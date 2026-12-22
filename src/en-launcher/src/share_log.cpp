#include "en/launcher/share_log.hpp"

#include <algorithm>

namespace en::launcher {
namespace {

bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool letter(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
// A byte of a word: a letter, a digit, or any byte of a character outside ASCII.
bool of_word(char c) noexcept { return letter(c) || digit(c) || static_cast<unsigned char>(c) >= 0x80; }
char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

bool names_a_drive(std::string_view line) noexcept {
  for (std::size_t i = 1; i + 1 < line.size(); ++i) {
    if (line[i] == ':' && letter(line[i - 1]) && (i < 2 || !of_word(line[i - 2])) &&
        (line[i + 1] == '\\' || line[i + 1] == '/')) {
      return true;
    }
  }
  return false;
}

bool names_an_account(std::string_view line) noexcept {
  for (std::size_t i = 0; i < line.size();) {
    if (!digit(line[i])) {
      ++i;
      continue;
    }
    const std::size_t from = i;
    while (i < line.size() && digit(line[i])) ++i;
    if (i - from == 17 && line.substr(from, 7) == "7656119") return true;
  }
  return false;
}

bool holds_word(std::string_view line, std::string_view name) noexcept {
  if (name.size() < 2) return false;
  const auto same = [](char a, char b) { return lower(a) == lower(b); };
  for (auto at = line.begin();; ++at) {
    at = std::search(at, line.end(), name.begin(), name.end(), same);
    if (at == line.end()) return false;
    const auto end = at + static_cast<std::ptrdiff_t>(name.size());
    if ((at == line.begin() || !of_word(at[-1])) && (end == line.end() || !of_word(*end))) return true;
  }
}

bool private_line(std::string_view line, std::span<const std::string> names) noexcept {
  for (const std::string_view mark : {"\\\\", "://", "/home/", "/Users/", "\\Users\\"}) {
    if (line.find(mark) != std::string_view::npos) return true;
  }
  return names_a_drive(line) || names_an_account(line) ||
         std::any_of(names.begin(), names.end(), [&](const std::string& n) { return holds_word(line, n); });
}

}  // namespace

SharedLog log_to_share(std::string_view log, std::span<const std::string> names) {
  SharedLog out;
  out.text.reserve(log.size());
  while (!log.empty()) {
    const std::size_t cut = log.find('\n');
    const std::string_view line = log.substr(0, cut);
    if (private_line(line, names)) {
      ++out.withheld;
      out.text.append(kWithheldLine);
    } else {
      out.text.append(line);
    }
    if (cut == std::string_view::npos) break;
    out.text.push_back('\n');
    log.remove_prefix(cut + 1);
  }
  return out;
}

}  // namespace en::launcher
