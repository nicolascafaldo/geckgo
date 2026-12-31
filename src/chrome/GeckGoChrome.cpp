// GeckGo Custom Chrome — Zero XUL, Zero Firefox browser/ UI

#include "chrome/GeckGoChrome.hpp"

#include <poll.h>
#include <cstdlib>

namespace geckgo {

namespace {

bool parse_host_and_port(const std::string& uri, std::string& out_host, uint16_t& out_port) {
  const auto scheme_end = uri.find("://");
  if (scheme_end == std::string::npos) return false;
  const std::string scheme = uri.substr(0, scheme_end);
  out_port = (scheme == "https" || scheme == "wss") ? 443 : 80;

  const std::size_t host_start = scheme_end + 3;
  const std::size_t path_pos = uri.find('/', host_start);
  const std::string authority = uri.substr(host_start, (path_pos == std::string::npos) ? std::string::npos : (path_pos - host_start));
  if (authority.empty()) return false;

  const auto colon = authority.rfind(':');
  if (colon != std::string::npos && authority.find(']') == std::string::npos) {
    out_host = authority.substr(0, colon);
    try {
      const int p = std::stoi(authority.substr(colon + 1));
      if (p >= 1 && p <= 65535) out_port = static_cast<uint16_t>(p);
    } catch (...) {
      return false;
    }
  } else {
    out_host = authority;
  }
  return !out_host.empty();
}

}  // namespace

GeckGoChrome::GeckGoChrome(WaylandShell& shell, LanGuardObserver& lan_guard)
    : shell_(shell), lan_guard_(lan_guard) {
  shell_.on_resize([this](uint32_t w, uint32_t h, uint32_t scale_120ths) {
    relayout_viewport(w, h, scale_120ths);
  });
}

void GeckGoChrome::open_tab(const std::string& uri) {
  tabs_.push_back(TabInstance{
      .id = next_tab_id_++,
      .url = uri,
      .title = uri,
  });
  active_tab_index_ = tabs_.size() - 1;
  navigate_active(uri);
}

bool GeckGoChrome::navigate_active(const std::string& raw_uri) {
  if (tabs_.empty()) return false;
  auto& tab = tabs_[active_tab_index_];

  if (raw_uri.starts_with("geckgo://")) {
    tab.url = raw_uri;
    return true;
  }

  std::string host;
  uint16_t port = 80;
  if (!parse_host_and_port(raw_uri, host, port) || !lan_guard_.is_approved_safe_target(host, port)) {
    tab.url = "geckgo://blocked";
    return false;
  }

  tab.url = raw_uri;
  return true;
}

void GeckGoChrome::relayout_viewport(uint32_t logical_w, uint32_t logical_h, uint32_t scale_120ths) {
  constexpr uint32_t kChromeHeaderHeight = 84;
  viewport_rect_ = ViewportRect{
      .x = 0,
      .y = kChromeHeaderHeight,
      .width = logical_w,
      .height = (logical_h > kChromeHeaderHeight) ? (logical_h - kChromeHeaderHeight) : 1,
      .scale_120ths = scale_120ths,
  };
}

int GeckGoChrome::run_event_loop() {
  struct pollfd pfd {};
  pfd.fd = shell_.display_fd();
  pfd.events = POLLIN;

  while (!shell_.is_closing()) {
    if (!shell_.dispatch_pending()) break;
    if (!shell_.flush()) break;
    if (poll(&pfd, 1, 16) > 0 && (pfd.revents & POLLIN)) {
      if (wl_display_dispatch(shell_.display()) < 0) break;
    }
  }
  return 0;
}

}  // namespace geckgo
