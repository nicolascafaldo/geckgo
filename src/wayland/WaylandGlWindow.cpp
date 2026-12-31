#include "wayland/WaylandGlWindow.hpp"
#include "xdg-shell-client-protocol.h"

#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>

namespace geckgo {

namespace {

void xdg_wm_base_ping(void*, xdg_wm_base* wm_base, uint32_t serial) {
  xdg_wm_base_pong(wm_base, serial);
}
constexpr xdg_wm_base_listener kWmBaseListener = {.ping = xdg_wm_base_ping};

constexpr const char* kVertShader = R"GLSL(
attribute vec2 aPos;
attribute vec2 aUv;
varying vec2 vUv;
void main() {
  vUv = aUv;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

constexpr const char* kFragShader = R"GLSL(
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
void main() {
  gl_FragColor = texture2D(uTex, vUv);
}
)GLSL";

GLuint compile_shader(GLenum type, const char* src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    glDeleteShader(s);
    return 0;
  }
  return s;
}

}  // namespace

WaylandGlWindow::~WaylandGlWindow() {
  destroy_egl();
  destroy_shm_buffer();
  if (xkb_state_) xkb_state_unref(xkb_state_);
  if (xkb_keymap_) xkb_keymap_unref(xkb_keymap_);
  if (xkb_ctx_) xkb_context_unref(xkb_ctx_);
  if (pointer_) wl_pointer_destroy(pointer_);
  if (keyboard_) wl_keyboard_destroy(keyboard_);
  if (seat_) wl_seat_destroy(seat_);
  if (xdg_toplevel_) xdg_toplevel_destroy(xdg_toplevel_);
  if (xdg_surface_) xdg_surface_destroy(xdg_surface_);
  if (surface_) wl_surface_destroy(surface_);
  if (xdg_wm_base_) xdg_wm_base_destroy(xdg_wm_base_);
  if (shm_) wl_shm_destroy(shm_);
  if (compositor_) wl_compositor_destroy(compositor_);
  if (registry_) wl_registry_destroy(registry_);
  if (display_) wl_display_disconnect(display_);
}

void WaylandGlWindow::destroy_egl() {
  if (egl_display_ != EGL_NO_DISPLAY) {
    eglMakeCurrent(egl_display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (gl_texture_) glDeleteTextures(1, &gl_texture_);
    if (gl_vbo_) glDeleteBuffers(1, &gl_vbo_);
    if (gl_program_) glDeleteProgram(gl_program_);
    if (egl_surface_ != EGL_NO_SURFACE) eglDestroySurface(egl_display_, egl_surface_);
    if (egl_context_ != EGL_NO_CONTEXT) eglDestroyContext(egl_display_, egl_context_);
    eglTerminate(egl_display_);
  }
  if (egl_window_) wl_egl_window_destroy(egl_window_);
  egl_window_ = nullptr;
  egl_display_ = EGL_NO_DISPLAY;
  egl_context_ = EGL_NO_CONTEXT;
  egl_surface_ = EGL_NO_SURFACE;
  gl_program_ = 0;
  gl_texture_ = 0;
  gl_vbo_ = 0;
  egl_active_ = false;
}

void WaylandGlWindow::destroy_shm_buffer() {
  if (shm_buffer_) {
    wl_buffer_destroy(shm_buffer_);
    shm_buffer_ = nullptr;
  }
  if (shm_data_ && shm_data_ != MAP_FAILED) {
    munmap(shm_data_, shm_size_);
    shm_data_ = nullptr;
    shm_size_ = 0;
  }
}

bool WaylandGlWindow::init_gl_quad() {
  GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertShader);
  GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kFragShader);
  if (!vs || !fs) return false;

  gl_program_ = glCreateProgram();
  glAttachShader(gl_program_, vs);
  glAttachShader(gl_program_, fs);
  glBindAttribLocation(gl_program_, 0, "aPos");
  glBindAttribLocation(gl_program_, 1, "aUv");
  glLinkProgram(gl_program_);
  glDeleteShader(vs);
  glDeleteShader(fs);

  GLint linked = 0;
  glGetProgramiv(gl_program_, GL_LINK_STATUS, &linked);
  if (!linked) return false;

  // Fullscreen triangle strip with top-left UV origin
  const float verts[] = {
      -1.0f,  1.0f, 0.0f, 0.0f,
      -1.0f, -1.0f, 0.0f, 1.0f,
       1.0f,  1.0f, 1.0f, 0.0f,
       1.0f, -1.0f, 1.0f, 1.0f,
  };
  glGenBuffers(1, &gl_vbo_);
  glBindBuffer(GL_ARRAY_BUFFER, gl_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

  glGenTextures(1, &gl_texture_);
  glBindTexture(GL_TEXTURE_2D, gl_texture_);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return true;
}

bool WaylandGlWindow::init_egl() {
  egl_display_ = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(display_));
  if (egl_display_ == EGL_NO_DISPLAY) return false;
  if (!eglInitialize(egl_display_, nullptr, nullptr)) {
    egl_display_ = EGL_NO_DISPLAY;
    return false;
  }

  const EGLint cfg_attribs[] = {
      EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
      EGL_RED_SIZE, 8,
      EGL_GREEN_SIZE, 8,
      EGL_BLUE_SIZE, 8,
      EGL_ALPHA_SIZE, 8,
      EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
      EGL_NONE,
  };
  EGLConfig config = nullptr;
  EGLint num_cfg = 0;
  if (!eglChooseConfig(egl_display_, cfg_attribs, &config, 1, &num_cfg) || num_cfg < 1) {
    destroy_egl();
    return false;
  }

  const EGLint ctx_attribs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
  egl_context_ = eglCreateContext(egl_display_, config, EGL_NO_CONTEXT, ctx_attribs);
  if (egl_context_ == EGL_NO_CONTEXT) {
    destroy_egl();
    return false;
  }

  egl_window_ = wl_egl_window_create(surface_, static_cast<int>(width_), static_cast<int>(height_));
  if (!egl_window_) {
    destroy_egl();
    return false;
  }

  egl_surface_ = eglCreateWindowSurface(
      egl_display_, config, reinterpret_cast<EGLNativeWindowType>(egl_window_), nullptr);
  if (egl_surface_ == EGL_NO_SURFACE) {
    destroy_egl();
    return false;
  }

  if (!eglMakeCurrent(egl_display_, egl_surface_, egl_surface_, egl_context_)) {
    destroy_egl();
    return false;
  }
  eglSwapInterval(egl_display_, 0);

  if (!init_gl_quad()) {
    destroy_egl();
    return false;
  }

  egl_active_ = true;
  return true;
}

bool WaylandGlWindow::present_via_egl(const uint32_t* pixels, uint32_t w, uint32_t h) {
  if (!egl_active_) return false;
  if (egl_window_) {
    wl_egl_window_resize(egl_window_, static_cast<int>(w), static_cast<int>(h), 0, 0);
  }
  glViewport(0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h));
  glUseProgram(gl_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, gl_texture_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, static_cast<GLsizei>(w), static_cast<GLsizei>(h),
               0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  glUniform1i(glGetUniformLocation(gl_program_, "uTex"), 0);

  glBindBuffer(GL_ARRAY_BUFFER, gl_vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  return eglSwapBuffers(egl_display_, egl_surface_) == EGL_TRUE;
}

bool WaylandGlWindow::present_via_shm(const uint32_t* pixels, uint32_t w, uint32_t h) {
  if (!shm_ || !surface_) return false;
  const uint32_t stride = w * 4u;
  const size_t size = static_cast<size_t>(stride) * h;

  destroy_shm_buffer();

  int fd = memfd_create("geckgo-shm", MFD_CLOEXEC);
  if (fd < 0) return false;
  if (ftruncate(fd, static_cast<off_t>(size)) < 0) {
    close(fd);
    return false;
  }

  void* data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (data == MAP_FAILED) {
    close(fd);
    return false;
  }

  // Convert 0xAABBGGRR (GL_RGBA) -> 0xAARRGGBB (WL_SHM_FORMAT_XRGB8888)
  auto* dst = static_cast<uint32_t*>(data);
  const size_t count = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < count; ++i) {
    const uint32_t px = pixels[i];
    const uint32_t r = px & 0xFFu;
    const uint32_t g = (px >> 8) & 0xFFu;
    const uint32_t b = (px >> 16) & 0xFFu;
    dst[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
  }

  wl_shm_pool* pool = wl_shm_create_pool(shm_, fd, static_cast<int32_t>(size));
  close(fd);
  if (!pool) {
    munmap(data, size);
    return false;
  }

  wl_buffer* buffer = wl_shm_pool_create_buffer(
      pool, 0, static_cast<int32_t>(w), static_cast<int32_t>(h),
      static_cast<int32_t>(stride), WL_SHM_FORMAT_XRGB8888);
  wl_shm_pool_destroy(pool);
  if (!buffer) {
    munmap(data, size);
    return false;
  }

  shm_buffer_ = buffer;
  shm_data_ = data;
  shm_size_ = size;

  wl_surface_attach(surface_, shm_buffer_, 0, 0);
  wl_surface_damage_buffer(surface_, 0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h));
  wl_surface_commit(surface_);
  wl_display_flush(display_);
  return true;
}

bool WaylandGlWindow::present_rgba(const uint32_t* pixels, uint32_t w, uint32_t h) {
  if (!configured_ || !pixels || w == 0 || h == 0) return false;
  if (egl_active_) return present_via_egl(pixels, w, h);
  return present_via_shm(pixels, w, h);
}

void WaylandGlWindow::set_title(const std::string& title) {
  if (xdg_toplevel_) {
    xdg_toplevel_set_title(xdg_toplevel_, title.c_str());
    wl_display_flush(display_);
  }
}

void WaylandGlWindow::handle_registry_global(
    void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
    self->compositor_ = static_cast<wl_compositor*>(wl_registry_bind(reg, id, &wl_compositor_interface, std::min(ver, 4u)));
  } else if (std::strcmp(iface, wl_shm_interface.name) == 0) {
    self->shm_ = static_cast<wl_shm*>(wl_registry_bind(reg, id, &wl_shm_interface, 1u));
  } else if (std::strcmp(iface, xdg_wm_base_interface.name) == 0) {
    self->xdg_wm_base_ = static_cast<xdg_wm_base*>(wl_registry_bind(reg, id, &xdg_wm_base_interface, std::min(ver, 2u)));
    xdg_wm_base_add_listener(self->xdg_wm_base_, &kWmBaseListener, self);
  } else if (std::strcmp(iface, wl_seat_interface.name) == 0) {
    self->seat_ = static_cast<wl_seat*>(wl_registry_bind(reg, id, &wl_seat_interface, std::min(ver, 5u)));
    static constexpr wl_seat_listener kSeatListener = {
        .capabilities = handle_seat_capabilities,
        .name = [](void*, wl_seat*, const char*) {},
    };
    wl_seat_add_listener(self->seat_, &kSeatListener, self);
  }
}

void WaylandGlWindow::handle_xdg_surface_configure(void* data, xdg_surface* s, uint32_t serial) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  xdg_surface_ack_configure(s, serial);
  self->configured_ = true;
  if (self->redraw_cb_) self->redraw_cb_();
}

void WaylandGlWindow::handle_xdg_toplevel_configure(
    void* data, xdg_toplevel*, int32_t w, int32_t h, wl_array*) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (w > 0 && h > 0) {
    const uint32_t nw = static_cast<uint32_t>(w);
    const uint32_t nh = static_cast<uint32_t>(h);
    if (nw != self->width_ || nh != self->height_) {
      self->width_ = nw;
      self->height_ = nh;
      if (self->resize_cb_) self->resize_cb_(nw, nh);
    }
  }
}

void WaylandGlWindow::handle_xdg_toplevel_close(void* data, xdg_toplevel*) {
  static_cast<WaylandGlWindow*>(data)->closing_ = true;
}

void WaylandGlWindow::handle_seat_capabilities(void* data, wl_seat* seat, uint32_t caps) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if ((caps & WL_SEAT_CAPABILITY_POINTER) && !self->pointer_) {
    self->pointer_ = wl_seat_get_pointer(seat);
    static constexpr wl_pointer_listener kPointerListener = {
        .enter = handle_pointer_enter,
        .leave = [](void*, wl_pointer*, uint32_t, wl_surface*) {},
        .motion = handle_pointer_motion,
        .button = handle_pointer_button,
        .axis = handle_pointer_axis,
        .frame = [](void*, wl_pointer*) {},
        .axis_source = [](void*, wl_pointer*, uint32_t) {},
        .axis_stop = [](void*, wl_pointer*, uint32_t, uint32_t) {},
        .axis_discrete = [](void*, wl_pointer*, uint32_t, int32_t) {},
        .axis_value120 = [](void*, wl_pointer*, uint32_t, int32_t) {},
        .axis_relative_direction = [](void*, wl_pointer*, uint32_t, uint32_t) {},
    };
    wl_pointer_add_listener(self->pointer_, &kPointerListener, self);
  }
  if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !self->keyboard_) {
    self->keyboard_ = wl_seat_get_keyboard(seat);
    static constexpr wl_keyboard_listener kKbListener = {
        .keymap = handle_keyboard_keymap,
        .enter = [](void*, wl_keyboard*, uint32_t, wl_surface*, wl_array*) {},
        .leave = [](void*, wl_keyboard*, uint32_t, wl_surface*) {},
        .key = handle_keyboard_key,
        .modifiers = handle_keyboard_modifiers,
        .repeat_info = [](void*, wl_keyboard*, int32_t, int32_t) {},
    };
    wl_keyboard_add_listener(self->keyboard_, &kKbListener, self);
  }
}

void WaylandGlWindow::handle_pointer_enter(
    void* data, wl_pointer*, uint32_t, wl_surface*, wl_fixed_t sx, wl_fixed_t sy) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  self->pointer_x_ = wl_fixed_to_double(sx);
  self->pointer_y_ = wl_fixed_to_double(sy);
}

void WaylandGlWindow::handle_pointer_motion(void* data, wl_pointer*, uint32_t, wl_fixed_t sx, wl_fixed_t sy) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  self->pointer_x_ = wl_fixed_to_double(sx);
  self->pointer_y_ = wl_fixed_to_double(sy);
  if (self->pointer_cb_) {
    self->pointer_cb_(PointerEvent{PointerEvent::Kind::Motion, self->pointer_x_, self->pointer_y_, 0, 0.0});
  }
}

void WaylandGlWindow::handle_pointer_button(
    void* data, wl_pointer*, uint32_t, uint32_t, uint32_t button, uint32_t state) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (self->pointer_cb_) {
    PointerEvent ev;
    ev.kind = (state == WL_POINTER_BUTTON_STATE_PRESSED) ? PointerEvent::Kind::ButtonDown : PointerEvent::Kind::ButtonUp;
    ev.x = self->pointer_x_;
    ev.y = self->pointer_y_;
    ev.button = button;
    self->pointer_cb_(ev);
  }
}

void WaylandGlWindow::handle_pointer_axis(void* data, wl_pointer*, uint32_t, uint32_t axis, wl_fixed_t value) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL && self->pointer_cb_) {
    PointerEvent ev;
    ev.kind = PointerEvent::Kind::Scroll;
    ev.x = self->pointer_x_;
    ev.y = self->pointer_y_;
    ev.scroll_y = wl_fixed_to_double(value);
    self->pointer_cb_(ev);
  }
}

void WaylandGlWindow::handle_keyboard_keymap(void* data, wl_keyboard*, uint32_t format, int32_t fd, uint32_t size) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1) {
    close(fd);
    return;
  }
  char* map = static_cast<char*>(mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0));
  close(fd);
  if (map == MAP_FAILED) return;

  if (self->xkb_state_) xkb_state_unref(self->xkb_state_);
  if (self->xkb_keymap_) xkb_keymap_unref(self->xkb_keymap_);
  self->xkb_keymap_ = xkb_keymap_new_from_string(
      self->xkb_ctx_, map, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
  munmap(map, size);
  if (self->xkb_keymap_) {
    self->xkb_state_ = xkb_state_new(self->xkb_keymap_);
  }
}

void WaylandGlWindow::handle_keyboard_key(
    void* data, wl_keyboard*, uint32_t, uint32_t, uint32_t key, uint32_t state) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (state != WL_KEYBOARD_KEY_STATE_PRESSED || !self->xkb_state_ || !self->key_cb_) return;

  const xkb_keycode_t keycode = key + 8;
  const xkb_keysym_t sym = xkb_state_key_get_one_sym(self->xkb_state_, keycode);
  char buf[32] = {};
  const int n = xkb_state_key_get_utf8(self->xkb_state_, keycode, buf, sizeof(buf));

  KeyEvent ev;
  ev.keysym = sym;
  if (n > 0) ev.utf8.assign(buf, static_cast<size_t>(n));
  ev.ctrl = xkb_state_mod_name_is_active(self->xkb_state_, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0;
  ev.alt = xkb_state_mod_name_is_active(self->xkb_state_, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0;
  ev.shift = xkb_state_mod_name_is_active(self->xkb_state_, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0;
  self->key_cb_(ev);
}

void WaylandGlWindow::handle_keyboard_modifiers(
    void* data, wl_keyboard*, uint32_t, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
  auto* self = static_cast<WaylandGlWindow*>(data);
  if (self->xkb_state_) {
    xkb_state_update_mask(self->xkb_state_, depressed, latched, locked, 0, 0, group);
  }
}

bool WaylandGlWindow::open(const std::string& title, const std::string& app_id, uint32_t initial_w, uint32_t initial_h) {
  width_ = initial_w;
  height_ = initial_h;
  xkb_ctx_ = xkb_context_new(XKB_CONTEXT_NO_FLAGS);

  display_ = wl_display_connect(nullptr);
  if (!display_) {
    std::fprintf(stderr, "geckgo: failed to connect to Wayland display\n");
    return false;
  }

  static constexpr wl_registry_listener kRegListener = {
      .global = handle_registry_global,
      .global_remove = [](void*, wl_registry*, uint32_t) {},
  };
  registry_ = wl_display_get_registry(display_);
  wl_registry_add_listener(registry_, &kRegListener, this);
  wl_display_roundtrip(display_);

  if (!compositor_ || !xdg_wm_base_) {
    std::fprintf(stderr, "geckgo: compositor missing wl_compositor or xdg_wm_base\n");
    return false;
  }

  surface_ = wl_compositor_create_surface(compositor_);
  xdg_surface_ = xdg_wm_base_get_xdg_surface(xdg_wm_base_, surface_);
  static constexpr xdg_surface_listener kXdgSurfaceListener = {
      .configure = handle_xdg_surface_configure,
  };
  xdg_surface_add_listener(xdg_surface_, &kXdgSurfaceListener, this);

  xdg_toplevel_ = xdg_surface_get_toplevel(xdg_surface_);
  static constexpr xdg_toplevel_listener kXdgToplevelListener = {
      .configure = handle_xdg_toplevel_configure,
      .close = handle_xdg_toplevel_close,
      .configure_bounds = [](void*, xdg_toplevel*, int32_t, int32_t) {},
      .wm_capabilities = [](void*, xdg_toplevel*, wl_array*) {},
  };
  xdg_toplevel_add_listener(xdg_toplevel_, &kXdgToplevelListener, this);
  xdg_toplevel_set_app_id(xdg_toplevel_, app_id.c_str());
  xdg_toplevel_set_title(xdg_toplevel_, title.c_str());
  // Explicitly no min/max size constraints so tiling WMs tile immediately!

  if (!init_egl()) {
    std::fprintf(stderr, "geckgo: EGL/OpenGL ES unavailable; using wl_shm software presentation\n");
  }

  wl_surface_commit(surface_);
  if (wl_display_roundtrip(display_) < 0) {
    const int err = wl_display_get_error(display_);
    std::fprintf(stderr, "geckgo: Wayland roundtrip failed (%d: %s)\n", err, std::strerror(err));
    return false;
  }
  wl_display_flush(display_);
  return true;
}

bool WaylandGlWindow::poll_events(int timeout_ms) {
  if (!display_ || closing_) return false;
  if (wl_display_dispatch_pending(display_) < 0) return false;
  while (wl_display_flush(display_) < 0) {
    if (errno == EAGAIN) break;
    return false;
  }

  struct pollfd pfd {};
  pfd.fd = wl_display_get_fd(display_);
  pfd.events = POLLIN;
  if (poll(&pfd, 1, timeout_ms) > 0 && (pfd.revents & POLLIN)) {
    if (wl_display_dispatch(display_) < 0) return false;
  }
  return !closing_;
}

}  // namespace geckgo
