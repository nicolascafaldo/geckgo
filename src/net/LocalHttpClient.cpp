#include "net/LocalHttpClient.hpp"

#include <curl/curl.h>
#include <algorithm>
#include <cctype>
#include <sstream>

namespace geckgo {

namespace {

size_t curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  const size_t total = size * nmemb;
  // Cap response body at 2 MB so a huge binary endpoint won't blow memory
  constexpr size_t kMaxBytes = 2u * 1024u * 1024u;
  if (out->size() + total > kMaxBytes) {
    out->append(ptr, kMaxBytes - out->size());
    return 0;
  }
  out->append(ptr, total);
  return total;
}

std::string to_lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string decode_entities(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] == '&') {
      if (in.compare(i, 5, "&amp;") == 0) { out.push_back('&'); i += 4; continue; }
      if (in.compare(i, 4, "&lt;") == 0) { out.push_back('<'); i += 3; continue; }
      if (in.compare(i, 4, "&gt;") == 0) { out.push_back('>'); i += 3; continue; }
      if (in.compare(i, 6, "&quot;") == 0) { out.push_back('"'); i += 5; continue; }
      if (in.compare(i, 5, "&#39;") == 0) { out.push_back('\''); i += 4; continue; }
      if (in.compare(i, 6, "&nbsp;") == 0) { out.push_back(' '); i += 5; continue; }
    }
    out.push_back(in[i]);
  }
  return out;
}

std::string collapse_ws(const std::string& in) {
  std::string out;
  bool prev_space = true;
  for (unsigned char c : in) {
    if (std::isspace(c)) {
      if (!prev_space) {
        out.push_back(' ');
        prev_space = true;
      }
    } else {
      out.push_back(static_cast<char>(c));
      prev_space = false;
    }
  }
  if (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::string extract_attr(const std::string& tag, const std::string& attr) {
  const std::string low = to_lower(tag);
  const std::string needle = attr + "=";
  size_t pos = low.find(needle);
  if (pos == std::string::npos) return "";
  pos += needle.size();
  while (pos < tag.size() && std::isspace(static_cast<unsigned char>(tag[pos]))) ++pos;
  if (pos >= tag.size()) return "";
  char quote = 0;
  if (tag[pos] == '"' || tag[pos] == '\'') {
    quote = tag[pos++];
  }
  size_t end = pos;
  while (end < tag.size()) {
    if (quote ? (tag[end] == quote) : std::isspace(static_cast<unsigned char>(tag[end]))) break;
    ++end;
  }
  return decode_entities(tag.substr(pos, end - pos));
}

void parse_html(const std::string& html, const std::string& base_url, FetchResult& res) {
  bool in_script = false;
  bool in_style = false;
  bool in_title = false;
  bool in_pre = false;
  bool in_link = false;
  std::string current_href;
  std::string current_text;
  DocBlock::Kind current_kind = DocBlock::Kind::Paragraph;

  auto flush_block = [&]() {
    std::string cleaned = in_pre ? decode_entities(current_text) : collapse_ws(decode_entities(current_text));
    current_text.clear();
    if (cleaned.empty()) return;
    if (in_title) {
      res.title = cleaned;
      return;
    }
    if (in_link && !current_href.empty()) {
      res.blocks.push_back(DocBlock{
          .kind = DocBlock::Kind::Link,
          .text = cleaned,
          .href = LocalHttpClient::resolve_relative_url(base_url, current_href),
      });
    } else {
      res.blocks.push_back(DocBlock{
          .kind = current_kind,
          .text = cleaned,
          .href = "",
      });
    }
  };

  size_t i = 0;
  while (i < html.size()) {
    if (html[i] == '<') {
      size_t close = html.find('>', i + 1);
      if (close == std::string::npos) break;
      const std::string raw_tag = html.substr(i + 1, close - i - 1);
      i = close + 1;

      std::string tag_low = to_lower(raw_tag);
      size_t sp = tag_low.find_first_of(" \t\r\n/");
      bool closing = (!tag_low.empty() && tag_low[0] == '/');
      std::string name = closing ? tag_low.substr(1, tag_low.find_first_of(" \t\r\n", 1) - 1)
                                 : tag_low.substr(0, sp);

      if (name == "script") { in_script = !closing; continue; }
      if (name == "style") { in_style = !closing; continue; }
      if (in_script || in_style) continue;

      if (name == "title") {
        if (!closing) { flush_block(); in_title = true; }
        else { flush_block(); in_title = false; }
      } else if (name == "h1") {
        flush_block();
        current_kind = closing ? DocBlock::Kind::Paragraph : DocBlock::Kind::Heading1;
      } else if (name == "h2" || name == "h3" || name == "h4") {
        flush_block();
        current_kind = closing ? DocBlock::Kind::Paragraph : DocBlock::Kind::Heading2;
      } else if (name == "pre" || name == "code") {
        flush_block();
        in_pre = !closing;
        current_kind = in_pre ? DocBlock::Kind::Code : DocBlock::Kind::Paragraph;
      } else if (name == "a") {
        if (!closing) {
          flush_block();
          in_link = true;
          current_href = extract_attr(raw_tag, "href");
        } else {
          flush_block();
          in_link = false;
          current_href.clear();
        }
      } else if (name == "p" || name == "div" || name == "li" || name == "br" || name == "tr" || name == "section" || name == "article") {
        flush_block();
      }
    } else {
      if (!in_script && !in_style) {
        current_text.push_back(html[i]);
      }
      ++i;
    }
  }
  flush_block();
}

}  // namespace

std::string LocalHttpClient::resolve_relative_url(const std::string& base_url, const std::string& href) {
  if (href.empty()) return base_url;
  if (href.find("://") != std::string::npos) return href;
  if (href.starts_with("//")) {
    const auto sep = base_url.find("://");
    const std::string scheme = (sep != std::string::npos) ? base_url.substr(0, sep) : "http";
    return scheme + ":" + href;
  }

  const auto sep = base_url.find("://");
  if (sep == std::string::npos) return href;
  const auto path_start = base_url.find('/', sep + 3);
  const std::string origin = (path_start == std::string::npos) ? base_url : base_url.substr(0, path_start);

  if (href[0] == '/') return origin + href;
  if (href[0] == '#') return base_url;

  const auto last_slash = base_url.rfind('/');
  if (last_slash == std::string::npos || last_slash < sep + 3) {
    return origin + "/" + href;
  }
  return base_url.substr(0, last_slash + 1) + href;
}

FetchResult LocalHttpClient::fetch_and_parse(const std::string& uri, const LanGuardObserver& guard) {
  FetchResult res;
  res.final_url = uri;

  std::string current_url = uri;
  for (int hop = 0; hop < 5; ++hop) {
    const PolicyEvaluation eval = guard.evaluate_uri(current_url);
    if (eval.verdict != PolicyVerdict::AllowLan) {
      res.ok = false;
      res.error = "Blocked by LAN Guard: " + eval.reason;
      res.final_url = current_url;
      return res;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
      res.error = "Failed to initialize libcurl";
      return res;
    }

    std::string body;
    curl_easy_setopt(curl, CURLOPT_URL, current_url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);  // We manually verify every redirect hop!
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "GeckGo/0.1 (Local-Network-Only; Wayland)");
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);  // Allow self-signed LAN certs (Proxmox/routers)
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    const CURLcode code = curl_easy_perform(curl);
    long status = 0;
    char* content_type = nullptr;
    char* redirect_url = nullptr;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_getinfo(curl, CURLINFO_CONTENT_TYPE, &content_type);
    curl_easy_getinfo(curl, CURLINFO_REDIRECT_URL, &redirect_url);

    res.http_status = status;
    res.final_url = current_url;
    if (content_type) res.content_type = content_type;

    if (code != CURLE_OK && code != CURLE_WRITE_ERROR) {
      res.error = curl_easy_strerror(code);
      curl_easy_cleanup(curl);
      return res;
    }

    if (status >= 300 && status < 400 && redirect_url && redirect_url[0] != '\0') {
      current_url = resolve_relative_url(current_url, redirect_url);
      curl_easy_cleanup(curl);
      continue;
    }

    curl_easy_cleanup(curl);
    res.ok = true;

    const std::string ct_low = to_lower(res.content_type);
    if (ct_low.find("html") != std::string::npos || body.find("<html") != std::string::npos ||
        body.find("<HTML") != std::string::npos || body.find("<!doctype") != std::string::npos ||
        body.find("<!DOCTYPE") != std::string::npos) {
      parse_html(body, current_url, res);
    } else {
      std::istringstream ss(body);
      std::string line;
      while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        res.blocks.push_back(DocBlock{.kind = DocBlock::Kind::Code, .text = line, .href = ""});
      }
    }
    if (res.title.empty()) res.title = current_url;
    return res;
  }

  res.error = "Too many redirects";
  return res;
}

}  // namespace geckgo
