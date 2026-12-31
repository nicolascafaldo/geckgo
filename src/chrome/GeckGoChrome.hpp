#pragma once

#include "net/LanGuardObserver.hpp"
#include "wayland/WaylandShell.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace geckgo {

struct TabInstance {
  uint64_t id = 0;
  std::string url;
  std::string title;
};

struct ViewportRect {
  uint32_t x = 0;
  uint32_t y = 84;
  uint32_t width = 1440;
  uint32_t height = 816;
  uint32_t scale_120ths = 120;
};

class GeckGoChrome {
 public:
  GeckGoChrome(WaylandShell& shell, LanGuardObserver& lan_guard);

  void open_tab(const std::string& uri);
  bool navigate_active(const std::string& raw_uri);
  int run_event_loop();

 private:
  void relayout_viewport(uint32_t logical_w, uint32_t logical_h, uint32_t scale_120ths);

  WaylandShell& shell_;
  LanGuardObserver& lan_guard_;
  std::vector<TabInstance> tabs_;
  std::size_t active_tab_index_ = 0;
  uint64_t next_tab_id_ = 1;
  ViewportRect viewport_rect_{};
};

}  // namespace geckgo
