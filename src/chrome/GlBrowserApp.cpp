#include "chrome/GlBrowserApp.hpp"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <algorithm>
#include <cmath>

namespace geckgo {

namespace {

constexpr int kTabBarH  = 38;
constexpr int kToolBarH = 46;
constexpr int kBmBarH   = 30;
constexpr int kChromeH  = kTabBarH + kToolBarH + kBmBarH;

std::string fit_text(const GlRenderer& gl, const std::string& s, float max_w, int slot) {
  if (gl.measure_text(s, slot) <= max_w) return s;
  if (max_w < 24.0f) return "";
  std::string out = s;
  while (!out.empty() && gl.measure_text(out + "...", slot) > max_w) {
    out.pop_back();
  }
  return out + "...";
}

}  // namespace

GlBrowserApp::GlBrowserApp(WaylandGlWindow& window,
                           LanGuardObserver& lan_guard,
                           BookmarkStore& bookmarks,
                           std::string user_safe_ips_path,
                           std::string user_bookmarks_path)
    : window_(window),
      lan_guard_(lan_guard),
      bookmarks_(bookmarks),
      user_safe_ips_path_(std::move(user_safe_ips_path)),
      user_bookmarks_path_(std::move(user_bookmarks_path)) {
  if (window_.using_egl()) {
    wpe_ready_ = WpeEngine::init_global(window_.egl_display());
  }

  window_.on_resize([this](uint32_t, uint32_t) {
    resize_wpe_views();
    dirty_ = true;
  });
  window_.on_redraw_needed([this]() {
    dirty_ = true;
    render();
  });
  window_.on_key([this](const KeyEvent& ev) { handle_key(ev); });
  window_.on_pointer([this](const PointerEvent& ev) { handle_pointer(ev); });
}

GlBrowserApp::TabState* GlBrowserApp::active_tab() {
  if (tabs_.empty()) return nullptr;
  if (active_idx_ >= tabs_.size()) active_idx_ = tabs_.size() - 1;
  return &tabs_[active_idx_];
}

void GlBrowserApp::resize_wpe_views() {
  const uint32_t vw = std::max(window_.width(), 120u);
  const uint32_t vh = (window_.height() > static_cast<uint32_t>(kChromeH))
                          ? (window_.height() - static_cast<uint32_t>(kChromeH))
                          : 120u;
  for (auto& tab : tabs_) {
    if (tab.wpe_view && tab.wpe_view->is_valid()) {
      tab.wpe_view->resize(vw, vh);
    }
  }
}

void GlBrowserApp::open_tab(const std::string& uri, bool switch_to) {
  TabState tab;
  if (wpe_ready_) {
    const uint32_t vw = std::max(window_.width(), 120u);
    const uint32_t vh = (window_.height() > static_cast<uint32_t>(kChromeH))
                            ? (window_.height() - static_cast<uint32_t>(kChromeH))
                            : 120u;
    tab.wpe_view = std::make_unique<WpeWebView>(lan_guard_, vw, vh);
    tab.wpe_view->on_frame_ready([this]() { dirty_ = true; });
  }
  tabs_.push_back(std::move(tab));
  const size_t idx = tabs_.size() - 1;
  if (tabs_[idx].wpe_view && tabs_[idx].wpe_view->is_valid()) {
    tabs_[idx].wpe_view->on_title_changed([this, idx](const std::string& t) {
      if (idx < tabs_.size()) {
        tabs_[idx].title = t;
        if (idx == active_idx_) window_.set_title(t + " — GeckGo");
        dirty_ = true;
      }
    });
    tabs_[idx].wpe_view->on_uri_changed([this, idx](const std::string& u) {
      if (idx < tabs_.size() && !tabs_[idx].is_internal && !tabs_[idx].is_blocked) {
        tabs_[idx].uri = u;
        if (idx == active_idx_ && !omnibar_focused_) omnibar_text_ = u;
        dirty_ = true;
      }
    });
    tabs_[idx].wpe_view->on_blocked([this, idx](const std::string& blocked_uri, const PolicyEvaluation& eval) {
      if (idx < tabs_.size()) {
        tabs_[idx].uri = blocked_uri;
        tabs_[idx].is_internal = false;
        tabs_[idx].is_blocked = true;
        tabs_[idx].last_eval = eval;
        tabs_[idx].title = "Blocked";
        if (idx == active_idx_) {
          omnibar_text_ = blocked_uri;
          window_.set_title("Blocked — GeckGo");
        }
        dirty_ = true;
      }
    });
  }
  if (switch_to) active_idx_ = idx;
  load_uri_in_tab(tabs_[idx], uri, true);
}

void GlBrowserApp::close_tab(size_t index) {
  if (index >= tabs_.size()) return;
  tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(index));
  if (tabs_.empty()) {
    open_tab("geckgo://home", true);
    return;
  }
  if (active_idx_ >= tabs_.size()) active_idx_ = tabs_.size() - 1;
  if (auto* t = active_tab()) {
    omnibar_text_ = t->uri;
    window_.set_title(t->title + " — GeckGo");
  }
  dirty_ = true;
}

void GlBrowserApp::navigate_active(const std::string& raw_uri) {
  if (tabs_.empty()) {
    open_tab(raw_uri, true);
    return;
  }
  load_uri_in_tab(*active_tab(), raw_uri, true);
}

void GlBrowserApp::load_uri_in_tab(TabState& tab, const std::string& raw_uri, bool push_history) {
  const std::string uri = LanGuardObserver::normalize_omnibar_input(raw_uri);

  if (uri.starts_with("geckgo://allow/")) {
    const std::string target = uri.substr(std::string("geckgo://allow/").size());
    if (lan_guard_.add_user_rule(target, "*", "Added via Omnibar")) {
      lan_guard_.save_user_rules(user_safe_ips_path_);
    }
    load_uri_in_tab(tab, "geckgo://network", push_history);
    return;
  }

  tab.uri = uri;
  tab.scroll_y = 0;
  omnibar_text_ = uri;
  omnibar_focused_ = false;

  if (push_history) {
    if (tab.history_index >= 0 && static_cast<size_t>(tab.history_index + 1) < tab.history.size()) {
      tab.history.resize(static_cast<size_t>(tab.history_index + 1));
    }
    if (tab.history.empty() || tab.history.back() != uri) {
      tab.history.push_back(uri);
      tab.history_index = static_cast<int>(tab.history.size()) - 1;
    }
  }

  tab.last_eval = lan_guard_.evaluate_uri(uri);
  if (tab.last_eval.verdict == PolicyVerdict::AllowInternal) {
    tab.is_internal = true;
    tab.is_blocked = false;
    if (uri.starts_with("geckgo://network")) tab.title = "Safe-IPs";
    else if (uri.starts_with("geckgo://bookmarks")) tab.title = "Bookmarks";
    else tab.title = "Home";
  } else if (tab.last_eval.verdict == PolicyVerdict::AllowLan) {
    tab.is_internal = false;
    tab.is_blocked = false;
    if (tab.wpe_view && tab.wpe_view->is_valid()) {
      tab.title = tab.last_eval.host;
      tab.wpe_view->load_uri(uri);
    } else {
      tab.last_fetch = LocalHttpClient::fetch_and_parse(uri, lan_guard_);
      tab.title = tab.last_fetch.ok ? tab.last_fetch.title : ("Error: " + tab.last_eval.host);
      if (!tab.last_fetch.final_url.empty()) {
        tab.uri = tab.last_fetch.final_url;
        omnibar_text_ = tab.uri;
      }
    }
  } else {
    tab.is_internal = false;
    tab.is_blocked = true;
    tab.title = "Blocked";
  }

  window_.set_title(tab.title + " — GeckGo");
  dirty_ = true;
}

void GlBrowserApp::go_back() {
  auto* tab = active_tab();
  if (!tab) return;
  if (!tab->is_internal && !tab->is_blocked && tab->wpe_view && tab->wpe_view->can_go_back()) {
    tab->wpe_view->go_back();
    return;
  }
  if (tab->history_index <= 0) return;
  tab->history_index--;
  load_uri_in_tab(*tab, tab->history[static_cast<size_t>(tab->history_index)], false);
}

void GlBrowserApp::go_forward() {
  auto* tab = active_tab();
  if (!tab) return;
  if (!tab->is_internal && !tab->is_blocked && tab->wpe_view && tab->wpe_view->can_go_forward()) {
    tab->wpe_view->go_forward();
    return;
  }
  if (tab->history_index + 1 >= static_cast<int>(tab->history.size())) return;
  tab->history_index++;
  load_uri_in_tab(*tab, tab->history[static_cast<size_t>(tab->history_index)], false);
}

void GlBrowserApp::reload_active() {
  auto* tab = active_tab();
  if (!tab) return;
  if (!tab->is_internal && !tab->is_blocked && tab->wpe_view && tab->wpe_view->is_valid()) {
    tab->wpe_view->reload();
    return;
  }
  load_uri_in_tab(*tab, tab->uri, false);
}

void GlBrowserApp::toggle_bookmark_active() {
  auto* tab = active_tab();
  if (!tab || tab->uri.empty()) return;
  if (bookmarks_.contains_url(tab->uri)) {
    bookmarks_.remove_by_url(tab->uri);
  } else {
    bookmarks_.add(tab->title.empty() ? tab->uri : tab->title, tab->uri, "LAN");
  }
  bookmarks_.save(user_bookmarks_path_);
  dirty_ = true;
}

void GlBrowserApp::handle_key(const KeyEvent& ev) {
  // Handle global shortcuts on press
  if (ev.pressed && ev.ctrl) {
    if (ev.keysym == XKB_KEY_l || ev.keysym == XKB_KEY_L) { omnibar_focused_ = true; dirty_ = true; return; }
    if (ev.keysym == XKB_KEY_u || ev.keysym == XKB_KEY_U) { if (omnibar_focused_) { omnibar_text_.clear(); dirty_ = true; } return; }
    if (ev.keysym == XKB_KEY_t || ev.keysym == XKB_KEY_T) { open_tab("geckgo://home", true); return; }
    if (ev.keysym == XKB_KEY_w || ev.keysym == XKB_KEY_W) { close_tab(active_idx_); return; }
    if (ev.keysym == XKB_KEY_r || ev.keysym == XKB_KEY_R) { reload_active(); return; }
    if (ev.keysym == XKB_KEY_d || ev.keysym == XKB_KEY_D) { toggle_bookmark_active(); return; }
    if (ev.keysym == XKB_KEY_q || ev.keysym == XKB_KEY_Q) { window_.request_close(); return; }
  }
  if (ev.pressed && ev.alt) {
    if (ev.keysym == XKB_KEY_Left) { go_back(); return; }
    if (ev.keysym == XKB_KEY_Right) { go_forward(); return; }
  }
  if (ev.pressed && ev.keysym == XKB_KEY_F5) { reload_active(); return; }

  if (omnibar_focused_) {
    if (!ev.pressed) return;
    if (ev.keysym == XKB_KEY_Return || ev.keysym == XKB_KEY_KP_Enter) { navigate_active(omnibar_text_); return; }
    if (ev.keysym == XKB_KEY_Escape) {
      omnibar_focused_ = false;
      if (auto* t = active_tab()) omnibar_text_ = t->uri;
      dirty_ = true;
      return;
    }
    if (ev.keysym == XKB_KEY_BackSpace) {
      if (!omnibar_text_.empty()) { omnibar_text_.pop_back(); dirty_ = true; }
      return;
    }
    if (!ev.utf8.empty() && static_cast<unsigned char>(ev.utf8[0]) >= 32 && static_cast<unsigned char>(ev.utf8[0]) < 127) {
      omnibar_text_ += ev.utf8;
      dirty_ = true;
    }
    return;
  }

  // Forward keyboard input to live WPE WebKit page!
  if (auto* tab = active_tab()) {
    if (!tab->is_internal && !tab->is_blocked && tab->wpe_view && tab->wpe_view->is_valid()) {
      tab->wpe_view->dispatch_key(ev);
      return;
    }
    if (!ev.pressed) return;
    if (ev.keysym == XKB_KEY_Down || ev.keysym == XKB_KEY_j) { tab->scroll_y += 40; dirty_ = true; }
    else if (ev.keysym == XKB_KEY_Up || ev.keysym == XKB_KEY_k) { tab->scroll_y = std::max(0, tab->scroll_y - 40); dirty_ = true; }
    else if (ev.keysym == XKB_KEY_Page_Down || ev.keysym == XKB_KEY_space) { tab->scroll_y += 280; dirty_ = true; }
    else if (ev.keysym == XKB_KEY_Page_Up) { tab->scroll_y = std::max(0, tab->scroll_y - 280); dirty_ = true; }
  }
}

void GlBrowserApp::handle_pointer(const PointerEvent& ev) {
  mouse_x_ = static_cast<int>(ev.x);
  mouse_y_ = static_cast<int>(ev.y);

  auto* tab = active_tab();
  const bool in_wpe_viewport = tab && !tab->is_internal && !tab->is_blocked &&
                               tab->wpe_view && tab->wpe_view->is_valid() && mouse_y_ >= kChromeH;

  if (ev.kind == PointerEvent::Kind::Motion) {
    if (in_wpe_viewport) {
      tab->wpe_view->dispatch_pointer_motion(ev.time, mouse_x_, mouse_y_ - kChromeH);
    } else if (mouse_y_ < kChromeH) {
      dirty_ = true;  // smooth hover feedback on chrome buttons
    }
    return;
  }

  if (ev.kind == PointerEvent::Kind::Scroll) {
    if (in_wpe_viewport) {
      tab->wpe_view->dispatch_pointer_scroll(ev.time, mouse_x_, mouse_y_ - kChromeH, ev.scroll_y);
    } else if (tab) {
      tab->scroll_y = std::max(0, tab->scroll_y + static_cast<int>(ev.scroll_y * 3.0));
      dirty_ = true;
    }
    return;
  }

  if (ev.kind == PointerEvent::Kind::ButtonUp) {
    if (in_wpe_viewport) {
      tab->wpe_view->dispatch_pointer_button(ev.time, mouse_x_, mouse_y_ - kChromeH, ev.button, false);
    }
    return;
  }

  if (ev.kind == PointerEvent::Kind::ButtonDown) {
    if (in_wpe_viewport) {
      if (omnibar_focused_) { omnibar_focused_ = false; dirty_ = true; }
      tab->wpe_view->dispatch_pointer_button(ev.time, mouse_x_, mouse_y_ - kChromeH, ev.button, true);
      return;
    }
    if (ev.button == BTN_LEFT) {
      bool hit_any = false;
      for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->rect.contains(mouse_x_, mouse_y_)) {
          auto fn = it->action;
          hit_any = true;
          fn();
          break;
        }
      }
      if (!hit_any && omnibar_focused_) {
        omnibar_focused_ = false;
        dirty_ = true;
      }
    }
  }
}

float GlBrowserApp::draw_wrapped_text(GlRenderer& gl, float x, float y, float max_w,
                                      const std::string& text, Color4f color, int font_slot, float min_y, float max_y) {
  const float lh = gl.line_height(font_slot) + 4.0f;
  size_t pos = 0;
  float cy = y;
  while (pos < text.size()) {
    size_t end = pos;
    size_t last_space = std::string::npos;
    while (end < text.size()) {
      if (text[end] == ' ') last_space = end;
      if (gl.measure_text(text.substr(pos, end - pos + 1), font_slot) > max_w && end > pos) {
        if (last_space != std::string::npos && last_space > pos) end = last_space;
        break;
      }
      ++end;
    }
    if (cy + lh >= min_y && cy < max_y) {
      gl.draw_text(x, cy, text.substr(pos, end - pos), color, font_slot, x + max_w);
    }
    cy += lh;
    pos = end;
    while (pos < text.size() && text[pos] == ' ') ++pos;
  }
  return cy;
}

void GlBrowserApp::draw_home_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y) {
  const auto& th = theme();
  const float pad = 32.0f;
  const float cw = std::min(1040.0f, std::max(260.0f, w - pad * 2.0f));
  const float ox = std::max(pad, (w - cw) * 0.5f);
  float y = top_y + 28.0f - static_cast<float>(scroll_y);

  auto in_view = [&](float ry, float rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 68.0f)) {
    gl.draw_gecko_logo(ox, y, 64.0f);
    const float tx = ox + 78.0f;
    gl.draw_text(tx, y + 6.0f, "GeckGo", th.text, 2);
    const std::string pill = lan_guard_.strict_mode() ? "Strict Safe-IP" : "Private LAN";
    const float pw = gl.measure_text(pill, 0) + 22.0f;
    gl.draw_round_rect(tx + 96.0f, y + 9.0f, pw, 22.0f, 11.0f, th.green_soft, 1.0f, th.green);
    gl.draw_text(tx + 107.0f, y + 13.0f, pill, th.green, 0);

    const std::string engine_desc = wpe_ready_
        ? "WPE WebKit (Full JS / HTML5 / CSS3 / WebGL)  •  Pure Wayland + OpenGL ES  •  Zero Telemetry"
        : "Pure Wayland (xdg-shell) + OpenGL ES + FreeType2  •  Install wpewebkit-devel (sudo make deps) for full JS/WebGL";
    draw_wrapped_text(gl, tx, y + 38.0f, cw - 78.0f, engine_desc, th.muted, 0, top_y, h);
  }
  y += 82.0f;

  // Quick action pills
  if (in_view(y, 36.0f)) {
    float bx = ox;
    auto pill_btn = [&](const std::string& label, bool primary, std::function<void()> fn) {
      const float bw = gl.measure_text(label, 0) + 26.0f;
      Rect r{static_cast<int>(bx), static_cast<int>(y), static_cast<int>(bw), 32};
      const bool hov = r.contains(mouse_x_, mouse_y_);
      gl.draw_round_rect(bx, y, bw, 32.0f, 8.0f,
                         primary ? th.accent : (hov ? th.surface_hover : th.surface),
                         primary ? 0.0f : 1.0f, th.border);
      gl.draw_text(bx + 13.0f, y + 9.0f, label, primary ? Color4f{1, 1, 1, 1} : th.text, 0);
      hits_.push_back({r, std::move(fn)});
      bx += bw + 10.0f;
    };
    pill_btn("Safe-IP Allowlist", true, [this]() { navigate_active("geckgo://network"); });
    pill_btn("Bookmarks", false, [this]() { navigate_active("geckgo://bookmarks"); });
    pill_btn("Focus Omnibar (Ctrl+L)", false, [this]() { omnibar_focused_ = true; dirty_ = true; });
  }
  y += 50.0f;

  // Bookmarks cards
  if (in_view(y, 24.0f)) gl.draw_text(ox, y, "Bookmarks", th.text, 1);
  y += 28.0f;

  const int cols = std::max(1, static_cast<int>((cw + 12.0f) / 252.0f));
  const float card_w = (cw - 12.0f * static_cast<float>(cols - 1)) / static_cast<float>(cols);
  int col = 0;
  for (const auto& bm : bookmarks_.entries()) {
    const float cx = ox + static_cast<float>(col) * (card_w + 12.0f);
    if (in_view(y, 62.0f)) {
      Rect r{static_cast<int>(cx), static_cast<int>(y), static_cast<int>(card_w), 58};
      const bool hov = r.contains(mouse_x_, mouse_y_);
      gl.draw_round_rect(cx, y, card_w, 58.0f, 10.0f, hov ? th.surface_hover : th.surface,
                         1.0f, hov ? th.accent : th.border);
      gl.draw_text(cx + 14.0f, y + 11.0f, fit_text(gl, bm.title, card_w - 28.0f, 1), th.text, 1);
      gl.draw_text(cx + 14.0f, y + 34.0f, fit_text(gl, bm.url, card_w - 28.0f, 0), th.accent, 0);
      std::string url = bm.url;
      hits_.push_back({r, [this, url]() { navigate_active(url); }});
    }
    if (++col >= cols) { col = 0; y += 70.0f; }
  }
  if (col != 0) y += 70.0f;
  y += 14.0f;

  // Approved Safe-IP targets
  if (in_view(y, 24.0f)) {
    gl.draw_text(ox, y, "Approved Safe-IP Targets (" + std::to_string(lan_guard_.rules().size()) + ")", th.text, 1);
  }
  y += 28.0f;

  col = 0;
  for (const auto& rule : lan_guard_.rules()) {
    const float cx = ox + static_cast<float>(col) * (card_w + 12.0f);
    if (in_view(y, 62.0f)) {
      Rect r{static_cast<int>(cx), static_cast<int>(y), static_cast<int>(card_w), 58};
      const bool hov = r.contains(mouse_x_, mouse_y_);
      gl.draw_round_rect(cx, y, card_w, 58.0f, 10.0f, hov ? th.surface_hover : th.surface_alt,
                         1.0f, hov ? th.green : th.border);
      const std::string lbl = rule.label.empty() ? rule.target : rule.label;
      gl.draw_text(cx + 14.0f, y + 11.0f, fit_text(gl, lbl, card_w - 28.0f, 1), th.text, 1);
      const std::string sub = rule.target + "  •  ports: " + LanGuardObserver::format_ports(rule.ports);
      gl.draw_text(cx + 14.0f, y + 34.0f, fit_text(gl, sub, card_w - 28.0f, 0), th.green, 0);
      std::string url = (rule.target.find('/') == std::string::npos) ? ("http://" + rule.target) : "geckgo://network";
      hits_.push_back({r, [this, url]() { navigate_active(url); }});
    }
    if (++col >= cols) { col = 0; y += 70.0f; }
  }
}

void GlBrowserApp::draw_network_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y) {
  const auto& th = theme();
  const float pad = 32.0f;
  const float cw = std::min(960.0f, std::max(260.0f, w - pad * 2.0f));
  const float ox = std::max(pad, (w - cw) * 0.5f);
  float y = top_y + 28.0f - static_cast<float>(scroll_y);
  auto in_view = [&](float ry, float rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 28.0f)) gl.draw_text(ox, y, "Safe-IP Allowlist & LAN Guard", th.text, 2);
  y += 34.0f;
  y = draw_wrapped_text(gl, ox, y, cw,
                        "Public WAN destinations are always permanently blocked. Add a local IP/CIDR anytime via omnibar: geckgo://allow/192.168.1.50",
                        th.muted, 0, top_y, h) + 14.0f;

  if (in_view(y, 36.0f)) {
    const std::string lbl = lan_guard_.strict_mode()
        ? "Mode: Strict Safe-IP Allowlist — Switch to Private LAN Mode"
        : "Mode: Private LAN — Switch to Strict Safe-IP Allowlist";
    const float bw = std::min(cw, gl.measure_text(lbl, 0) + 28.0f);
    Rect r{static_cast<int>(ox), static_cast<int>(y), static_cast<int>(bw), 32};
    gl.draw_round_rect(ox, y, bw, 32.0f, 8.0f, th.green_soft, 1.0f, th.green);
    gl.draw_text(ox + 14.0f, y + 9.0f, fit_text(gl, lbl, bw - 28.0f, 0), th.green, 0);
    hits_.push_back({r, [this]() { lan_guard_.set_strict_mode(!lan_guard_.strict_mode()); dirty_ = true; }});
  }
  y += 48.0f;

  const auto& rules = lan_guard_.rules();
  for (size_t i = 0; i < rules.size(); ++i) {
    const auto& r = rules[i];
    if (in_view(y, 44.0f)) {
      gl.draw_round_rect(ox, y, cw, 40.0f, 8.0f, th.surface, 1.0f, th.border);
      const std::string row = r.target + "   •   ports: " + LanGuardObserver::format_ports(r.ports) +
                              "   •   " + (r.label.empty() ? "—" : r.label) +
                              (r.is_user_rule ? "  (User)" : "  (System)");
      gl.draw_text(ox + 14.0f, y + 13.0f, fit_text(gl, row, cw - 110.0f, 0), th.text, 0);
      if (r.is_user_rule) {
        Rect del{static_cast<int>(ox + cw - 84.0f), static_cast<int>(y + 6.0f), 74, 28};
        gl.draw_round_rect(static_cast<float>(del.x), static_cast<float>(del.y), 74.0f, 28.0f, 6.0f,
                           th.deny_soft, 1.0f, th.deny);
        gl.draw_text(static_cast<float>(del.x) + 14.0f, static_cast<float>(del.y) + 7.0f, "Remove", th.deny, 0);
        hits_.push_back({del, [this, i]() {
          if (lan_guard_.remove_user_rule(i)) {
            lan_guard_.save_user_rules(user_safe_ips_path_);
            dirty_ = true;
          }
        }});
      }
    }
    y += 48.0f;
  }
}

void GlBrowserApp::draw_bookmarks_view(GlRenderer& gl, float top_y, float w, float h, int scroll_y) {
  const auto& th = theme();
  const float pad = 32.0f;
  const float cw = std::min(960.0f, std::max(260.0f, w - pad * 2.0f));
  const float ox = std::max(pad, (w - cw) * 0.5f);
  float y = top_y + 28.0f - static_cast<float>(scroll_y);
  auto in_view = [&](float ry, float rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 28.0f)) gl.draw_text(ox, y, "Local Bookmarks", th.text, 2);
  y += 34.0f;
  y = draw_wrapped_text(gl, ox, y, cw,
                        "Saved locally to ~/.config/geckgo/bookmarks.tsv. Press Ctrl+D on any page to bookmark it.",
                        th.muted, 0, top_y, h) + 16.0f;

  for (const auto& bm : bookmarks_.entries()) {
    if (in_view(y, 54.0f)) {
      Rect open_r{static_cast<int>(ox), static_cast<int>(y), static_cast<int>(cw - 92.0f), 48};
      const bool hov = open_r.contains(mouse_x_, mouse_y_);
      gl.draw_round_rect(ox, y, cw - 92.0f, 48.0f, 8.0f, hov ? th.surface_hover : th.surface,
                         1.0f, hov ? th.accent : th.border);
      gl.draw_text(ox + 14.0f, y + 8.0f, fit_text(gl, bm.title, cw - 120.0f, 1), th.text, 1);
      gl.draw_text(ox + 14.0f, y + 28.0f, fit_text(gl, bm.url, cw - 120.0f, 0), th.accent, 0);
      std::string url = bm.url;
      hits_.push_back({open_r, [this, url]() { navigate_active(url); }});

      Rect del{static_cast<int>(ox + cw - 82.0f), static_cast<int>(y + 8.0f), 78, 32};
      gl.draw_round_rect(static_cast<float>(del.x), static_cast<float>(del.y), 78.0f, 32.0f, 8.0f,
                         th.deny_soft, 1.0f, th.deny);
      gl.draw_text(static_cast<float>(del.x) + 18.0f, static_cast<float>(del.y) + 9.0f, "Delete", th.deny, 0);
      hits_.push_back({del, [this, url]() {
        bookmarks_.remove_by_url(url);
        bookmarks_.save(user_bookmarks_path_);
        dirty_ = true;
      }});
    }
    y += 56.0f;
  }
}

void GlBrowserApp::draw_blocked_view(GlRenderer& gl, const TabState& tab, float top_y, float w, float h, int scroll_y) {
  const auto& th = theme();
  const float pad = 32.0f;
  const float cw = std::min(780.0f, std::max(260.0f, w - pad * 2.0f));
  const float ox = std::max(pad, (w - cw) * 0.5f);
  const float y = top_y + 44.0f - static_cast<float>(scroll_y);

  const bool unapproved_local = (tab.last_eval.verdict == PolicyVerdict::BlockUnapprovedLocal);
  const Color4f col = unapproved_local ? th.warn : th.deny;
  const Color4f bg = unapproved_local ? th.warn_soft : th.deny_soft;

  gl.draw_round_rect(ox, y, cw, 196.0f, 12.0f, th.surface, 1.0f, col);
  gl.draw_round_rect(ox + 20.0f, y + 18.0f, 170.0f, 22.0f, 11.0f, bg, 1.0f, col);
  gl.draw_text(ox + 32.0f, y + 22.0f, unapproved_local ? "Unapproved Local Host" : "Permanent WAN Block", col, 0);

  gl.draw_text(ox + 20.0f, y + 50.0f,
               unapproved_local ? "Local Host Requires Safe-IP Approval" : "Public Internet Permanently Blocked",
               th.text, 2, ox + cw - 20.0f);

  float ty = draw_wrapped_text(gl, ox + 20.0f, y + 84.0f, cw - 40.0f, tab.last_eval.reason, th.muted, 0, top_y, h);
  ty = draw_wrapped_text(gl, ox + 20.0f, ty + 4.0f, cw - 40.0f, "Requested: " + tab.uri, th.text, 0, top_y, h);

  float bx = ox + 20.0f;
  const float by = std::max(ty + 14.0f, y + 146.0f);
  if (unapproved_local && !tab.last_eval.host.empty()) {
    const std::string lbl = "Approve " + tab.last_eval.host + ":" + std::to_string(tab.last_eval.port) + " & Load";
    const float bw = gl.measure_text(lbl, 0) + 26.0f;
    Rect r{static_cast<int>(bx), static_cast<int>(by), static_cast<int>(bw), 32};
    gl.draw_round_rect(bx, by, bw, 32.0f, 8.0f, th.accent);
    gl.draw_text(bx + 13.0f, by + 9.0f, lbl, {1, 1, 1, 1}, 0);
    std::string host = tab.last_eval.host;
    std::string port_s = std::to_string(tab.last_eval.port);
    std::string req_uri = tab.uri;
    hits_.push_back({r, [this, host, port_s, req_uri]() {
      if (lan_guard_.add_user_rule(host, port_s, "Approved from Interstitial")) {
        lan_guard_.save_user_rules(user_safe_ips_path_);
        navigate_active(req_uri);
      }
    }});
    bx += bw + 10.0f;
  }

  Rect home_r{static_cast<int>(bx), static_cast<int>(by), 116, 32};
  gl.draw_round_rect(bx, by, 116.0f, 32.0f, 8.0f, th.surface_alt, 1.0f, th.border);
  gl.draw_text(bx + 18.0f, by + 9.0f, "Back to Home", th.text, 0);
  hits_.push_back({home_r, [this]() { navigate_active("geckgo://home"); }});
}

void GlBrowserApp::draw_fallback_lan_view(GlRenderer& gl, const TabState& tab, float top_y, float w, float h, int scroll_y) {
  const auto& th = theme();
  const float pad = 32.0f;
  const float cw = std::min(960.0f, std::max(260.0f, w - pad * 2.0f));
  const float ox = std::max(pad, (w - cw) * 0.5f);
  float y = top_y + 24.0f - static_cast<float>(scroll_y);

  if (!tab.last_fetch.ok) {
    gl.draw_round_rect(ox, y, cw, 96.0f, 10.0f, th.surface, 1.0f, th.deny);
    gl.draw_text(ox + 18.0f, y + 16.0f, "Local Connection Failed", th.deny, 1);
    draw_wrapped_text(gl, ox + 18.0f, y + 44.0f, cw - 36.0f, tab.last_fetch.error, th.muted, 0, top_y, h);
    return;
  }

  const std::string status_line = "HTTP " + std::to_string(tab.last_fetch.http_status) +
                                  "  •  " + tab.last_fetch.content_type + "  •  " + tab.uri;
  y = draw_wrapped_text(gl, ox, y, cw, status_line, th.green, 0, top_y, h) + 12.0f;

  for (const auto& blk : tab.last_fetch.blocks) {
    if (y > h + 160.0f) break;
    switch (blk.kind) {
      case DocBlock::Kind::Heading1:
        y = draw_wrapped_text(gl, ox, y, cw, blk.text, th.text, 2, top_y, h) + 10.0f;
        break;
      case DocBlock::Kind::Heading2:
        y = draw_wrapped_text(gl, ox, y, cw, blk.text, th.accent, 1, top_y, h) + 8.0f;
        break;
      case DocBlock::Kind::Code:
        y = draw_wrapped_text(gl, ox + 12.0f, y, cw - 12.0f, blk.text, th.muted, 0, top_y, h) + 2.0f;
        break;
      case DocBlock::Kind::Link: {
        const float start_y = y;
        y = draw_wrapped_text(gl, ox, y, cw, "→ " + blk.text, th.accent, 0, top_y, h) + 4.0f;
        if (y > top_y && start_y < h && !blk.href.empty()) {
          Rect r{static_cast<int>(ox), static_cast<int>(std::max(top_y, start_y)),
                 static_cast<int>(cw), static_cast<int>(std::min(h, y) - std::max(top_y, start_y))};
          std::string href = blk.href;
          hits_.push_back({r, [this, href]() { navigate_active(href); }});
        }
        break;
      }
      case DocBlock::Kind::Paragraph:
      default:
        y = draw_wrapped_text(gl, ox, y, cw, blk.text, th.text, 0, top_y, h) + 6.0f;
        break;
    }
  }
}

void GlBrowserApp::render() {
  const auto& th = theme();
  if (!window_.begin_frame(th.canvas)) {
    dirty_ = false;
    return;
  }

  GlRenderer& gl = window_.renderer();
  const float w = static_cast<float>(std::max(window_.width(), 320u));
  const float h = static_cast<float>(std::max(window_.height(), 240u));
  hits_.clear();

  // 1. Viewport content first
  if (auto* tab = active_tab()) {
    if (tab->is_blocked) {
      draw_blocked_view(gl, *tab, static_cast<float>(kChromeH), w, h, tab->scroll_y);
    } else if (tab->is_internal) {
      if (tab->uri.starts_with("geckgo://network")) draw_network_view(gl, static_cast<float>(kChromeH), w, h, tab->scroll_y);
      else if (tab->uri.starts_with("geckgo://bookmarks")) draw_bookmarks_view(gl, static_cast<float>(kChromeH), w, h, tab->scroll_y);
      else draw_home_view(gl, static_cast<float>(kChromeH), w, h, tab->scroll_y);
    } else if (tab->wpe_view && tab->wpe_view->is_valid()) {
      const GLuint tex = tab->wpe_view->texture_id();
      if (tex) {
        gl.draw_textured_rect(0.0f, static_cast<float>(kChromeH), w, std::max(1.0f, h - static_cast<float>(kChromeH)), tex, false);
      } else {
        gl.draw_text(32.0f, static_cast<float>(kChromeH) + 28.0f, "Loading " + tab->uri + "...", th.muted, 1);
      }
    } else {
      draw_fallback_lan_view(gl, *tab, static_cast<float>(kChromeH), w, h, tab->scroll_y);
    }
  }

  // 2. Modern Tab Strip
  gl.draw_round_rect(0, 0, w, static_cast<float>(kTabBarH), 0.0f, th.surface_alt);
  gl.draw_round_rect(0, static_cast<float>(kTabBarH - 1), w, 1.0f, 0.0f, th.border);

  float tx = 8.0f;
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const float tw = std::min(196.0f, std::max(96.0f, (w - 56.0f) / std::max(1.0f, static_cast<float>(tabs_.size()))));
    if (tx + tw > w - 40.0f) break;
    const bool is_active = (i == active_idx_);
    Rect tab_r{static_cast<int>(tx), 5, static_cast<int>(tw), kTabBarH - 7};
    const bool hov = tab_r.contains(mouse_x_, mouse_y_);
    gl.draw_round_rect(tx, 5.0f, tw, static_cast<float>(kTabBarH - 7), 8.0f,
                       is_active ? th.surface : (hov ? th.surface_hover : th.surface_alt),
                       1.0f, is_active ? th.accent : th.border);
    gl.draw_text(tx + 12.0f, 13.0f, fit_text(gl, tabs_[i].title, tw - 36.0f, 0),
                 is_active ? th.text : th.muted, 0);
    hits_.push_back({tab_r, [this, i]() {
      active_idx_ = i;
      if (auto* t = active_tab()) {
        omnibar_text_ = t->uri;
        window_.set_title(t->title + " — GeckGo");
      }
      dirty_ = true;
    }});

    Rect close_r{static_cast<int>(tx + tw - 24.0f), 10, 18, 20};
    gl.draw_text(tx + tw - 18.0f, 13.0f, "x", close_r.contains(mouse_x_, mouse_y_) ? th.deny : th.muted, 0);
    hits_.push_back({close_r, [this, i]() { close_tab(i); }});
    tx += tw + 6.0f;
  }

  Rect add_r{static_cast<int>(tx), 6, 28, 26};
  gl.draw_round_rect(tx, 6.0f, 28.0f, 26.0f, 7.0f,
                     add_r.contains(mouse_x_, mouse_y_) ? th.surface_hover : th.surface, 1.0f, th.border);
  gl.draw_text(tx + 10.0f, 12.0f, "+", th.text, 0);
  hits_.push_back({add_r, [this]() { open_tab("geckgo://home", true); }});

  // 3. Modern Navigation Toolbar
  const float ty = static_cast<float>(kTabBarH);
  gl.draw_round_rect(0, ty, w, static_cast<float>(kToolBarH), 0.0f, th.surface);
  gl.draw_round_rect(0, ty + static_cast<float>(kToolBarH - 1), w, 1.0f, 0.0f, th.border);

  float bx = 10.0f;
  // Clickable Gecko brand emblem (returns to geckgo://home)
  {
    Rect logo_r{static_cast<int>(bx), static_cast<int>(ty + 8.0f), 30, 30};
    gl.draw_gecko_logo(bx, ty + 8.0f, 30.0f);
    hits_.push_back({logo_r, [this]() { navigate_active("geckgo://home"); }});
    bx += 38.0f;
  }

  auto nav_btn = [&](const std::string& lbl, float bw, std::function<void()> fn) {
    Rect r{static_cast<int>(bx), static_cast<int>(ty + 7.0f), static_cast<int>(bw), 32};
    const bool hov = r.contains(mouse_x_, mouse_y_);
    gl.draw_round_rect(bx, ty + 7.0f, bw, 32.0f, 8.0f,
                       hov ? th.surface_hover : th.surface_alt, 1.0f, hov ? th.accent : th.border);
    const float lw = gl.measure_text(lbl, 0);
    gl.draw_text(bx + (bw - lw) * 0.5f, ty + 16.0f, lbl, th.text, 0);
    hits_.push_back({r, std::move(fn)});
    bx += bw + 6.0f;
  };
  nav_btn("<", 30.0f, [this]() { go_back(); });
  nav_btn(">", 30.0f, [this]() { go_forward(); });
  nav_btn("R", 30.0f, [this]() { reload_active(); });
  nav_btn("Home", 54.0f, [this]() { navigate_active("geckgo://home"); });

  // Safe-IP status pill
  std::string badge = "Internal";
  Color4f b_col = th.accent;
  Color4f b_bg = th.accent_soft;
  if (auto* t = active_tab()) {
    if (t->is_blocked) { badge = "Blocked"; b_col = th.deny; b_bg = th.deny_soft; }
    else if (!t->is_internal) { badge = "LAN Safe"; b_col = th.green; b_bg = th.green_soft; }
  }
  const float badge_w = gl.measure_text(badge, 0) + 22.0f;
  gl.draw_round_rect(bx, ty + 10.0f, badge_w, 26.0f, 13.0f, b_bg, 1.0f, b_col);
  gl.draw_text(bx + 11.0f, ty + 16.0f, badge, b_col, 0);
  bx += badge_w + 8.0f;

  // Right-side buttons: Bookmark, Safe-IPs, Theme
  const float right_w = 32.0f + 6.0f + 68.0f + 6.0f + 54.0f + 10.0f;
  const float omni_w = std::max(80.0f, w - bx - right_w);
  Rect omni_r{static_cast<int>(bx), static_cast<int>(ty + 7.0f), static_cast<int>(omni_w), 32};
  gl.draw_round_rect(bx, ty + 7.0f, omni_w, 32.0f, 9.0f, th.input_bg,
                     omnibar_focused_ ? 1.5f : 1.0f, omnibar_focused_ ? th.accent : th.border);
  const std::string display_omni = omnibar_focused_ ? (omnibar_text_ + "|") : omnibar_text_;
  gl.draw_text(bx + 12.0f, ty + 16.0f, fit_text(gl, display_omni, omni_w - 24.0f, 0), th.text, 0);
  hits_.push_back({omni_r, [this]() { omnibar_focused_ = true; dirty_ = true; }});
  bx += omni_w + 8.0f;

  const bool is_bm = active_tab() && bookmarks_.contains_url(active_tab()->uri);
  nav_btn(is_bm ? "*" : "+", 32.0f, [this]() { toggle_bookmark_active(); });
  nav_btn("Safe-IPs", 68.0f, [this]() { navigate_active("geckgo://network"); });
  nav_btn(dark_mode_ ? "Light" : "Dark", 54.0f, [this]() { dark_mode_ = !dark_mode_; dirty_ = true; });

  // 4. Bookmarks Bar
  const float by = static_cast<float>(kTabBarH + kToolBarH);
  gl.draw_round_rect(0, by, w, static_cast<float>(kBmBarH), 0.0f, th.surface_alt);
  gl.draw_round_rect(0, by + static_cast<float>(kBmBarH - 1), w, 1.0f, 0.0f, th.border);

  float bmx = 10.0f;
  for (const auto& bm : bookmarks_.entries()) {
    const std::string lbl = fit_text(gl, bm.title, 150.0f, 0);
    const float bw = gl.measure_text(lbl, 0) + 18.0f;
    if (bmx + bw > w - 10.0f) break;
    Rect r{static_cast<int>(bmx), static_cast<int>(by + 4.0f), static_cast<int>(bw), 22};
    const bool hov = r.contains(mouse_x_, mouse_y_);
    gl.draw_round_rect(bmx, by + 4.0f, bw, 22.0f, 6.0f, hov ? th.surface_hover : th.surface_alt,
                       hov ? 1.0f : 0.0f, th.border);
    gl.draw_text(bmx + 9.0f, by + 8.0f, lbl, hov ? th.text : th.muted, 0);
    std::string url = bm.url;
    hits_.push_back({r, [this, url]() { navigate_active(url); }});
    bmx += bw + 6.0f;
  }

  window_.end_frame();
  dirty_ = false;
}

int GlBrowserApp::run() {
  if (tabs_.empty()) {
    open_tab("geckgo://home", true);
  }
  render();
  while (window_.poll_events(8)) {
    WpeEngine::pump_events();
    if (dirty_) render();
  }
  return 0;
}

}  // namespace geckgo
