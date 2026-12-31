#pragma once

#include "net/LanGuardObserver.hpp"
#include "wayland/WaylandGlWindow.hpp"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace geckgo {

// Full-featured WebKit browser engine (JavaScriptCore JIT/WASM, HTML5, CSS3, WebGL,
// Audio/Video, WebSockets) via WPE WebKit + WPEBackend-fdo EGLImage compositing.
// Strictly zero GTK, zero GDK, zero Qt, zero MATE, zero X11.
class WpeEngine {
 public:
  static bool is_compiled_in();
  static bool init_global(EGLDisplay egl_display);
  static void pump_events();
};

class WpeWebView {
 public:
  WpeWebView(LanGuardObserver& guard, uint32_t width, uint32_t height);
  ~WpeWebView();

  WpeWebView(const WpeWebView&) = delete;
  WpeWebView& operator=(const WpeWebView&) = delete;

  bool is_valid() const;
  void resize(uint32_t width, uint32_t height);
  void load_uri(const std::string& uri);
  void load_html(const std::string& html, const std::string& base_uri);
  void go_back();
  void go_forward();
  void reload();
  bool can_go_back() const;
  bool can_go_forward() const;

  void dispatch_pointer_motion(uint32_t time, int x, int y);
  void dispatch_pointer_button(uint32_t time, int x, int y, uint32_t button, bool pressed);
  void dispatch_pointer_scroll(uint32_t time, int x, int y, double scroll_y);
  void dispatch_key(const KeyEvent& ev);

  // Returns an OpenGL GL_TEXTURE_2D containing the latest composited WebKit frame (0 if not ready).
  GLuint texture_id();

  const std::string& title() const { return title_; }
  const std::string& uri() const { return uri_; }

  void on_frame_ready(std::function<void()> cb) { frame_cb_ = std::move(cb); }
  void on_title_changed(std::function<void(const std::string&)> cb) { title_cb_ = std::move(cb); }
  void on_uri_changed(std::function<void(const std::string&)> cb) { uri_cb_ = std::move(cb); }
  void on_blocked(std::function<void(const std::string&, const PolicyEvaluation&)> cb) { blocked_cb_ = std::move(cb); }

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string title_ = "New Tab";
  std::string uri_;
  std::function<void()> frame_cb_;
  std::function<void(const std::string&)> title_cb_;
  std::function<void(const std::string&)> uri_cb_;
  std::function<void(const std::string&, const PolicyEvaluation&)> blocked_cb_;
};

}  // namespace geckgo
