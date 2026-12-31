#pragma once

#include "net/LanGuardObserver.hpp"

#include <gtk/gtk.h>
#include <webkit/webkit.h>
#include <memory>
#include <string>
#include <vector>

namespace geckgo {

class BrowserWindow {
 public:
  BrowserWindow(GtkApplication* app,
                LanGuardObserver& lan_guard,
                BookmarkStore& bookmarks,
                std::string user_safe_ips_path,
                std::string user_bookmarks_path);
  ~BrowserWindow();

  BrowserWindow(const BrowserWindow&) = delete;
  BrowserWindow& operator=(const BrowserWindow&) = delete;

  void show();
  void open_tab(const std::string& raw_uri, bool switch_to_tab = true);
  void navigate_active(const std::string& raw_uri);

 private:
  struct TabContext {
    BrowserWindow* owner = nullptr;
    WebKitWebView* web_view = nullptr;
    GtkLabel* tab_title_label = nullptr;
    GtkWidget* page_widget = nullptr;
    std::string logical_uri;
  };

  void apply_css();
  void build_ui(GtkApplication* app);
  void rebuild_bookmarks_bar();
  void sync_chrome_to_active_tab();
  void update_status_badge(const std::string& uri);
  void close_tab(TabContext* tab);
  TabContext* active_tab() const;
  TabContext* find_tab(WebKitWebView* view) const;

  void load_uri_in_tab(TabContext* tab, const std::string& raw_uri);
  void handle_script_message(TabContext* tab, const std::string& message);

  // GTK / WebKit callbacks
  static void on_geckgo_scheme_request(WebKitURISchemeRequest* request, gpointer user_data);
  static gboolean on_decide_policy(WebKitWebView* view,
                                   WebKitPolicyDecision* decision,
                                   WebKitPolicyDecisionType type,
                                   gpointer user_data);
  static void on_load_changed(WebKitWebView* view, WebKitLoadEvent event, gpointer user_data);
  static void on_title_changed(GObject* obj, GParamSpec* pspec, gpointer user_data);
  static void on_uri_changed(GObject* obj, GParamSpec* pspec, gpointer user_data);
  static void on_script_message(WebKitUserContentManager* mgr, JSCValue* value, gpointer user_data);
  static void on_switch_page(GtkNotebook* notebook, GtkWidget* page, guint page_num, gpointer user_data);
  static gboolean on_key_pressed(GtkEventControllerKey* ctrl,
                                 guint keyval,
                                 guint keycode,
                                 GdkModifierType state,
                                 gpointer user_data);

  LanGuardObserver& lan_guard_;
  BookmarkStore& bookmarks_;
  std::string user_safe_ips_path_;
  std::string user_bookmarks_path_;

  GtkWidget* window_ = nullptr;
  GtkWidget* back_btn_ = nullptr;
  GtkWidget* forward_btn_ = nullptr;
  GtkWidget* reload_btn_ = nullptr;
  GtkWidget* status_badge_ = nullptr;
  GtkWidget* url_entry_ = nullptr;
  GtkWidget* bookmark_btn_ = nullptr;
  GtkWidget* bookmarks_bar_ = nullptr;
  GtkWidget* notebook_ = nullptr;

  WebKitNetworkSession* network_session_ = nullptr;
  WebKitSettings* settings_ = nullptr;

  std::vector<std::unique_ptr<TabContext>> tabs_;
};

}  // namespace geckgo
