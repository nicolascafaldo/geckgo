#include "wayland/WaylandShell.hpp"

#include "fractional-scale-v1-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"
#include "linux-drm-syncobj-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

#include <sys/mman.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace geckgo {

namespace {
void xdg_wm_base_ping(void*, xdg_wm_base* wm_base, uint32_t serial) {
  xdg_wm_base_pong(wm_base, serial);
}
constexpr xdg_wm_base_listener kWmBaseListener = {.ping = xdg_wm_base_ping};
}  // namespace

WaylandShell::~WaylandShell() {
  destroy_shm_buffer();
  if (syncobj_surface_) wp_linux_drm_syncobj_surface_v1_destroy(syncobj_surface_);
  if (fractional_scale_) wp_fractional_scale_v1_destroy(fractional_scale_);
  if (egl_window_) wl_egl_window_destroy(egl_window_);
  if (xdg_toplevel_) xdg_toplevel_destroy(xdg_toplevel_);
  if (xdg_surface_) xdg_surface_destroy(xdg_surface_);
  if (surface_) wl_surface_destroy(surface_);
  if (shm_) wl_shm_destroy(shm_);
  if (display_) wl_display_disconnect(display_);
}

void WaylandShell::destroy_shm_buffer() {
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

bool WaylandShell::render_and_commit_frame() {
  if (!shm_ || !surface_) return false;
  const uint32_t width = std::max(metrics_.logical_width, 320u);
  const uint32_t height = std::max(metrics_.logical_height, 240u);
  const uint32_t stride = width * 4u;
  const size_t size = static_cast<size_t>(stride) * height;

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

  // Paint a clean dark GeckGo chrome frame (ARGB8888):
  // - 3px top accent bar (#2f6feb)
  // - 84px header bar (#141923) with 1px bottom border (#222938)
  // - Viewport canvas (#0d1016)
  auto* pixels = static_cast<uint32_t*>(data);
  constexpr uint32_t kAccent = 0xFF2F6FEBu;
  constexpr uint32_t kHeaderBg = 0xFF141923u;
  constexpr uint32_t kBorder = 0xFF222938u;
  constexpr uint32_t kCanvasBg = 0xFF0D1016u;
  constexpr uint32_t kHeaderHeight = 84u;

  for (uint32_t y = 0; y < height; ++y) {
    uint32_t row_color = kCanvasBg;
    if (y < 3u) {
      row_color = kAccent;
    } else if (y < kHeaderHeight - 1u) {
      row_color = kHeaderBg;
    } else if (y == kHeaderHeight - 1u) {
      row_color = kBorder;
    }
    uint32_t* row = pixels + static_cast<size_t>(y) * width;
    std::fill_n(row, width, row_color);
  }

  wl_shm_pool* pool = wl_shm_create_pool(shm_, fd, static_cast<int32_t>(size));
  close(fd);
  if (!pool) {
    munmap(data, size);
    return false;
  }

  wl_buffer* buffer = wl_shm_pool_create_buffer(
      pool, 0, static_cast<int32_t>(width), static_cast<int32_t>(height),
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
  wl_surface_damage_buffer(surface_, 0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height));
  wl_surface_commit(surface_);
  return true;
}

void WaylandShell::handle_xdg_surface_configure(void* data, xdg_surface* xdg_surface, uint32_t serial) {
  auto* self = static_cast<WaylandShell*>(data);
  xdg_surface_ack_configure(xdg_surface, serial);
  self->configured_ = true;
  self->render_and_commit_frame();
}

void WaylandShell::handle_xdg_toplevel_configure(
    void* data, xdg_toplevel*, int32_t width, int32_t height, wl_array*) {
  auto* self = static_cast<WaylandShell*>(data);
  if (width > 0 && height > 0) {
    self->metrics_.logical_width = static_cast<uint32_t>(width);
    self->metrics_.logical_height = static_cast<uint32_t>(height);
    const uint32_t phys_w = static_cast<uint32_t>(std::lround(width * (self->metrics_.scale_120ths / 120.0)));
    const uint32_t phys_h = static_cast<uint32_t>(std::lround(height * (self->metrics_.scale_120ths / 120.0)));
    if (self->egl_window_) {
      wl_egl_window_resize(self->egl_window_, static_cast<int>(phys_w), static_cast<int>(phys_h), 0, 0);
    }
    if (self->resize_cb_) {
      self->resize_cb_(self->metrics_.logical_width, self->metrics_.logical_height, self->metrics_.scale_120ths);
    }
  }
}

void WaylandShell::handle_xdg_toplevel_close(void* data, xdg_toplevel*) {
  auto* self = static_cast<WaylandShell*>(data);
  self->request_close();
}

void WaylandShell::handle_registry_global(
    void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver) {
  auto* self = static_cast<WaylandShell*>(data);
  if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
    self->compositor_ = static_cast<wl_compositor*>(wl_registry_bind(reg, id, &wl_compositor_interface, std::min(ver, 6u)));
  } else if (std::strcmp(iface, wl_shm_interface.name) == 0) {
    self->shm_ = static_cast<wl_shm*>(wl_registry_bind(reg, id, &wl_shm_interface, 1u));
  } else if (std::strcmp(iface, xdg_wm_base_interface.name) == 0) {
    self->xdg_wm_base_ = static_cast<xdg_wm_base*>(wl_registry_bind(reg, id, &xdg_wm_base_interface, std::min(ver, 6u)));
    xdg_wm_base_add_listener(self->xdg_wm_base_, &kWmBaseListener, self);
  } else if (std::strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0) {
    self->fractional_mgr_ = static_cast<wp_fractional_scale_manager_v1*>(wl_registry_bind(reg, id, &wp_fractional_scale_manager_v1_interface, 1));
  } else if (std::strcmp(iface, zwp_linux_dmabuf_v1_interface.name) == 0) {
    self->dmabuf_ = static_cast<zwp_linux_dmabuf_v1*>(wl_registry_bind(reg, id, &zwp_linux_dmabuf_v1_interface, std::min(ver, 4u)));
    self->metrics_.dmabuf_zero_copy_active = true;
  } else if (std::strcmp(iface, wp_linux_drm_syncobj_manager_v1_interface.name) == 0) {
    self->syncobj_mgr_ = static_cast<wp_linux_drm_syncobj_manager_v1*>(wl_registry_bind(reg, id, &wp_linux_drm_syncobj_manager_v1_interface, 1));
    self->metrics_.drm_explicit_sync_active = true;
  }
}

bool WaylandShell::connect_and_create_toplevel(const std::string& app_title, uint32_t width, uint32_t height) {
  metrics_.logical_width = width;
  metrics_.logical_height = height;

  display_ = wl_display_connect(nullptr);
  if (!display_) return false;

  static constexpr wl_registry_listener kRegListener = {
      .global = handle_registry_global,
      .global_remove = [](void*, wl_registry*, uint32_t) {},
  };
  registry_ = wl_display_get_registry(display_);
  wl_registry_add_listener(registry_, &kRegListener, this);
  wl_display_roundtrip(display_);
  if (!compositor_ || !xdg_wm_base_ || !shm_) return false;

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
  xdg_toplevel_set_app_id(xdg_toplevel_, "org.geckgo.Browser");
  xdg_toplevel_set_title(xdg_toplevel_, app_title.c_str());

  // Note: Do not attach wp_linux_drm_syncobj_surface_v1 to a wl_shm surface;
  // linux-drm-syncobj-v1 raises a fatal unsupported_buffer / no_acquire_point
  // protocol error if a buffer without explicit DRM syncobj timelines is committed.
  if (fractional_mgr_) {
    fractional_scale_ = wp_fractional_scale_manager_v1_get_fractional_scale(fractional_mgr_, surface_);
    static constexpr wp_fractional_scale_v1_listener kScaleListener = {
        .preferred_scale = [](void* data, wp_fractional_scale_v1*, uint32_t scale) {
          auto* self = static_cast<WaylandShell*>(data);
          self->metrics_.scale_120ths = scale;
          if (self->resize_cb_) self->resize_cb_(self->metrics_.logical_width, self->metrics_.logical_height, scale);
        },
    };
    wp_fractional_scale_v1_add_listener(fractional_scale_, &kScaleListener, this);
  }

  // Initial empty commit triggers the compositor's xdg_surface.configure event.
  wl_surface_commit(surface_);
  if (wl_display_roundtrip(display_) < 0) {
    const int err = wl_display_get_error(display_);
    if (err == EPROTO) {
      const wl_interface* iface = nullptr;
      uint32_t id = 0;
      uint32_t code = wl_display_get_protocol_error(display_, &iface, &id);
      std::fprintf(stderr, "geckgo: Wayland protocol error on %s@%u: code %u\n",
                   iface ? iface->name : "unknown", id, code);
    } else {
      std::fprintf(stderr, "geckgo: Wayland roundtrip failed (error %d: %s)\n", err, std::strerror(err));
    }
    return false;
  }
  wl_display_flush(display_);
  return true;
}

int WaylandShell::display_fd() const {
  return display_ ? wl_display_get_fd(display_) : -1;
}

bool WaylandShell::dispatch_pending() {
  if (!display_) return false;
  if (wl_display_dispatch_pending(display_) < 0) {
    const int err = wl_display_get_error(display_);
    if (err == EPROTO) {
      const wl_interface* iface = nullptr;
      uint32_t id = 0;
      uint32_t code = wl_display_get_protocol_error(display_, &iface, &id);
      std::fprintf(stderr, "geckgo: Wayland protocol error on %s@%u: code %u\n",
                   iface ? iface->name : "unknown", id, code);
    } else {
      std::fprintf(stderr, "geckgo: Wayland dispatch error %d (%s)\n", err, std::strerror(err));
    }
    return false;
  }
  return true;
}

bool WaylandShell::flush() {
  if (!display_) return false;
  while (wl_display_flush(display_) < 0) {
    if (errno == EAGAIN) return true;
    std::fprintf(stderr, "geckgo: Wayland flush failed: %s\n", std::strerror(errno));
    return false;
  }
  return true;
}

void WaylandShell::request_close() {
  closing_ = true;
}

}  // namespace geckgo
