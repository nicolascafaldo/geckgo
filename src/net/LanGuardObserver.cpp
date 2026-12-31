// GeckGo Hardened LAN Guard — Default-Deny Safe IP & Port Enforcement
// Rejects all public WAN traffic permanently AND enforces /etc/geckgo/safe_ips.conf.

#include "net/LanGuardObserver.hpp"

#include <arpa/inet.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace geckgo {

namespace {

std::string trim_copy(const std::string& input) {
  auto begin = std::find_if_not(input.begin(), input.end(), [](unsigned char ch) { return std::isspace(ch); });
  auto end = std::find_if_not(input.rbegin(), input.rend(), [](unsigned char ch) { return std::isspace(ch); }).base();
  return (begin < end) ? std::string(begin, end) : std::string();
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

}  // namespace

bool LanGuardObserver::is_private_ipv4(const in_addr& addr) {
  const uint32_t ip = ntohl(addr.s_addr);
  const uint8_t a = (ip >> 24) & 0xFF;
  const uint8_t b = (ip >> 16) & 0xFF;

  if (a == 127) return true;                          // 127.0.0.0/8   RFC 1122 Loopback
  if (a == 10) return true;                           // 10.0.0.0/8    RFC 1918 Private A
  if (a == 172 && b >= 16 && b <= 31) return true;    // 172.16.0.0/12 RFC 1918 Private B
  if (a == 192 && b == 168) return true;              // 192.168.0.0/16 RFC 1918 Private C
  if (a == 169 && b == 254) return true;              // 169.254.0.0/16 RFC 3927 Link-Local
  return false;
}

bool LanGuardObserver::is_private_ipv6(const in6_addr& addr) {
  if (IN6_IS_ADDR_LOOPBACK(&addr)) return true;       // ::1/128
  if (IN6_IS_ADDR_LINKLOCAL(&addr)) return true;      // fe80::/10
  if ((addr.s6_addr[0] & 0xFE) == 0xFC) return true;  // fc00::/7 RFC 4193 ULA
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

bool LanGuardObserver::load_safe_ips_file(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;

  safe_rules_.clear();
  std::string line;
  while (std::getline(in, line)) {
    const std::string trimmed = trim_copy(line);
    if (trimmed.empty() || trimmed[0] == '#') continue;

    std::stringstream ss(trimmed);
    std::string target, ports, label;
    if (!std::getline(ss, target, '|')) continue;
    std::getline(ss, ports, '|');
    std::getline(ss, label, '|');

    const std::string clean_target = trim_copy(target);
    if (clean_target.empty()) continue;

    safe_rules_.push_back(SafeRule{
        .target = clean_target,
        .ports = parse_ports_list(ports),
        .label = trim_copy(label),
    });
  }
  return true;
}

bool LanGuardObserver::is_approved_safe_target(const std::string& host, uint16_t port) const {
  if (host.empty()) return false;

  in_addr v4{};
  const bool is_v4 = (inet_pton(AF_INET, host.c_str(), &v4) == 1);
  if (is_v4 && !is_private_ipv4(v4)) return false;

  in6_addr v6{};
  const bool is_v6 = (inet_pton(AF_INET6, host.c_str(), &v6) == 1);
  if (is_v6 && !is_private_ipv6(v6)) return false;

  if (!is_v4 && !is_v6) {
    const bool local_name = (host == "localhost" || host.ends_with(".local") ||
                             host.ends_with(".home.arpa") || host.ends_with(".lan"));
    if (!local_name) return false;
  }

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

}  // namespace geckgo
