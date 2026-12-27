#pragma once
// What reading and writing a file of the player's needs, a layer's (layer.cpp) and an own character's (own.cpp) alike:
// the findings, the caps, the wording checks and a TOML string. Internal to en-core.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <toml.hpp>

#include "en/core/content.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_lint.hpp"
#include "schema.hpp"
#include "wording.hpp"

namespace en::core::layer_read {

// NPC §3.3's registers, as a file names them.
inline constexpr std::array<std::string_view, 5> kRegisterNames = {"archaic-regal", "formal", "colloquial", "broken",
                                                                   "chant"};

// One value written as a TOML basic string: quotes, backslashes and control characters escaped, a line break or a tab
// a space (a layer's text is one paragraph).
inline std::string toml_string(std::string_view s) {
  std::string out = "\"";
  for (const char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n':
      case '\r':
      case '\t': out += ' '; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04X", static_cast<unsigned>(static_cast<unsigned char>(c)));
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out + "\"";
}

class Findings {
 public:
  Findings(std::string file, std::vector<LayerFinding>& out) : file_(std::move(file)), out_(out) {}
  void add(std::string_view field, int item, bool error, LayerProblem problem, std::uint32_t limit = 0,
           std::uint32_t value = 0) {
    errors_ = errors_ || error;
    out_.push_back(LayerFinding{file_, std::string(field), item, error, problem, limit, value});
  }
  [[nodiscard]] bool errors() const noexcept { return errors_; }

 private:
  std::string file_;
  std::vector<LayerFinding>& out_;
  bool errors_ = false;
};

// PL1: a text field's caps.
inline void text_caps(Findings& f, std::string_view field, int item, std::string_view s, std::size_t words, std::size_t chars) {
  if (s.empty()) {
    f.add(field, item, true, LayerProblem::Empty);
    return;
  }
  if (schema::words_of(s) > words) f.add(field, item, true, LayerProblem::TooManyWords, static_cast<std::uint32_t>(words));
  if (schema::chars_of(s) > chars) f.add(field, item, true, LayerProblem::TooManyChars, static_cast<std::uint32_t>(chars));
}

// The wording of the player's text (PL4, PL5): errors for template marks and the safety list, warnings for the rest.
inline void wording_of(Findings& f, const Lexicon& lexicon, std::string_view field, int item, std::string_view text, bool subject) {
  if (wording::has_template_mark(text)) f.add(field, item, true, LayerProblem::Template);
  if (wording::safety_hit(lexicon, text)) f.add(field, item, true, LayerProblem::Safety);
  if (wording::banned(lexicon, text)) f.add(field, item, false, LayerProblem::Banned);
  if (subject) {
    if (!wording::noun_phrase(text)) f.add(field, item, false, LayerProblem::NounPhrase);
    return;
  }
  if (wording::has_quote(text)) f.add(field, item, false, LayerProblem::Quote);
  if (wording::has_effect_word(text)) f.add(field, item, false, LayerProblem::Effect);
}

// The file's table: its size, the TOML pre-check and the parse, one finding when it cannot be read.
inline std::optional<toml::table> table_of(Findings& f, const ContentFile& file) {
  if (file.text.size() > kLayerFileMaxBytes) {
    f.add("", -1, true, LayerProblem::NotRead, static_cast<std::uint32_t>(kLayerFileMaxBytes >> 10));
    return std::nullopt;
  }
  if (!proto::unsafe_for_toml(file.text, proto::TomlText::Player)) {
    if (toml::parse_result parsed = toml::parse(file.text)) return std::move(parsed).table();
  }
  f.add("", -1, true, LayerProblem::NotRead);
  return std::nullopt;
}

// What every such file says of itself: its version of the format, its revision and its provenance.
inline void read_head(Findings& f, const toml::table& t, PersonaLayer& layer) {
  // Exactly: the library's looser reading casts a number like 4e62 to a whole one unchecked.
  const auto s = t["schema"].value_exact<std::int64_t>();
  if (!s || *s < kLayerSchema) {
    f.add("", -1, true, LayerProblem::BadSchema);
  } else if (*s > kLayerSchema) {
    f.add("", -1, true, LayerProblem::NewerSchema);
  }
  if (const toml::node* n = t.get("rev")) {
    const auto rev = n->value_exact<std::int64_t>();
    if (!rev || *rev < 0 || *rev > std::numeric_limits<std::uint32_t>::max()) {
      f.add("", -1, true, LayerProblem::WrongType);
    } else {
      layer.rev = static_cast<std::uint32_t>(*rev);
    }
  }
  if (const toml::node* n = t.get("drafted")) {
    const auto d = n->value<std::string>();
    if (!n->is_string() || (d != "hand" && d != "assisted")) {
      f.add("", -1, true, LayerProblem::WrongType);
    } else {
      layer.assisted = d == "assisted";
    }
  }
}

}  // namespace en::core::layer_read
