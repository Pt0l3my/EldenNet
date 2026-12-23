#include "en/shell/report.hpp"

#include <algorithm>
#include <array>

#include "en/shell/workshop.hpp"

namespace en::shell {
namespace {

constexpr std::string_view kMask = "redacted";

// Account and machine names that say nothing of anybody, in small letters.
constexpr std::array<std::string_view, 22> kEveryday = {
    "admin", "administrator", "default", "desktop", "game",   "gamer", "gaming",  "guest",   "home",      "laptop", "local",
    "owner", "pc",            "player",  "public",  "steam",  "test",  "user",    "users",   "windows",   "work",   "workgroup"};

std::string small(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
  return out;
}

void keep(std::vector<std::string>& names, std::string_view name, std::size_t least) {
  if (name.size() < least) return;
  const std::string low = small(name);
  if (std::find(kEveryday.begin(), kEveryday.end(), low) != kEveryday.end()) return;
  if (std::any_of(names.begin(), names.end(), [&](const std::string& n) { return small(n) == low; })) return;
  names.emplace_back(name);
}

}  // namespace

std::vector<std::string> report_names(const std::vector<std::string>& given) {
  std::vector<std::string> out;
  for (const std::string& name : given) keep(out, name, 2);
  for (const std::string& name : given) {
    if (name.find(' ') == std::string::npos) continue;
    for (std::size_t at = 0; at < name.size();) {
      const std::size_t end = std::min(name.find(' ', at), name.size());
      keep(out, std::string_view(name).substr(at, end - at), 3);
      at = end + 1;
    }
  }
  // The longest first: a name of several words is replaced whole before a word of it is.
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
  return out;
}

std::string report_host(std::string_view base_url) {
  const std::size_t scheme = base_url.find("://");
  if (scheme == std::string_view::npos) return {};
  std::string_view host = base_url.substr(scheme + 3);
  host = host.substr(0, host.find('/'));
  if (const std::size_t at = host.rfind('@'); at != std::string_view::npos) host.remove_prefix(at + 1);
  if (host.empty() || host.front() == '[') return {};  // an address of digits, told by its shape or this PC's
  host = host.substr(0, host.find(':'));
  return small(host) == "localhost" ? std::string() : std::string(host);
}

std::string report_masked(std::string_view text, const ReportNever& never) {
  std::string out(text);
  for (const std::string& host : never.hosts) out = mask_word(out, host, kMask);
  for (const std::string& name : never.names) out = mask_word(out, name, kMask);
  return mask_name(out, never.tarnished);
}

std::string report_file(std::string_view file, int n) {
  constexpr std::string_view kEnd = ".txt";
  if (n <= 1 || file.size() <= kEnd.size() || file.substr(file.size() - kEnd.size()) != kEnd) return std::string(file);
  return std::string(file.substr(0, file.size() - kEnd.size())) + "-" + std::to_string(n) + std::string(kEnd);
}

}  // namespace en::shell
