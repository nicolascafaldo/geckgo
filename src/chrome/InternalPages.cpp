#include "chrome/InternalPages.hpp"

#include <fstream>
#include <sstream>

namespace geckgo {

namespace {

constexpr const char* kBaseCss = R"CSS(
:root {
  --bg: #0d1016;
  --surface: #141923;
  --surface-alt: #10151f;
  --border: #222938;
  --text: #f1f5f9;
  --muted: #94a3b8;
  --accent: #4c8dff;
  --accent-bg: rgba(76, 141, 255, 0.14);
  --allow: #4ade80;
  --allow-bg: rgba(74, 222, 128, 0.12);
  --warn: #fbbf24;
  --warn-bg: rgba(251, 191, 36, 0.12);
  --deny: #f87171;
  --deny-bg: rgba(248, 113, 113, 0.12);
}
* { box-sizing: border-box; }
body {
  margin: 0;
  background: var(--bg);
  color: var(--text);
  font-family: system-ui, -apple-system, 'Cantarell', 'Segoe UI', sans-serif;
  font-size: 14.5px;
  line-height: 1.55;
}
code, .mono {
  font-family: ui-monospace, 'JetBrains Mono', 'Source Code Pro', monospace;
}
a { color: var(--accent); text-decoration: none; }
a:hover { text-decoration: underline; }
.wrap { max-width: 1020px; margin: 0 auto; padding: 36px 24px 64px; }
.header {
  display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between;
  gap: 16px; padding-bottom: 20px; border-bottom: 1px solid var(--border); margin-bottom: 28px;
}
.brand { display: flex; align-items: center; gap: 12px; }
.brand h1 { margin: 0; font-size: 22px; letter-spacing: -0.02em; }
.badge {
  display: inline-flex; align-items: center; gap: 6px; padding: 4px 10px;
  border-radius: 999px; font-size: 12px; font-weight: 600;
  border: 1px solid var(--border); background: var(--surface);
}
.badge.allow { color: var(--allow); border-color: rgba(74, 222, 128, 0.35); background: var(--allow-bg); }
.badge.warn { color: var(--warn); border-color: rgba(251, 191, 36, 0.35); background: var(--warn-bg); }
.badge.deny { color: var(--deny); border-color: rgba(248, 113, 113, 0.35); background: var(--deny-bg); }
.nav { display: flex; flex-wrap: wrap; gap: 10px; }
.nav a, .btn {
  display: inline-flex; align-items: center; gap: 6px;
  padding: 8px 14px; border-radius: 8px; border: 1px solid var(--border);
  background: var(--surface); color: var(--text); font-size: 13px; font-weight: 600;
  cursor: pointer; text-decoration: none;
}
.nav a:hover, .btn:hover { border-color: var(--accent); background: var(--accent-bg); text-decoration: none; }
.btn.primary { background: #2563eb; border-color: #3b82f6; color: #fff; }
.btn.primary:hover { background: #1d4ed8; }
.btn.danger { color: var(--deny); border-color: rgba(248, 113, 113, 0.35); }
.btn.danger:hover { background: var(--deny-bg); }
.card {
  background: var(--surface); border: 1px solid var(--border);
  border-radius: 12px; padding: 20px; margin-bottom: 20px;
}
.card h2 { margin: 0 0 8px; font-size: 17px; }
.muted { color: var(--muted); font-size: 13px; margin: 0; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(220px, 1fr)); gap: 12px; margin-top: 14px; }
.tile {
  display: block; padding: 14px 16px; border-radius: 10px;
  background: var(--surface-alt); border: 1px solid var(--border);
  color: var(--text); transition: border-color 120ms ease;
}
.tile:hover { border-color: var(--accent); text-decoration: none; }
.tile-title { font-weight: 600; font-size: 14px; margin-bottom: 4px; }
.tile-sub { color: var(--muted); font-size: 12px; word-break: break-all; }
.row { display: flex; flex-wrap: wrap; gap: 10px; align-items: center; }
input[type="text"] {
  background: var(--surface-alt); color: var(--text);
  border: 1px solid var(--border); border-radius: 8px;
  padding: 9px 12px; font-size: 13.5px; outline: none; flex: 1; min-width: 180px;
}
input[type="text"]:focus { border-color: var(--accent); }
table { width: 100%; border-collapse: collapse; margin-top: 12px; font-size: 13.5px; }
th, td { text-align: left; padding: 10px 12px; border-bottom: 1px solid var(--border); }
th { color: var(--muted); font-size: 12px; font-weight: 600; background: var(--surface-alt); }
tr:last-child td { border-bottom: none; }
)CSS";

std::string render_page_shell(const std::string& title, const std::string& body) {
  std::ostringstream out;
  out << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
      << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
      << "<title>" << html_escape(title) << "</title>"
      << "<style>" << kBaseCss << "</style></head><body>"
      << "<div class=\"wrap\">" << body << "</div>"
      << "<script>"
      << "function geckgoSend(cmd){"
      << "  if(window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.geckgo){"
      << "    window.webkit.messageHandlers.geckgo.postMessage(cmd);"
      << "  }"
      << "}"
      << "</script></body></html>";
  return out.str();
}

std::string render_top_nav(const std::string& subtitle, const std::string& badge_text, const std::string& badge_cls) {
  std::ostringstream out;
  out << "<div class=\"header\">"
      << "<div class=\"brand\"><div>"
      << "<h1>GeckGo</h1>"
      << "<p class=\"muted\">" << html_escape(subtitle) << "</p>"
      << "</div>"
      << "<span class=\"badge " << badge_cls << "\">" << html_escape(badge_text) << "</span>"
      << "</div>"
      << "<div class=\"nav\">"
      << "<a href=\"geckgo://home\">Home</a>"
      << "<a href=\"geckgo://network\">Safe-IPs</a>"
      << "<a href=\"geckgo://bookmarks\">Bookmarks</a>"
      << "<a href=\"geckgo://overview\">Overview</a>"
      << "</div></div>";
  return out.str();
}

}  // namespace

std::string html_escape(const std::string& input) {
  std::string out;
  out.reserve(input.size() + 16);
  for (char c : input) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out.push_back(c); break;
    }
  }
  return out;
}

std::string render_home_page(const LanGuardObserver& guard, const BookmarkStore& bookmarks) {
  std::ostringstream body;
  const std::string mode_badge = guard.strict_mode() ? "Strict Safe-IP Allowlist" : "Private LAN Mode";
  body << render_top_nav("Zero-Telemetry Local-Network Browser (Native Wayland)", mode_badge, "allow");

  body << "<div class=\"card\">"
       << "<h2>Open Local Address</h2>"
       << "<p class=\"muted\">Enter any approved local IP, CIDR host, or .local/.home.arpa service. Public WAN addresses are permanently blocked.</p>"
       << "<form class=\"row\" style=\"margin-top:12px\" onsubmit=\"event.preventDefault(); var u=document.getElementById('jumpUrl').value.trim(); if(u) geckgoSend('navigate|' + u);\">"
       << "<input id=\"jumpUrl\" type=\"text\" placeholder=\"http://192.168.1.1 or localhost:3000 or proxmox.local:8006\" autofocus />"
       << "<button type=\"submit\" class=\"btn primary\">Go</button>"
       << "</form></div>";

  body << "<div class=\"card\"><h2>Bookmarks</h2>";
  if (bookmarks.entries().empty()) {
    body << "<p class=\"muted\">No bookmarks saved yet. Click the ★ button in the toolbar or visit <a href=\"geckgo://bookmarks\">geckgo://bookmarks</a>.</p>";
  } else {
    body << "<div class=\"grid\">";
    for (const auto& b : bookmarks.entries()) {
      body << "<a class=\"tile\" href=\"" << html_escape(b.url) << "\">"
           << "<div class=\"tile-title\">" << html_escape(b.title) << "</div>"
           << "<div class=\"tile-sub mono\">" << html_escape(b.url) << "</div>"
           << "</a>";
    }
    body << "</div>";
  }
  body << "</div>";

  body << "<div class=\"card\">"
       << "<h2>Approved Safe-IP Targets (" << guard.rules().size() << ")</h2>"
       << "<p class=\"muted\">Loaded from <code class=\"mono\">/etc/geckgo/safe_ips.conf</code> and <code class=\"mono\">~/.config/geckgo/safe_ips.conf</code>.</p>"
       << "<div class=\"grid\">";
  for (const auto& r : guard.rules()) {
    std::string url = (r.target.find('/') == std::string::npos) ? ("http://" + r.target) : "geckgo://network";
    body << "<a class=\"tile\" href=\"" << html_escape(url) << "\">"
         << "<div class=\"tile-title\">" << html_escape(r.label.empty() ? r.target : r.label) << "</div>"
         << "<div class=\"tile-sub mono\">" << html_escape(r.target)
         << " · ports: " << html_escape(LanGuardObserver::format_ports(r.ports)) << "</div>"
         << "</a>";
  }
  body << "</div></div>";

  return render_page_shell("GeckGo — Local Home", body.str());
}

std::string render_network_page(const LanGuardObserver& guard) {
  std::ostringstream body;
  const std::string mode_badge = guard.strict_mode() ? "Strict Safe-IP Allowlist" : "Private LAN Mode";
  body << render_top_nav("Safe-IP Allowlist & Default-Deny LAN Guard", mode_badge, "allow");

  body << "<div class=\"card\">"
       << "<div class=\"row\" style=\"justify-content:space-between\">"
       << "<div><h2>Enforcement Mode</h2>"
       << "<p class=\"muted\">Public WAN destinations are always permanently blocked in both modes.</p></div>"
       << "<button class=\"btn\" onclick=\"geckgoSend('toggle_strict')\">"
       << (guard.strict_mode() ? "Switch to Private LAN Mode" : "Switch to Strict Safe-IP Mode")
       << "</button></div></div>";

  body << "<div class=\"card\">"
       << "<h2>Add Approved Local Target</h2>"
       << "<p class=\"muted\">Only RFC1918, loopback, link-local, ULA, CGNAT, localhost, *.local, *.home.arpa, and *.lan targets are accepted.</p>"
       << "<form class=\"row\" style=\"margin-top:12px\" onsubmit=\"event.preventDefault(); "
       << "var t=document.getElementById('ipTarget').value.trim(); "
       << "var p=document.getElementById('ipPorts').value.trim() || '*'; "
       << "var l=document.getElementById('ipLabel').value.trim(); "
       << "if(t) geckgoSend('add_rule|' + t + '|' + p + '|' + l);\">"
       << "<input id=\"ipTarget\" type=\"text\" placeholder=\"192.168.1.10 or 192.168.1.0/24 or nas.local\" required />"
       << "<input id=\"ipPorts\" type=\"text\" placeholder=\"Ports (e.g. 80,443,8006 or *)\" style=\"max-width:220px\" />"
       << "<input id=\"ipLabel\" type=\"text\" placeholder=\"Label (e.g. Proxmox)\" style=\"max-width:200px\" />"
       << "<button type=\"submit\" class=\"btn primary\">Add Rule</button>"
       << "</form></div>";

  body << "<div class=\"card\"><h2>Active Safe-IP Rules (" << guard.rules().size() << ")</h2>"
       << "<table><thead><tr><th>Target</th><th>Ports</th><th>Label</th><th>Source</th><th>Action</th></tr></thead><tbody>";
  const auto& rules = guard.rules();
  for (std::size_t i = 0; i < rules.size(); ++i) {
    const auto& r = rules[i];
    body << "<tr><td class=\"mono\">" << html_escape(r.target) << "</td>"
         << "<td class=\"mono\">" << html_escape(LanGuardObserver::format_ports(r.ports)) << "</td>"
         << "<td>" << html_escape(r.label) << "</td>"
         << "<td>" << (r.is_user_rule ? "User" : "System") << "</td><td>";
    if (r.is_user_rule) {
      body << "<button class=\"btn danger\" onclick=\"geckgoSend('remove_rule|" << i << "')\">Remove</button>";
    } else {
      body << "<span class=\"muted\">/etc/geckgo</span>";
    }
    body << "</td></tr>";
  }
  body << "</tbody></table></div>";

  return render_page_shell("GeckGo — Safe-IP Allowlist", body.str());
}

std::string render_bookmarks_page(const BookmarkStore& bookmarks) {
  std::ostringstream body;
  body << render_top_nav("Local Bookmarks Manager", std::to_string(bookmarks.entries().size()) + " Saved", "allow");

  body << "<div class=\"card\">"
       << "<h2>Add Bookmark</h2>"
       << "<form class=\"row\" style=\"margin-top:12px\" onsubmit=\"event.preventDefault(); "
       << "var t=document.getElementById('bmTitle').value.trim(); "
       << "var u=document.getElementById('bmUrl').value.trim(); "
       << "var f=document.getElementById('bmFolder').value.trim() || 'LAN'; "
       << "if(u) geckgoSend('add_bookmark|' + t + '|' + u + '|' + f);\">"
       << "<input id=\"bmTitle\" type=\"text\" placeholder=\"Name (e.g. Router Admin)\" />"
       << "<input id=\"bmUrl\" type=\"text\" placeholder=\"http://192.168.1.1\" required />"
       << "<input id=\"bmFolder\" type=\"text\" placeholder=\"Folder (LAN)\" style=\"max-width:160px\" />"
       << "<button type=\"submit\" class=\"btn primary\">Save Bookmark</button>"
       << "</form></div>";

  body << "<div class=\"card\"><h2>Saved Bookmarks</h2>";
  if (bookmarks.entries().empty()) {
    body << "<p class=\"muted\">No bookmarks yet.</p>";
  } else {
    body << "<table><thead><tr><th>Title</th><th>URL</th><th>Folder</th><th>Action</th></tr></thead><tbody>";
    for (const auto& b : bookmarks.entries()) {
      body << "<tr><td><a href=\"" << html_escape(b.url) << "\">" << html_escape(b.title) << "</a></td>"
           << "<td class=\"mono\">" << html_escape(b.url) << "</td>"
           << "<td>" << html_escape(b.folder) << "</td>"
           << "<td><button class=\"btn danger\" onclick=\"geckgoSend('remove_bookmark|' + decodeURIComponent('"
           << html_escape(b.url) << "'))\">Delete</button></td></tr>";
    }
    body << "</tbody></table>";
  }
  body << "</div>";

  return render_page_shell("GeckGo — Bookmarks", body.str());
}

std::string render_overview_page() {
  const char* candidates[] = {
      "/usr/share/doc/geckgo/geckgo-overview.html",
      "docs/geckgo-overview.html",
      "geckgo-overview.html",
  };
  for (const char* path : candidates) {
    std::ifstream in(path);
    if (in.is_open()) {
      std::ostringstream ss;
      ss << in.rdbuf();
      if (!ss.str().empty()) return ss.str();
    }
  }
  return render_page_shell(
      "GeckGo — Overview",
      render_top_nav("Offline Architecture Guide", "Offline", "allow") +
          "<div class=\"card\"><h2>Overview document not found</h2>"
          "<p class=\"muted\">Run <code>sudo make install</code> to install <code>/usr/share/doc/geckgo/geckgo-overview.html</code>.</p></div>");
}

std::string render_blocked_page(const std::string& requested_uri, const PolicyEvaluation& eval) {
  const bool is_unapproved_local = (eval.verdict == PolicyVerdict::BlockUnapprovedLocal);
  const std::string badge_cls = is_unapproved_local ? "warn" : "deny";
  const std::string badge_txt = is_unapproved_local ? "UNAPPROVED LOCAL HOST" : "PERMANENT WAN BLOCK";
  const std::string heading =
      is_unapproved_local ? "Local Host Not Yet Approved" : "Public WAN Connection Permanently Blocked";

  std::ostringstream body;
  body << render_top_nav("GeckGo LAN Guard", badge_txt, badge_cls);
  body << "<div class=\"card\">"
       << "<h2>" << heading << "</h2>"
       << "<p class=\"muted\" style=\"margin-bottom:14px\">" << html_escape(eval.reason) << "</p>"
       << "<p><strong>Requested URL:</strong> <code class=\"mono\">" << html_escape(requested_uri) << "</code></p>";

  if (is_unapproved_local && !eval.host.empty()) {
    body << "<div class=\"row\" style=\"margin-top:18px\">"
         << "<button class=\"btn primary\" onclick=\"geckgoSend('approve_and_load|"
         << html_escape(eval.host) << "|" << eval.port << "|" << html_escape(requested_uri)
         << "')\">Approve " << html_escape(eval.host) << ":" << eval.port << " &amp; Load</button>"
         << "<a class=\"btn\" href=\"geckgo://network\">Manage Safe-IPs</a>"
         << "<a class=\"btn\" href=\"geckgo://home\">Back to Home</a>"
         << "</div>";
  } else {
    body << "<p class=\"muted\" style=\"margin-top:12px\">Zero DNS queries and zero TCP/UDP packets were sent. Public internet destinations cannot be bypassed in GeckGo.</p>"
         << "<div class=\"row\" style=\"margin-top:18px\">"
         << "<a class=\"btn primary\" href=\"geckgo://home\">Back to Home</a>"
         << "<a class=\"btn\" href=\"geckgo://network\">Inspect Safe-IP Policy</a>"
         << "</div>";
  }
  body << "</div>";

  return render_page_shell("GeckGo — Blocked", body.str());
}

}  // namespace geckgo
