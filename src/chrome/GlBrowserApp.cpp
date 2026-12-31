#include "chrome/GlBrowserApp.hpp"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <algorithm>

namespace geckgo {

namespace {

constexpr uint32_t kColBg        = hex_rgb(0x0D1016);
constexpr uint32_t kColSurface   = hex_rgb(0x141923);
constexpr uint32_t kColSurface2  = hex_rgb(0x10151F);
constexpr uint32_t kColBtn       = hex_rgb(0x1A2130);
constexpr uint32_t kColBtnHover  = hex_rgb(0x243047);
constexpr uint32_t kColBorder    = hex_rgb(0x253045);
constexpr uint32_t kColAccent    = hex_rgb(0x3B82F6);
constexpr uint32_t kColLink      = hex_rgb(0x60A5FA);
constexpr uint32_t kColText      = hex_rgb(0xF1F5F9);
constexpr uint32_t kColMuted     = hex_rgb(0x94A3B8);
constexpr uint32_t kColAllow     = hex_rgb(0x4ADE80);
constexpr uint32_t kColAllowBg   = hex_rgb(0x112B1E);
constexpr uint32_t kColWarn      = hex_rgb(0xFBBF24);
constexpr uint32_t kColWarnBg    = hex_rgb(0x2D230E);
constexpr uint32_t kColDeny      = hex_rgb(0xF87171);
constexpr uint32_t kColDenyBg    = hex_rgb(0x2E1418);
constexpr uint32_t kColInputBg   = hex_rgb(0x0A0D13);

constexpr int kTabBarH  = 34;
constexpr int kToolBarH = 42;
constexpr int kBmBarH   = 28;
constexpr int kChromeH  = kTabBarH + kToolBarH + kBmBarH;

std::string truncate_str(const std::string& s, size_t max_chars) {
  if (s.size() <= max_chars) return s;
  if (max_chars <= 3) return s.substr(0, max_chars);
  return s.substr(0, max_chars - 3) + "...";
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
  window_.on_resize([this](uint32_t, uint32_t) { dirty_ = true; });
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

void GlBrowserApp::open_tab(const std::string& uri, bool switch_to) {
  TabState tab;
  tabs_.push_back(tab);
  const size_t idx = tabs_.size() - 1;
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
    window_.set_title(t->title + " - GeckGo");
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

  // Quick command: geckgo://allow/<local-host-or-cidr>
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
    tab.last_fetch = LocalHttpClient::fetch_and_parse(uri, lan_guard_);
    tab.title = tab.last_fetch.ok ? tab.last_fetch.title : ("Error: " + tab.last_eval.host);
    if (!tab.last_fetch.final_url.empty()) {
      tab.uri = tab.last_fetch.final_url;
      omnibar_text_ = tab.uri;
    }
  } else {
    tab.is_internal = false;
    tab.is_blocked = true;
    tab.title = "Blocked";
  }

  window_.set_title(tab.title + " - GeckGo");
  dirty_ = true;
}

void GlBrowserApp::go_back() {
  auto* tab = active_tab();
  if (!tab || tab->history_index <= 0) return;
  tab->history_index--;
  load_uri_in_tab(*tab, tab->history[static_cast<size_t>(tab->history_index)], false);
}

void GlBrowserApp::go_forward() {
  auto* tab = active_tab();
  if (!tab || tab->history_index + 1 >= static_cast<int>(tab->history.size())) return;
  tab->history_index++;
  load_uri_in_tab(*tab, tab->history[static_cast<size_t>(tab->history_index)], false);
}

void GlBrowserApp::reload_active() {
  if (auto* tab = active_tab()) {
    load_uri_in_tab(*tab, tab->uri, false);
  }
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
  if (ev.ctrl) {
    if (ev.keysym == XKB_KEY_l || ev.keysym == XKB_KEY_L) {
      omnibar_focused_ = true;
      dirty_ = true;
      return;
    }
    if (ev.keysym == XKB_KEY_u || ev.keysym == XKB_KEY_U) {
      if (omnibar_focused_) {
        omnibar_text_.clear();
        dirty_ = true;
      }
      return;
    }
    if (ev.keysym == XKB_KEY_t || ev.keysym == XKB_KEY_T) {
      open_tab("geckgo://home", true);
      return;
    }
    if (ev.keysym == XKB_KEY_w || ev.keysym == XKB_KEY_W) {
      close_tab(active_idx_);
      return;
    }
    if (ev.keysym == XKB_KEY_r || ev.keysym == XKB_KEY_R) {
      reload_active();
      return;
    }
    if (ev.keysym == XKB_KEY_d || ev.keysym == XKB_KEY_D) {
      toggle_bookmark_active();
      return;
    }
    if (ev.keysym == XKB_KEY_q || ev.keysym == XKB_KEY_Q) {
      window_.request_close();
      return;
    }
  }

  if (ev.alt) {
    if (ev.keysym == XKB_KEY_Left) { go_back(); return; }
    if (ev.keysym == XKB_KEY_Right) { go_forward(); return; }
  }

  if (ev.keysym == XKB_KEY_F5) {
    reload_active();
    return;
  }

  if (omnibar_focused_) {
    if (ev.keysym == XKB_KEY_Return || ev.keysym == XKB_KEY_KP_Enter) {
      navigate_active(omnibar_text_);
      return;
    }
    if (ev.keysym == XKB_KEY_Escape) {
      omnibar_focused_ = false;
      if (auto* t = active_tab()) omnibar_text_ = t->uri;
      dirty_ = true;
      return;
    }
    if (ev.keysym == XKB_KEY_BackSpace) {
      if (!omnibar_text_.empty()) {
        omnibar_text_.pop_back();
        dirty_ = true;
      }
      return;
    }
    if (!ev.utf8.empty() && static_cast<unsigned char>(ev.utf8[0]) >= 32 &&
        static_cast<unsigned char>(ev.utf8[0]) < 127) {
      omnibar_text_ += ev.utf8;
      dirty_ = true;
      return;
    }
    return;
  }

  // Page scroll keys when omnibar is not focused
  if (auto* tab = active_tab()) {
    if (ev.keysym == XKB_KEY_Down || ev.keysym == XKB_KEY_j) {
      tab->scroll_y += 40;
      dirty_ = true;
    } else if (ev.keysym == XKB_KEY_Up || ev.keysym == XKB_KEY_k) {
      tab->scroll_y = std::max(0, tab->scroll_y - 40);
      dirty_ = true;
    } else if (ev.keysym == XKB_KEY_Page_Down || ev.keysym == XKB_KEY_space) {
      tab->scroll_y += 260;
      dirty_ = true;
    } else if (ev.keysym == XKB_KEY_Page_Up) {
      tab->scroll_y = std::max(0, tab->scroll_y - 260);
      dirty_ = true;
    }
  }
}

void GlBrowserApp::handle_pointer(const PointerEvent& ev) {
  mouse_x_ = static_cast<int>(ev.x);
  mouse_y_ = static_cast<int>(ev.y);

  if (ev.kind == PointerEvent::Kind::Scroll) {
    if (auto* tab = active_tab()) {
      tab->scroll_y = std::max(0, tab->scroll_y + static_cast<int>(ev.scroll_y * 3.0));
      dirty_ = true;
    }
    return;
  }

  if (ev.kind == PointerEvent::Kind::ButtonDown && ev.button == BTN_LEFT) {
    bool hit_any = false;
    // Iterate in reverse so topmost elements win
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

int GlBrowserApp::draw_wrapped_text(
    int x, int y, int max_w, const std::string& text, uint32_t color, int scale, int min_y, int max_y) {
  const int cw = Canvas2D::char_width(scale);
  const int line_h = Canvas2D::char_height(scale) + 6;
  const int chars_per_line = std::max(8, max_w / cw);

  size_t pos = 0;
  int cy = y;
  while (pos < text.size()) {
    size_t len = std::min(static_cast<size_t>(chars_per_line), text.size() - pos);
    if (pos + len < text.size()) {
      size_t sp = text.rfind(' ', pos + len);
      if (sp != std::string::npos && sp > pos) {
        len = sp - pos;
      }
    }
    std::string line = text.substr(pos, len);
    if (cy + line_h >= min_y && cy < max_y) {
      canvas_.draw_text(x, cy, line, color, scale, x + max_w);
    }
    cy += line_h;
    pos += len;
    while (pos < text.size() && text[pos] == ' ') ++pos;
  }
  return cy;
}

void GlBrowserApp::draw_home_view(int top_y, int w, int h, int scroll_y) {
  const int pad = 28;
  const int content_w = std::max(240, w - pad * 2);
  int y = top_y + 24 - scroll_y;

  auto in_view = [&](int ry, int rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 28)) {
    canvas_.draw_text(pad, y, "GeckGo", kColText, 3, pad + content_w);
    const std::string mode = lan_guard_.strict_mode() ? "[STRICT SAFE-IP]" : "[PRIVATE LAN]";
    const int mw = Canvas2D::measure_text(mode, 1) + 16;
    if (pad + 180 + mw < w - pad) {
      canvas_.fill_rect(pad + 170, y + 2, mw, 20, kColAllowBg);
      canvas_.stroke_rect(pad + 170, y + 2, mw, 20, kColAllow);
      canvas_.draw_text(pad + 178, y + 8, mode, kColAllow, 1);
    }
  }
  y += 34;

  const std::string backend = window_.using_egl()
      ? "Pure Wayland (xdg-shell) + OpenGL ES 2  |  Zero GTK/GDK/Qt  |  Zero Telemetry"
      : "Pure Wayland (xdg-shell) + SHM  |  Zero GTK/GDK/Qt  |  Zero Telemetry";
  y = draw_wrapped_text(pad, y, content_w, backend, kColMuted, 1, top_y, h) + 16;

  // Quick action buttons
  if (in_view(y, 32)) {
    int bx = pad;
    auto add_btn = [&](const std::string& label, uint32_t bg, uint32_t border, std::function<void()> fn) {
      const int bw = Canvas2D::measure_text(label, 1) + 20;
      Rect r{bx, y, bw, 28};
      canvas_.fill_rect(r.x, r.y, r.w, r.h, bg);
      canvas_.stroke_rect(r.x, r.y, r.w, r.h, border);
      canvas_.draw_text(r.x + 10, r.y + 10, label, kColText, 1);
      hits_.push_back({r, std::move(fn)});
      bx += bw + 10;
    };
    add_btn("Manage Safe-IPs", kColBtn, kColAccent, [this]() { navigate_active("geckgo://network"); });
    add_btn("Bookmarks", kColBtn, kColBorder, [this]() { navigate_active("geckgo://bookmarks"); });
    add_btn("Focus Omnibar (Ctrl+L)", kColBtn, kColBorder, [this]() { omnibar_focused_ = true; dirty_ = true; });
  }
  y += 46;

  // Bookmarks section
  if (in_view(y, 20)) canvas_.draw_text(pad, y, "BOOKMARKS", kColMuted, 2, pad + content_w);
  y += 26;

  const int card_w = std::min(300, std::max(180, (content_w - 16) / 2));
  const int cols = std::max(1, content_w / (card_w + 12));
  int col = 0;
  for (const auto& bm : bookmarks_.entries()) {
    const int cx = pad + col * (card_w + 12);
    const int cy = y;
    if (in_view(cy, 54)) {
      Rect r{cx, cy, card_w, 52};
      canvas_.fill_rect(r.x, r.y, r.w, r.h, kColSurface);
      canvas_.stroke_rect(r.x, r.y, r.w, r.h, kColBorder);
      canvas_.draw_text(r.x + 10, r.y + 10, truncate_str(bm.title, static_cast<size_t>((card_w - 20) / 8)), kColText, 1);
      canvas_.draw_text(r.x + 10, r.y + 28, truncate_str(bm.url, static_cast<size_t>((card_w - 20) / 8)), kColLink, 1);
      std::string url = bm.url;
      hits_.push_back({r, [this, url]() { navigate_active(url); }});
    }
    if (++col >= cols) { col = 0; y += 64; }
  }
  if (col != 0) y += 64;
  y += 12;

  // Approved Safe-IP targets section
  if (in_view(y, 20)) {
    canvas_.draw_text(pad, y, "APPROVED SAFE-IP TARGETS (" + std::to_string(lan_guard_.rules().size()) + ")",
                      kColMuted, 2, pad + content_w);
  }
  y += 26;

  col = 0;
  for (const auto& rule : lan_guard_.rules()) {
    const int cx = pad + col * (card_w + 12);
    const int cy = y;
    if (in_view(cy, 54)) {
      Rect r{cx, cy, card_w, 52};
      canvas_.fill_rect(r.x, r.y, r.w, r.h, kColSurface2);
      canvas_.stroke_rect(r.x, r.y, r.w, r.h, kColBorder);
      const std::string lbl = rule.label.empty() ? rule.target : rule.label;
      canvas_.draw_text(r.x + 10, r.y + 10, truncate_str(lbl, static_cast<size_t>((card_w - 20) / 8)), kColText, 1);
      const std::string sub = rule.target + "  ports:" + LanGuardObserver::format_ports(rule.ports);
      canvas_.draw_text(r.x + 10, r.y + 28, truncate_str(sub, static_cast<size_t>((card_w - 20) / 8)), kColAllow, 1);
      std::string target_url = (rule.target.find('/') == std::string::npos) ? ("http://" + rule.target) : "geckgo://network";
      hits_.push_back({r, [this, target_url]() { navigate_active(target_url); }});
    }
    if (++col >= cols) { col = 0; y += 64; }
  }
  if (col != 0) y += 64;

  y += 16;
  draw_wrapped_text(pad, y, content_w,
                    "Shortcuts: Ctrl+L Omnibar | Ctrl+T New Tab | Ctrl+W Close Tab | Ctrl+R Reload | Ctrl+D Bookmark | Alt+Left/Right History | Ctrl+Q Quit",
                    kColMuted, 1, top_y, h);
}

void GlBrowserApp::draw_network_view(int top_y, int w, int h, int scroll_y) {
  const int pad = 28;
  const int content_w = std::max(240, w - pad * 2);
  int y = top_y + 24 - scroll_y;
  auto in_view = [&](int ry, int rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 24)) canvas_.draw_text(pad, y, "SAFE-IP ALLOWLIST & LAN GUARD", kColText, 2, pad + content_w);
  y += 30;

  y = draw_wrapped_text(pad, y, content_w,
                        "Public WAN addresses are permanently blocked. To add a local IP/CIDR from the omnibar, type: geckgo://allow/192.168.1.50",
                        kColMuted, 1, top_y, h) + 12;

  if (in_view(y, 32)) {
    const std::string label = lan_guard_.strict_mode()
        ? "Mode: STRICT SAFE-IP (Click to switch to Private LAN)"
        : "Mode: PRIVATE LAN (Click to switch to Strict Safe-IP)";
    const int bw = std::min(content_w, Canvas2D::measure_text(label, 1) + 24);
    Rect r{pad, y, bw, 28};
    canvas_.fill_rect(r.x, r.y, r.w, r.h, kColAllowBg);
    canvas_.stroke_rect(r.x, r.y, r.w, r.h, kColAllow);
    canvas_.draw_text(r.x + 12, r.y + 10, label, kColAllow, 1, r.x + r.w - 8);
    hits_.push_back({r, [this]() {
      lan_guard_.set_strict_mode(!lan_guard_.strict_mode());
      dirty_ = true;
    }});
  }
  y += 44;

  const auto& rules = lan_guard_.rules();
  for (size_t i = 0; i < rules.size(); ++i) {
    const auto& r = rules[i];
    if (in_view(y, 36)) {
      canvas_.fill_rect(pad, y, content_w, 32, kColSurface);
      canvas_.stroke_rect(pad, y, content_w, 32, kColBorder);
      const std::string row = r.target + "  |  ports: " + LanGuardObserver::format_ports(r.ports) +
                              "  |  " + (r.label.empty() ? "-" : r.label) +
                              (r.is_user_rule ? "  [User]" : "  [System]");
      canvas_.draw_text(pad + 10, y + 12, row, kColText, 1, pad + content_w - 90);
      if (r.is_user_rule) {
        Rect del{pad + content_w - 78, y + 4, 70, 24};
        canvas_.fill_rect(del.x, del.y, del.w, del.h, kColDenyBg);
        canvas_.stroke_rect(del.x, del.y, del.w, del.h, kColDeny);
        canvas_.draw_text(del.x + 10, del.y + 8, "Remove", kColDeny, 1);
        hits_.push_back({del, [this, i]() {
          if (lan_guard_.remove_user_rule(i)) {
            lan_guard_.save_user_rules(user_safe_ips_path_);
            dirty_ = true;
          }
        }});
      }
    }
    y += 38;
  }
}

void GlBrowserApp::draw_bookmarks_view(int top_y, int w, int h, int scroll_y) {
  const int pad = 28;
  const int content_w = std::max(240, w - pad * 2);
  int y = top_y + 24 - scroll_y;
  auto in_view = [&](int ry, int rh) { return (ry + rh >= top_y) && (ry < h); };

  if (in_view(y, 24)) canvas_.draw_text(pad, y, "LOCAL BOOKMARKS", kColText, 2, pad + content_w);
  y += 30;
  y = draw_wrapped_text(pad, y, content_w,
                        "Stored in ~/.config/geckgo/bookmarks.tsv. Press Ctrl+D or click [*] on any page to bookmark it.",
                        kColMuted, 1, top_y, h) + 14;

  for (const auto& bm : bookmarks_.entries()) {
    if (in_view(y, 38)) {
      Rect open_r{pad, y, content_w - 86, 34};
      canvas_.fill_rect(open_r.x, open_r.y, open_r.w, open_r.h, kColSurface);
      canvas_.stroke_rect(open_r.x, open_r.y, open_r.w, open_r.h, kColBorder);
      canvas_.draw_text(open_r.x + 10, open_r.y + 6, bm.title, kColText, 1, open_r.x + open_r.w - 8);
      canvas_.draw_text(open_r.x + 10, open_r.y + 20, bm.url, kColLink, 1, open_r.x + open_r.w - 8);
      std::string url = bm.url;
      hits_.push_back({open_r, [this, url]() { navigate_active(url); }});

      Rect del{pad + content_w - 78, y + 4, 74, 26};
      canvas_.fill_rect(del.x, del.y, del.w, del.h, kColDenyBg);
      canvas_.stroke_rect(del.x, del.y, del.w, del.h, kColDeny);
      canvas_.draw_text(del.x + 12, del.y + 9, "Delete", kColDeny, 1);
      hits_.push_back({del, [this, url]() {
        bookmarks_.remove_by_url(url);
        bookmarks_.save(user_bookmarks_path_);
        dirty_ = true;
      }});
    }
    y += 42;
  }
}

void GlBrowserApp::draw_blocked_view(const TabState& tab, int top_y, int w, int h, int scroll_y) {
  const int pad = 28;
  const int content_w = std::max(240, w - pad * 2);
  int y = top_y + 32 - scroll_y;
  const bool unapproved_local = (tab.last_eval.verdict == PolicyVerdict::BlockUnapprovedLocal);
  const uint32_t col = unapproved_local ? kColWarn : kColDeny;
  const uint32_t bg = unapproved_local ? kColWarnBg : kColDenyBg;

  canvas_.fill_rect(pad, y, content_w, 160, bg);
  canvas_.stroke_rect(pad, y, content_w, 160, col);

  const std::string heading = unapproved_local ? "LOCAL HOST NOT YET APPROVED" : "PERMANENT WAN BLOCK";
  canvas_.draw_text(pad + 18, y + 18, heading, col, 2, pad + content_w - 18);
  int ty = draw_wrapped_text(pad + 18, y + 46, content_w - 36, tab.last_eval.reason, kColText, 1, top_y, h);
  ty = draw_wrapped_text(pad + 18, ty + 6, content_w - 36, "Requested: " + tab.uri, kColMuted, 1, top_y, h);

  int bx = pad + 18;
  int by = std::max(ty + 14, y + 114);
  if (unapproved_local && !tab.last_eval.host.empty()) {
    const std::string approve_lbl = "Approve " + tab.last_eval.host + ":" + std::to_string(tab.last_eval.port) + " & Load";
    const int bw = Canvas2D::measure_text(approve_lbl, 1) + 20;
    Rect r{bx, by, bw, 28};
    canvas_.fill_rect(r.x, r.y, r.w, r.h, kColAccent);
    canvas_.draw_text(r.x + 10, r.y + 10, approve_lbl, kColText, 1);
    std::string host = tab.last_eval.host;
    std::string port_s = std::to_string(tab.last_eval.port);
    std::string req_uri = tab.uri;
    hits_.push_back({r, [this, host, port_s, req_uri]() {
      if (lan_guard_.add_user_rule(host, port_s, "Approved from Interstitial")) {
        lan_guard_.save_user_rules(user_safe_ips_path_);
        navigate_active(req_uri);
      }
    }});
    bx += bw + 12;
  }

  Rect home_r{bx, by, 120, 28};
  canvas_.fill_rect(home_r.x, home_r.y, home_r.w, home_r.h, kColBtn);
  canvas_.stroke_rect(home_r.x, home_r.y, home_r.w, home_r.h, kColBorder);
  canvas_.draw_text(home_r.x + 14, home_r.y + 10, "Back to Home", kColText, 1);
  hits_.push_back({home_r, [this]() { navigate_active("geckgo://home"); }});
}

void GlBrowserApp::draw_lan_page_view(const TabState& tab, int top_y, int w, int h, int scroll_y) {
  const int pad = 28;
  const int content_w = std::max(240, w - pad * 2);
  int y = top_y + 20 - scroll_y;

  if (!tab.last_fetch.ok) {
    canvas_.fill_rect(pad, y, content_w, 90, kColDenyBg);
    canvas_.stroke_rect(pad, y, content_w, 90, kColDeny);
    canvas_.draw_text(pad + 14, y + 14, "LOCAL CONNECTION FAILED", kColDeny, 2, pad + content_w - 14);
    draw_wrapped_text(pad + 14, y + 42, content_w - 28, tab.last_fetch.error, kColText, 1, top_y, h);
    return;
  }

  const std::string status_line = "HTTP " + std::to_string(tab.last_fetch.http_status) +
                                  "  |  " + tab.last_fetch.content_type + "  |  " + tab.uri;
  y = draw_wrapped_text(pad, y, content_w, status_line, kColAllow, 1, top_y, h) + 8;
  if (y >= top_y && y < h) canvas_.draw_hline(pad, y, content_w, kColBorder);
  y += 14;

  for (const auto& blk : tab.last_fetch.blocks) {
    if (y > h + 200) break;
    switch (blk.kind) {
      case DocBlock::Kind::Heading1:
        y = draw_wrapped_text(pad, y, content_w, blk.text, kColText, 2, top_y, h) + 10;
        break;
      case DocBlock::Kind::Heading2:
        y = draw_wrapped_text(pad, y, content_w, blk.text, kColAccent, 2, top_y, h) + 8;
        break;
      case DocBlock::Kind::Code:
        y = draw_wrapped_text(pad + 12, y, content_w - 12, blk.text, kColMuted, 1, top_y, h) + 2;
        break;
      case DocBlock::Kind::Link: {
        const int start_y = y;
        y = draw_wrapped_text(pad, y, content_w, "[Link] " + blk.text, kColLink, 1, top_y, h) + 4;
        if (y > top_y && start_y < h && !blk.href.empty()) {
          Rect r{pad, std::max(top_y, start_y), content_w, std::min(h, y) - std::max(top_y, start_y)};
          std::string href = blk.href;
          hits_.push_back({r, [this, href]() { navigate_active(href); }});
        }
        break;
      }
      case DocBlock::Kind::Paragraph:
      default:
        y = draw_wrapped_text(pad, y, content_w, blk.text, kColText, 1, top_y, h) + 6;
        break;
    }
  }
}

void GlBrowserApp::render() {
  const uint32_t w = std::max(window_.width(), 320u);
  const uint32_t h = std::max(window_.height(), 240u);
  if (canvas_.width() != w || canvas_.height() != h) {
    canvas_.resize(w, h);
  }
  hits_.clear();
  canvas_.clear(kColBg);

  const int iw = static_cast<int>(w);
  const int ih = static_cast<int>(h);

  // 1. Viewport content first (so chrome bars cleanly clip/overdraw the top)
  if (auto* tab = active_tab()) {
    if (tab->is_blocked) {
      draw_blocked_view(*tab, kChromeH, iw, ih, tab->scroll_y);
    } else if (tab->is_internal) {
      if (tab->uri.starts_with("geckgo://network")) draw_network_view(kChromeH, iw, ih, tab->scroll_y);
      else if (tab->uri.starts_with("geckgo://bookmarks")) draw_bookmarks_view(kChromeH, iw, ih, tab->scroll_y);
      else draw_home_view(kChromeH, iw, ih, tab->scroll_y);
    } else {
      draw_lan_page_view(*tab, kChromeH, iw, ih, tab->scroll_y);
    }
  }

  // 2. Tab Bar
  canvas_.fill_rect(0, 0, iw, kTabBarH, kColSurface2);
  canvas_.draw_hline(0, kTabBarH - 1, iw, kColBorder);
  int tx = 6;
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const int tw = std::min(180, std::max(90, (iw - 48) / std::max<int>(1, static_cast<int>(tabs_.size()))));
    if (tx + tw > iw - 36) break;
    const bool is_active = (i == active_idx_);
    Rect tab_r{tx, 4, tw, kTabBarH - 5};
    canvas_.fill_rect(tab_r.x, tab_r.y, tab_r.w, tab_r.h, is_active ? kColSurface : kColSurface2);
    canvas_.stroke_rect(tab_r.x, tab_r.y, tab_r.w, tab_r.h, is_active ? kColAccent : kColBorder);
    canvas_.draw_text(tab_r.x + 8, tab_r.y + 10, truncate_str(tabs_[i].title, static_cast<size_t>((tw - 30) / 8)),
                      is_active ? kColText : kColMuted, 1);
    hits_.push_back({tab_r, [this, i]() {
      active_idx_ = i;
      if (auto* t = active_tab()) {
        omnibar_text_ = t->uri;
        window_.set_title(t->title + " - GeckGo");
      }
      dirty_ = true;
    }});

    Rect close_r{tab_r.x + tab_r.w - 20, tab_r.y + 5, 16, 18};
    canvas_.draw_text(close_r.x + 4, close_r.y + 5, "x", kColMuted, 1);
    hits_.push_back({close_r, [this, i]() { close_tab(i); }});
    tx += tw + 4;
  }
  Rect add_tab_r{tx, 4, 26, kTabBarH - 8};
  canvas_.fill_rect(add_tab_r.x, add_tab_r.y, add_tab_r.w, add_tab_r.h, kColBtn);
  canvas_.stroke_rect(add_tab_r.x, add_tab_r.y, add_tab_r.w, add_tab_r.h, kColBorder);
  canvas_.draw_text(add_tab_r.x + 9, add_tab_r.y + 9, "+", kColText, 1);
  hits_.push_back({add_tab_r, [this]() { open_tab("geckgo://home", true); }});

  // 3. Navigation Toolbar
  const int ty = kTabBarH;
  canvas_.fill_rect(0, ty, iw, kToolBarH, kColSurface);
  canvas_.draw_hline(0, ty + kToolBarH - 1, iw, kColBorder);

  int bx = 8;
  auto nav_btn = [&](const std::string& lbl, int bw, std::function<void()> fn) {
    Rect r{bx, ty + 6, bw, 30};
    canvas_.fill_rect(r.x, r.y, r.w, r.h, r.contains(mouse_x_, mouse_y_) ? kColBtnHover : kColBtn);
    canvas_.stroke_rect(r.x, r.y, r.w, r.h, kColBorder);
    canvas_.draw_text(r.x + (bw - Canvas2D::measure_text(lbl, 1)) / 2, r.y + 11, lbl, kColText, 1);
    hits_.push_back({r, std::move(fn)});
    bx += bw + 4;
  };
  nav_btn("<", 28, [this]() { go_back(); });
  nav_btn(">", 28, [this]() { go_forward(); });
  nav_btn("R", 28, [this]() { reload_active(); });
  nav_btn("H", 28, [this]() { navigate_active("geckgo://home"); });

  // Status badge
  std::string badge = "INTERNAL";
  uint32_t b_col = kColLink;
  uint32_t b_bg = hex_rgb(0x13223C);
  if (auto* t = active_tab()) {
    if (t->is_blocked) { badge = "BLOCKED"; b_col = kColDeny; b_bg = kColDenyBg; }
    else if (!t->is_internal) { badge = "LAN SAFE"; b_col = kColAllow; b_bg = kColAllowBg; }
  }
  const int badge_w = 78;
  canvas_.fill_rect(bx, ty + 8, badge_w, 26, b_bg);
  canvas_.stroke_rect(bx, ty + 8, badge_w, 26, b_col);
  canvas_.draw_text(bx + (badge_w - Canvas2D::measure_text(badge, 1)) / 2, ty + 17, badge, b_col, 1);
  bx += badge_w + 6;

  // Right-side toolbar buttons
  const int right_buttons_w = 28 + 4 + 38 + 4 + 38 + 8;
  const int omni_w = std::max(60, iw - bx - right_buttons_w);
  Rect omni_r{bx, ty + 6, omni_w, 30};
  canvas_.fill_rect(omni_r.x, omni_r.y, omni_r.w, omni_r.h, kColInputBg);
  canvas_.stroke_rect(omni_r.x, omni_r.y, omni_r.w, omni_r.h, omnibar_focused_ ? kColAccent : kColBorder);
  const std::string display_omni = omnibar_focused_ ? (omnibar_text_ + "_") : omnibar_text_;
  canvas_.draw_text(omni_r.x + 8, omni_r.y + 11, display_omni, kColText, 1, omni_r.x + omni_r.w - 8);
  hits_.push_back({omni_r, [this]() { omnibar_focused_ = true; dirty_ = true; }});
  bx += omni_w + 6;

  const bool is_bm = active_tab() && bookmarks_.contains_url(active_tab()->uri);
  nav_btn(is_bm ? "*" : "+", 28, [this]() { toggle_bookmark_active(); });
  nav_btn("IPs", 38, [this]() { navigate_active("geckgo://network"); });
  nav_btn("BMs", 38, [this]() { navigate_active("geckgo://bookmarks"); });

  // 4. Bookmarks Bar
  const int by = kTabBarH + kToolBarH;
  canvas_.fill_rect(0, by, iw, kBmBarH, kColSurface2);
  canvas_.draw_hline(0, by + kBmBarH - 1, iw, kColBorder);
  int bmx = 8;
  for (const auto& bm : bookmarks_.entries()) {
    const std::string lbl = truncate_str(bm.title, 18);
    const int bw = Canvas2D::measure_text(lbl, 1) + 14;
    if (bmx + bw > iw - 8) break;
    Rect r{bmx, by + 3, bw, kBmBarH - 6};
    canvas_.fill_rect(r.x, r.y, r.w, r.h, kColSurface);
    canvas_.stroke_rect(r.x, r.y, r.w, r.h, kColBorder);
    canvas_.draw_text(r.x + 7, r.y + 7, lbl, kColMuted, 1);
    std::string url = bm.url;
    hits_.push_back({r, [this, url]() { navigate_active(url); }});
    bmx += bw + 6;
  }

  window_.present_rgba(canvas_.data(), canvas_.width(), canvas_.height());
  dirty_ = false;
}

int GlBrowserApp::run() {
  if (tabs_.empty()) {
    open_tab("geckgo://home", true);
  }
  render();
  while (window_.poll_events(16)) {
    if (dirty_) render();
  }
  return 0;
}

}  // namespace geckgo
