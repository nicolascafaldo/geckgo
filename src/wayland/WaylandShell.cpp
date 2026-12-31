#include "wayland/WaylandShell.hpp"

#include "fractional-scale-v1-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"
#include "linux-drm-syncobj-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace geckgo {

namespace {
void xdg_wm_base_ping(void*, xdg_wm_base* wm_base, uint32_t serial) {
  xdg_wm_base_pong(wm_base, serial);
}
constexpr xdg_wm_base_listener kWmBaseListener = {.ping = xdg_wm_base_ping};
}  // namespace

WaylandShell::~WaylandShell() {
  if (syncobj_surface_) wp_linux_drm_syncobj_surface_v1_destroy(syncobj_surface_);
  if (fractional_scale_) wp_fractional_scale_v1_destroy(fractional_scale_);
  if (egl_window_) wl_egl_window_destroy(egl_window_);
  if (xdg_toplevel_) xdg_toplevel_destroy(xdg_toplevel_);
  if (xdg_surface_) xdg_surface_destroy(xdg_surface_);
  if (surface_) wl_surface_destroy(surface_);
  if (display_) wl_display_disconnect(display_);
}

void WaylandShell::handle_registry_global(
    void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver) {
  auto* self = static_cast<WaylandShell*>(data);
  if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
    self->compositor_ = static_cast<wl_compositor*>(wl_registry_bind(reg, id, &wl_compositor_interface, std::min(ver, 6u)));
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
  if (!compositor_ || !xdg_wm_base_) return false;

  surface_ = wl_compositor_create_surface(compositor_);
  xdg_surface_ = xdg_wm_base_get_xdg_surface(xdg_wm_base_, surface_);
  xdg_toplevel_ = xdg_surface_get_toplevel(xdg_surface_);
  xdg_toplevel_set_app_id(xdg_toplevel_, "org.geckgo.Browser");
  xdg_toplevel_set_title(xdg_toplevel_, app_title.c_str());

  if (syncobj_mgr_) {
    syncobj_surface_ = wp_linux_drm_syncobj_manager_v1_get_surface(syncobj_mgr_, surface_);
  }
  if (fractional_mgr_) {
    fractional_scale_ = wp_fractional_scale_manager_v1_get_fractional_scale(fractional_mgr_, surface_);
    static constexpr wp_fractional_scale_v1_listener kScaleListener = {
        .preferred_scale = [](void* data, wp_fractional_scale_v1*, uint32_t scale) {
          auto* self = static_cast<WaylandShell*>(data);
          self->metrics_.scale_120ths = scale;
          const uint32_t phys_w = static_cast<uint32_t>(std::lround(self->metrics_.logical_width * (scale / 120.0)));
          const uint32_t phys_h = static_cast<uint32_t>(std::lround(self->metrics_.logical_height * (scale / 120.0)));
          if (self->egl_window_) wl_egl_window_resize(self->egl_window_, static_cast<int>(phys_w), static_cast<int>(phys_h), 0, 0);
          if (self->resize_cb_) self->resize_cb_(self->metrics_.logical_width, self->metrics_.logical_height, scale);
        },
    };
    wp_fractional_scale_v1_add_listener(fractional_scale_, &kScaleListener, this);
  }

  egl_window_ = wl_egl_window_create(surface_, static_cast<int>(width), static_cast<int>(height));
  wl_surface_commit(surface_);
  wl_display_roundtrip(display_);
  return true;
}

int WaylandShell::display_fd() const {
  return display_ ? wl_display_get_fd(display_) : -1;
}

bool WaylandShell::dispatch_pending() {
  if (!display_) return false;
  return wl_display_dispatch_pending(display_) >= 0;
}

void WaylandShell::request_close() {
  closing_ = true;
}

}  // namespace geckgo
