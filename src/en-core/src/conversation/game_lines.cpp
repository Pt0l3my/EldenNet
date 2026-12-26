#include "en/core/game_lines.hpp"

#include <algorithm>
#include <utility>

#include "../knowledge/word_forms.hpp"
#include "en/core/speech_lint.hpp"  // lint_words

namespace en::core {

namespace {

bool holds(std::span<const std::uint32_t> ids, std::uint32_t id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// A line's words on one line: every run of blanks one space, none at the ends.
std::string on_one_line(std::string_view s) {
  std::string out;
  for (const char c : s) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!out.empty() && out.back() != ' ') out += ' ';
    } else {
      out += c;
    }
  }
  if (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// lint_words, a possessive's ending aside.
std::vector<std::string> plain_words(std::string_view s) {
  std::vector<std::string> out = lint_words(s);
  for (std::string& w : out) {
    if (w.size() > 2 && w.ends_with("'s")) w.resize(w.size() - 2);
  }
  return out;
}

// The names in a text: its words with a capital that don't open a sentence,
// lower-cased as lint_words has them. What one is called by (the Tarnished) is
// none, and neither is "I".
std::vector<std::string> names_in(std::string_view text) {
  std::vector<std::string> out;
  bool opens = true;
  std::size_t at = 0;
  while (at < text.size()) {
    const std::size_t to = std::min(text.find(' ', at), text.size());
    const std::string_view word = text.substr(at, to - at);
    at = to + 1;
    const std::vector<std::string> plain = plain_words(word);
    if (plain.empty()) continue;  // a dash
    const auto letter = std::find_if(word.begin(), word.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || static_cast<unsigned char>(c) >= 0x80;
    });
    const bool capital = letter != word.end() && *letter >= 'A' && *letter <= 'Z';
    if (capital && !opens && plain[0] != "i" && plain[0].rfind("i'", 0) != 0 && plain[0] != "tarnished") {
      if (std::find(out.begin(), out.end(), plain[0]) == out.end()) out.push_back(plain[0]);
    }
    opens = word.find_first_of(".!?:") != std::string_view::npos;
  }
  return out;
}

// A line of so many telling words has matter of its own.
constexpr std::size_t kOwnMatter = 3;

// How much of some words a reply holds. Words with no name in them and fewer than two telling ones ("Ah. You again.")
// hold nothing to tell: `any` is false.
struct Told {
  bool any = false;
  bool names = true;  // every name in them
  bool named = false;  // one of them at least
  std::size_t words = 0;
  std::size_t told = 0;
};

Told told_of(const std::vector<std::string>& said, std::string_view matter) {
  Told out;
  const std::vector<std::string> names = names_in(matter);
  const auto one_of = [](const std::vector<std::string>& words, const std::string& w) {
    return std::any_of(words.begin(), words.end(), [&](const std::string& have) { return same_word(have, w); });
  };
  for (const std::string& n : names) {
    const bool held = one_of(said, n);
    out.names = out.names && held;
    out.named = out.named || held;
  }
  std::vector<std::string> rest = plain_words(matter);
  std::erase_if(rest, [&](const std::string& w) { return w == "tarnished" || one_of(names, w); });
  const std::vector<std::vector<std::string>> telling = describing_words(rest);
  out.words = telling.size();
  for (const std::vector<std::string>& stems_of : telling) {
    const bool held = std::any_of(said.begin(), said.end(), [&](const std::string& w) {
      const std::vector<std::string> s = stems(w);
      return std::find_first_of(s.begin(), s.end(), stems_of.begin(), stems_of.end()) != s.end();
    });
    out.told += held ? 1 : 0;
  }
  out.any = !names.empty() || out.words >= 2;
  return out;
}

}  // namespace

std::string Passage::text(std::size_t n) const {
  std::string out;
  for (std::size_t i = 0; i < std::min(n, lines.size()); ++i) {
    if (!out.empty()) out += ' ';
    out += lines[i].text;
  }
  return out;
}

std::optional<Passage> next_passage(std::span<const GameLine> ahead, std::span<const std::uint32_t> done) {
  Passage p;
  std::size_t bytes = 0;
  for (const GameLine& line : ahead) {
    if (holds(done, line.id)) continue;
    std::string text = on_one_line(line.text);
    if (p.lines.empty()) {
      if (text.empty() || text.size() > kPassageFirstBytes) return std::nullopt;
    } else if (text.empty() || bytes + 1 + text.size() > kPassageBytes) {
      break;
    }
    bytes += text.size() + (p.lines.empty() ? 0 : 1);
    p.lines.push_back(GameLine{line.id, std::move(text)});
    if (p.lines.size() == kPassageLines) break;
  }
  if (p.lines.empty()) return std::nullopt;
  return p;
}

bool tells(std::string_view reply, std::string_view matter) {
  const Told t = told_of(plain_words(reply), matter);
  return !t.any || (t.names && t.told * 3 >= t.words);
}

std::uint16_t words_for(const Passage& passage, std::uint16_t usual) {
  const std::size_t own = lint_words(passage.text()).size() + 10;
  return std::max(usual, static_cast<std::uint16_t>(std::min<std::size_t>(own, kPassageWords)));
}

std::uint8_t sentences_for(const Passage& passage) {
  return static_cast<std::uint8_t>(std::clamp<std::size_t>(passage.lines.size() * 2 + 1, 4, 7));
}

void GameTelling::ahead(std::vector<GameLine> lines, std::span<const std::uint32_t> told) {
  ahead_ = std::move(lines);
  for (const std::uint32_t id : told) {
    if (!holds(done_, id)) done_.push_back(id);
  }
}

std::optional<Passage> GameTelling::give() {
  std::optional<Passage> p = next_passage(ahead_, done_);
  if (!p) return p;
  if (waits_ != p->lines.front().id) {
    waits_ = p->lines.front().id;
    turns_ = 0;
  }
  if (turns_ >= kPassageTurns) return std::nullopt;
  ++turns_;
  return p;
}

std::vector<std::uint32_t> lines_told(const Passage& passage, std::string_view text) {
  const std::vector<std::string> said = plain_words(text);
  std::size_t most = 0;
  while (most < passage.lines.size()) {
    const Told t = told_of(said, passage.lines[most].text);
    if (t.any && t.told == 0 && !t.named) break;
    ++most;
  }
  while (most > 0 && !tells(text, passage.text(most))) --most;
  std::vector<std::uint32_t> out;
  for (std::size_t i = 0; i < most; ++i) out.push_back(passage.lines[i].id);
  return out;
}

std::vector<std::uint32_t> GameTelling::replied(const Passage& passage, std::string_view reply) {
  // As many of its first lines as the reply holds the matter of. A line with matter of its own has a part in it, so that
  // one the reply said nothing of isn't carried by the ones before it; a few words between them ("All right, I'll tell
  // you.") are.
  const std::vector<std::string> said = plain_words(reply);
  std::size_t most = 0;
  while (most < passage.lines.size()) {
    const Told t = told_of(said, passage.lines[most].text);
    if (t.words >= kOwnMatter && t.told == 0 && !t.named) break;
    ++most;
  }
  while (most > 0 && !tells(reply, passage.text(most))) --most;
  std::vector<std::uint32_t> out;
  for (std::size_t i = 0; i < most; ++i) out.push_back(passage.lines[i].id);
  for (const std::uint32_t id : out) {
    if (!holds(done_, id)) done_.push_back(id);
  }
  return out;
}

}  // namespace en::core
