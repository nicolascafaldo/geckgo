#pragma once

#include "net/LanGuardObserver.hpp"

#include <string>

namespace geckgo {

std::string html_escape(const std::string& input);

std::string render_home_page(const LanGuardObserver& guard, const BookmarkStore& bookmarks);
std::string render_network_page(const LanGuardObserver& guard);
std::string render_bookmarks_page(const BookmarkStore& bookmarks);
std::string render_overview_page();
std::string render_blocked_page(const std::string& requested_uri, const PolicyEvaluation& eval);

}  // namespace geckgo
