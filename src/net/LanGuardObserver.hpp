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
  bool is_user_rule = false;
};

enum class PolicyVerdict {
  AllowInternal,
  AllowLan,
  BlockUnapprovedLocal,
  BlockPublicWan,
  BlockInvalid,
};

struct PolicyEvaluation {
  PolicyVerdict verdict = PolicyVerdict::BlockInvalid;
  std::string host;
  uint16_t port = 0;
  std::string reason;
  std::string matched_label;
};

struct BookmarkEntry {
  std::string title;
  std::string url;
  std::string folder;
};

class LanGuardObserver {
 public:
  LanGuardObserver() = default;

  bool load_safe_ips_file(const std::string& path, bool append = false, bool mark_as_user = false);
  bool save_user_rules(const std::string& user_path) const;

  bool add_user_rule(const std::string& target, const std::string& ports_spec, const std::string& label);
  bool remove_user_rule(std::size_t index);

  bool is_approved_safe_target(const std::string& host, uint16_t port) const;
  PolicyEvaluation evaluate_uri(const std::string& uri) const;

  static std::string normalize_omnibar_input(const std::string& raw);
  static bool parse_uri_host_port(const std::string& uri, std::string& out_scheme, std::string& out_host, uint16_t& out_port);
  static bool is_local_scope_host(const std::string& host);
  static bool is_private_ipv4(const in_addr& addr);
  static bool is_private_ipv6(const in6_addr& addr);
  static bool match_ipv4_cidr(uint32_t ip_host_order, const std::string& cidr);
  static std::string format_ports(const std::set<uint16_t>& ports);

  const std::vector<SafeRule>& rules() const { return safe_rules_; }
  bool strict_mode() const { return strict_mode_; }
  void set_strict_mode(bool strict) { strict_mode_ = strict; }

 private:
  std::vector<SafeRule> safe_rules_;
  bool strict_mode_ = true;
};

class BookmarkStore {
 public:
  bool load(const std::string& path);
  bool save(const std::string& path) const;
  void add(const std::string& title, const std::string& url, const std::string& folder = "LAN");
  bool remove_by_url(const std::string& url);
  bool contains_url(const std::string& url) const;
  const std::vector<BookmarkEntry>& entries() const { return entries_; }

 private:
  std::vector<BookmarkEntry> entries_;
};

}  // namespace geckgo
