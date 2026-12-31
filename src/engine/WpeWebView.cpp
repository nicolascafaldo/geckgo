#include "engine/WpeWebView.hpp"

#include <cstdio>

#if defined(GECKGO_HAS_WPE_WEBKIT) && GECKGO_HAS_WPE_WEBKIT == 1

#include <EGL/eglext.h>
#include <GLES2/gl2ext.h>
#include <glib.h>
#include <linux/input-event-codes.h>
#include <wpe/fdo-egl.h>
#include <wpe/fdo.h>
#include <wpe/webkit.h>

namespace geckgo {

namespace {

using GlEGLImageTargetTex2DFn = void (*)(GLenum, GLeglImageOES);
GlEGLImageTargetTex2DFn g_glEGLImageTargetTexture2DOES = nullptr;
bool g_wpe_initialized = false;
WebKitNetworkSession* g_network_session = nullptr;
WebKitSettings* g_shared_settings = nullptr;

uint32_t to_wpe_modifiers(bool ctrl, bool shift, bool alt) {
  uint32_t m = 0;
  if (ctrl) m |= wpe_input_keyboard_modifier_control;
  if (shift) m |= wpe_input_keyboard_modifier_shift;
  if (alt) m |= wpe_input_keyboard_modifier_alt;
  return m;
}

uint32_t to_wpe_button(uint32_t linux_btn) {
  switch (linux_btn) {
    case BTN_LEFT: return 1;
    case BTN_MIDDLE: return 2;
    case BTN_RIGHT: return 3;
    default: return 1;
  }
}

}  // namespace

bool WpeEngine::is_compiled_in() { return true; }

bool WpeEngine::init_global(EGLDisplay egl_display) {
  if (g_wpe_initialized) return true;
  if (egl_display == EGL_NO_DISPLAY) return false;

  g_glEGLImageTargetTexture2DOES =
      reinterpret_cast<GlEGLImageTargetTex2DFn>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
  if (!g_glEGLImageTargetTexture2DOES) {
    std::fprintf(stderr, "geckgo: glEGLImageTargetTexture2DOES unavailable; WPE EGL compositing disabled\n");
    return false;
  }

  if (!wpe_loader_init("libWPEBackend-fdo-1.0.so")) {
    std::fprintf(stderr, "geckgo: wpe_loader_init(libWPEBackend-fdo-1.0.so) failed\n");
    return false;
  }
  if (!wpe_fdo_initialize_for_egl_display(egl_display)) {
    std::fprintf(stderr, "geckgo: wpe_fdo_initialize_for_egl_display failed\n");
    return false;
  }

  // Ephemeral zero-telemetry network session; allow self-signed LAN certs (Proxmox, routers, etc.)
  g_network_session = webkit_network_session_new_ephemeral();
  webkit_network_session_set_tls_errors_policy(g_network_session, WEBKIT_TLS_ERRORS_POLICY_IGNORE);

  g_shared_settings = webkit_settings_new();
  webkit_settings_set_enable_javascript(g_shared_settings, TRUE);
  webkit_settings_set_enable_webgl(g_shared_settings, TRUE);
  webkit_settings_set_enable_smooth_scrolling(g_shared_settings, TRUE);
  webkit_settings_set_enable_developer_extras(g_shared_settings, TRUE);

  g_wpe_initialized = true;
  std::fprintf(stderr, "geckgo: WPE WebKit engine initialized (full JS/HTML5/CSS3/WebGL, zero GTK/GDK/Qt)\n");
  return true;
}

void WpeEngine::pump_events() {
  while (g_main_context_iteration(nullptr, FALSE)) {
  }
}

struct WpeWebView::Impl {
  WpeWebView* owner = nullptr;
  LanGuardObserver* guard = nullptr;
  struct wpe_view_backend_exportable_fdo* exportable = nullptr;
  struct wpe_view_backend* wpe_backend = nullptr;
  WebKitWebView* web_view = nullptr;

  struct wpe_fdo_egl_exported_image* current_image = nullptr;
  struct wpe_fdo_egl_exported_image* pending_image = nullptr;
  GLuint texture = 0;

  static void on_export_fdo_egl_image(void* data, struct wpe_fdo_egl_exported_image* image) {
    auto* self = static_cast<Impl*>(data);
    if (self->pending_image) {
      wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(self->exportable, self->pending_image);
    }
    self->pending_image = image;
    wpe_view_backend_exportable_fdo_dispatch_frame_complete(self->exportable);
    if (self->owner->frame_cb_) self->owner->frame_cb_();
  }

  static gboolean on_decide_policy(WebKitWebView*,
                                   WebKitPolicyDecision* decision,
                                   WebKitPolicyDecisionType type,
                                   gpointer user_data) {
    auto* self = static_cast<Impl*>(user_data);
    if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION &&
        type != WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
      return FALSE;
    }
    auto* nav = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
    WebKitNavigationAction* action = webkit_navigation_policy_decision_get_navigation_action(nav);
    WebKitURIRequest* req = webkit_navigation_action_get_request(action);
    const char* raw_uri = req ? webkit_uri_request_get_uri(req) : nullptr;
    if (!raw_uri) return FALSE;

    const std::string uri(raw_uri);
    const PolicyEvaluation eval = self->guard->evaluate_uri(uri);
    if (eval.verdict == PolicyVerdict::AllowInternal || eval.verdict == PolicyVerdict::AllowLan) {
      webkit_policy_decision_use(decision);
      return TRUE;
    }

    webkit_policy_decision_ignore(decision);
    if (self->owner->blocked_cb_) {
      self->owner->blocked_cb_(uri, eval);
    }
    return TRUE;
  }

  static void on_title_notify(GObject* obj, GParamSpec*, gpointer user_data) {
    auto* self = static_cast<Impl*>(user_data);
    const char* t = webkit_web_view_get_title(WEBKIT_WEB_VIEW(obj));
    if (t && t[0] != '\0') {
      self->owner->title_ = t;
      if (self->owner->title_cb_) self->owner->title_cb_(self->owner->title_);
    }
  }

  static void on_uri_notify(GObject* obj, GParamSpec*, gpointer user_data) {
    auto* self = static_cast<Impl*>(user_data);
    const char* u = webkit_web_view_get_uri(WEBKIT_WEB_VIEW(obj));
    if (u && u[0] != '\0') {
      self->owner->uri_ = u;
      if (self->owner->uri_cb_) self->owner->uri_cb_(self->owner->uri_);
    }
  }
};

WpeWebView::WpeWebView(LanGuardObserver& guard, uint32_t width, uint32_t height)
    : impl_(std::make_unique<Impl>()) {
  impl_->owner = this;
  impl_->guard = &guard;
  if (!g_wpe_initialized) return;

  static const struct wpe_view_backend_exportable_fdo_egl_client kClient = {
      .export_egl_image = nullptr,
      .export_fdo_egl_image = Impl::on_export_fdo_egl_image,
      .export_shm_buffer = nullptr,
      ._wpe_reserved0 = nullptr,
      ._wpe_reserved1 = nullptr,
  };

  impl_->exportable = wpe_view_backend_exportable_fdo_egl_create(
      &kClient, impl_.get(), std::max(width, 64u), std::max(height, 64u));
  if (!impl_->exportable) return;

  impl_->wpe_backend = wpe_view_backend_exportable_fdo_get_view_backend(impl_->exportable);
  WebKitWebViewBackend* wk_backend = webkit_web_view_backend_new(
      impl_->wpe_backend,
      +[](gpointer data) {
        wpe_view_backend_exportable_fdo_destroy(static_cast<struct wpe_view_backend_exportable_fdo*>(data));
      },
      impl_->exportable);

  impl_->web_view = WEBKIT_WEB_VIEW(g_object_new(
      WEBKIT_TYPE_WEB_VIEW,
      "backend", wk_backend,
      "network-session", g_network_session,
      "settings", g_shared_settings,
      nullptr));

  wpe_view_backend_add_activity_state(
      impl_->wpe_backend,
      wpe_view_activity_state_visible | wpe_view_activity_state_in_window | wpe_view_activity_state_focused);

  g_signal_connect(impl_->web_view, "decide-policy", G_CALLBACK(Impl::on_decide_policy), impl_.get());
  g_signal_connect(impl_->web_view, "notify::title", G_CALLBACK(Impl::on_title_notify), impl_.get());
  g_signal_connect(impl_->web_view, "notify::uri", G_CALLBACK(Impl::on_uri_notify), impl_.get());

  glGenTextures(1, &impl_->texture);
  glBindTexture(GL_TEXTURE_2D, impl_->texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

WpeWebView::~WpeWebView() {
  if (!impl_) return;
  if (impl_->pending_image && impl_->exportable) {
    wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(impl_->exportable, impl_->pending_image);
    impl_->pending_image = nullptr;
  }
  if (impl_->current_image && impl_->exportable) {
    wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(impl_->exportable, impl_->current_image);
    impl_->current_image = nullptr;
  }
  if (impl_->texture) {
    glDeleteTextures(1, &impl_->texture);
    impl_->texture = 0;
  }
  if (impl_->web_view) {
    g_object_unref(impl_->web_view);
    impl_->web_view = nullptr;
  }
}

bool WpeWebView::is_valid() const { return impl_ && impl_->web_view != nullptr; }

void WpeWebView::resize(uint32_t width, uint32_t height) {
  if (!is_valid()) return;
  wpe_view_backend_dispatch_set_size(impl_->wpe_backend, std::max(width, 64u), std::max(height, 64u));
}

void WpeWebView::load_uri(const std::string& uri) {
  if (!is_valid()) return;
  uri_ = uri;
  webkit_web_view_load_uri(impl_->web_view, uri.c_str());
}

void WpeWebView::load_html(const std::string& html, const std::string& base_uri) {
  if (!is_valid()) return;
  webkit_web_view_load_html(impl_->web_view, html.c_str(), base_uri.c_str());
}

void WpeWebView::go_back() {
  if (is_valid() && webkit_web_view_can_go_back(impl_->web_view)) webkit_web_view_go_back(impl_->web_view);
}

void WpeWebView::go_forward() {
  if (is_valid() && webkit_web_view_can_go_forward(impl_->web_view)) webkit_web_view_go_forward(impl_->web_view);
}

void WpeWebView::reload() {
  if (is_valid()) webkit_web_view_reload(impl_->web_view);
}

bool WpeWebView::can_go_back() const {
  return is_valid() && webkit_web_view_can_go_back(impl_->web_view);
}

bool WpeWebView::can_go_forward() const {
  return is_valid() && webkit_web_view_can_go_forward(impl_->web_view);
}

void WpeWebView::dispatch_pointer_motion(uint32_t time, int x, int y) {
  if (!is_valid()) return;
  struct wpe_input_pointer_event ev = {
      .type = wpe_input_pointer_event_type_motion,
      .time = time,
      .x = x,
      .y = y,
      .button = 0,
      .state = 0,
      .modifiers = 0,
  };
  wpe_view_backend_dispatch_pointer_event(impl_->wpe_backend, &ev);
}

void WpeWebView::dispatch_pointer_button(uint32_t time, int x, int y, uint32_t button, bool pressed) {
  if (!is_valid()) return;
  struct wpe_input_pointer_event ev = {
      .type = wpe_input_pointer_event_type_button,
      .time = time,
      .x = x,
      .y = y,
      .button = to_wpe_button(button),
      .state = pressed ? 1u : 0u,
      .modifiers = 0,
  };
  wpe_view_backend_dispatch_pointer_event(impl_->wpe_backend, &ev);
}

void WpeWebView::dispatch_pointer_scroll(uint32_t time, int x, int y, double scroll_y) {
  if (!is_valid()) return;
  struct wpe_input_axis_event ev = {
      .type = wpe_input_axis_event_type_motion,
      .time = time,
      .x = x,
      .y = y,
      .axis = 0,
      .value = static_cast<int32_t>(-scroll_y * 2.0),
      .modifiers = 0,
  };
  wpe_view_backend_dispatch_axis_event(impl_->wpe_backend, &ev);
}

void WpeWebView::dispatch_key(const KeyEvent& ev) {
  if (!is_valid()) return;
  struct wpe_input_keyboard_event kev = {
      .time = ev.time,
      .key_code = ev.keysym,
      .hardware_key_code = ev.hardware_key_code,
      .pressed = ev.pressed,
      .modifiers = to_wpe_modifiers(ev.ctrl, ev.shift, ev.alt),
  };
  wpe_view_backend_dispatch_keyboard_event(impl_->wpe_backend, &kev);
}

GLuint WpeWebView::texture_id() {
  if (!is_valid() || !g_glEGLImageTargetTexture2DOES) return 0;
  if (impl_->pending_image) {
    if (impl_->current_image) {
      wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(impl_->exportable, impl_->current_image);
    }
    impl_->current_image = impl_->pending_image;
    impl_->pending_image = nullptr;

    EGLImageKHR egl_img = wpe_fdo_egl_exported_image_get_egl_image(impl_->current_image);
    if (egl_img && impl_->texture) {
      glBindTexture(GL_TEXTURE_2D, impl_->texture);
      g_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, egl_img);
    }
  }
  return impl_->current_image ? impl_->texture : 0;
}

}  // namespace geckgo

#else

namespace geckgo {

struct WpeWebView::Impl {};

bool WpeEngine::is_compiled_in() { return false; }
bool WpeEngine::init_global(EGLDisplay) { return false; }
void WpeEngine::pump_events() {}

WpeWebView::WpeWebView(LanGuardObserver&, uint32_t, uint32_t) : impl_(std::make_unique<Impl>()) {}
WpeWebView::~WpeWebView() = default;
bool WpeWebView::is_valid() const { return false; }
void WpeWebView::resize(uint32_t, uint32_t) {}
void WpeWebView::load_uri(const std::string& uri) { uri_ = uri; }
void WpeWebView::load_html(const std::string&, const std::string&) {}
void WpeWebView::go_back() {}
void WpeWebView::go_forward() {}
void WpeWebView::reload() {}
bool WpeWebView::can_go_back() const { return false; }
bool WpeWebView::can_go_forward() const { return false; }
void WpeWebView::dispatch_pointer_motion(uint32_t, int, int) {}
void WpeWebView::dispatch_pointer_button(uint32_t, int, int, uint32_t, bool) {}
void WpeWebView::dispatch_pointer_scroll(uint32_t, int, int, double) {}
void WpeWebView::dispatch_key(const KeyEvent&) {}
GLuint WpeWebView::texture_id() { return 0; }

}  // namespace geckgo

#endif
