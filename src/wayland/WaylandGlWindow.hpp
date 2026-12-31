#pragma once

#include "render/GlRenderer.hpp"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <wayland-client.h>
#include <wayland-egl.h>
#include <xkbcommon/xkbcommon.h>

#include <cstdint>
#include <functional>
#include <string>

struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;

namespace geckgo {

struct KeyEvent {
  uint32_t time = 0;
  uint32_t keysym = 0;
  uint32_t hardware_key_code = 0;  // evdev + 8 (XKB keycode)
  bool pressed = true;
  std::string utf8;
  bool ctrl = false;
  bool alt = false;
  bool shift = false;
};

struct PointerEvent {
  enum class Kind { Motion, ButtonDown, ButtonUp, Scroll };
  Kind kind = Kind::Motion;
  uint32_t time = 0;
  double x = 0.0;
  double y = 0.0;
  uint32_t button = 0;  // BTN_LEFT = 272, BTN_RIGHT = 273, BTN_MIDDLE = 274
  double scroll_y = 0.0;
};

class WaylandGlWindow {
 public:
  WaylandGlWindow() = default;
  ~WaylandGlWindow();

  WaylandGlWindow(const WaylandGlWindow&) = delete;
  WaylandGlWindow& operator=(const WaylandGlWindow&) = delete;

  bool open(const std::string& title, const std::string& app_id, uint32_t initial_w = 1120, uint32_t initial_h = 740);
  void set_title(const std::string& title);

  uint32_t width() const { return width_; }
  uint32_t height() const { return height_; }
  bool is_closing() const { return closing_; }
  bool is_configured() const { return configured_; }
  bool using_egl() const { return egl_active_; }
  EGLDisplay egl_display() const { return egl_display_; }
  GlRenderer& renderer() { return renderer_; }
  void request_close() { closing_ = true; }

  bool begin_frame(Color4f clear_color);
  bool end_frame();

  // Poll and dispatch Wayland events (timeout_ms < 0 waits indefinitely).
  bool poll_events(int timeout_ms = 8);

  void on_resize(std::function<void(uint32_t, uint32_t)> cb) { resize_cb_ = std::move(cb); }
  void on_key(std::function<void(const KeyEvent&)> cb) { key_cb_ = std::move(cb); }
  void on_pointer(std::function<void(const PointerEvent&)> cb) { pointer_cb_ = std::move(cb); }
  void on_redraw_needed(std::function<void()> cb) { redraw_cb_ = std::move(cb); }

 private:
  bool init_egl();
  void destroy_egl();
  void present_shm_fallback(Color4f clear_color);
  void destroy_shm_buffer();

  wl_display* display_ = nullptr;
  wl_registry* registry_ = nullptr;
  wl_compositor* compositor_ = nullptr;
  wl_shm* shm_ = nullptr;
  wl_seat* seat_ = nullptr;
  wl_pointer* pointer_ = nullptr;
  wl_keyboard* keyboard_ = nullptr;
  wl_surface* surface_ = nullptr;

  xdg_wm_base* xdg_wm_base_ = nullptr;
  xdg_surface* xdg_surface_ = nullptr;
  xdg_toplevel* xdg_toplevel_ = nullptr;

  // EGL / OpenGL ES 2 state
  wl_egl_window* egl_window_ = nullptr;
  EGLDisplay egl_display_ = EGL_NO_DISPLAY;
  EGLContext egl_context_ = EGL_NO_CONTEXT;
  EGLSurface egl_surface_ = EGL_NO_SURFACE;
  bool egl_active_ = false;
  GlRenderer renderer_;

  // Minimal SHM fallback (only used on headless/no-GPU compositors)
  wl_buffer* shm_buffer_ = nullptr;
  void* shm_data_ = nullptr;
  size_t shm_size_ = 0;

  // xkbcommon keyboard state
  xkb_context* xkb_ctx_ = nullptr;
  xkb_keymap* xkb_keymap_ = nullptr;
  xkb_state* xkb_state_ = nullptr;

  uint32_t width_ = 1120;
  uint32_t height_ = 740;
  double pointer_x_ = 0.0;
  double pointer_y_ = 0.0;
  bool configured_ = false;
  bool closing_ = false;

  std::function<void(uint32_t, uint32_t)> resize_cb_;
  std::function<void(const KeyEvent&)> key_cb_;
  std::function<void(const PointerEvent&)> pointer_cb_;
  std::function<void()> redraw_cb_;

  static void handle_registry_global(void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver);
  static void handle_xdg_surface_configure(void* data, xdg_surface* s, uint32_t serial);
  static void handle_xdg_toplevel_configure(void* data, xdg_toplevel* t, int32_t w, int32_t h, wl_array* states);
  static void handle_xdg_toplevel_close(void* data, xdg_toplevel* t);
  static void handle_seat_capabilities(void* data, wl_seat* seat, uint32_t caps);
  static void handle_pointer_enter(void* data, wl_pointer* p, uint32_t serial, wl_surface* s, wl_fixed_t sx, wl_fixed_t sy);
  static void handle_pointer_motion(void* data, wl_pointer* p, uint32_t time, wl_fixed_t sx, wl_fixed_t sy);
  static void handle_pointer_button(void* data, wl_pointer* p, uint32_t serial, uint32_t time, uint32_t button, uint32_t state);
  static void handle_pointer_axis(void* data, wl_pointer* p, uint32_t time, uint32_t axis, wl_fixed_t value);
  static void handle_keyboard_keymap(void* data, wl_keyboard* k, uint32_t format, int32_t fd, uint32_t size);
  static void handle_keyboard_key(void* data, wl_keyboard* k, uint32_t serial, uint32_t time, uint32_t key, uint32_t state);
  static void handle_keyboard_modifiers(void* data, wl_keyboard* k, uint32_t serial, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group);
};

}  // namespace geckgo
