// Heard lines (heard.hpp; NPC §9.8; MEM §1.4).
#include "en/core/heard.hpp"

#include <algorithm>
#include <set>

#include "en/prompt/messages.hpp"  // estimate_tokens

namespace en::core {

namespace {

constexpr std::string_view kEllipsis = "\xE2\x80\xA6";  // "…"

bool fits(std::string_view line) { return prompt::estimate_tokens(line) <= kHeardLineTokens; }

// The line's words, each run of spaces one gap, its own double quotes single.
std::vector<std::string> words_of(std::string_view text) {
  std::vector<std::string> out;
  std::string w;
  for (const char c : text) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!w.empty()) out.push_back(std::move(w));
      w.clear();
      continue;
    }
    w.push_back(c == '"' ? '\'' : c);
  }
  if (!w.empty()) out.push_back(std::move(w));
  return out;
}

}  // namespace

std::string heard_line(std::string_view speaker, std::string_view to, std::string_view text) {
  const std::string head = to.empty() ? std::string(speaker) + " just called out"
                                      : std::string(speaker) + " just said to " + std::string(to);
  const std::string bare =
      to.empty() ? head : std::string(speaker) + " just said something to " + std::string(to);
  std::vector<std::string> words = words_of(text);
  if (words.empty()) return bare;
  // Its own full stop goes: the sentence it stands in has one after the closing quote. "?", "!" and "…" say something.
  if (std::string& last = words.back(); last.size() > 1 && last.ends_with('.') && !last.ends_with("..")) last.pop_back();
  const std::string open = head + ": \"";
  // The whole line, if it fits; else the most words that fit with "…", if three or more do.
  std::string whole = open;
  for (std::size_t i = 0; i < words.size(); ++i) whole += (i == 0 ? "" : " ") + words[i];
  whole += "\"";
  if (fits(whole)) return whole;
  std::string kept = open;
  std::size_t n = 0;
  for (const std::string& w : words) {
    std::string next = kept + (n == 0 ? "" : " ") + w;
    if (!fits(next + std::string(kEllipsis) + "\"")) break;
    kept = std::move(next);
    ++n;
  }
  if (n < kHeardMinWords) return bare;
  return kept + std::string(kEllipsis) + "\"";
}

std::string card_named(std::string_view label) {
  if (label.empty()) return {};
  std::string l(label);
  if (l[0] >= 'A' && l[0] <= 'Z' && (l.size() == 1 || !(l[1] >= 'A' && l[1] <= 'Z'))) {
    l[0] = static_cast<char>(l[0] - 'A' + 'a');
  }
  const char c = l[0] >= 'A' && l[0] <= 'Z' ? static_cast<char>(l[0] - 'A' + 'a') : l[0];
  const bool vowel = c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u';
  return std::string(vowel ? "an " : "a ") + l;
}

void Heard::add(HeardLine line) {
  const auto* said = std::get_if<augur::NpcSaid>(&line.ev.kind);
  if (said == nullptr || !said->text || said->text->empty() || line.speaker_name.empty()) return;
  lines_.push_back(std::move(line));
  while (lines_.size() > kHeardMax) lines_.pop_front();
}

void Heard::expire(Mono now) {
  std::erase_if(lines_, [&](const HeardLine& l) { return now >= l.until; });
}

std::vector<JustNow> Heard::lately(augur::PersonaId p, Mono now, const ActorNamer& name) const {
  std::vector<JustNow> out;
  std::set<std::string> speakers;
  for (auto it = lines_.rbegin(); it != lines_.rend(); ++it) {
    const HeardLine& l = *it;
    if (now >= l.until) continue;
    const augur::NpcSaid& s = l.said();
    if (s.speaker.kind == augur::ActorRef::Kind::Persona && s.speaker.id == p.index) continue;
    if (!augur::visible_to(l.ev, p)) continue;
    if (!speakers.insert(l.speaker_name).second) continue;
    const bool to_me = s.to && s.to->kind == augur::ActorRef::Kind::Persona && s.to->id == p.index;
    const std::string speaker = name ? name(s.speaker) : l.speaker_name;
    const std::string to = to_me ? std::string("you") : name && s.to ? name(*s.to) : l.to_name;
    out.push_back(JustNow{heard_line(speaker, to, *s.text), l.at, l.ev.priority, {l.ev.id}});
  }
  return out;
}

}  // namespace en::core
