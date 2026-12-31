#pragma once

#include "chrome/Theme.hpp"
#include "engine/WpeWebView.hpp"
#include "net/LanGuardObserver.hpp"
#include "net/LocalHttpClient.hpp"
#include "render/GlRenderer.hpp"
#include "wayland/WaylandGlWindow.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace geckgo {

class GlBrowserApp {
 public:
  GlBrowserApp(WaylandGlWindow& window,
               LanGuardObserver& lan_guard,
               BookmarkStore& bookmarks,
               std::string user_safe_ips_path,
               std::string user_bookmarks_path);

  void open_tab(const std::string& uri, bool switch_to = true);
  void navigate_active(const std::string& raw_uri);
  int run();

 private:
  struct HitRegion {
    Rect rect;
    std::function<void()> action;
  };

  struct TabState {
    std::string uri;
    std::string title = "GeckGo";
    std::vector<std::string> history;
    int history_index = -1;
    int scroll_y = 0;

    bool is_internal = true;
    bool is_blocked = false;
    PolicyEvaluation last_eval{};
    FetchResult last_fetch{};
    std::unique_ptr<WpeWebView> wpe_view;
  };

  TabState* active_tab();
  const ThemePalette& theme() const { return dark_mode_ ? kObsidianDark : kAlabasterLight; }
  void close_tab(size_t index);
  void load_uri_in_tab(TabState& tab, const std::string& raw_uri, bool push_history);
  void go_back();
  void go_forward();
  void reload_active();
  void toggle_bookmark_active();
  void resize_wpe_views();

  void handle_key(const KeyEvent& ev);
  void handle_pointer(const PointerEvent& ev);
  void render();

  float draw_wrapped_text(GlRenderer& gl, float x, float y, float max_w,
                          const std::string& text, Color4f color, int font_slot, float min_y, float max_y);
  void draw_home_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y);
  void draw_network_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y);
  void draw_bookmarks_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y);
  void draw_blocked_view(GlRenderer& gl, const TabState& tab, float top_y, float w, float h, int scroll_y);
  void draw_fallback_lan_view(GlRenderer& gl, const TabState& tab, float top_y, float w, float h, int scroll_y);

  WaylandGlWindow& window_;
  LanGuardObserver& lan_guard_;
  BookmarkStore& bookmarks_;
  std::string user_safe_ips_path_;
  std::string user_bookmarks_path_;

  bool wpe_ready_ = false;
  bool dark_mode_ = true;
  std::vector<TabState> tabs_;
  size_t active_idx_ = 0;

  std::string omnibar_text_;
  bool omnibar_focused_ = false;
  bool dirty_ = true;
  int mouse_x_ = 0;
  int mouse_y_ = 0;
  std::vector<HitRegion> hits_;
};

}  // namespace geckgo
