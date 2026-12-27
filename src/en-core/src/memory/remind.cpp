// Which memories a moment brings back (remind.hpp; proposal 0023 §5.4). The weights below were tried on 510 memories
// and 150 lines of two hands (WHY§2094): meaning alone does nearly all of it; words and weight only settle what lies
// close together. People, shared subjects and place could not be measured there, so they get no more say than that.
#include "en/core/remind.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>

#include "en/core/spelling.hpp"
#include "keepsake_json.hpp"

namespace en::core {

namespace {

constexpr double kByWeight = 0.02;
constexpr double kPeople = 0.03, kSubject = 0.03, kThread = 0.03, kPlace = 0.01;
constexpr double kWordsAlone = 0.12;  // for a memory without numbers: as much as many rare words may lift it
constexpr double kWordsLeast = 0.15;  // it takes this much of shared words to be reminded by them alone,
constexpr double kWordsStrong = 0.4;  // and this much where its numbers say that it is about something else,
constexpr double kWordsNear = 0.05;   // by no more than this below the net's bound; or a name, which no net knows
constexpr double kWordsFull = 8.0;    // the score of a few shared rare words

// Whether most of a text's letters are Chinese, Japanese or Korean. A net that knows only words of Latin letters gives
// such a line numbers that lie near to everything (QY285: up to 9 of 20 memories that it had nothing to do with).
bool mostly_cjk(std::string_view text) {
  std::size_t cjk = 0;
  std::size_t other = 0;
  for (const char c : text) {
    const auto b = static_cast<unsigned char>(c);
    if (b >= 0xE3 && b <= 0xED) {  // U+3000 to U+DFFF
      ++cjk;
    } else if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= 0xC3 && b < 0xE2)) {
      ++other;
    }
  }
  return cjk > other;
}

// The commonest words, which tell nothing of what a line is about; "tarnished" and "remember" are such here.
constexpr auto kCommon = std::to_array<std::string_view>(
    {"a",     "about", "again",  "all",   "am",    "an",    "and",   "any",       "are",      "as",    "ask",
     "asked", "asks",  "at",     "be",    "been",  "being", "but",   "by",        "can",      "could", "did",
     "do",    "does",  "done",   "down",  "ever",  "for",   "from",  "had",       "has",      "have",  "he",
     "her",   "here",  "him",    "his",   "how",   "i",     "if",    "in",        "into",     "is",    "it",
     "its",   "just",  "know",   "may",   "me",    "might", "more",  "most",      "must",     "my",    "never",
     "no",    "nor",   "not",    "now",   "of",    "oh",    "on",    "one",       "only",     "or",    "our",
     "out",   "over",  "own",    "remember", "said", "same", "say",  "shall",     "she",      "should", "so",
     "some",  "such",  "tarnished", "tell", "than", "that",  "the",   "their",     "them",     "then",  "there",
     "these", "they",  "this",   "those", "to",    "told",  "too",   "up",        "very",     "was",   "we",
     "well",  "were",  "what",   "when",  "where", "which", "who",   "whom",      "why",      "will",  "with",
     "would", "you",   "your",   "still"});

bool common(std::string_view w) { return std::ranges::find(kCommon, w) != kCommon.end(); }

std::string stem(std::string w) {
  constexpr auto kEndings = std::to_array<std::string_view>({"ing", "ies", "ied", "ed", "es", "s"});
  for (const std::string_view e : kEndings) {
    if (w.size() >= e.size() + 3 && std::string_view(w).ends_with(e)) {
      w.resize(w.size() - e.size());
      break;
    }
  }
  if (w.size() > 3 && w[w.size() - 1] == w[w.size() - 2]) w.pop_back();
  while (!w.empty() && w.back() == 'e') w.pop_back();
  return w;
}

std::uint32_t times(const Memory& m, const std::string& word) {
  const auto it = std::ranges::lower_bound(m.words, word, {}, &std::pair<std::string, std::uint32_t>::first);
  return it != m.words.end() && it->first == word ? it->second : 0;
}

// What a memory shares of a text's words: how much, and whether a name is among them.
struct Shared {
  double much = 0;
  bool name = false;
};

// How much each memory shares of a text's words, a rare one counting more (BM25), into `out`, `by` times over.
void add_words(std::span<const Memory> all, std::string_view text, double by, std::vector<Shared>& out) {
  std::vector<std::string> asked = stems_of(text);
  std::ranges::sort(asked);
  asked.erase(std::ranges::unique(asked).begin(), asked.end());
  double total = 0;
  std::vector<double> length(all.size());
  for (std::size_t i = 0; i < all.size(); ++i) {
    for (const auto& [w, n] : all[i].words) length[i] += n;
    total += length[i];
  }
  const double count = static_cast<double>(all.size()), usual = std::max(1.0, total / std::max(1.0, count));
  std::vector<std::uint32_t> has(all.size());
  for (const std::string& w : asked) {
    double holders = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
      has[i] = times(all[i], w);
      holders += has[i] > 0 ? 1 : 0;
    }
    if (holders == 0) continue;
    const double rare = std::log(1.0 + (count - holders + 0.5) / (holders + 0.5));
    for (std::size_t i = 0; i < all.size(); ++i) {
      if (has[i] == 0) continue;
      out[i].much += by * rare * has[i] * 2.2 / (has[i] + 1.2 * (0.25 + 0.75 * length[i] / usual));
      out[i].name = out[i].name || std::ranges::binary_search(all[i].names, w);
    }
  }
}

struct Word {
  std::string stem;
  bool capital = false;  // written with one
  bool first = false;    // of its sentence, where every word has one
};

std::vector<Word> words_of(std::string_view text) {
  std::vector<Word> out;
  std::string word;
  bool first = true;
  const auto end = [&] {
    if (word.empty()) return;
    Word one;
    one.capital = (word[0] >= 'A' && word[0] <= 'Z') ||
                  (word.size() > 1 && word[0] == '\xC3' && static_cast<unsigned char>(word[1]) <= 0x9E);
    one.first = std::exchange(first, false);
    // Small letters, the accented ones of two bytes (U+00C0 to U+00DE) too.
    for (std::size_t i = 0; i < word.size(); ++i) {
      const auto b = static_cast<unsigned char>(word[i]);
      const bool accented = i > 0 && word[i - 1] == '\xC3' && b >= 0x80 && b <= 0x9E;
      if ((b >= 'A' && b <= 'Z') || accented) word[i] = static_cast<char>(b + 0x20);
    }
    std::string w = plain_letters(word);
    word.clear();
    std::erase_if(w, [](char c) { return c < 'a' || c > 'z'; });
    if (w.size() < 2 || common(w)) return;
    one.stem = stem(std::move(w));
    if (!one.stem.empty()) out.push_back(std::move(one));
  };
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || static_cast<unsigned char>(c) >= 0x80;
    // A dash or a curly mark of three bytes parts two words; a letter with an accent has two.
    if (static_cast<unsigned char>(c) == 0xE2 && i + 2 < text.size()) {
      end();
      i += 2;
      if (i + 1 < text.size() && text[i + 1] == 's' && (i + 2 == text.size() || text[i + 2] == ' ')) ++i;
      continue;
    }
    if (letter) {
      word += c;
      continue;
    }
    end();
    if (c == '\'' && i + 1 < text.size() && text[i + 1] == 's') ++i;
    first = first || c == '.' || c == '!' || c == '?';
  }
  end();
  return out;
}

}  // namespace

std::vector<std::string> stems_of(std::string_view text) {
  std::vector<std::string> out;
  for (Word& w : words_of(text)) out.push_back(std::move(w.stem));
  return out;
}

std::vector<Memory> memories_of(const std::vector<proto::MemoryRow>& rows) {
  std::vector<Memory> out;
  out.reserve(rows.size());
  std::vector<std::string> small;                           // the words that some memory writes without a capital
  std::vector<std::pair<std::size_t, std::string>> firsts;  // the first words of sentences, and whose
  for (const proto::MemoryRow& r : rows) {
    auto k = keepsake_of(nlohmann::json::parse(r.body, nullptr, false));
    if (!k) continue;
    Memory m;
    m.k = std::move(*k);
    m.model = r.model;
    m.vec = r.vec;
    std::vector<std::string> words;
    for (Word& w : words_of(m.k.text)) {
      words.push_back(w.stem);
      if (!w.capital) {
        small.push_back(std::move(w.stem));
      } else if (w.first) {
        firsts.emplace_back(out.size(), std::move(w.stem));
      } else {
        m.names.push_back(std::move(w.stem));
      }
    }
    for (const std::string& s : m.k.subjects) {
      for (std::string& w : stems_of(s)) words.push_back(std::move(w));
    }
    std::ranges::sort(words);
    for (std::string& w : words) {
      if (!m.words.empty() && m.words.back().first == w) {
        ++m.words.back().second;
      } else {
        m.words.emplace_back(std::move(w), 1);
      }
    }
    out.push_back(std::move(m));
  }
  // A sentence's first word is a name where no memory writes it small.
  std::ranges::sort(small);
  for (auto& [at, w] : firsts) {
    if (!std::ranges::binary_search(small, w)) out[at].names.push_back(std::move(w));
  }
  for (Memory& m : out) {
    std::ranges::sort(m.names);
    m.names.erase(std::ranges::unique(m.names).begin(), m.names.end());
  }
  return out;
}

std::vector<Reminded> reminded(std::span<const Memory> all, const TalkMoment& moment, const MeaningSearch* meaning,
                               std::span<const std::string> shown, std::size_t most, TalkNumbers* numbers) {
  if (all.empty() || most == 0) return {};
  const bool numbered = meaning != nullptr && meaning->line && meaning->like &&
                        std::ranges::any_of(all, [&](const Memory& m) { return m.model == meaning->model; });
  const bool said = !moment.line.empty();
  TalkNumbers own;
  TalkNumbers& of = numbers != nullptr ? *numbers : own;
  if (numbered && said) {
    const std::string both = moment.before.empty() ? std::string() : moment.before + " / " + moment.line;
    // The model's name with them: two models' numbers may be as many, and nothing would tell them apart.
    if (const std::string texts = meaning->model + "\n" + moment.line + "\n" + both; of.of != texts) {
      const auto numbers_of = [&](const std::string& text) {
        return text.empty() || (!meaning->cjk && mostly_cjk(text)) ? std::vector<float>() : meaning->line(text);
      };
      of.line = numbers_of(moment.line);
      of.whole = numbers_of(both);
      of.of = texts;
    }
  }
  std::vector<Shared> words(all.size());
  add_words(all, moment.line, 1.0, words);
  if (!moment.before.empty()) add_words(all, moment.before, 0.5, words);
  const double least = numbered ? meaning->least : 0.0;
  // Each text by a bound of its own: "Tell me more." is near to what is said to anybody, and with the line before it
  // it is about that.
  const auto bound_of = [&](const std::vector<float>& text) {
    return numbered && meaning->bound && !text.empty() ? std::max(least, static_cast<double>(meaning->bound(text)))
                                                       : least;
  };
  const double line_least = bound_of(of.line), whole_least = bound_of(of.whole);
  std::vector<Reminded> found;
  for (std::size_t i = 0; i < all.size(); ++i) {
    const Memory& m = all[i];
    if (std::ranges::find(shown, m.k.id) != shown.end()) continue;
    const double word = std::min(words[i].much / kWordsFull, 1.0);
    const bool has = numbered && said && m.model == meaning->model && !(of.line.empty() && of.whole.empty());
    double like = 0;
    bool near = false;
    const auto held = [&](const std::vector<float>& text, double from) {
      if (!has || text.empty()) return;
      const double by = meaning->like(text, m.vec);
      like = std::max(like, by);
      near = near || by >= from;
    };
    held(of.line, line_least);
    held(of.whole, whole_least);
    // The land two things lie in is no subject of either: it would bring back all that was ever said there.
    const bool subject = std::ranges::any_of(m.k.keys, [&](const std::string& k) {
      return !k.starts_with("region:") && std::ranges::find(moment.keys, k) != moment.keys.end();
    });
    Reminded r{i, 0, RemindedBy::Meaning};
    if (near) {
      r.score = like;
    } else if (has ? word >= kWordsStrong && (like >= least - kWordsNear || words[i].name) : word >= kWordsLeast) {
      r.score = has ? std::max(like, least) : least + kWordsAlone * word;
      r.by = RemindedBy::Words;
    } else if (subject) {
      r.score = has ? std::max(like, least) : least;
      r.by = RemindedBy::Kin;
    } else {
      continue;
    }
    r.score += kByWeight * m.k.weight;  // no more for shared words: that made it worse (tests/recall)
    const std::string_view about = about_npc(m.k);
    const bool person = std::ranges::any_of(moment.people, [&](const std::string& p) {
      return p == about || std::ranges::any_of(m.k.actors, [&](const std::string& a) { return persona_of(a) == p; });
    });
    if (person) r.score += kPeople;
    if (subject) r.score += kSubject;
    if (moment.place && m.k.place == moment.place) r.score += kPlace;
    if (std::ranges::find(moment.lately, m.k.id) != moment.lately.end()) r.score += kThread;
    found.push_back(r);
  }
  std::ranges::stable_sort(found, [&](const Reminded& a, const Reminded& b) {
    if (std::abs(a.score - b.score) > 1e-9) return a.score > b.score;
    return all[a.at].k.updated_pt > all[b.at].k.updated_pt;
  });
  // Nothing is told twice. What only lies as near as a second telling comes after the rest, in the room they leave, and
  // is never dropped for it: to a net "I owe them" and "They owe me" are as good as one (ES198).
  std::vector<std::size_t> told;
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (std::ranges::find(shown, all[i].k.id) != shown.end()) told.push_back(i);
  }
  std::vector<Reminded> out;
  std::vector<Reminded> twins;
  for (const Reminded& r : found) {
    if (out.size() == most) break;
    const Memory& m = all[r.at];
    if (std::ranges::any_of(told, [&](std::size_t t) { return all[t].k.text == m.k.text; })) continue;
    const bool twin = std::ranges::any_of(told, [&](std::size_t t) {
      const Memory& o = all[t];
      return meaning != nullptr && meaning->alike && !m.vec.empty() && m.model == o.model &&
             m.model == meaning->model && meaning->alike(m.vec, o.vec) >= meaning->twin;
    });
    told.push_back(r.at);
    (twin ? twins : out).push_back(r);
  }
  for (const Reminded& r : twins) {
    if (out.size() == most) break;
    out.push_back(r);
  }
  return out;
}

RemindNote remind(TarnishedBlock& b, std::span<const Memory> all, const TalkMoment& moment, const MeaningSearch* meaning,
                  std::size_t most, const std::function<bool(std::string_view)>& proved, TalkNumbers* numbers) {
  most = std::clamp(most, kMemoryLinesLeast, kMemoryLinesMost);
  RemindNote note;
  note.all = all.size();
  const auto shown = [&b] { return b.seen.size() + b.proved.size() + b.said.size() + b.heard.size(); };
  // Those that are there for their weight whatever is talked of: the protected one and the heaviest beside it.
  std::vector<std::string> always;
  {
    TarnishedBlock heaviest = b;
    while (heaviest.seen.size() + heaviest.proved.size() + heaviest.said.size() + heaviest.heard.size() >
               always_shown(most) &&
           drop_lightest(heaviest)) {
    }
    for (const auto* g : {&heaviest.seen, &heaviest.proved, &heaviest.said, &heaviest.heard}) {
      for (const TarnishedBlock::Line& l : *g) always.push_back(l.id);
    }
  }
  const std::size_t room = most > always.size() ? most - always.size() : 0;
  const std::vector<Reminded> found = reminded(all, moment, meaning, always, room, numbers);
  b.reminded.clear();
  std::vector<RemindedBy> by;  // beside note.ids
  for (auto r = found.rbegin(); r != found.rend(); ++r) {
    const Keepsake& k = all[r->at].k;
    note.ids.push_back(k.id);
    by.push_back(r->by);
    // Whose word it rests on. A memory of another NPC names who said it (the job's own rule), so it needs none.
    std::string whose;
    if (about_npc(k).empty() && k.basis == Keepsake::Basis::Heard) {
      whose = "so others told you";
    } else if (about_npc(k).empty() && k.basis == Keepsake::Basis::Said) {
      const bool holds = k.check_key && proved && proved(*k.check_key);
      whose = std::string(b.spoken ? "" : "overheard, ") + (holds ? "their word, and it proved true" : "their word only");
    }
    TarnishedBlock::Line line{k.text, k.weight, false, k.check_key.value_or(std::string()), {}, k.id, std::move(whose)};
    for (const auto* g : {&b.seen, &b.proved, &b.said, &b.heard}) {  // the line it had for its weight, moved here
      for (const TarnishedBlock::Line& l : *g) {
        if (l.id == k.id) line.fallen = l.fallen;
      }
    }
    b.reminded.push_back(std::move(line));
  }
  for (auto* g : {&b.seen, &b.proved, &b.said, &b.heard, &b.others}) {
    std::erase_if(*g, [&](const TarnishedBlock::Line& l) {
      return !l.id.empty() && std::ranges::find(note.ids, l.id) != note.ids.end();
    });
  }
  while (shown() + b.reminded.size() > most && drop_lightest(b)) {
  }
  b.cap = kBlock8Cap + kRemindedRoom * static_cast<std::uint32_t>(b.reminded.size());
  while (block_tokens(b) > b.cap) {
    if (shown() > always.size() && drop_lightest(b)) continue;
    if (!b.reminded.empty()) {  // the farthest
      b.reminded.erase(b.reminded.begin());
      continue;
    }
    if (!drop_lightest(b)) break;
  }
  // The farthest, which stand first, may have gone for want of room.
  const auto gone = static_cast<std::ptrdiff_t>(note.ids.size() - b.reminded.size());
  note.ids.erase(note.ids.begin(), note.ids.begin() + gone);
  by.erase(by.begin(), by.begin() + gone);
  for (const RemindedBy way : by) ++note.by[static_cast<std::size_t>(way)];
  note.weighty = shown();
  return note;
}

}  // namespace en::core
