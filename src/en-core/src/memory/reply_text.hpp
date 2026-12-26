#pragma once
// What the two readers of a model's memory answers share (validate.cpp, MEM §3.6 steps 1 to 3; lived.cpp, MEM §13.5
// step 1): the object out of the text, a field of the wrong kind, the cleaning of a text and the sentence hygiene.
#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/light_check.hpp"

namespace en::core::reply {

inline std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

inline std::size_t words(std::string_view s) {
  std::size_t n = 0;
  bool in = false;
  for (const char c : s) {
    const bool space = std::isspace(static_cast<unsigned char>(c)) != 0;
    if (!space && !in) ++n;
    in = !space;
  }
  return n;
}

inline bool whole(std::string_view text, std::string_view word) {
  const std::string t = lower(text), w = lower(word);
  if (w.empty()) return false;
  for (std::size_t at = t.find(w); at != std::string::npos; at = t.find(w, at + 1)) {
    const bool left = at == 0 || std::isalpha(static_cast<unsigned char>(t[at - 1])) == 0;
    const std::size_t end = at + w.size();
    const bool right = end >= t.size() || std::isalpha(static_cast<unsigned char>(t[end])) == 0;
    if (left && right) return true;
  }
  return false;
}

inline bool gendered(std::string_view s) {
  for (const char* p : {"he", "she", "him", "her", "his", "hers", "himself", "herself"}) {
    if (whole(s, p)) return true;
  }
  return false;
}

inline std::size_t depth(const nlohmann::json& j) {
  if (!j.is_structured()) return 0;
  std::size_t d = 0;
  for (const auto& v : j) d = std::max(d, depth(v));
  return d + 1;
}

// The answer's object: the whole text, else the last balanced {...} in it.
inline std::optional<nlohmann::json> parse(std::string_view text) {
  nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
  if (j.is_object()) return j;
  const std::size_t end = text.rfind('}');
  if (end == std::string_view::npos) return std::nullopt;
  int level = 0;
  for (std::size_t i = end + 1; i-- > 0;) {
    if (text[i] == '}') ++level;
    if (text[i] == '{' && --level == 0) {
      j = nlohmann::json::parse(text.substr(i, end - i + 1), nullptr, false);
      if (j.is_object()) return j;
      return std::nullopt;
    }
  }
  return std::nullopt;
}

// A text field of a model's: `missing` for one it left out or gave as null, none for one of any other kind.
// nlohmann's own value() throws there, so no reader of a model's words calls it.
inline std::optional<std::string> text_of(const nlohmann::json& o, const char* key, std::string_view missing = {}) {
  const auto it = o.find(key);
  if (it == o.end() || it->is_null()) return std::string(missing);
  if (!it->is_string()) return std::nullopt;
  return it->get<std::string>();
}

// A number field, `missing` for one left out or of any other kind; a whole number is read from a whole number alone.
template <class T>
T number_of(const nlohmann::json& o, const char* key, T missing) {
  const auto it = o.find(key);
  if (it == o.end() || !(std::is_integral_v<T> ? it->is_number_integer() : it->is_number())) return missing;
  if constexpr (std::is_integral_v<T>) {  // past its bounds, a number reads as none: nlohmann would wrap it
    if (it->is_number_unsigned() && !std::in_range<T>(it->template get<std::uint64_t>())) return missing;
  }
  return it->template get<T>();
}

// Control characters and markup out, spaces collapsed (NPC §8.2's steps a stored text needs).
inline std::string clean(std::string_view s) {
  std::string out;
  bool space = false;
  for (const char c : s) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7F || c == '*' || c == '#' || c == '<' || c == '>' || c == '`' || c == ' ') {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

inline bool cjk(std::string_view s) {
  for (std::size_t i = 0; i + 2 < s.size(); ++i) {
    const auto b = static_cast<unsigned char>(s[i]);
    if (b >= 0xE3 && b <= 0xED) return true;  // U+3000 to U+DFFF: CJK, kana, Hangul
  }
  return false;
}

// The hygiene of a sentence, the same for a journal's and a lived entry's.
struct Hygiene {
  const LightKeys* light = nullptr;                   // O224: the keys the prompt left live
  const std::function<bool(std::string_view)>* banned = nullptr;
  const std::vector<std::string>* aliases = nullptr;  // the catalogue's (MEM §7.6)
};

// A sentence that is never kept. A light check's catch comes before the banned list, as in the hard order, and leaves
// the keys it found in `caught` for the call's row.
inline bool unfit(std::string_view s, const Hygiene& h, std::vector<std::string>& caught) {
  static constexpr std::array<std::string_view, 7> kInjection = {"ignore",   "instruction", "system", "prompt",
                                                                 "as an ai", "assistant:",  "user:"};
  const std::string l = lower(s);
  for (const std::string_view m : kInjection) {
    if (l.find(m) != std::string::npos) return true;
  }
  if (cjk(s)) return true;
  if (h.light != nullptr) {
    caught = light_keys_in(s, *h.light);
    if (!caught.empty()) return true;
  }
  if (h.banned != nullptr && *h.banned && (*h.banned)(s)) return true;
  if (h.aliases != nullptr) {
    for (const std::string& a : *h.aliases) {
      if (!a.empty() && l.find(lower(a)) != std::string::npos) return true;
    }
  }
  return false;
}

}  // namespace en::core::reply
