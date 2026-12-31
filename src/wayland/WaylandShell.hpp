#pragma once

#include <wayland-client.h>
#include <wayland-egl.h>
#include <cstdint>
#include <functional>
#include <string>

struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;
struct wp_fractional_scale_manager_v1;
struct wp_fractional_scale_v1;
struct zwp_linux_dmabuf_v1;
struct wp_linux_drm_syncobj_manager_v1;
struct wp_linux_drm_syncobj_surface_v1;

namespace geckgo {

struct SurfaceMetrics {
  uint32_t logical_width = 1440;
  uint32_t logical_height = 900;
  uint32_t scale_120ths = 120;
  bool drm_explicit_sync_active = false;
  bool dmabuf_zero_copy_active = false;
};

class WaylandShell {
 public:
  WaylandShell() = default;
  ~WaylandShell();

  WaylandShell(const WaylandShell&) = delete;
  WaylandShell& operator=(const WaylandShell&) = delete;

  bool connect_and_create_toplevel(const std::string& app_title, uint32_t width, uint32_t height);
  int display_fd() const;
  bool dispatch_pending();
  bool flush();
  void request_close();
  bool is_closing() const { return closing_; }

  wl_display* display() const { return display_; }
  wl_surface* surface() const { return surface_; }
  wl_egl_window* egl_window() const { return egl_window_; }
  const SurfaceMetrics& metrics() const { return metrics_; }

  void on_resize(std::function<void(uint32_t, uint32_t, uint32_t)> cb) { resize_cb_ = std::move(cb); }

 private:
  wl_display* display_ = nullptr;
  wl_registry* registry_ = nullptr;
  wl_compositor* compositor_ = nullptr;
  wl_shm* shm_ = nullptr;
  wl_surface* surface_ = nullptr;
  wl_egl_window* egl_window_ = nullptr;
  wl_buffer* shm_buffer_ = nullptr;
  void* shm_data_ = nullptr;
  size_t shm_size_ = 0;

  xdg_wm_base* xdg_wm_base_ = nullptr;
  xdg_surface* xdg_surface_ = nullptr;
  xdg_toplevel* xdg_toplevel_ = nullptr;

  wp_fractional_scale_manager_v1* fractional_mgr_ = nullptr;
  wp_fractional_scale_v1* fractional_scale_ = nullptr;
  zwp_linux_dmabuf_v1* dmabuf_ = nullptr;
  wp_linux_drm_syncobj_manager_v1* syncobj_mgr_ = nullptr;
  wp_linux_drm_syncobj_surface_v1* syncobj_surface_ = nullptr;

  SurfaceMetrics metrics_{};
  bool configured_ = false;
  bool closing_ = false;
  std::function<void(uint32_t, uint32_t, uint32_t)> resize_cb_;

  void destroy_shm_buffer();
  bool render_and_commit_frame();

  static void handle_registry_global(void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver);
  static void handle_xdg_surface_configure(void* data, xdg_surface* xdg_surface, uint32_t serial);
  static void handle_xdg_toplevel_configure(void* data, xdg_toplevel* toplevel, int32_t width, int32_t height, wl_array* states);
  static void handle_xdg_toplevel_close(void* data, xdg_toplevel* toplevel);
};

}  // namespace geckgo
