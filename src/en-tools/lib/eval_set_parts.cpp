#include "eval_set_parts.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace en::tools {

std::string at_line(const toml::node& n, const std::string& what) {
  return "line " + std::to_string(n.source().begin.line) + ": " + what;
}

bool set_slug(std::string_view s, std::size_t max) {
  return !s.empty() && s.size() <= max && std::all_of(s.begin(), s.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

bool set_line_ok(std::string_view s, std::size_t max) {
  return !s.empty() && s.size() <= max && s.front() != ' ' && s.back() != ' ' &&
         std::none_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; });
}

std::string trimmed(std::string_view s) {
  const auto a = s.find_first_not_of(" \t\r\n");
  if (a == std::string_view::npos) return {};
  return std::string(s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1));
}

std::string reply_code(const X1Line& l) {
  std::uint64_t h = 14695981039346656037ull;
  const auto take = [&](std::string_view s) {
    for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    h = (h ^ 0xFFu) * 1099511628211ull;
  };
  take(l.id);
  take(std::to_string(l.run));
  take(l.server);
  take(l.model);
  char b[17];
  std::snprintf(b, sizeof b, "%08llx", static_cast<unsigned long long>((h ^ (h >> 32)) & 0xFFFFFFFFull));
  return b;
}

std::vector<std::pair<std::string, std::string>> models_of(const X1Import& import) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const X1Line& l : import.lines) {
    if (std::find(out.begin(), out.end(), std::make_pair(l.server, l.model)) == out.end()) {
      out.emplace_back(l.server, l.model);
    }
  }
  return out;
}

}  // namespace en::tools
