// The memory job's reply, validated in code (memory_job.hpp; MEM §2.3, §2.5, §3.6, §3.7).
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <map>
#include <set>
#include <utility>

#include "en/core/memory_job.hpp"

#include "en/core/light_check.hpp"
#include "en/core/remind.hpp"  // stems_of
#include "reply_text.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;
using namespace reply;

constexpr std::size_t kRawMax = 8192;
constexpr std::size_t kSummaryWords = 120, kSummaryHard = 160, kKeepsakeWords = 25, kKeepsakeCut = 32,
                      kFeelingLeast = 3, kFeelingWords = 32;

// A ref in a job's own numbering (L1, N2, C3), as journals stored before 2026-12-05.
bool job_local(std::string_view r) {
  if (r.size() < 2 || r.size() > 4 || (r[0] != 'L' && r[0] != 'N' && r[0] != 'C')) return false;
  return std::all_of(r.begin() + 1, r.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
}

// The event refs among a keepsake's, sorted: what makes two keepsakes one memory.
std::vector<std::string> event_refs(const std::vector<std::string>& refs) {
  std::vector<std::string> out;
  for (const std::string& r : refs) {
    if (r.rfind("e:", 0) == 0) out.push_back(r);
  }
  std::sort(out.begin(), out.end());
  return out;
}

// Whether two texts, by their words (stems_of), tell the same: more than half of the shorter one's are the other's too.
bool same_told(const std::vector<std::string>& a, const std::vector<std::string>& b) {
  const std::set<std::string_view> x(a.begin(), a.end()), y(b.begin(), b.end());
  if (x.empty() || y.empty()) return x.empty() && y.empty();
  const auto both = std::ranges::count_if(x, [&](std::string_view w) { return y.contains(w); });
  return static_cast<std::size_t>(both) * 2 > std::min(x.size(), y.size());
}

template <std::size_t N>
bool listed(const std::array<std::string_view, N>& list, std::string_view s) {
  return std::find(list.begin(), list.end(), s) != list.end();
}

// What a memory is about, by its words: without the Tarnished, whom nearly every one names, and the words that only
// carry the rest ("holds a fear of", "has told me").
std::set<std::string> matter_of(std::string_view text) {
  static constexpr auto kCarry = std::to_array<std::string_view>(
      {"tarnish", "tarnished", "hold", "held", "feel", "felt", "bear", "said", "say", "told", "tell", "speak", "spoke",
       "mention", "name", "named", "call", "called"});
  std::set<std::string> out;
  for (std::string& w : stems_of(text)) {
    if (!listed(kCarry, w)) out.insert(std::move(w));
  }
  return out;
}

std::size_t shared(const std::set<std::string>& a, const std::set<std::string>& b) {
  return static_cast<std::size_t>(std::ranges::count_if(a, [&](const std::string& w) { return b.contains(w); }));
}

// Whether what an answer writes under a memory's id is that memory still. A small model puts a new one under an old
// one's id, often with that id under "keep" too: a sister in the north went under the cloth somebody wears, a lost
// horse under a fear (the owner's journey, 2026-12-28; WHY§2121). An id left out of "keep" is a change meant, and a
// single matter in common will do ("owes me for the salt", "paid for the salt"); one listed there needs more than half.
bool one_matter(const Keepsake& was, std::string_view text, std::span<const std::string> subjects, bool kept) {
  const std::set<std::string> a = matter_of(was.text), b = matter_of(text);
  const std::size_t both = shared(a, b);
  if (kept) return a.empty() || b.empty() || both * 2 > std::min(a.size(), b.size());
  if (both != 0 || a.empty() || b.empty()) return true;
  std::set<std::string> x, y;
  for (const std::string& s : was.subjects) x.merge(matter_of(s));
  for (const std::string& s : subjects) y.merge(matter_of(s));
  return shared(x, y) != 0;
}

// Whether one memory's text says all that another's does, of the same one who did it and no more denied than there.
// "The Tarnished fears deep water and the sea" says all of "The Tarnished holds a fear of deep water".
bool says_all_of(std::string_view more, std::string_view less) {
  const std::set<std::string> a = matter_of(more), b = matter_of(less);
  if (b.size() < 2 || shared(b, a) != b.size()) return false;
  static constexpr auto kTurns = std::to_array<std::string_view>(
      {"not", "no", "never", "nothing", "nobody", "without", "longer", "by", "to", "from", "before", "after"});
  const auto look = [&](std::string_view text) {  // the first word, and which of those that turn the sense it holds
    std::string first;
    std::set<std::string_view> turns;
    std::string w;
    const std::string t = lower(text) + " ";
    for (std::size_t i = 0; i < t.size(); ++i) {
      if (std::isalpha(static_cast<unsigned char>(t[i])) != 0) {
        w += t[i];
        continue;
      }
      if (w.empty()) continue;
      if (first.empty()) first = w;
      if (const auto it = std::ranges::find(kTurns, w); it != kTurns.end()) turns.insert(*it);
      if (t[i] == '\'' && w.ends_with('n') && i + 1 < t.size() && t[i + 1] == 't') turns.insert("not");
      w.clear();
    }
    return std::pair{first, turns};
  };
  return look(more) == look(less);
}

// Whether `text` tells again what the player's own hand took away or put otherwise (O282): more than half of what it was
// about, and, where it was put otherwise, a word of those that were changed.
bool says_again(const ByHand& hand, std::string_view text) {
  const std::set<std::string> now = matter_of(text);
  return std::ranges::any_of(hand.gone, [&](const ByHand::Gone& g) {
    const std::set<std::string> was = matter_of(g.was), instead = matter_of(g.now);
    if (was.empty() || now.empty() || shared(was, now) * 2 <= std::min(was.size(), now.size())) return false;
    return std::ranges::any_of(was, [&](const std::string& w) { return !instead.contains(w) && now.contains(w); });
  });
}

std::size_t type_rank(std::string_view t) {
  const auto it = std::find(kKeepsakeTypes.begin(), kKeepsakeTypes.end(), t);
  return it == kKeepsakeTypes.end() ? 0 : static_cast<std::size_t>(it - kKeepsakeTypes.begin());
}

std::vector<std::string> sentences(std::string_view s) {
  std::vector<std::string> out;
  std::string cur;
  for (std::size_t i = 0; i < s.size(); ++i) {
    cur.push_back(s[i]);
    const bool end = s[i] == '.' || s[i] == '!' || s[i] == '?';
    if (end && (i + 1 == s.size() || s[i + 1] == ' ')) {
      out.push_back(clean(cur));
      cur.clear();
    }
  }
  if (!clean(cur).empty()) out.push_back(clean(cur));
  return out;
}

std::string joined(const std::vector<std::string>& v) {
  std::string out;
  for (const std::string& s : v) out += (out.empty() ? "" : " ") + s;
  return out;
}

// Words a character may be called that a summary can hardly do without: one of them at a sentence's start names no one.
constexpr std::array<std::string_view, 44> kSmallWords = {
    "a",    "all", "an",  "and", "as",  "at",  "but", "by",   "for",  "from",  "he",   "her",  "here", "his", "i",
    "if",   "in",  "it",  "my",  "no",  "not", "now", "of",   "on",   "once",  "one",  "or",   "our",  "she", "so",
    "some", "that", "the", "their", "then", "there", "they", "this", "to", "we", "when", "will", "with", "you"};

// Whether a text calls someone by the character's name: the whole word as a name is written, with a capital, or just as
// the player wrote it when that has one. A character may be called Hope, Grace or Will: "they rested at a grace" names
// no one.
bool calls_by(std::string_view text, const std::string& name) {
  const std::string t = lower(text), w = lower(name);
  if (w.empty() || w == "i") return false;
  const bool capital = std::any_of(name.begin(), name.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
  const bool letter = std::isalpha(static_cast<unsigned char>(w[0])) != 0;
  const bool small = listed(kSmallWords, w);
  for (std::size_t at = t.find(w); at != std::string::npos; at = t.find(w, at + 1)) {
    const std::size_t end = at + w.size();
    if (at > 0 && std::isalpha(static_cast<unsigned char>(t[at - 1])) != 0) continue;
    if (end < t.size() && std::isalpha(static_cast<unsigned char>(t[end])) != 0) continue;
    const bool written = text[at] >= 'A' && text[at] <= 'Z';
    if (letter && !written && !(capital && text.substr(at, w.size()) == name)) continue;
    if (small) {  // at a sentence's start a capital says nothing of it
      const std::size_t before = text.find_last_not_of(" \"'(", at == 0 ? std::string_view::npos : at - 1);
      if (at == 0 || before == std::string_view::npos || text[before] == '.' || text[before] == '!' ||
          text[before] == '?') {
        continue;
      }
    }
    return true;
  }
  return false;
}

std::string first_word(const std::string& name) { return name.substr(0, name.find_first_of(" ,")); }

double round05(double w) { return std::round(std::clamp(w, 0.0, 1.0) * 20.0) / 20.0; }

// Of the other NPCs the cited lines involve, the one a keepsake is about (MEM §2.3): the only one, else the first its
// text names, by the whole name or its first word, else the first of them; empty when they involve none.
std::string other_of(const std::vector<const JobLine*>& cited, const JobInput& in, std::string_view text) {
  std::vector<const std::pair<std::string, std::string>*> found;
  for (const JobLine* l : cited) {
    for (const std::string& a : l->actors) {
      const auto it = std::find_if(in.others.begin(), in.others.end(),
                                   [&](const auto& o) { return a == "persona:" + o.first; });
      if (it != in.others.end() && std::find(found.begin(), found.end(), &*it) == found.end()) found.push_back(&*it);
    }
  }
  if (found.empty()) return {};
  for (const auto* o : found) {
    if (whole(text, o->second) || whole(text, first_word(o->second))) return o->first;
  }
  return found.front()->first;
}

// The Tarnished's answer to a line the keeper spoke, when it bears out what a keepsake says: the very next line of the
// talk, which agrees or speaks of the same thing, and neither asks nor denies ("Sixty runes, when you have them." "so
// i owe you 60"). What the two agreed on is the Tarnished's word as well, also when the model cites the keeper's line
// alone.
const JobLine* answer_to(const std::vector<const JobLine*>& cited, const JobInput& in, std::string_view text) {
  static constexpr auto kDenials = std::to_array<std::string_view>(
      {"no", "not", "never", "nothing", "nobody", "none", "nope", "nah", "nay", "naw", "cannot", "cant", "dont",
       "didnt", "doesnt", "wont", "wouldnt", "shouldnt", "couldnt", "isnt", "aint", "arent", "wasnt", "werent",
       "havent", "hasnt", "hadnt", "neither", "nor", "but", "false", "lie", "lies", "liar", "wrong", "refuse",
       "robbery"});
  // Said at once or in a few words, they agree; far into a long line they may be about anything.
  static constexpr auto kAgrees = std::to_array<std::string_view>(
      {"agreed", "alright", "aye", "certainly", "deal", "gladly", "k", "ok", "okay", "promise", "sure", "swear",
       "thank", "thanks", "thx", "true", "ty", "ye", "yea", "yeah", "yep", "yes"});
  static constexpr auto kNoMatter = std::to_array<std::string_view>({"bother", "doubt", "problem", "trouble", "worries"});
  static constexpr auto kPays = std::to_array<std::string_view>({"bring", "do", "give", "pay", "repay", "return"});
  const auto agrees = [](const std::vector<std::string>& said) {
    for (std::size_t w = 0; w < said.size(); ++w) {
      if ((w < 2 || said.size() <= 5) && listed(kAgrees, said[w])) return true;
      // "I will", "I'll pay you": not "I will kill you", nor "you will pay for this".
      const bool will = said[w] == "ill" || (said[w] == "will" && w > 0 && (said[w - 1] == "i" || said[w - 1] == "we"));
      if (will && (w + 1 == said.size() || listed(kPays, said[w + 1]))) return true;
    }
    if (said.size() == 1) return said[0] == "done" || said[0] == "good" || said[0] == "fine" || said[0] == "right";
    return (said.size() == 2 || said.size() == 3) &&  // "All right then.", "That's fine."
           (said[0] == "fine" || said[1] == "fine" || said[1] == "right");
  };
  for (std::size_t i = 0; i + 1 < in.lines.size(); ++i) {
    if (std::ranges::find(cited, &in.lines[i]) == cited.end() || !in.lines[i].own) continue;
    const JobLine& next = in.lines[i + 1];
    if (!next.player || next.overheard || next.begins || next.text.find('?') != std::string::npos) continue;
    std::vector<std::string> spoken;
    std::string word;
    std::string answer = lower(next.text) + " ";
    for (std::size_t at = 0; (at = answer.find("\xE2\x80\x99", at)) != std::string::npos;) answer.replace(at, 3, "'");
    for (const char c : answer) {
      if (std::isalpha(static_cast<unsigned char>(c)) != 0) {
        word += c;
      } else if (c != '\'' && !word.empty()) {  // "don't" is one word
        spoken.push_back(std::exchange(word, {}));
      }
    }
    // "No problem, I'll pay": the word of refusal refuses nothing here.
    for (std::size_t w = 0; w + 1 < spoken.size(); ++w) {
      if (spoken[w] != "no" || !listed(kNoMatter, spoken[w + 1])) continue;
      spoken.erase(spoken.begin() + static_cast<std::ptrdiff_t>(w));
    }
    if (std::ranges::any_of(spoken, [](const std::string& w) { return listed(kDenials, w); })) continue;
    if (spoken.size() > 1 && spoken[0] == "keep" && spoken[1] == "your") continue;  // "Keep your lantern."
    const std::vector<std::string> of = stems_of(text), said = stems_of(next.text);
    if (agrees(spoken) ||
        std::ranges::any_of(said, [&](const std::string& w) { return std::ranges::find(of, w) != of.end(); })) {
      return &next;
    }
  }
  return nullptr;
}

// Whether a sight's "he" or "she" is another's, whom the Tarnished met in it: every such word comes after the name of
// an NPC its lines involve ("I saw the Tarnished strike Ada in her own shop"). A told line has no such pardon: "told
// Ada he would come" makes a man of the Tarnished.
bool another_is_meant(const std::vector<const JobLine*>& cited, const JobInput& in, const std::string& text) {
  for (const JobLine* l : cited) {
    for (const auto& [id, name] : in.others) {
      if (std::find(l->actors.begin(), l->actors.end(), "persona:" + id) == l->actors.end()) continue;
      for (const std::string& n : {name, first_word(name)}) {
        const std::size_t at = n.empty() ? std::string::npos : text.find(n);
        if (at != std::string::npos && !gendered(text.substr(0, at))) return true;
      }
    }
  }
  return false;
}

}  // namespace

const char* to_string(JobFailure f) noexcept {
  switch (f) {
    case JobFailure::None:
      return "none";
    case JobFailure::Empty:
      return "empty";
    case JobFailure::Parse:
      return "parse";
    case JobFailure::Truncated:
      return "truncated";
    case JobFailure::Summary:
      return "summary";
    case JobFailure::Provider:
      return "provider";
    case JobFailure::Name:
      return "name";
  }
  return "parse";
}

JobFailure failure_of(proto::ErrorClass e) noexcept {
  if (e == proto::ErrorClass::Truncated) return JobFailure::Truncated;
  return e == proto::ErrorClass::Empty ? JobFailure::Empty : JobFailure::Provider;
}

std::string_view retry_reminder(JobFailure f) noexcept {
  switch (f) {
    case JobFailure::Summary:
      return "Keep the summary to at most 120 words, and keep what the journal already holds.";
    case JobFailure::Truncated:
      return "Answer shorter: list unchanged keepsakes in \"keep\" by their id instead of writing them out.";
    case JobFailure::Name:
      return "The summary calls the Tarnished by a name. If they gave it themselves, put it in \"told_name\"; if not, "
             "write no name for them.";
    case JobFailure::Empty:
    case JobFailure::Parse:
      return "Return only the JSON object, with exactly these keys.";
    case JobFailure::None:
    case JobFailure::Provider:
      return {};
  }
  return {};
}

proto::Expected<Validated, JobFailure> validate_reply(std::string_view text, std::string_view finish,
                                                      const JobInput& in, const ValidateCtx& ctx) {
  // 1. Parse.
  if (finish == "length") return proto::Unexpected{JobFailure::Truncated};
  if (text.empty()) return proto::Unexpected{JobFailure::Empty};
  if (text.size() > kRawMax) return proto::Unexpected{JobFailure::Truncated};
  const Hygiene hygiene{ctx.light, &ctx.banned, &ctx.aliases};
  const std::optional<json> parsed = parse(text);
  if (!parsed || depth(*parsed) > 6) return proto::Unexpected{JobFailure::Parse};
  const json& o = *parsed;
  for (const char* k : {"summary", "keep", "keepsakes", "told_name", "disposition_delta"}) {
    if (!o.contains(k)) return proto::Unexpected{JobFailure::Parse};
  }
  if (!o["summary"].is_string() || !o["keep"].is_array() || !o["keepsakes"].is_array()) {
    return proto::Unexpected{JobFailure::Parse};
  }
  Validated v;
  for (auto it = o.begin(); it != o.end(); ++it) {
    if (it.key() != "summary" && it.key() != "keep" && it.key() != "keepsakes" && it.key() != "told_name" &&
        it.key() != "disposition_delta" && it.key() != "feeling" && it.key() != "over") {
      ++v.unknown_keys;
    }
  }
  const Journal old = in.journal.value_or(Journal{});
  Journal& j = v.journal;
  j = old;
  j.version = old.version + 1;
  j.upto_event = in.upto;
  j.as_of_pt = std::max(old.as_of_pt, in.as_of_pt);
  // 2-5. The summary: cleaned, its unfit sentences out, within 120 words.
  std::vector<std::string> kept;
  const std::vector<std::string> all = sentences(o["summary"].get<std::string>());
  for (const std::string& s : all) {
    std::vector<std::string> caught;
    if (unfit(s, hygiene, caught)) {
      ++v.dropped;
      if (!caught.empty()) v.light.push_back(light_catch(caught));
      continue;
    }
    kept.push_back(s);
  }
  std::size_t total = words(joined(kept));
  if (total > kSummaryHard) return proto::Unexpected{JobFailure::Summary};
  while (total > kSummaryWords && !kept.empty()) {
    kept.pop_back();
    total = words(joined(kept));
  }
  if (!old.summary.empty() && (kept.empty() || (all.size() > 0 && v.dropped * 2 > all.size()))) {
    return proto::Unexpected{JobFailure::Summary};
  }
  j.summary = joined(kept);
  // 6. Keepsakes.
  std::map<std::string, const JobLine*> refs;
  for (const auto* group : {&in.lines, &in.notes, &in.context}) {
    for (const JobLine& l : *group) refs[l.id] = &l;
  }
  std::set<std::string> offered;
  for (const CheckOffer& c : in.checks) offered.insert(c.key);
  std::uint32_t next = std::max(old.next_keepsake, 1u);
  // What the job showed, on the short list and beyond it.
  std::vector<Keepsake> known = old.keepsakes;
  for (const Keepsake& k : in.older) {
    if (std::ranges::find(known, k.id, &Keepsake::id) == known.end()) known.push_back(k);
  }
  for (const Keepsake& k : known) {
    std::uint32_t n = 0;  // "k12"'s number; an id of another form takes none
    if (k.id.size() > 1) (void)std::from_chars(k.id.data() + 1, k.id.data() + k.id.size(), n);
    if (n < 1'000'000'000) next = std::max(next, n + 1);
  }
  std::vector<Keepsake> out;
  for (const json& id : o["keep"]) {
    if (!id.is_string()) continue;
    const auto it = std::ranges::find(known, id.get<std::string>(), &Keepsake::id);
    if (it != known.end() &&
        std::none_of(out.begin(), out.end(), [&](const Keepsake& k) { return k.id == it->id; })) {
      out.push_back(*it);
    }
  }
  std::uint32_t fresh = 0;
  bool name_claimed = false;
  // Of each new keepsake taken (MEM §2.3): the event refs it cites, and its words.
  std::vector<std::pair<std::vector<std::string>, std::vector<std::string>>> moments;
  for (const json& item : o["keepsakes"]) {
    if (!item.is_object() || !item.contains("text") || !item["text"].is_string()) continue;
    Keepsake k;
    const Keepsake* before = nullptr;
    if (item.contains("id") && item["id"].is_string()) {
      const auto it = std::ranges::find(known, item["id"].get<std::string>(), &Keepsake::id);
      if (it != known.end()) before = &*it;
    }
    std::string t = clean(item["text"].get<std::string>());
    if (words(t) > kKeepsakeCut || t.empty()) {
      ++v.dropped;
      continue;
    }
    if (words(t) > kKeepsakeWords) {  // cut at the last clause boundary within 25 words
      const std::size_t comma = t.rfind(',', t.size() / 2 + t.size() / 4);
      if (comma == std::string::npos) {
        ++v.dropped;
        continue;
      }
      t = t.substr(0, comma) + ".";
    }
    std::vector<std::string> caught;
    if (unfit(t, hygiene, caught)) {
      ++v.dropped;
      if (!caught.empty()) v.light.push_back(light_catch(caught));
      continue;
    }
    k.text = t;
    const std::string basis = text_of(item, "basis", "said").value_or("?");  // of another kind: no word of the list
    const std::string about = text_of(item, "about", "tarnished").value_or("?");
    if ((basis != "said" && basis != "seen" && basis != "heard") ||
        (about != "tarnished" && about != "self" && about != "world" && about != "other")) {
      ++v.dropped;
      continue;
    }
    // An id stays with its matter: what is about something else is a memory of its own, and the old one stays.
    if (before != nullptr) {
      std::vector<std::string> subjects;
      if (item.contains("subjects") && item["subjects"].is_array()) {
        for (const json& s : item["subjects"]) {
          if (s.is_string()) subjects.push_back(s.get<std::string>());
        }
      }
      const bool kept = std::ranges::any_of(o["keep"], [&](const json& id) { return id == json(before->id); });
      if (!one_matter(*before, t, subjects, kept)) {
        if (std::ranges::find(out, before->id, &Keepsake::id) == out.end()) out.push_back(*before);
        before = nullptr;
        ++v.other_matter;
      }
    }
    const auto stays = [&](const Keepsake* x) {
      return x != nullptr && std::ranges::find(in.by_hand.stays, x->id) != in.by_hand.stays.end();
    };
    // Refs and basis (MEM §2.5).
    std::vector<const JobLine*> cited;
    if (item.contains("refs") && item["refs"].is_array()) {
      for (const json& r : item["refs"]) {
        if (!r.is_string()) continue;
        const auto it = refs.find(r.get<std::string>());
        if (it != refs.end()) {
          cited.push_back(it->second);
          // Stored by the id that holds across jobs (MEM §2.3), never the job's own L, N or C number.
          const std::string& ref = it->second->ref.empty() ? it->first : it->second->ref;
          if (std::find(k.refs.begin(), k.refs.end(), ref) == k.refs.end()) k.refs.push_back(ref);
        }
      }
    }
    if (before == nullptr && about == "tarnished" && !cited.empty() &&
        std::ranges::all_of(cited, [](const JobLine* l) { return l->own; })) {
      if (const JobLine* answer = answer_to(cited, in, t); answer != nullptr) {
        cited.push_back(answer);
        k.refs.push_back(answer->ref.empty() ? answer->id : answer->ref);
      }
    }
    // And what is remembered already is no second memory: a new one that says all of an old one, and more, changes it;
    // one that says less than an old one leaves nothing. Of the talk alone: two deeds alike are two.
    if (before == nullptr && about == "tarnished" && !cited.empty() &&
        std::ranges::all_of(cited, [](const JobLine* l) { return l->kind == JobLine::Kind::Talk && !l->exchange; })) {
      const auto untouched = [&](const Keepsake& x) {
        const auto it = std::ranges::find(out, x.id, &Keepsake::id);
        return x.about == "tarnished" && (it == out.end() || *it == x);
      };
      const auto more = std::ranges::find_if(
          known, [&](const Keepsake& x) { return untouched(x) && says_all_of(t, x.text); });
      if (more != known.end()) {
        before = &*more;
      } else if (const auto less = std::ranges::find_if(
                     known, [&](const Keepsake& x) { return untouched(x) && says_all_of(x.text, t); });
                 less != known.end()) {
        if (std::ranges::find(out, less->id, &Keepsake::id) == out.end()) out.push_back(*less);
        ++v.known_already;
        continue;
      }
    }
    // What the player set right by hand after all of these lines were said stays so: they may say the old yet.
    if (std::ranges::none_of(cited, [&](const JobLine* l) { return l->event > in.by_hand.upto; }) &&
        (stays(before) || says_again(in.by_hand, t))) {
      if (before != nullptr && std::ranges::find(out, before->id, &Keepsake::id) == out.end()) out.push_back(*before);
      ++v.by_hand;
      continue;
    }
    if (before != nullptr) {
      for (const std::string& r : before->refs) {
        if (job_local(r)) continue;  // a journal from before 2026-12-05: that job's numbering, which names nothing now
        if (std::find(k.refs.begin(), k.refs.end(), r) == k.refs.end()) k.refs.push_back(r);
      }
    }
    if (before == nullptr && cited.empty()) {
      ++v.dropped;
      continue;
    }
    // What another NPC said (MEM §2.5): a talk between NPCs, which the keeper heard or was in.
    const bool cites_other = std::any_of(cited.begin(), cited.end(), [](const JobLine* l) { return l->exchange; });
    const bool cites_player =
        std::any_of(cited.begin(), cited.end(), [](const JobLine* l) { return l->player || l->overheard; });
    const bool cites_seen = std::any_of(cited.begin(), cited.end(), [&](const JobLine* l) {
      return (l->kind == JobLine::Kind::Note && l->seen && !l->overheard) || l->just_now ||
             (about == "self" && (l->own || l->took_part));
    });
    const bool only_own =
        !cited.empty() && std::all_of(cited.begin(), cited.end(), [](const JobLine* l) { return l->own; });
    using Basis = Keepsake::Basis;
    // Another's word, whatever the model wrote, when a talk between NPCs is all it cites; beside a line of the
    // Tarnished's, only as the model has it.
    const bool word = cites_other && (!cites_player || basis == "heard");
    if (basis == "seen") {
      k.basis = cites_seen ? Basis::Seen : word ? Basis::Heard : Basis::Said;
      if (!cites_seen && !cites_player && !cites_other && before == nullptr) {
        ++v.dropped;
        continue;
      }
    } else {
      const bool saw = only_own || (basis == "heard" && cites_seen && !cites_other && !cites_player);
      k.basis = saw ? Basis::Seen : word ? Basis::Heard : Basis::Said;
    }
    // A word is never made a sight; and a rewrite that cites nothing new stays what it was.
    if (before != nullptr && (before->basis != Basis::Seen || cited.empty())) k.basis = before->basis;
    // Whom it is about. Another NPC is named by code, from what it cites (MEM §2.3): the one the lines involve, or of
    // several the one its text names. Another's news of the world is about the one who told it (O34: a heard line
    // spreads none). With no NPC to name, it is about the Tarnished, whose talk it then comes from.
    k.about = about;
    if (about == "other" || (about == "world" && k.basis == Basis::Heard)) {
      const std::string who = other_of(cited, in, t);
      k.about = !who.empty() ? "npc:" + who
                : before != nullptr && !about_npc(*before).empty() ? before->about
                                                                   : std::string("tarnished");
    }
    if (k.about == "tarnished" && gendered(t) &&
        !(k.basis == Basis::Seen && another_is_meant(cited, in, t))) {
      ++v.dropped;
      continue;
    }
    if (about == "world" && !cited.empty() &&
        std::all_of(cited.begin(), cited.end(), [](const JobLine* l) { return l->world; })) {
      ++v.kept_by_world;
      continue;
    }
    if (item.contains("check_key") && item["check_key"].is_string() && k.basis == Keepsake::Basis::Said) {
      const std::string key = item["check_key"].get<std::string>();
      if (key == "name") {
        name_claimed = true;
        continue;  // folded into told_name (step 8)
      }
      if (offered.contains(key)) k.check_key = key;
    }
    // The model's two fields, from their closed lists (MEM §2.3, §3.6 step 6): a feeling off the list becomes calm, a
    // tag off it or past the second is removed, each counted; a rewrite that gives none keeps the ones it had.
    if (const std::string e = text_of(item, "emotion").value_or(""); listed(kKeepsakeEmotions, e)) {
      k.emotion = e;
    } else if (!item.contains("emotion") && before != nullptr && !before->emotion.empty()) {
      k.emotion = before->emotion;
    } else {
      k.emotion = "calm";
      ++v.off_list;
    }
    if (item.contains("tags") && item["tags"].is_array()) {
      for (const json& t : item["tags"]) {
        const std::string tag = t.is_string() ? t.get<std::string>() : std::string();
        if (std::find(k.tags.begin(), k.tags.end(), tag) != k.tags.end()) continue;  // the same tag twice
        if (listed(kKeepsakeTags, tag) && k.tags.size() < kKeepsakeTagsMax) {
          k.tags.push_back(tag);
        } else {
          ++v.off_list;
        }
      }
    } else if (before != nullptr) {
      k.tags = before->tags;
    }
    // What it is about, in the model's words (O283): what a line finds it again by, beside its text.
    if (item.contains("subjects") && item["subjects"].is_array()) {
      for (const json& given : item["subjects"]) {
        if (!given.is_string() || k.subjects.size() == kSubjectsMax) continue;
        std::string s = clean(given.get<std::string>());
        while (!s.empty() && (s.back() == '.' || s.back() == ',')) s.pop_back();
        std::vector<std::string> bad;
        if (s.size() < 2 || s.size() > kSubjectBytes || unfit(s, hygiene, bad)) continue;
        const std::string same = lower(s);
        if (std::ranges::none_of(k.subjects, [&](const std::string& x) { return lower(x) == same; })) {
          k.subjects.push_back(std::move(s));
        }
      }
    } else if (before != nullptr) {
      k.subjects = before->subjects;
    }
    // Code's four, from the lines it cites (MEM §2.3; O202): the strongest kind, every actor, the newest event's place
    // and every subject key; a rewritten keepsake keeps what it had, since its earlier evidence is not in this job.
    if (before != nullptr) {
      k.type = before->type;
      k.actors = before->actors;
      k.place = before->place;
      k.keys = before->keys;
    }
    proto::EventId newest = 0;
    for (const JobLine* l : cited) {
      if (type_rank(l->type) > type_rank(k.type)) k.type = l->type;
      for (const std::string& a : l->actors) {
        if (std::find(k.actors.begin(), k.actors.end(), a) == k.actors.end()) k.actors.push_back(a);
      }
      for (const std::string& key : l->keys) {
        if (std::find(k.keys.begin(), k.keys.end(), key) == k.keys.end()) k.keys.push_back(key);
      }
      if (l->place && l->event >= newest) {
        k.place = l->place;
        newest = l->event;
      }
    }
    // One memory per witness and moment (MEM §2.3, §3.6 step 6): a new keepsake citing the very events another new
    // one of this answer cites is the same memory. A talk between NPCs is one note of several lines, so there it is one
    // memory for each it is about.
    std::vector<std::string> mine = before == nullptr ? event_refs(k.refs) : std::vector<std::string>();
    if (cites_other && !mine.empty()) mine.push_back(k.about);
    // One line of the talk may tell of two things, a horse and a sword: what cites nothing but the talk's own lines is
    // the same memory only when it says the same.
    const bool talk = std::all_of(cited.begin(), cited.end(), [](const JobLine* l) {
      return l->kind == JobLine::Kind::Talk && !l->exchange;
    });
    const std::vector<std::string> said = stems_of(k.text);
    if (!mine.empty() && std::ranges::any_of(moments, [&](const auto& m) {
          return m.first == mine && (!talk || same_told(m.second, said));
        })) {
      ++v.same_moment;
      continue;
    }
    // The weight as one of four words; the one the job showed for a keepsake leaves it as it was. A number, which the
    // job took before, is read still.
    const auto weighed = [&]() -> double {
      const auto it = item.find("weight");
      if (it != item.end() && it->is_number()) return it->get<double>();
      const std::string word = it != item.end() && it->is_string() ? it->get<std::string>() : std::string();
      if (before != nullptr && (word.empty() || word == weight_word(before->weight))) return before->weight;
      return weight_of(word).value_or(0.5);
    };
    const double w = weighed();
    if (before != nullptr) {
      k.id = before->id;
      k.weight = round05(std::clamp(w, before->weight - 0.2, before->weight + 0.2));
      k.since_pt = before->since_pt;
      k.check_key = k.check_key ? k.check_key : before->check_key;
      std::erase_if(out, [&](const Keepsake& x) { return x.id == k.id; });
    } else {
      if (fresh >= 5) continue;  // at most 5 new per job (3 until O283)
      ++fresh;
      if (!mine.empty()) moments.emplace_back(std::move(mine), said);
      k.id = "k" + std::to_string(next++);
      // What was done weighs more than what was said, but only the answer itself says "never forgotten".
      const bool done = k.type == "deed" || k.type == "death";
      k.weight = round05(done && w < 0.7 ? std::min(w + 0.1, 0.65) : std::min(w, 0.9));
      k.since_pt = j.as_of_pt;
    }
    k.updated_pt = j.as_of_pt;
    out.push_back(std::move(k));
  }
  // What the answer says is over, and nothing the persona never forgets nor what the answer changed just now.
  if (o.contains("over") && o["over"].is_array()) {
    for (const json& given : o["over"]) {
      if (!given.is_string()) continue;
      const std::string id = given.get<std::string>();
      const auto was = std::ranges::find(known, id, &Keepsake::id);
      if (was == known.end() || was->weight >= kNeverForgotten - 1e-9) continue;
      if (std::ranges::find(in.by_hand.stays, id) != in.by_hand.stays.end()) continue;
      const auto it = std::ranges::find(out, id, &Keepsake::id);
      if (it != out.end() && std::ranges::find(known, *it) == known.end()) continue;
      if (it != out.end()) out.erase(it);
      if (std::ranges::find(v.over, id) == v.over.end()) v.over.push_back(id);
    }
  }
  // The protected keepsake survives (MEM §2.3), then eviction: one that has no room on the short list is kept beyond it.
  if (const auto prot = protected_keepsake(old)) {
    const Keepsake& p = old.keepsakes[*prot];
    if (std::none_of(out.begin(), out.end(), [&](const Keepsake& k) { return k.id == p.id; })) out.push_back(p);
  }
  Journal probe = j;
  probe.keepsakes = out;
  const auto keep_id = protected_keepsake(probe);
  const std::string protected_id = keep_id ? out[*keep_id].id : std::string();
  // The lightest of those `of` holds for goes until `cap` of them are left, the longer unchanged first on a tie.
  const auto evict = [&](std::size_t cap, const auto& of) {
    for (;;) {
      auto victim = out.end();
      std::size_t n = 0;
      for (auto it = out.begin(); it != out.end(); ++it) {
        if (!of(*it)) continue;
        ++n;
        if (it->id == protected_id) continue;
        if (victim == out.end() || it->weight < victim->weight ||
            (it->weight == victim->weight && it->updated_pt < victim->updated_pt)) {
          victim = it;
        }
      }
      if (n <= cap || victim == out.end()) return;
      if (std::ranges::find(known, *victim) == known.end()) v.beyond.push_back(*victim);
      out.erase(victim);
    }
  };
  // Those about other NPCs have a room of their own (MEM §2.3), so neither crowds the other out: fourteen in all, which
  // the file takes since migration 0006.
  std::set<std::string> people;
  for (const Keepsake& k : out) {
    if (!about_npc(k).empty()) people.insert(k.about);
  }
  for (const std::string& who : people) evict(kOthersEach, [&](const Keepsake& k) { return k.about == who; });
  evict(kOthersMax, [](const Keepsake& k) { return !about_npc(k).empty(); });
  evict(8, [](const Keepsake& k) { return about_npc(k).empty(); });
  j.keepsakes = std::move(out);
  j.next_keepsake = v.next_keepsake = next;
  // 7. Promotion: each check key as it stands now.
  for (const auto* of : {&j.keepsakes, &v.beyond}) {
    for (const Keepsake& k : *of) {
      if (k.check_key && ctx.proved && ctx.proved(*k.check_key)) {
        v.verified.push_back(proto::FactRow{"verified:" + *k.check_key, "1", std::nullopt, ctx.now});
      }
    }
  }
  // 8. told_name: a name the Tarnished said in the persona's hearing.
  if (o["told_name"].is_string()) {
    const std::string n = clean(o["told_name"].get<std::string>());
    // Sixteen letters, as the game's own box takes them, not bytes: "Александр" is nine.
    const auto letters = std::count_if(n.begin(), n.end(),
                                       [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
    const bool shape = !n.empty() && letters <= 16 && std::all_of(n.begin(), n.end(), [](char c) {
      return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == ' ' || c == '\'' || c == '-' ||
             static_cast<unsigned char>(c) >= 0x80;
    });
    // One set right or taken away by hand gives way only to a name told after it.
    const bool set = std::ranges::find(in.by_hand.stays, proto::db::kNameItem) != in.by_hand.stays.end();
    const auto says = [&](const JobLine& l) {
      return l.player && whole(l.text, n) && (!set || l.event > in.by_hand.upto);
    };
    const bool said =
        std::any_of(in.lines.begin(), in.lines.end(), says) ||
        std::any_of(in.notes.begin(), in.notes.end(), [&](const JobLine& l) { return l.overheard && says(l); });
    // "null" or "none" written as text is no name, though the Tarnished may well have said "none".
    const bool named = lower(n) != "tarnished" && lower(n) != "null" && lower(n) != "none";
    if (shape && said && named && !(ctx.banned && ctx.banned(n))) {
      // Told once, it stays told: hearing it given to another later makes no hearsay of it.
      const bool told = j.told_name && !j.told_name_heard && lower(*j.told_name) == lower(n);
      j.told_name = n;
      j.told_name_verified = !ctx.character.empty() && lower(n) == lower(ctx.character);
      j.told_name_heard = !told;
    }
  }
  // A name only heard becomes told once the Tarnished gives it to the persona itself, whatever the reply says of it.
  if (j.told_name && j.told_name_heard) {
    j.told_name_heard = !std::any_of(in.lines.begin(), in.lines.end(),
                                     [&](const JobLine& l) { return l.player && whole(l.text, *j.told_name); });
  }
  (void)name_claimed;
  // Without a told name, the character's name never reaches a prompt through the journal (NPC §11).
  if (!j.told_name && !ctx.character.empty()) {
    std::vector<std::string> safe;
    for (const std::string& s : sentences(j.summary)) {
      if (calls_by(s, ctx.character)) {
        ++v.dropped;
      } else {
        safe.push_back(s);
      }
    }
    // As step 5's: an answer that loses its summary here never wipes the journal; the next is asked for the name.
    const bool lost = safe.empty() && !j.summary.empty();
    if (lost || (!old.summary.empty() && safe.size() < kept.size() && safe.size() * 2 < all.size())) {
      return proto::Unexpected{JobFailure::Name};
    }
    j.summary = joined(safe);
    for (auto* of : {&j.keepsakes, &v.beyond}) {
      std::erase_if(*of, [&](const Keepsake& k) { return calls_by(k.text, ctx.character); });
      for (Keepsake& k : *of) {
        std::erase_if(k.subjects, [&](const std::string& s) { return calls_by(s, ctx.character); });
      }
    }
  }
  // 9. Disposition: one step at most, clamped.
  std::int64_t delta = number_of(o, "disposition_delta", std::int64_t{0});
  if (delta < -1 || delta > 1) delta = 0;
  j.disposition = static_cast<std::int8_t>(std::clamp(old.disposition + static_cast<int>(delta), -2, 2));
  // What the talk left it feeling (MEM §2.4): one clean sentence, or nothing. A job with no word of the Tarnished's in
  // it (a talk of others, a sight) leaves what the last talk left, unless it says otherwise.
  const std::string felt = text_of(o, "feeling").value_or("");
  if (words(felt) < kFeelingLeast) {  // nothing, also as the text "null" or "None.", and the example's own "..."
    if (!in.lines.empty()) j.feeling.clear();
  } else {
    std::vector<std::string> caught;
    const bool bad = unfit(felt, hygiene, caught) || words(felt) > kFeelingWords ||
                     (!j.told_name && !ctx.character.empty() && calls_by(felt, ctx.character));
    if (!caught.empty()) v.light.push_back(light_catch(caught));
    if (bad) ++v.dropped;
    j.feeling = bad ? std::string() : felt;
  }
  return v;
}

}  // namespace en::core
