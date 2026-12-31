#pragma once

#include <netinet/in.h>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace geckgo {

struct SafeRule {
  std::string target;
  std::set<uint16_t> ports;
  std::string label;
};

class LanGuardObserver {
 public:
  LanGuardObserver() = default;

  bool load_safe_ips_file(const std::string& path);
  bool is_approved_safe_target(const std::string& host, uint16_t port) const;

  static bool is_private_ipv4(const in_addr& addr);
  static bool is_private_ipv6(const in6_addr& addr);
  static bool match_ipv4_cidr(uint32_t ip_host_order, const std::string& cidr);

  const std::vector<SafeRule>& rules() const { return safe_rules_; }

 private:
  std::vector<SafeRule> safe_rules_;
};

}  // namespace geckgo
