// The light check's keys (light_check.hpp): fingerprints, matching and lightcheck.toml.
#include "en/core/light_check.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <memory>
#include <utility>

#include <toml.hpp>

#include "en/proto/toml_check.hpp"
#include "sha256.hpp"

namespace en::core {
namespace {

std::string word_fingerprint(std::string_view phrase) {
  return speech::sha256_hex(std::string(kLightDomain) + std::string(phrase));
}

std::string stem_fingerprint(std::string_view stem) {
  return speech::sha256_hex(std::string(kLightStemDomain) + std::string(stem));
}

bool is_fingerprint(const std::string& s) {
  return s.size() == 64 &&
         std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

LexiconError error(std::size_t line, std::string problem) {
  return LexiconError{"lightcheck.toml", line, std::move(problem)};
}

std::size_t line_of(const toml::node& n) { return static_cast<std::size_t>(n.source().begin.line); }

bool found(const std::vector<std::string>& sorted, const std::string& fp) {
  return std::binary_search(sorted.begin(), sorted.end(), fp);
}

}  // namespace

const LightKeys* LightList::of(std::string_view persona) const {
  const auto it = std::lower_bound(personas.begin(), personas.end(), persona,
                                   [](const auto& e, std::string_view id) { return e.first < id; });
  return it != personas.end() && it->first == persona ? &it->second : nullptr;
}

void LightList::set(std::string persona, LightKeys keys) {
  const auto it = std::lower_bound(personas.begin(), personas.end(), persona,
                                   [](const auto& e, const std::string& id) { return e.first < id; });
  if (it != personas.end() && it->first == persona) {
    it->second = std::move(keys);
  } else {
    personas.emplace(it, std::move(persona), std::move(keys));
  }
}

std::vector<std::string> light_words(std::string_view text) {
  std::vector<std::string> words = lint_words(text);
  for (std::string& w : words) {
    if (w.size() > 2 && w.ends_with("'s")) w.resize(w.size() - 2);
  }
  return words;
}

std::optional<LightKey> light_key(std::string_view plain) {
  const bool stem = plain.ends_with('*');
  const std::string_view body = stem ? plain.substr(0, plain.size() - 1) : plain;
  if (body.find('*') != std::string_view::npos) return std::nullopt;
  const std::vector<std::string> words = light_words(body);
  if (words.empty() || words.size() > kLightPhraseWords) return std::nullopt;
  // Taken as written: the words joined by one space give the key back (no case, accent, possessive or stray mark).
  std::string joined;
  for (const std::string& w : words) joined += (joined.empty() ? "" : " ") + w;
  if (joined != body) return std::nullopt;
  if (stem) {
    if (words.size() != 1 || words.front().size() < kLightStemMin) return std::nullopt;
    return LightKey{true, stem_fingerprint(words.front())};
  }
  return LightKey{false, word_fingerprint(joined)};
}

std::vector<std::string> light_keys_in(std::string_view text, const LightKeys& keys) {
  std::vector<std::string> out;
  if (keys.empty()) return out;
  const std::vector<std::string> words = light_words(text);
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (!keys.words.empty()) {
      std::string phrase;
      for (std::size_t n = 0; n < kLightPhraseWords && i + n < words.size(); ++n) {
        phrase += (n == 0 ? "" : " ") + words[i + n];
        std::string fp = word_fingerprint(phrase);
        if (found(keys.words, fp)) {
          out.push_back(std::move(fp));
          continue;
        }
        // The plain plural of a key's last word: "lanterns" for "lantern", never "glass" for "glas".
        const std::string& last = words[i + n];
        if (last.size() < kLightPluralMin || !last.ends_with('s') || last.ends_with("ss")) continue;
        fp = word_fingerprint(std::string_view(phrase).substr(0, phrase.size() - 1));
        if (found(keys.words, fp)) out.push_back(std::move(fp));
      }
    }
    if (!keys.stems.empty()) {
      const std::string& w = words[i];
      for (std::size_t len = kLightStemMin; len <= std::min(w.size(), kLightStemMax); ++len) {
        std::string fp = stem_fingerprint(std::string_view(w).substr(0, len));
        if (found(keys.stems, fp)) out.push_back(std::move(fp));
      }
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

LightKeys light_without(const LightKeys& keys, std::span<const std::string> silenced) {
  LightKeys out;
  // A form silenced silences its key: every other form in its group goes too (L1 §11).
  std::vector<std::string> gone(silenced.begin(), silenced.end());
  for (const std::vector<std::string>& g : keys.groups) {
    const bool hit = std::any_of(g.begin(), g.end(), [&](const std::string& fp) {
      return std::binary_search(silenced.begin(), silenced.end(), fp);
    });
    if (hit) {
      gone.insert(gone.end(), g.begin(), g.end());
    } else {
      out.groups.push_back(g);
    }
  }
  std::sort(gone.begin(), gone.end());
  gone.erase(std::unique(gone.begin(), gone.end()), gone.end());
  const auto keep = [&](const std::vector<std::string>& from, std::vector<std::string>& into) {
    std::set_difference(from.begin(), from.end(), gone.begin(), gone.end(), std::back_inserter(into));
  };
  keep(keys.words, out.words);
  keep(keys.stems, out.stems);
  return out;
}

namespace {

// A line that quotes the Tarnished: kTarnishedQuote at its start, or after a memory job's talk id ("L3 ").
bool tarnished_line(std::string_view line) {
  if (line.size() > 1 && line[0] == 'L' && std::isdigit(static_cast<unsigned char>(line[1])) != 0) {
    std::size_t i = 1;
    while (i < line.size() && std::isdigit(static_cast<unsigned char>(line[i])) != 0) ++i;
    if (i < line.size() && line[i] == ' ') line.remove_prefix(i + 1);
  }
  return line.substr(0, kTarnishedQuote.size()) == kTarnishedQuote;
}

}  // namespace

std::string light_prompt_text(std::span<const proto::Message> messages) {
  std::string out;
  for (const proto::Message& m : messages) {
    bool checks = false;  // inside a memory job's checks block: its header, then its "- " lines, within one message
    const std::string text = m.joined();
    std::string_view rest = text;
    while (!rest.empty()) {
      const std::size_t end = rest.find('\n');
      const std::string_view line = rest.substr(0, end);
      checks = line == kChecksHeader || (checks && line.substr(0, 2) == "- ");
      if (!checks && !tarnished_line(line) && !line.starts_with(kUnknownLine)) {
        out.append(line);
        out += '\n';
      }
      if (end == std::string_view::npos) break;
      rest.remove_prefix(end + 1);
    }
  }
  return out;
}

std::shared_ptr<const LightKeys> light_for(const LightList& list, std::string_view persona,
                                           std::span<const proto::Message> messages) {
  const LightKeys* keys = list.of(persona);
  if (keys == nullptr || keys->empty()) return nullptr;
  const std::vector<std::string> silenced = light_keys_in(light_prompt_text(messages), *keys);
  LightKeys left = light_without(*keys, silenced);
  if (left.empty()) return nullptr;
  return std::make_shared<const LightKeys>(std::move(left));
}

std::string light_catch(std::span<const std::string> fingerprints) {
  std::vector<std::string> ids;
  ids.reserve(fingerprints.size());
  for (const std::string& f : fingerprints) ids.push_back(f.substr(0, kLightShortId));
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  std::string out;
  for (const std::string& id : ids) {
    if (!out.empty()) out.push_back(' ');
    out += id;
  }
  return out;
}

proto::Expected<LightList, LexiconError> parse_light(std::string_view text) {
  using Refused = proto::Unexpected<LexiconError>;
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Gal)) {
    return Refused{error(unsafe->line, std::string("is refused before it is parsed: ") + unsafe->problem)};
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    const toml::parse_error& e = parsed.error();
    return Refused{error(static_cast<std::size_t>(e.source().begin.line),
                         "is not valid TOML: " + std::string(e.description()))};
  }
  bool format = false;
  LightList out;
  for (auto&& [k, v] : parsed.table()) {
    const std::string persona(k.str());
    if (persona == "format") {
      const auto* f = v.as_integer();
      if (f == nullptr || f->get() != kLightFormat) return Refused{error(line_of(v), "format must be 1")};
      format = true;
      continue;
    }
    const toml::table* t = v.as_table();
    if (t == nullptr) return Refused{error(line_of(v), persona + " must be a table of words and stems")};
    LightKeys keys;
    const toml::node* groups = nullptr;
    const auto fingerprint_at = [](const toml::node& e) -> std::optional<std::string> {
      const auto* s = e.as_string();
      if (s == nullptr || !is_fingerprint(s->get())) return std::nullopt;
      return s->get();
    };
    for (auto&& [lk, lv] : *t) {
      const std::string list(lk.str());
      if (list == "groups") {
        groups = &lv;  // read once words and stems are known, whatever the order of the keys
        continue;
      }
      if (list != "words" && list != "stems") {
        return Refused{error(line_of(lv), persona + " has an unknown key " + list)};
      }
      const toml::array* a = lv.as_array();
      if (a == nullptr) return Refused{error(line_of(lv), persona + "." + list + " must be a list of fingerprints")};
      std::vector<std::string>& into = list == "words" ? keys.words : keys.stems;
      for (std::size_t i = 0; i < a->size(); ++i) {
        const toml::node& e = *a->get(i);
        const std::string where = persona + "." + list + "[" + std::to_string(i) + "]";
        const std::optional<std::string> fp = fingerprint_at(e);
        if (!fp) return Refused{error(line_of(e), where + " is not a fingerprint (64 lower-case hex digits)")};
        into.push_back(*fp);
      }
      std::sort(into.begin(), into.end());
      if (std::adjacent_find(into.begin(), into.end()) != into.end()) {
        return Refused{error(line_of(lv), persona + "." + list + " holds a fingerprint twice")};
      }
    }
    if (keys.empty()) return Refused{error(line_of(v), persona + " has no key")};
    if (groups != nullptr) {
      const toml::array* a = groups->as_array();
      if (a == nullptr) return Refused{error(line_of(*groups), persona + ".groups must be a list of lists")};
      std::vector<std::string> seen;
      for (std::size_t i = 0; i < a->size(); ++i) {
        const toml::node& gn = *a->get(i);
        const std::string where = persona + ".groups[" + std::to_string(i) + "]";
        const toml::array* ga = gn.as_array();
        if (ga == nullptr || ga->size() < 2) {
          return Refused{error(line_of(gn), where + " must be a list of two fingerprints or more")};
        }
        std::vector<std::string> g;
        for (std::size_t j = 0; j < ga->size(); ++j) {
          const toml::node& e = *ga->get(j);
          const std::string at = where + "[" + std::to_string(j) + "]";
          const std::optional<std::string> fp = fingerprint_at(e);
          if (!fp) return Refused{error(line_of(e), at + " is not a fingerprint (64 lower-case hex digits)")};
          if (!found(keys.words, *fp) && !found(keys.stems, *fp)) {
            return Refused{error(line_of(e), at + " is in neither " + persona + ".words nor " + persona + ".stems")};
          }
          g.push_back(*fp);
        }
        std::sort(g.begin(), g.end());
        seen.insert(seen.end(), g.begin(), g.end());
        keys.groups.push_back(std::move(g));
      }
      std::sort(seen.begin(), seen.end());
      if (std::adjacent_find(seen.begin(), seen.end()) != seen.end()) {
        return Refused{error(line_of(*groups), persona + ".groups holds a fingerprint twice")};
      }
      std::sort(keys.groups.begin(), keys.groups.end());
    }
    out.set(persona, std::move(keys));
  }
  if (!format) return Refused{error(0, "has no format")};
  return out;
}

std::string write_light(const LightList& list) {
  std::string out =
      "# The light check's keys (DESIGN §10.4; O224), as fingerprints only: written by `eldennet-engine lexicon "
      "light`\n# from the plain list, which is never shipped. Do not edit by hand.\nformat = 1\n";
  const auto array = [&](const char* name, std::vector<std::string> fps) {
    std::sort(fps.begin(), fps.end());
    out += name;
    out += " = [";
    for (std::size_t i = 0; i < fps.size(); ++i) out += std::string(i == 0 ? "\n  \"" : ",\n  \"") + fps[i] + "\"";
    out += fps.empty() ? "]\n" : ",\n]\n";
  };
  for (const auto& [persona, keys] : list.personas) {
    out += "\n[" + persona + "]\n";
    array("words", keys.words);
    array("stems", keys.stems);
    if (keys.groups.empty()) continue;
    std::vector<std::vector<std::string>> groups = keys.groups;
    for (std::vector<std::string>& g : groups) std::sort(g.begin(), g.end());
    std::sort(groups.begin(), groups.end());
    // A group opens on its first fingerprint's line: the reader's safety check refuses a line that starts with '['
    // and no key (proto::unsafe_for_toml).
    out += "groups = [";
    for (const std::vector<std::string>& g : groups) {
      for (std::size_t i = 0; i < g.size(); ++i) out += std::string(i == 0 ? "\n  [\"" : ",\n   \"") + g[i] + "\"";
      out += "],";
    }
    out += "\n]\n";
  }
  return out;
}

}  // namespace en::core
