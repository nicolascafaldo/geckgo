#include "chrome/BrowserWindow.hpp"
#include "chrome/InternalPages.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace geckgo {

namespace {

constexpr const char* kChromeCss = R"CSS(
window.geckgo-window {
  background-color: #0d1016;
  color: #f1f5f9;
}
.geckgo-toolbar {
  background-color: #141923;
  border-bottom: 1px solid #222938;
  padding: 6px 10px;
}
.geckgo-bookmarks-bar {
  background-color: #10151f;
  border-bottom: 1px solid #222938;
  padding: 4px 10px;
}
.geckgo-nav-btn {
  background: #1a2130;
  color: #e2e8f0;
  border: 1px solid #263044;
  border-radius: 7px;
  min-width: 30px;
  min-height: 30px;
  padding: 0 8px;
}
.geckgo-nav-btn:hover {
  background: #232d42;
  border-color: #4c8dff;
}
.geckgo-bm-btn {
  background: transparent;
  color: #cbd5e1;
  border: 1px solid transparent;
  border-radius: 6px;
  padding: 2px 8px;
  font-size: 12px;
}
.geckgo-bm-btn:hover {
  background: #1b2333;
  border-color: #2c3852;
  color: #ffffff;
}
entry.geckgo-omnibar {
  background-color: #0b0e14;
  color: #f8fafc;
  border: 1px solid #2a3448;
  border-radius: 8px;
  padding: 4px 10px;
  font-family: monospace;
  font-size: 13px;
}
entry.geckgo-omnibar:focus-within {
  border-color: #4c8dff;
}
.geckgo-badge {
  border-radius: 999px;
  padding: 2px 10px;
  font-size: 11px;
  font-weight: 700;
}
.geckgo-badge-internal {
  background: rgba(76, 141, 255, 0.16);
  color: #60a5fa;
  border: 1px solid rgba(76, 141, 255, 0.35);
}
.geckgo-badge-lan {
  background: rgba(74, 222, 128, 0.16);
  color: #4ade80;
  border: 1px solid rgba(74, 222, 128, 0.35);
}
.geckgo-badge-blocked {
  background: rgba(248, 113, 113, 0.18);
  color: #f87171;
  border: 1px solid rgba(248, 113, 113, 0.4);
}
notebook.geckgo-tabs > header {
  background-color: #0f141e;
  border-bottom: 1px solid #222938;
}
notebook.geckgo-tabs > header tab {
  background-color: #141923;
  color: #94a3b8;
  border: 1px solid #1e2636;
  border-bottom: none;
  border-radius: 7px 7px 0 0;
  margin: 4px 2px 0 2px;
  padding: 4px 8px;
}
notebook.geckgo-tabs > header tab:checked {
  background-color: #1c2434;
  color: #f8fafc;
  border-color: #3b82f6;
}
.geckgo-tab-close {
  background: transparent;
  color: #94a3b8;
  border: none;
  padding: 0 4px;
  min-width: 18px;
  min-height: 18px;
}
.geckgo-tab-close:hover {
  color: #f87171;
}
)CSS";

std::vector<std::string> split_pipe(const std::string& input) {
  std::vector<std::string> parts;
  std::stringstream ss(input);
  std::string token;
  while (std::getline(ss, token, '|')) {
    parts.push_back(token);
  }
  return parts;
}

}  // namespace

BrowserWindow::BrowserWindow(GtkApplication* app,
                             LanGuardObserver& lan_guard,
                             BookmarkStore& bookmarks,
                             std::string user_safe_ips_path,
                             std::string user_bookmarks_path)
    : lan_guard_(lan_guard),
      bookmarks_(bookmarks),
      user_safe_ips_path_(std::move(user_safe_ips_path)),
      user_bookmarks_path_(std::move(user_bookmarks_path)) {
  apply_css();

  // Ephemeral zero-telemetry WebKit network session (no persistent tracking cookies/history).
  // Self-signed TLS certs are accepted for approved local LAN hosts (Proxmox, routers, etc.).
  network_session_ = webkit_network_session_new_ephemeral();
  webkit_network_session_set_tls_errors_policy(network_session_, WEBKIT_TLS_ERRORS_POLICY_IGNORE);

  settings_ = webkit_settings_new();
  webkit_settings_set_enable_developer_extras(settings_, TRUE);
  webkit_settings_set_enable_webgl(settings_, TRUE);
  webkit_settings_set_enable_smooth_scrolling(settings_, TRUE);
  webkit_settings_set_hardware_acceleration_policy(settings_, WEBKIT_HARDWARE_ACCELERATION_POLICY_ALWAYS);

  static bool scheme_registered = false;
  if (!scheme_registered) {
    WebKitWebContext* ctx = webkit_web_context_get_default();
    webkit_web_context_register_uri_scheme(ctx, "geckgo", on_geckgo_scheme_request, this, nullptr);
    scheme_registered = true;
  }

  build_ui(app);
}

BrowserWindow::~BrowserWindow() {
  if (settings_) g_object_unref(settings_);
  if (network_session_) g_object_unref(network_session_);
}

void BrowserWindow::apply_css() {
  GtkCssProvider* provider = gtk_css_provider_new();
  gtk_css_provider_load_from_string(provider, kChromeCss);
  if (GdkDisplay* display = gdk_display_get_default()) {
    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  }
  g_object_unref(provider);
}

void BrowserWindow::build_ui(GtkApplication* app) {
  window_ = gtk_application_window_new(app);
  gtk_window_set_title(GTK_WINDOW(window_), "GeckGo — Local-Network Browser");
  gtk_window_set_resizable(GTK_WINDOW(window_), TRUE);
  gtk_window_set_default_size(GTK_WINDOW(window_), 1024, 700);
  gtk_widget_add_css_class(window_, "geckgo-window");

  GtkEventController* key_ctrl = gtk_event_controller_key_new();
  gtk_event_controller_set_propagation_phase(key_ctrl, GTK_PHASE_CAPTURE);
  g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_key_pressed), this);
  gtk_widget_add_controller(window_, key_ctrl);

  GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_window_set_child(GTK_WINDOW(window_), root);

  // Navigation Toolbar inside an external-policy ScrolledWindow so xdg_toplevel min_width stays tiny for tiling WMs
  GtkWidget* toolbar_scroll = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(toolbar_scroll), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
  gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(toolbar_scroll), FALSE);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(toolbar_scroll), TRUE);
  gtk_widget_set_hexpand(toolbar_scroll, TRUE);

  GtkWidget* toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_add_css_class(toolbar, "geckgo-toolbar");
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(toolbar_scroll), toolbar);
  gtk_box_append(GTK_BOX(root), toolbar_scroll);

  back_btn_ = gtk_button_new_with_label("←");
  gtk_widget_add_css_class(back_btn_, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(back_btn_, "Back (Alt+Left)");
  g_signal_connect_swapped(back_btn_, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    if (auto* t = self->active_tab(); t && webkit_web_view_can_go_back(t->web_view)) {
      webkit_web_view_go_back(t->web_view);
    }
  }), this);
  gtk_box_append(GTK_BOX(toolbar), back_btn_);

  forward_btn_ = gtk_button_new_with_label("→");
  gtk_widget_add_css_class(forward_btn_, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(forward_btn_, "Forward (Alt+Right)");
  g_signal_connect_swapped(forward_btn_, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    if (auto* t = self->active_tab(); t && webkit_web_view_can_go_forward(t->web_view)) {
      webkit_web_view_go_forward(t->web_view);
    }
  }), this);
  gtk_box_append(GTK_BOX(toolbar), forward_btn_);

  reload_btn_ = gtk_button_new_with_label("↻");
  gtk_widget_add_css_class(reload_btn_, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(reload_btn_, "Reload (Ctrl+R)");
  g_signal_connect_swapped(reload_btn_, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    if (auto* t = self->active_tab()) {
      if (webkit_web_view_is_loading(t->web_view)) {
        webkit_web_view_stop_loading(t->web_view);
      } else {
        webkit_web_view_reload(t->web_view);
      }
    }
  }), this);
  gtk_box_append(GTK_BOX(toolbar), reload_btn_);

  GtkWidget* home_btn = gtk_button_new_with_label("⌂");
  gtk_widget_add_css_class(home_btn, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(home_btn, "GeckGo Home (geckgo://home)");
  g_signal_connect_swapped(home_btn, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    self->navigate_active("geckgo://home");
  }), this);
  gtk_box_append(GTK_BOX(toolbar), home_btn);

  status_badge_ = gtk_label_new("INTERNAL");
  gtk_widget_add_css_class(status_badge_, "geckgo-badge");
  gtk_widget_add_css_class(status_badge_, "geckgo-badge-internal");
  gtk_box_append(GTK_BOX(toolbar), status_badge_);

  url_entry_ = gtk_entry_new();
  gtk_widget_add_css_class(url_entry_, "geckgo-omnibar");
  gtk_widget_set_hexpand(url_entry_, TRUE);
  gtk_editable_set_width_chars(GTK_EDITABLE(url_entry_), 4);
  gtk_entry_set_placeholder_text(GTK_ENTRY(url_entry_), "Local IP, .local host, or geckgo://home");
  g_signal_connect_swapped(url_entry_, "activate", G_CALLBACK(+[](BrowserWindow* self) {
    const char* text = gtk_editable_get_text(GTK_EDITABLE(self->url_entry_));
    if (text) self->navigate_active(text);
  }), this);
  gtk_box_append(GTK_BOX(toolbar), url_entry_);

  bookmark_btn_ = gtk_button_new_with_label("☆");
  gtk_widget_add_css_class(bookmark_btn_, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(bookmark_btn_, "Bookmark Current Page (Ctrl+D)");
  g_signal_connect_swapped(bookmark_btn_, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    auto* t = self->active_tab();
    if (!t || t->logical_uri.empty()) return;
    if (self->bookmarks_.contains_url(t->logical_uri)) {
      self->bookmarks_.remove_by_url(t->logical_uri);
    } else {
      const char* title = webkit_web_view_get_title(t->web_view);
      self->bookmarks_.add((title && title[0]) ? title : t->logical_uri, t->logical_uri, "LAN");
    }
    self->bookmarks_.save(self->user_bookmarks_path_);
    self->rebuild_bookmarks_bar();
    self->sync_chrome_to_active_tab();
  }), this);
  gtk_box_append(GTK_BOX(toolbar), bookmark_btn_);

  GtkWidget* net_btn = gtk_button_new_with_label("Safe-IPs");
  gtk_widget_add_css_class(net_btn, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(net_btn, "Manage Safe-IP Allowlist (geckgo://network)");
  g_signal_connect_swapped(net_btn, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    self->navigate_active("geckgo://network");
  }), this);
  gtk_box_append(GTK_BOX(toolbar), net_btn);

  GtkWidget* bm_mgr_btn = gtk_button_new_with_label("Bookmarks");
  gtk_widget_add_css_class(bm_mgr_btn, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(bm_mgr_btn, "Open Bookmarks Manager (geckgo://bookmarks)");
  g_signal_connect_swapped(bm_mgr_btn, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    self->navigate_active("geckgo://bookmarks");
  }), this);
  gtk_box_append(GTK_BOX(toolbar), bm_mgr_btn);

  GtkWidget* new_tab_btn = gtk_button_new_with_label("+");
  gtk_widget_add_css_class(new_tab_btn, "geckgo-nav-btn");
  gtk_widget_set_tooltip_text(new_tab_btn, "New Tab (Ctrl+T)");
  g_signal_connect_swapped(new_tab_btn, "clicked", G_CALLBACK(+[](BrowserWindow* self) {
    self->open_tab("geckgo://home", true);
  }), this);
  gtk_box_append(GTK_BOX(toolbar), new_tab_btn);

  // Quick-launch Bookmarks Bar inside a horizontal ScrolledWindow so it never inflates min_width
  GtkWidget* bm_scroll = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(bm_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
  gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(bm_scroll), FALSE);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(bm_scroll), TRUE);
  gtk_widget_set_hexpand(bm_scroll, TRUE);

  bookmarks_bar_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_add_css_class(bookmarks_bar_, "geckgo-bookmarks-bar");
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(bm_scroll), bookmarks_bar_);
  gtk_box_append(GTK_BOX(root), bm_scroll);
  rebuild_bookmarks_bar();

  // Multi-tab WebKit Notebook
  notebook_ = gtk_notebook_new();
  gtk_widget_add_css_class(notebook_, "geckgo-tabs");
  gtk_notebook_set_scrollable(GTK_NOTEBOOK(notebook_), TRUE);
  gtk_widget_set_vexpand(notebook_, TRUE);
  gtk_widget_set_hexpand(notebook_, TRUE);
  g_signal_connect(notebook_, "switch-page", G_CALLBACK(on_switch_page), this);
  gtk_box_append(GTK_BOX(root), notebook_);
}

void BrowserWindow::show() {
  gtk_window_present(GTK_WINDOW(window_));
}

void BrowserWindow::rebuild_bookmarks_bar() {
  while (GtkWidget* child = gtk_widget_get_first_child(bookmarks_bar_)) {
    gtk_box_remove(GTK_BOX(bookmarks_bar_), child);
  }
  struct BookmarkClick {
    BrowserWindow* owner;
    std::string url;
  };
  auto on_click = +[](GtkButton*, gpointer data) {
    auto* p = static_cast<BookmarkClick*>(data);
    p->owner->navigate_active(p->url);
  };
  auto on_free = +[](gpointer data, GClosure*) {
    delete static_cast<BookmarkClick*>(data);
  };
  for (const auto& bm : bookmarks_.entries()) {
    GtkWidget* btn = gtk_button_new_with_label(bm.title.c_str());
    gtk_widget_add_css_class(btn, "geckgo-bm-btn");
    gtk_widget_set_tooltip_text(btn, bm.url.c_str());
    auto* payload = new BookmarkClick{this, bm.url};
    g_signal_connect_data(btn, "clicked", G_CALLBACK(on_click), payload, on_free, static_cast<GConnectFlags>(0));
    gtk_box_append(GTK_BOX(bookmarks_bar_), btn);
  }
}

void BrowserWindow::open_tab(const std::string& raw_uri, bool switch_to_tab) {
  auto tab = std::make_unique<TabContext>();
  tab->owner = this;

  WebKitUserContentManager* ucm = webkit_user_content_manager_new();
  webkit_user_content_manager_register_script_message_handler(ucm, "geckgo", nullptr);

  GtkWidget* view_widget = GTK_WIDGET(g_object_new(
      WEBKIT_TYPE_WEB_VIEW,
      "network-session", network_session_,
      "user-content-manager", ucm,
      "settings", settings_,
      nullptr));
  g_object_unref(ucm);

  tab->web_view = WEBKIT_WEB_VIEW(view_widget);
  tab->page_widget = view_widget;
  gtk_widget_set_vexpand(view_widget, TRUE);
  gtk_widget_set_hexpand(view_widget, TRUE);

  TabContext* raw_tab = tab.get();
  g_signal_connect(ucm, "script-message-received::geckgo", G_CALLBACK(on_script_message), raw_tab);
  g_signal_connect(tab->web_view, "decide-policy", G_CALLBACK(on_decide_policy), raw_tab);
  g_signal_connect(tab->web_view, "load-changed", G_CALLBACK(on_load_changed), raw_tab);
  g_signal_connect(tab->web_view, "notify::title", G_CALLBACK(on_title_changed), raw_tab);
  g_signal_connect(tab->web_view, "notify::uri", G_CALLBACK(on_uri_changed), raw_tab);

  // Tab header widget with title + close button
  GtkWidget* tab_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget* title_lbl = gtk_label_new("New Tab");
  gtk_label_set_ellipsize(GTK_LABEL(title_lbl), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars(GTK_LABEL(title_lbl), 24);
  tab->tab_title_label = GTK_LABEL(title_lbl);
  gtk_box_append(GTK_BOX(tab_box), title_lbl);

  GtkWidget* close_btn = gtk_button_new_with_label("×");
  gtk_widget_add_css_class(close_btn, "geckgo-tab-close");
  g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(+[](TabContext* t) {
    t->owner->close_tab(t);
  }), raw_tab);
  gtk_box_append(GTK_BOX(tab_box), close_btn);

  const int page_idx = gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), view_widget, tab_box);
  tabs_.push_back(std::move(tab));

  if (switch_to_tab) {
    gtk_notebook_set_current_page(GTK_NOTEBOOK(notebook_), page_idx);
  }

  load_uri_in_tab(raw_tab, raw_uri);
  sync_chrome_to_active_tab();
}

void BrowserWindow::close_tab(TabContext* tab) {
  if (!tab) return;
  const int page_idx = gtk_notebook_page_num(GTK_NOTEBOOK(notebook_), tab->page_widget);
  if (page_idx >= 0) {
    gtk_notebook_remove_page(GTK_NOTEBOOK(notebook_), page_idx);
  }
  tabs_.erase(
      std::remove_if(tabs_.begin(), tabs_.end(), [&](const std::unique_ptr<TabContext>& t) { return t.get() == tab; }),
      tabs_.end());
  if (tabs_.empty()) {
    open_tab("geckgo://home", true);
  } else {
    sync_chrome_to_active_tab();
  }
}

BrowserWindow::TabContext* BrowserWindow::active_tab() const {
  const int idx = gtk_notebook_get_current_page(GTK_NOTEBOOK(notebook_));
  if (idx < 0) return nullptr;
  GtkWidget* page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(notebook_), idx);
  for (const auto& t : tabs_) {
    if (t->page_widget == page) return t.get();
  }
  return nullptr;
}

BrowserWindow::TabContext* BrowserWindow::find_tab(WebKitWebView* view) const {
  for (const auto& t : tabs_) {
    if (t->web_view == view) return t.get();
  }
  return nullptr;
}

void BrowserWindow::navigate_active(const std::string& raw_uri) {
  TabContext* tab = active_tab();
  if (!tab) {
    open_tab(raw_uri, true);
    return;
  }
  load_uri_in_tab(tab, raw_uri);
}

void BrowserWindow::load_uri_in_tab(TabContext* tab, const std::string& raw_uri) {
  if (!tab) return;
  const std::string uri = LanGuardObserver::normalize_omnibar_input(raw_uri);
  const PolicyEvaluation eval = lan_guard_.evaluate_uri(uri);

  if (eval.verdict == PolicyVerdict::AllowInternal || eval.verdict == PolicyVerdict::AllowLan) {
    tab->logical_uri = uri;
    webkit_web_view_load_uri(tab->web_view, uri.c_str());
  } else {
    tab->logical_uri = uri;
    const std::string html = render_blocked_page(uri, eval);
    webkit_web_view_load_html(tab->web_view, html.c_str(), "geckgo://blocked");
  }
  sync_chrome_to_active_tab();
}

void BrowserWindow::update_status_badge(const std::string& uri) {
  gtk_widget_remove_css_class(status_badge_, "geckgo-badge-internal");
  gtk_widget_remove_css_class(status_badge_, "geckgo-badge-lan");
  gtk_widget_remove_css_class(status_badge_, "geckgo-badge-blocked");

  const PolicyEvaluation eval = lan_guard_.evaluate_uri(uri);
  if (uri == "geckgo://blocked") {
    gtk_label_set_text(GTK_LABEL(status_badge_), "BLOCKED");
    gtk_widget_add_css_class(status_badge_, "geckgo-badge-blocked");
  } else if (eval.verdict == PolicyVerdict::AllowInternal) {
    gtk_label_set_text(GTK_LABEL(status_badge_), "INTERNAL");
    gtk_widget_add_css_class(status_badge_, "geckgo-badge-internal");
  } else if (eval.verdict == PolicyVerdict::AllowLan) {
    gtk_label_set_text(GTK_LABEL(status_badge_), "LAN SAFE");
    gtk_widget_add_css_class(status_badge_, "geckgo-badge-lan");
  } else {
    gtk_label_set_text(GTK_LABEL(status_badge_), "BLOCKED");
    gtk_widget_add_css_class(status_badge_, "geckgo-badge-blocked");
  }
}

void BrowserWindow::sync_chrome_to_active_tab() {
  TabContext* tab = active_tab();
  if (!tab) return;

  const char* webkit_uri = webkit_web_view_get_uri(tab->web_view);
  std::string display_uri = tab->logical_uri;
  if (webkit_uri && webkit_uri[0] != '\0' && std::strcmp(webkit_uri, "geckgo://blocked") != 0) {
    display_uri = webkit_uri;
    tab->logical_uri = display_uri;
  }

  gtk_editable_set_text(GTK_EDITABLE(url_entry_), display_uri.c_str());
  gtk_widget_set_sensitive(back_btn_, webkit_web_view_can_go_back(tab->web_view));
  gtk_widget_set_sensitive(forward_btn_, webkit_web_view_can_go_forward(tab->web_view));
  gtk_button_set_label(GTK_BUTTON(reload_btn_), webkit_web_view_is_loading(tab->web_view) ? "✕" : "↻");
  gtk_button_set_label(GTK_BUTTON(bookmark_btn_), bookmarks_.contains_url(display_uri) ? "★" : "☆");
  update_status_badge((webkit_uri && std::strcmp(webkit_uri, "geckgo://blocked") == 0) ? "geckgo://blocked" : display_uri);
}

void BrowserWindow::handle_script_message(TabContext* tab, const std::string& message) {
  const auto parts = split_pipe(message);
  if (parts.empty()) return;
  const std::string& action = parts[0];

  if (action == "navigate" && parts.size() >= 2) {
    load_uri_in_tab(tab, parts[1]);
  } else if (action == "toggle_strict") {
    lan_guard_.set_strict_mode(!lan_guard_.strict_mode());
    load_uri_in_tab(tab, "geckgo://network");
  } else if (action == "add_rule" && parts.size() >= 3) {
    const std::string label = (parts.size() >= 4) ? parts[3] : "";
    if (lan_guard_.add_user_rule(parts[1], parts[2], label)) {
      lan_guard_.save_user_rules(user_safe_ips_path_);
    }
    load_uri_in_tab(tab, "geckgo://network");
  } else if (action == "remove_rule" && parts.size() >= 2) {
    try {
      const std::size_t idx = static_cast<std::size_t>(std::stoul(parts[1]));
      if (lan_guard_.remove_user_rule(idx)) {
        lan_guard_.save_user_rules(user_safe_ips_path_);
      }
    } catch (...) {
    }
    load_uri_in_tab(tab, "geckgo://network");
  } else if (action == "approve_and_load" && parts.size() >= 4) {
    if (lan_guard_.add_user_rule(parts[1], parts[2], "Approved from Interstitial")) {
      lan_guard_.save_user_rules(user_safe_ips_path_);
      load_uri_in_tab(tab, parts[3]);
    }
  } else if (action == "add_bookmark" && parts.size() >= 3) {
    const std::string folder = (parts.size() >= 4) ? parts[3] : "LAN";
    bookmarks_.add(parts[1], LanGuardObserver::normalize_omnibar_input(parts[2]), folder);
    bookmarks_.save(user_bookmarks_path_);
    rebuild_bookmarks_bar();
    load_uri_in_tab(tab, "geckgo://bookmarks");
  } else if (action == "remove_bookmark" && parts.size() >= 2) {
    bookmarks_.remove_by_url(parts[1]);
    bookmarks_.save(user_bookmarks_path_);
    rebuild_bookmarks_bar();
    load_uri_in_tab(tab, "geckgo://bookmarks");
  }
}

void BrowserWindow::on_geckgo_scheme_request(WebKitURISchemeRequest* request, gpointer user_data) {
  auto* self = static_cast<BrowserWindow*>(user_data);
  const char* raw = webkit_uri_scheme_request_get_uri(request);
  const std::string uri = raw ? raw : "geckgo://home";

  std::string html;
  if (uri.starts_with("geckgo://network")) {
    html = render_network_page(self->lan_guard_);
  } else if (uri.starts_with("geckgo://bookmarks")) {
    html = render_bookmarks_page(self->bookmarks_);
  } else if (uri.starts_with("geckgo://overview")) {
    html = render_overview_page();
  } else {
    html = render_home_page(self->lan_guard_, self->bookmarks_);
  }

  GInputStream* stream = g_memory_input_stream_new_from_data(g_strdup(html.c_str()), static_cast<gssize>(html.size()), g_free);
  webkit_uri_scheme_request_finish(request, stream, static_cast<gint64>(html.size()), "text/html; charset=utf-8");
  g_object_unref(stream);
}

gboolean BrowserWindow::on_decide_policy(WebKitWebView* view,
                                         WebKitPolicyDecision* decision,
                                         WebKitPolicyDecisionType type,
                                         gpointer user_data) {
  auto* tab = static_cast<TabContext*>(user_data);
  if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION &&
      type != WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
    return FALSE;
  }

  auto* nav_decision = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
  WebKitNavigationAction* action = webkit_navigation_policy_decision_get_navigation_action(nav_decision);
  WebKitURIRequest* req = webkit_navigation_action_get_request(action);
  const char* raw_uri = req ? webkit_uri_request_get_uri(req) : nullptr;
  if (!raw_uri) return FALSE;

  const std::string uri(raw_uri);
  if (uri == "geckgo://blocked") {
    webkit_policy_decision_use(decision);
    return TRUE;
  }

  const PolicyEvaluation eval = tab->owner->lan_guard_.evaluate_uri(uri);
  if (eval.verdict == PolicyVerdict::AllowInternal || eval.verdict == PolicyVerdict::AllowLan) {
    if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
      webkit_policy_decision_ignore(decision);
      tab->owner->open_tab(uri, true);
      return TRUE;
    }
    tab->logical_uri = uri;
    webkit_policy_decision_use(decision);
    return TRUE;
  }

  webkit_policy_decision_ignore(decision);
  tab->logical_uri = uri;
  const std::string html = render_blocked_page(uri, eval);
  webkit_web_view_load_html(view, html.c_str(), "geckgo://blocked");
  tab->owner->sync_chrome_to_active_tab();
  return TRUE;
}

void BrowserWindow::on_load_changed(WebKitWebView*, WebKitLoadEvent, gpointer user_data) {
  auto* tab = static_cast<TabContext*>(user_data);
  if (tab->owner->active_tab() == tab) {
    tab->owner->sync_chrome_to_active_tab();
  }
}

void BrowserWindow::on_title_changed(GObject* obj, GParamSpec*, gpointer user_data) {
  auto* tab = static_cast<TabContext*>(user_data);
  const char* title = webkit_web_view_get_title(WEBKIT_WEB_VIEW(obj));
  const char* display = (title && title[0] != '\0') ? title : tab->logical_uri.c_str();
  gtk_label_set_text(tab->tab_title_label, (display && display[0]) ? display : "GeckGo");
  if (tab->owner->active_tab() == tab) {
    std::string win_title = std::string((display && display[0]) ? display : "GeckGo") + " — GeckGo";
    gtk_window_set_title(GTK_WINDOW(tab->owner->window_), win_title.c_str());
  }
}

void BrowserWindow::on_uri_changed(GObject*, GParamSpec*, gpointer user_data) {
  auto* tab = static_cast<TabContext*>(user_data);
  if (tab->owner->active_tab() == tab) {
    tab->owner->sync_chrome_to_active_tab();
  }
}

void BrowserWindow::on_script_message(WebKitUserContentManager*, JSCValue* value, gpointer user_data) {
  auto* tab = static_cast<TabContext*>(user_data);
  if (!value || !jsc_value_is_string(value)) return;
  char* raw = jsc_value_to_string(value);
  if (raw) {
    tab->owner->handle_script_message(tab, raw);
    g_free(raw);
  }
}

void BrowserWindow::on_switch_page(GtkNotebook*, GtkWidget*, guint, gpointer user_data) {
  auto* self = static_cast<BrowserWindow*>(user_data);
  self->sync_chrome_to_active_tab();
}

gboolean BrowserWindow::on_key_pressed(GtkEventControllerKey*,
                                       guint keyval,
                                       guint,
                                       GdkModifierType state,
                                       gpointer user_data) {
  auto* self = static_cast<BrowserWindow*>(user_data);
  const bool ctrl = (state & GDK_CONTROL_MASK) != 0;
  const bool alt = (state & GDK_ALT_MASK) != 0;

  if (ctrl && (keyval == GDK_KEY_t || keyval == GDK_KEY_T)) {
    self->open_tab("geckgo://home", true);
    return TRUE;
  }
  if (ctrl && (keyval == GDK_KEY_w || keyval == GDK_KEY_W)) {
    self->close_tab(self->active_tab());
    return TRUE;
  }
  if (ctrl && (keyval == GDK_KEY_l || keyval == GDK_KEY_L)) {
    gtk_widget_grab_focus(self->url_entry_);
    gtk_editable_select_region(GTK_EDITABLE(self->url_entry_), 0, -1);
    return TRUE;
  }
  if ((ctrl && (keyval == GDK_KEY_r || keyval == GDK_KEY_R)) || keyval == GDK_KEY_F5) {
    if (auto* t = self->active_tab()) webkit_web_view_reload(t->web_view);
    return TRUE;
  }
  if (ctrl && (keyval == GDK_KEY_d || keyval == GDK_KEY_D)) {
    gtk_widget_activate(self->bookmark_btn_);
    return TRUE;
  }
  if (alt && keyval == GDK_KEY_Left) {
    if (auto* t = self->active_tab(); t && webkit_web_view_can_go_back(t->web_view)) {
      webkit_web_view_go_back(t->web_view);
    }
    return TRUE;
  }
  if (alt && keyval == GDK_KEY_Right) {
    if (auto* t = self->active_tab(); t && webkit_web_view_can_go_forward(t->web_view)) {
      webkit_web_view_go_forward(t->web_view);
    }
    return TRUE;
  }
  return FALSE;
}

}  // namespace geckgo
