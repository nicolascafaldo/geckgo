#pragma once

#include "net/LanGuardObserver.hpp"

#include <string>
#include <vector>

namespace geckgo {

struct DocBlock {
  enum class Kind { Heading1, Heading2, Paragraph, Code, Link };
  Kind kind = Kind::Paragraph;
  std::string text;
  std::string href;  // for Link blocks
};

struct FetchResult {
  bool ok = false;
  long http_status = 0;
  std::string final_url;
  std::string content_type;
  std::string title;
  std::string error;
  std::vector<DocBlock> blocks;
};

class LocalHttpClient {
 public:
  static FetchResult fetch_and_parse(const std::string& uri, const LanGuardObserver& guard);
  static std::string resolve_relative_url(const std::string& base_url, const std::string& href);
};

}  // namespace geckgo
