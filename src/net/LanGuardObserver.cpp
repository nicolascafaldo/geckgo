// GeckGo Hardened LAN Guard — Default-Deny Safe IP & Port Enforcement
// Rejects all public WAN traffic permanently AND enforces /etc/geckgo/safe_ips.conf + user allowlist.

#include "net/LanGuardObserver.hpp"

#include <arpa/inet.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace geckgo {

namespace {

std::string trim_copy(const std::string& input) {
  auto begin = std::find_if_not(input.begin(), input.end(), [](unsigned char ch) { return std::isspace(ch); });
  auto end = std::find_if_not(input.rbegin(), input.rend(), [](unsigned char ch) { return std::isspace(ch); }).base();
  return (begin < end) ? std::string(begin, end) : std::string();
}

std::string to_lower_copy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::set<uint16_t> parse_ports_list(const std::string& raw) {
  std::set<uint16_t> ports;
  const std::string cleaned = trim_copy(raw);
  if (cleaned.empty() || cleaned == "*") return ports;

  std::stringstream ss(cleaned);
  std::string token;
  while (std::getline(ss, token, ',')) {
    const std::string part = trim_copy(token);
    if (part.empty()) continue;
    try {
      const int val = std::stoi(part);
      if (val >= 1 && val <= 65535) {
        ports.insert(static_cast<uint16_t>(val));
      }
    } catch (...) {
      // Ignore malformed port tokens
    }
  }
  return ports;
}

std::string sanitize_tsv(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c == '\t' || c == '\n' || c == '\r') {
      out.push_back(' ');
    } else {
      out.push_back(c);
    }
  }
  return trim_copy(out);
}

}  // namespace

std::string LanGuardObserver::format_ports(const std::set<uint16_t>& ports) {
  if (ports.empty()) return "*";
  std::ostringstream out;
  bool first = true;
  for (uint16_t p : ports) {
    if (!first) out << ",";
    out << p;
    first = false;
  }
  return out.str();
}

bool LanGuardObserver::is_private_ipv4(const in_addr& addr) {
  const uint32_t ip = ntohl(addr.s_addr);
  const uint8_t a = (ip >> 24) & 0xFF;
  const uint8_t b = (ip >> 16) & 0xFF;

  if (a == 127) return true;                           // 127.0.0.0/8    RFC 1122 Loopback
  if (a == 10) return true;                            // 10.0.0.0/8     RFC 1918 Private A
  if (a == 172 && b >= 16 && b <= 31) return true;     // 172.16.0.0/12  RFC 1918 Private B
  if (a == 192 && b == 168) return true;               // 192.168.0.0/16 RFC 1918 Private C
  if (a == 169 && b == 254) return true;               // 169.254.0.0/16 RFC 3927 Link-Local
  if (a == 100 && b >= 64 && b <= 127) return true;    // 100.64.0.0/10  RFC 6598 Tailscale/CGNAT
  return false;
}

bool LanGuardObserver::is_private_ipv6(const in6_addr& addr) {
  if (IN6_IS_ADDR_LOOPBACK(&addr)) return true;        // ::1/128
  if (IN6_IS_ADDR_LINKLOCAL(&addr)) return true;       // fe80::/10
  if ((addr.s6_addr[0] & 0xFE) == 0xFC) return true;   // fc00::/7 RFC 4193 ULA
  return false;
}

bool LanGuardObserver::match_ipv4_cidr(uint32_t ip_host_order, const std::string& cidr) {
  const auto slash = cidr.find('/');
  const std::string net_str = (slash == std::string::npos) ? cidr : cidr.substr(0, slash);
  int prefix = 32;
  if (slash != std::string::npos) {
    try {
      prefix = std::stoi(cidr.substr(slash + 1));
    } catch (...) {
      return false;
    }
  }
  if (prefix < 8 || prefix > 32) return false;

  in_addr net{};
  if (inet_pton(AF_INET, net_str.c_str(), &net) != 1) return false;
  if (!is_private_ipv4(net)) return false;

  const uint32_t mask = (prefix == 32) ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - prefix));
  return (ip_host_order & mask) == (ntohl(net.s_addr) & mask);
}

bool LanGuardObserver::is_local_scope_host(const std::string& raw_host) {
  std::string host = to_lower_copy(trim_copy(raw_host));
  if (host.empty()) return false;
  if (host.size() >= 2 && host.front() == '[' && host.back() == ']') {
    host = host.substr(1, host.size() - 2);
  }
  // Strip IPv6 zone index if present (e.g. fe80::1%eth0)
  if (const auto pct = host.find('%'); pct != std::string::npos) {
    host = host.substr(0, pct);
  }

  in_addr v4{};
  if (inet_pton(AF_INET, host.c_str(), &v4) == 1) {
    return is_private_ipv4(v4);
  }

  in6_addr v6{};
  if (inet_pton(AF_INET6, host.c_str(), &v6) == 1) {
    return is_private_ipv6(v6);
  }

  if (host == "localhost" || host.ends_with(".localhost") || host.ends_with(".local") ||
      host.ends_with(".home.arpa") || host.ends_with(".lan")) {
    return true;
  }
  return false;
}

std::string LanGuardObserver::normalize_omnibar_input(const std::string& raw) {
  const std::string s = trim_copy(raw);
  if (s.empty()) return "geckgo://home";
  if (s.find("://") != std::string::npos) return s;
  if (s == "about:blank") return s;
  return "http://" + s;
}

bool LanGuardObserver::parse_uri_host_port(
    const std::string& uri, std::string& out_scheme, std::string& out_host, uint16_t& out_port) {
  const auto scheme_end = uri.find("://");
  if (scheme_end == std::string::npos) return false;
  out_scheme = to_lower_copy(uri.substr(0, scheme_end));
  if (out_scheme == "https" || out_scheme == "wss") {
    out_port = 443;
  } else if (out_scheme == "http" || out_scheme == "ws") {
    out_port = 80;
  } else {
    out_port = 0;
  }

  const std::size_t host_start = scheme_end + 3;
  std::size_t authority_end = uri.find_first_of("/?#", host_start);
  std::string authority = uri.substr(
      host_start, (authority_end == std::string::npos) ? std::string::npos : (authority_end - host_start));
  if (authority.empty()) return false;

  // Strip optional userinfo@
  if (const auto at = authority.rfind('@'); at != std::string::npos) {
    authority = authority.substr(at + 1);
  }
  if (authority.empty()) return false;

  if (authority.front() == '[') {
    const auto close_bracket = authority.find(']');
    if (close_bracket == std::string::npos) return false;
    out_host = to_lower_copy(authority.substr(1, close_bracket - 1));
    if (close_bracket + 1 < authority.size() && authority[close_bracket + 1] == ':') {
      try {
        const int p = std::stoi(authority.substr(close_bracket + 2));
        if (p < 1 || p > 65535) return false;
        out_port = static_cast<uint16_t>(p);
      } catch (...) {
        return false;
      }
    }
  } else {
    const auto colon = authority.rfind(':');
    if (colon != std::string::npos) {
      out_host = to_lower_copy(authority.substr(0, colon));
      try {
        const int p = std::stoi(authority.substr(colon + 1));
        if (p < 1 || p > 65535) return false;
        out_port = static_cast<uint16_t>(p);
      } catch (...) {
        return false;
      }
    } else {
      out_host = to_lower_copy(authority);
    }
  }

  return !out_host.empty();
}

bool LanGuardObserver::load_safe_ips_file(const std::string& path, bool append, bool mark_as_user) {
  std::ifstream in(path);
  if (!in.is_open()) return false;

  if (!append) safe_rules_.clear();

  std::string line;
  while (std::getline(in, line)) {
    const std::string trimmed = trim_copy(line);
    if (trimmed.empty() || trimmed[0] == '#') continue;

    std::stringstream ss(trimmed);
    std::string target, ports, label;
    if (!std::getline(ss, target, '|')) continue;
    std::getline(ss, ports, '|');
    std::getline(ss, label, '|');

    const std::string clean_target = to_lower_copy(trim_copy(target));
    if (clean_target.empty()) continue;

    safe_rules_.push_back(SafeRule{
        .target = clean_target,
        .ports = parse_ports_list(ports),
        .label = trim_copy(label),
        .is_user_rule = mark_as_user,
    });
  }
  return true;
}

bool LanGuardObserver::save_user_rules(const std::string& user_path) const {
  try {
    std::filesystem::path p(user_path);
    if (p.has_parent_path()) {
      std::filesystem::create_directories(p.parent_path());
    }
    std::ofstream out(user_path, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "# GeckGo User Safe-IP Allowlist\n";
    out << "# Format: <ip-or-cidr-or-local-host> | <ports-or-*> | <label>\n\n";
    for (const auto& rule : safe_rules_) {
      if (!rule.is_user_rule) continue;
      out << rule.target << " | " << format_ports(rule.ports) << " | " << rule.label << "\n";
    }
    return true;
  } catch (...) {
    return false;
  }
}

bool LanGuardObserver::add_user_rule(
    const std::string& target, const std::string& ports_spec, const std::string& label) {
  const std::string clean = to_lower_copy(trim_copy(target));
  if (clean.empty()) return false;

  // Validate that target is strictly local-scope (either a private CIDR or local host/IP)
  bool valid_local = false;
  if (clean.find('/') != std::string::npos) {
    const auto slash = clean.find('/');
    in_addr net{};
    if (inet_pton(AF_INET, clean.substr(0, slash).c_str(), &net) == 1 && is_private_ipv4(net)) {
      try {
        int prefix = std::stoi(clean.substr(slash + 1));
        valid_local = (prefix >= 8 && prefix <= 32);
      } catch (...) {
        valid_local = false;
      }
    }
  } else {
    valid_local = is_local_scope_host(clean);
  }
  if (!valid_local) return false;

  safe_rules_.push_back(SafeRule{
      .target = clean,
      .ports = parse_ports_list(ports_spec),
      .label = trim_copy(label).empty() ? "User Approved Local Host" : trim_copy(label),
      .is_user_rule = true,
  });
  return true;
}

bool LanGuardObserver::remove_user_rule(std::size_t index) {
  if (index >= safe_rules_.size() || !safe_rules_[index].is_user_rule) return false;
  safe_rules_.erase(safe_rules_.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

bool LanGuardObserver::is_approved_safe_target(const std::string& raw_host, uint16_t port) const {
  const std::string host = to_lower_copy(trim_copy(raw_host));
  if (!is_local_scope_host(host)) return false;
  if (!strict_mode_) return true;

  in_addr v4{};
  const bool is_v4 = (inet_pton(AF_INET, host.c_str(), &v4) == 1);

  for (const auto& rule : safe_rules_) {
    bool host_ok = false;
    if (is_v4 && rule.target.find('/') != std::string::npos) {
      host_ok = match_ipv4_cidr(ntohl(v4.s_addr), rule.target);
    } else {
      host_ok = (host == rule.target);
    }
    if (!host_ok) continue;
    if (rule.ports.empty() || rule.ports.contains(port)) {
      return true;
    }
  }
  return false;
}

PolicyEvaluation LanGuardObserver::evaluate_uri(const std::string& uri) const {
  if (uri.starts_with("geckgo://") || uri == "about:blank") {
    return PolicyEvaluation{
        .verdict = PolicyVerdict::AllowInternal,
        .host = "geckgo",
        .port = 0,
        .reason = "Built-in internal GeckGo view (zero network sockets).",
        .matched_label = "Internal",
    };
  }

  std::string scheme, host;
  uint16_t port = 0;
  if (!parse_uri_host_port(uri, scheme, host, port)) {
    return PolicyEvaluation{
        .verdict = PolicyVerdict::BlockInvalid,
        .host = "",
        .port = 0,
        .reason = "Unsupported or malformed URI scheme. Only geckgo://, http://, and https:// local addresses are allowed.",
        .matched_label = "",
    };
  }

  if (scheme != "http" && scheme != "https" && scheme != "ws" && scheme != "wss") {
    return PolicyEvaluation{
        .verdict = PolicyVerdict::BlockInvalid,
        .host = host,
        .port = port,
        .reason = "Blocked URI scheme '" + scheme + "://'. Only local HTTP/HTTPS/WS/WSS is permitted.",
        .matched_label = "",
    };
  }

  if (!is_local_scope_host(host)) {
    return PolicyEvaluation{
        .verdict = PolicyVerdict::BlockPublicWan,
        .host = host,
        .port = port,
        .reason = "Permanent WAN Block: '" + host + "' is outside RFC1918, Loopback, Link-Local, ULA, and local mDNS scopes.",
        .matched_label = "",
    };
  }

  if (!strict_mode_) {
    return PolicyEvaluation{
        .verdict = PolicyVerdict::AllowLan,
        .host = host,
        .port = port,
        .reason = "Allowed under Private LAN mode.",
        .matched_label = "Private LAN",
    };
  }

  in_addr v4{};
  const bool is_v4 = (inet_pton(AF_INET, host.c_str(), &v4) == 1);
  for (const auto& rule : safe_rules_) {
    bool host_ok = false;
    if (is_v4 && rule.target.find('/') != std::string::npos) {
      host_ok = match_ipv4_cidr(ntohl(v4.s_addr), rule.target);
    } else {
      host_ok = (host == rule.target);
    }
    if (!host_ok) continue;
    if (rule.ports.empty() || rule.ports.contains(port)) {
      return PolicyEvaluation{
          .verdict = PolicyVerdict::AllowLan,
          .host = host,
          .port = port,
          .reason = "Matched Safe-IP rule: " + rule.target + " (" + format_ports(rule.ports) + ")",
          .matched_label = rule.label.empty() ? rule.target : rule.label,
      };
    }
  }

  return PolicyEvaluation{
      .verdict = PolicyVerdict::BlockUnapprovedLocal,
      .host = host,
      .port = port,
      .reason = "Local host '" + host + ":" + std::to_string(port) + "' is not yet in your Safe-IP allowlist.",
      .matched_label = "",
  };
}

bool BookmarkStore::load(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;
  entries_.clear();
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::stringstream ss(line);
    std::string title, url, folder;
    if (!std::getline(ss, title, '\t')) continue;
    if (!std::getline(ss, url, '\t')) continue;
    std::getline(ss, folder, '\t');
    title = trim_copy(title);
    url = trim_copy(url);
    folder = trim_copy(folder);
    if (!url.empty()) {
      entries_.push_back(BookmarkEntry{
          .title = title.empty() ? url : title,
          .url = url,
          .folder = folder.empty() ? "LAN" : folder,
      });
    }
  }
  return true;
}

bool BookmarkStore::save(const std::string& path) const {
  try {
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
      std::filesystem::create_directories(p.parent_path());
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "# GeckGo Bookmarks (TSV: title\\turl\\tfolder)\n";
    for (const auto& b : entries_) {
      out << sanitize_tsv(b.title) << "\t" << sanitize_tsv(b.url) << "\t" << sanitize_tsv(b.folder) << "\n";
    }
    return true;
  } catch (...) {
    return false;
  }
}

void BookmarkStore::add(const std::string& title, const std::string& url, const std::string& folder) {
  const std::string clean_url = sanitize_tsv(url);
  if (clean_url.empty()) return;
  for (auto& existing : entries_) {
    if (existing.url == clean_url) {
      existing.title = sanitize_tsv(title).empty() ? clean_url : sanitize_tsv(title);
      existing.folder = sanitize_tsv(folder).empty() ? "LAN" : sanitize_tsv(folder);
      return;
    }
  }
  entries_.push_back(BookmarkEntry{
      .title = sanitize_tsv(title).empty() ? clean_url : sanitize_tsv(title),
      .url = clean_url,
      .folder = sanitize_tsv(folder).empty() ? "LAN" : sanitize_tsv(folder),
  });
}

bool BookmarkStore::remove_by_url(const std::string& url) {
  auto it = std::remove_if(entries_.begin(), entries_.end(), [&](const BookmarkEntry& b) { return b.url == url; });
  if (it == entries_.end()) return false;
  entries_.erase(it, entries_.end());
  return true;
}

bool BookmarkStore::contains_url(const std::string& url) const {
  return std::any_of(entries_.begin(), entries_.end(), [&](const BookmarkEntry& b) { return b.url == url; });
}

}  // namespace geckgo
