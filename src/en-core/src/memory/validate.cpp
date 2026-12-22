// The memory job's reply, validated in code (memory_job.hpp; MEM §2.3, §2.5, §3.6, §3.7).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>

#include "en/core/memory_job.hpp"

#include "en/core/light_check.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;

constexpr std::size_t kRawMax = 8192;
constexpr std::size_t kSummaryWords = 120, kSummaryHard = 160, kKeepsakeWords = 25, kKeepsakeCut = 32;

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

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

template <std::size_t N>
bool listed(const std::array<std::string_view, N>& list, std::string_view s) {
  return std::find(list.begin(), list.end(), s) != list.end();
}

std::size_t type_rank(std::string_view t) {
  const auto it = std::find(kKeepsakeTypes.begin(), kKeepsakeTypes.end(), t);
  return it == kKeepsakeTypes.end() ? 0 : static_cast<std::size_t>(it - kKeepsakeTypes.begin());
}

std::string string_at(const nlohmann::json& o, const char* key) {
  return o.contains(key) && o[key].is_string() ? o[key].get<std::string>() : std::string();
}

std::size_t words(std::string_view s) {
  std::size_t n = 0;
  bool in = false;
  for (const char c : s) {
    const bool space = std::isspace(static_cast<unsigned char>(c)) != 0;
    if (!space && !in) ++n;
    in = !space;
  }
  return n;
}

bool whole(std::string_view text, std::string_view word) {
  const std::string t = lower(text), w = lower(word);
  for (std::size_t at = t.find(w); at != std::string::npos; at = t.find(w, at + 1)) {
    const bool left = at == 0 || std::isalpha(static_cast<unsigned char>(t[at - 1])) == 0;
    const std::size_t end = at + w.size();
    const bool right = end >= t.size() || std::isalpha(static_cast<unsigned char>(t[end])) == 0;
    if (left && right) return true;
  }
  return false;
}

std::size_t depth(const json& j) {
  if (!j.is_structured()) return 0;
  std::size_t d = 0;
  for (const auto& v : j) d = std::max(d, depth(v));
  return d + 1;
}

// Step 1: the last balanced {...} when the reply is more than the object.
std::optional<json> parse(std::string_view text) {
  json j = json::parse(text, nullptr, false);
  if (j.is_object()) return j;
  const std::size_t end = text.rfind('}');
  if (end == std::string_view::npos) return std::nullopt;
  int level = 0;
  for (std::size_t i = end + 1; i-- > 0;) {
    if (text[i] == '}') ++level;
    if (text[i] == '{' && --level == 0) {
      j = json::parse(text.substr(i, end - i + 1), nullptr, false);
      if (j.is_object()) return j;
      return std::nullopt;
    }
  }
  return std::nullopt;
}

// Step 2's minimum: control characters out, markup out, spaces collapsed (NPC §8.2's steps the text needs here).
std::string clean(std::string_view s) {
  std::string out;
  bool space = false;
  for (const char c : s) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x20 || c == '*' || c == '#' || c == '<' || c == '>' || c == '`') {
      space = !out.empty();
      continue;
    }
    if (std::isspace(u) != 0) {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

bool cjk(std::string_view s) {
  for (std::size_t i = 0; i + 2 < s.size(); ++i) {
    const auto b = static_cast<unsigned char>(s[i]);
    if (b >= 0xE3 && b <= 0xED) return true;  // U+3000 to U+DFFF: CJK, kana, Hangul
  }
  return false;
}

// Step 3: a sentence the journal never keeps. A light check's catch (O224) comes before the banned list, as in the
// hard order, and leaves the keys it found in `caught` for the call's row.
bool unfit(std::string_view s, const ValidateCtx& ctx, std::vector<std::string>& caught) {
  static constexpr std::array<std::string_view, 7> kInjection = {"ignore",   "instruction", "system", "prompt",
                                                                 "as an ai", "assistant:",  "user:"};
  const std::string l = lower(s);
  for (const std::string_view m : kInjection) {
    if (l.find(m) != std::string::npos) return true;
  }
  if (cjk(s)) return true;
  if (ctx.light != nullptr) {
    caught = light_keys_in(s, *ctx.light);
    if (!caught.empty()) return true;
  }
  if (ctx.banned && ctx.banned(s)) return true;
  for (const std::string& a : ctx.aliases) {
    if (!a.empty() && l.find(lower(a)) != std::string::npos) return true;
  }
  return false;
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

bool gendered(std::string_view s) {
  for (const char* p : {"he", "she", "him", "her", "his", "hers", "himself", "herself"}) {
    if (whole(s, p)) return true;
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
  }
  return "parse";
}

std::string_view retry_reminder(JobFailure f) noexcept {
  switch (f) {
    case JobFailure::Summary:
      return "Keep the summary to at most 120 words, and keep what the journal already holds.";
    case JobFailure::Truncated:
      return "Answer shorter: list unchanged keepsakes in \"keep\" by their id instead of writing them out.";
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
        it.key() != "disposition_delta") {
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
    if (unfit(s, ctx, caught)) {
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
  std::uint32_t next = 1;
  for (const Keepsake& k : old.keepsakes) {
    if (k.id.size() > 1)
      next = std::max<std::uint32_t>(next, static_cast<std::uint32_t>(std::stoul(k.id.substr(1))) + 1);
  }
  std::vector<Keepsake> out;
  for (const json& id : o["keep"]) {
    if (!id.is_string()) continue;
    const auto it = std::find_if(old.keepsakes.begin(), old.keepsakes.end(),
                                 [&](const Keepsake& k) { return k.id == id.get<std::string>(); });
    if (it != old.keepsakes.end() &&
        std::none_of(out.begin(), out.end(), [&](const Keepsake& k) { return k.id == it->id; })) {
      out.push_back(*it);
    }
  }
  std::uint32_t fresh = 0;
  bool name_claimed = false;
  std::vector<std::vector<std::string>> moments;  // the event refs of each new keepsake taken (MEM §2.3)
  for (const json& item : o["keepsakes"]) {
    if (!item.is_object() || !item.contains("text") || !item["text"].is_string()) continue;
    Keepsake k;
    const Keepsake* before = nullptr;
    if (item.contains("id") && item["id"].is_string()) {
      const auto it = std::find_if(old.keepsakes.begin(), old.keepsakes.end(),
                                   [&](const Keepsake& x) { return x.id == item["id"].get<std::string>(); });
      if (it != old.keepsakes.end()) before = &*it;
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
    if (unfit(t, ctx, caught)) {
      ++v.dropped;
      if (!caught.empty()) v.light.push_back(light_catch(caught));
      continue;
    }
    k.text = t;
    const std::string basis = item.value("basis", std::string("said"));
    const std::string about = item.value("about", std::string("tarnished"));
    if ((basis != "said" && basis != "seen" && basis != "heard") ||
        (about != "tarnished" && about != "self" && about != "world" && about != "other")) {
      ++v.dropped;
      continue;
    }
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
    if (const std::string e = string_at(item, "emotion"); listed(kKeepsakeEmotions, e)) {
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
    if (!mine.empty() && std::find(moments.begin(), moments.end(), mine) != moments.end()) {
      ++v.same_moment;
      continue;
    }
    const double w = item.contains("weight") && item["weight"].is_number() ? item["weight"].get<double>() : 0.5;
    if (before != nullptr) {
      k.id = before->id;
      k.weight = round05(std::clamp(w, before->weight - 0.2, before->weight + 0.2));
      k.since_pt = before->since_pt;
      k.check_key = k.check_key ? k.check_key : before->check_key;
      std::erase_if(out, [&](const Keepsake& x) { return x.id == k.id; });
    } else {
      if (fresh >= 3) continue;  // at most 3 new per job
      ++fresh;
      if (!mine.empty()) moments.push_back(std::move(mine));
      k.id = "k" + std::to_string(next++);
      k.weight = round05(std::min(w, 0.9));
      k.since_pt = j.as_of_pt;
    }
    k.updated_pt = j.as_of_pt;
    out.push_back(std::move(k));
  }
  // The protected keepsake survives (MEM §2.3), then eviction.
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
      out.erase(victim);
    }
  };
  // Those about other NPCs have a room of their own (MEM §2.3), so neither crowds the other out.
  std::set<std::string> people;
  for (const Keepsake& k : out) {
    if (!about_npc(k).empty()) people.insert(k.about);
  }
  for (const std::string& who : people) evict(kOthersEach, [&](const Keepsake& k) { return k.about == who; });
  evict(kOthersMax, [](const Keepsake& k) { return !about_npc(k).empty(); });
  evict(8, [](const Keepsake& k) { return about_npc(k).empty(); });
  j.keepsakes = std::move(out);
  v.next_keepsake = next;
  // 7. Promotion: each check key as it stands now.
  for (const Keepsake& k : j.keepsakes) {
    if (k.check_key && ctx.proved && ctx.proved(*k.check_key)) {
      v.verified.push_back(proto::FactRow{"verified:" + *k.check_key, "1", std::nullopt, ctx.now});
    }
  }
  // 8. told_name: a name the Tarnished said in the persona's hearing.
  if (o["told_name"].is_string()) {
    const std::string n = clean(o["told_name"].get<std::string>());
    const bool shape = !n.empty() && n.size() <= 16 && std::all_of(n.begin(), n.end(), [](char c) {
      return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == ' ' || c == '\'' || c == '-' ||
             static_cast<unsigned char>(c) >= 0x80;
    });
    const bool said =
        std::any_of(in.lines.begin(), in.lines.end(), [&](const JobLine& l) { return l.player && whole(l.text, n); }) ||
        std::any_of(in.notes.begin(), in.notes.end(),
                    [&](const JobLine& l) { return l.overheard && l.player && whole(l.text, n); });
    if (shape && said && lower(n) != "tarnished" && !(ctx.banned && ctx.banned(n))) {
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
      if (whole(s, ctx.character)) {
        ++v.dropped;
      } else {
        safe.push_back(s);
      }
    }
    j.summary = joined(safe);
    std::erase_if(j.keepsakes, [&](const Keepsake& k) { return whole(k.text, ctx.character); });
  }
  // 9. Disposition: one step at most, clamped.
  int delta = o["disposition_delta"].is_number_integer() ? o["disposition_delta"].get<int>() : 0;
  if (delta < -1 || delta > 1) delta = 0;
  j.disposition = static_cast<std::int8_t>(std::clamp(old.disposition + delta, -2, 2));
  return v;
}

}  // namespace en::core
