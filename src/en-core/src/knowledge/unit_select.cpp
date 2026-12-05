// Block 7's knowledge lines for a turn, block 3's later truths, and a unit's text by id (MEM §5.4, §5.5; proposal
// 0006 §5). Pure. Nothing here opens a unit: open_units() says what is open, and the talk only chooses among it.
#include "en/core/knowledge.hpp"

#include <algorithm>
#include <set>

#include "en/core/speech_lint.hpp"  // lint_words: accents folded, lower case, cut at anything but letters and digits

namespace en::core {

namespace {

// A word with a plural's ending aside: itself, and without a final `s` or `es` where enough of it is left.
std::array<std::string_view, 3> forms(std::string_view w) {
  std::array<std::string_view, 3> out = {w, w, w};
  if (w.size() > 3 && w.back() == 's') out[1] = w.substr(0, w.size() - 1);
  if (w.size() > 4 && w.substr(w.size() - 2) == "es") out[2] = w.substr(0, w.size() - 2);
  return out;
}

bool same_word(std::string_view a, std::string_view b) {
  for (const std::string_view x : forms(a)) {
    for (const std::string_view y : forms(b)) {
      if (x == y) return true;
    }
  }
  return false;
}

bool same_phrase(std::span<const std::string> a, std::span<const std::string> b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!same_word(a[i], b[i])) return false;
  }
  return true;
}

// Whether `phrase` stands in `words` as contiguous words.
bool phrase_in(std::span<const std::string> phrase, std::span<const std::string> words) {
  if (phrase.empty() || phrase.size() > words.size()) return false;
  for (std::size_t at = 0; at + phrase.size() <= words.size(); ++at) {
    if (same_phrase(phrase, words.subspan(at, phrase.size()))) return true;
  }
  return false;
}

std::size_t words_in(std::string_view text) {
  std::size_t n = 0;
  bool in = false;
  for (const char c : text) {
    const bool space = c == ' ' || c == '\t' || c == '\n';
    if (!space && !in) ++n;
    in = !space;
  }
  return n;
}

}  // namespace

std::vector<std::string> topic_words(std::string_view text) {
  std::vector<std::string> words = lint_words(text);
  for (std::string& w : words) {
    // A possessive's ending, and any apostrophe left inside ("o'clock" reads as one word).
    if (w.size() > 2 && w.compare(w.size() - 2, 2, "'s") == 0) w.resize(w.size() - 2);
    std::erase(w, '\'');
  }
  std::erase_if(words, [](const std::string& w) { return w.empty(); });
  return words;
}

bool same_topic(std::string_view a, std::string_view b) {
  const std::vector<std::string> x = topic_words(a);
  return !x.empty() && same_phrase(x, topic_words(b));
}

bool topic_in(std::string_view term, std::span<const std::string> words, std::span<const TopicAlias> aliases) {
  const std::vector<std::string> t = topic_words(term);
  if (t.empty()) return false;
  if (phrase_in(t, words)) return true;
  for (const TopicAlias& a : aliases) {
    if (!same_phrase(topic_words(a.topic), t)) continue;
    for (const std::string& says : a.says) {
      if (phrase_in(topic_words(says), words)) return true;
    }
  }
  return false;
}

std::span<const std::string> Knowledge::topics_of(std::string_view item) const {
  if (item.substr(0, 2) != "w:") return {};
  for (const WorldStage& w : stages_) {
    if (w.id == item.substr(2)) return w.topics;
  }
  return {};
}

std::vector<KnowledgeLine> Knowledge::knowledge_lines(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                      const TurnTalk& talk, std::span<const Seen> seen,
                                                      const Recall& recall) const {
  std::vector<KnowledgeLine> out;
  const std::vector<OpenUnit> open = open_units(subject, fs, view, seen, recall);

  // The `always` units: by priority, then the file's order.
  std::vector<const OpenUnit*> always;
  for (const OpenUnit& u : open) {
    if (u.block == UnitBlock::Known && u.mode == UnitMode::Always && u.certainty) always.push_back(&u);
  }
  std::stable_sort(always.begin(), always.end(),
                   [](const OpenUnit* a, const OpenUnit* b) { return a->priority > b->priority; });
  if (always.size() > kAlwaysLinesMax) always.resize(kAlwaysLinesMax);
  for (const OpenUnit* u : always) {
    out.push_back(KnowledgeLine{u->id, *u->certainty, u->text, false, false, u->version, 0});
  }

  // The talk: the Tarnished's newest line, and what was said just before it.
  const std::size_t n = talk.player.size();
  const std::vector<std::string> newest = n > 0 ? topic_words(talk.player[n - 1]) : std::vector<std::string>();
  std::vector<std::vector<std::string>> older;
  for (std::size_t i = n > 3 ? n - 3 : 0; i + 1 < n; ++i) older.push_back(topic_words(talk.player[i]));
  older.push_back(topic_words(talk.npc_last));
  const auto score = [&](std::span<const std::string> topics, std::string_view id) {
    int s = 0;
    std::vector<std::vector<std::string>> counted;  // distinct terms
    for (const std::string& t : topics) {
      const std::vector<std::string> term = topic_words(t);
      if (term.empty()) continue;
      const bool again = std::any_of(counted.begin(), counted.end(),
                                     [&](const std::vector<std::string>& c) { return same_phrase(c, term); });
      if (again) continue;
      counted.push_back(term);
      if (topic_in(t, newest, aliases_)) {
        s += 4;
      } else if (std::any_of(older.begin(), older.end(),
                             [&](const std::vector<std::string>& w) { return topic_in(t, w, aliases_); })) {
        s += 2;
      }
    }
    if (std::find(talk.shown_last.begin(), talk.shown_last.end(), id) != talk.shown_last.end()) s += 1;
    return s;
  };

  struct Candidate {
    KnowledgeLine line;
    bool own = false;  // the NPC's own text: before the library's and the land's at an equal score
    int priority = 0;
  };
  std::vector<Candidate> topic;
  for (const OpenUnit& u : open) {
    if (u.block != UnitBlock::Known || u.mode != UnitMode::Topic || !u.certainty) continue;
    const int s = score(u.topics, u.id);
    if (s <= 0) continue;
    topic.push_back(Candidate{KnowledgeLine{u.id, *u.certainty, u.text, true, false, u.version, s}, !u.library, u.priority});
  }
  // The world topic offers (MEM §12.6): known items block 5b does not show, each with its own line.
  if (!talk.offered.empty()) {
    for (const KnownLine& l : known_lines(subject, fs, view, seen)) {
      if (l.line.empty() || l.known.item == talk.cued) continue;
      if (std::find(talk.offered.begin(), talk.offered.end(), l.known.item) == talk.offered.end()) continue;
      const int s = score(topics_of(l.known.item), l.known.item);
      if (s <= 0) continue;
      topic.push_back(Candidate{KnowledgeLine{l.known.item, l.known.certainty, l.line, true, true, -1, s}, false, l.rank});
    }
  }
  std::stable_sort(topic.begin(), topic.end(), [](const Candidate& a, const Candidate& b) {
    if (a.line.score != b.line.score) return a.line.score > b.line.score;
    if (a.own != b.own) return a.own;
    if (a.priority != b.priority) return a.priority > b.priority;
    return a.line.id < b.line.id;
  });
  // The setting `knowledge.lines` holds the whole turn, the standing lines within it (proposal 0010 §2.2 point 3).
  const std::size_t room = talk.lines > out.size() ? talk.lines - out.size() : 0;
  const std::size_t slots = std::min({talk.topic_slots, kTopicLinesMax, room});
  for (std::size_t i = 0; i < topic.size() && i < slots; ++i) out.push_back(std::move(topic[i].line));
  return out;
}

std::vector<std::string> Knowledge::self_lines(std::size_t subject, const FlagState& fs, const WorldView& view,
                                               std::span<const Seen> seen, const Recall& recall) const {
  std::vector<std::string> out;
  std::size_t words = 0;
  for (OpenUnit& u : open_units(subject, fs, view, seen, recall)) {
    if (u.block != UnitBlock::Self || u.text.empty()) continue;
    words += words_in(u.text);
    if (words > kSelfWordsMax) break;
    out.push_back(std::move(u.text));
  }
  return out;
}

std::string Knowledge::unit_text(std::string_view npc, std::string_view id, int version) const {
  const auto text_of = [&](const KnPart* part) -> std::string {
    if (part == nullptr || part->versions.empty()) return {};
    const std::size_t v = part->versioned ? static_cast<std::size_t>(std::max(version, 0)) : 0;
    return v < part->versions.size() ? part->versions[v].text : std::string();
  };
  const std::size_t hash = id.find('#');
  const std::string_view head = id.substr(0, hash);
  const std::string_view part = hash == std::string_view::npos ? std::string_view("base") : id.substr(hash + 1);
  if (head.rfind("lore.", 0) == 0) {
    const LoreEntry* e = files_.entry(head);
    return e != nullptr ? text_of(e->part(part)) : std::string();
  }
  const NpcKnowledge* file = files_.npc(npc);
  if (file == nullptr) return {};
  for (const Segment& s : file->segments) {
    if (s.id != head) continue;
    for (const KnPart& p : s.parts) {
      if (p.id == part) return text_of(&p);
    }
  }
  return {};
}

}  // namespace en::core
