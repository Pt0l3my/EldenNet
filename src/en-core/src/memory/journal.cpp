// The journal's form and block 8 (memory.hpp; MEM §2.2, §2.3, §2.4, §4.3, §4.4).
#include <algorithm>
#include <charconv>
#include <cmath>
#include <nlohmann/json.hpp>

#include "en/core/facts.hpp"
#include "en/core/memory.hpp"
#include "keepsake_json.hpp"
#include "reply_text.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;

constexpr proto::Pt kHour = 3600000;
constexpr proto::Pt kShortWhile = 600000;  // "only a short while ago": within 10 min of play

std::optional<std::int64_t> num(const proto::PersonaFacts* f, std::string_view key) {
  return f != nullptr ? fact_number(*f, key) : std::nullopt;
}

bool verified(const proto::PersonaFacts* f, const std::string& check_key, const BlockNow& now) {
  if (now.proved) return now.proved(check_key);
  if (f == nullptr) return false;
  const proto::FactRow* r = find_fact(*f, "verified:" + check_key);
  return r != nullptr && (r->value == "1" || r->value == "true");
}

// MEM §2.2's words, in the table's order, after the told name.
std::vector<std::string> fact_words(const proto::PersonaFacts* f, const Journal* j, const BlockNow& now,
                                    std::size_t& kept_core) {
  std::vector<std::string> out;
  if (j != nullptr && j->told_name && !j->told_name->empty()) {
    out.push_back(j->told_name_heard      ? "You heard them give their name as " + *j->told_name + "."
                  : j->told_name_verified ? "They told you their name is " + *j->told_name + "."
                                          : "They asked you to call them " + *j->told_name + ".");
  }
  const std::int64_t met = num(f, fact::kMetCount).value_or(0);
  if (met == 0) {
    out.emplace_back(now.past_first_stage
                         ? "You know of this Tarnished only what is told here, and you remember no earlier talk with "
                           "them."
                         : "Until now you had never spoken with this Tarnished.");
  } else if (met == 1) {
    out.emplace_back("You have spoken with the Tarnished once before.");
  } else if (met <= 4) {
    out.emplace_back("You have spoken with the Tarnished a few times.");
  } else {
    out.emplace_back("You have spoken with the Tarnished many times.");
  }
  if (const auto attacked = num(f, fact::kTimesAttacked); attacked && *attacked > 0) {
    std::string s = *attacked == 1   ? "The Tarnished struck you once"
                    : *attacked <= 3 ? "The Tarnished struck you more than once"
                                     : "The Tarnished struck you many times";
    const auto last = num(f, fact::kLastAttackedPt);
    if (last && now.pt >= *last && now.pt - *last <= kShortWhile) s += ", only a short while ago";
    out.push_back(s + ".");
  }
  kept_core = out.size();  // the name, the meetings and the attacks are never trimmed (MEM §4.4)
  if (const auto last = num(f, fact::kLastMetPt); met > 0 && last && now.pt > *last) {
    const proto::Pt gap = now.pt - *last;
    if (gap > 6 * kHour) {
      out.emplace_back("A long while has passed since you two last talked.");
    } else if (gap >= kHour) {
      out.emplace_back("Some time has passed since you two last talked.");
    }
  }
  if (const auto seen = num(f, fact::kSeenCount);
      met == 0 && !now.past_first_stage && seen && *seen >= 2) {
    out.emplace_back("You have seen this Tarnished pass by, but you have never spoken.");
  }
  if (const auto fought = num(f, fact::kFoughtBeside); fought && *fought > 0) {
    const auto boss = num(f, fact::kFoughtLastBoss);
    const auto name = boss ? now.boss_names.find(static_cast<std::int32_t>(*boss)) : now.boss_names.end();
    if (name != now.boss_names.end() && !name->second.empty()) {
      out.push_back(*fought == 1 ? "You fought beside the Tarnished against " + name->second + "."
                                 : "You fought beside the Tarnished more than once, most recently against " +
                                       name->second + ".");
    } else {
      out.emplace_back(*fought == 1 ? "You fought beside the Tarnished."
                                    : "You fought beside the Tarnished more "
                                      "than once.");
    }
  }
  if (const auto fell = num(f, fact::kSeenPlayerDie); fell && *fell > 0) {
    out.emplace_back(*fell == 1 ? "You have seen the Tarnished fall once, and come back."
                                : "You have seen the Tarnished fall more than once, and come back.");
  }
  return out;
}

std::string disposition_words(std::int8_t d, std::int64_t met) {
  switch (std::clamp<int>(d, -2, 2)) {
    case -2:
      return "You distrust the Tarnished and would sooner they moved on.";
    case -1:
      return "You are wary of the Tarnished.";
    case 1:
      return "You have come to think fairly well of the Tarnished.";
    case 2:
      return "You trust the Tarnished, as far as you trust anyone.";
    default:
      return met >= 1 ? "You have not made up your mind about the Tarnished." : std::string();
  }
}

double rounded(double w) { return std::round(std::clamp(w, 0.0, 1.0) * 20.0) / 20.0; }

}  // namespace

std::uint32_t estimate_tokens(std::size_t bytes) noexcept {
  return static_cast<std::uint32_t>(std::ceil(static_cast<double>(bytes) / 3.6 * 1.15));
}

std::string memory_words(std::string_view typed) { return reply::clean(typed); }

std::optional<Keepsake> keepsake_of(const json& k) {
  using reply::number_of;
  using reply::text_of;
  if (!k.is_object() || !k.contains("id") || !k.contains("text")) return std::nullopt;
  Keepsake s;
  s.id = text_of(k, "id").value_or("");
  s.text = text_of(k, "text").value_or("");
  const std::string basis = text_of(k, "basis").value_or("");
  s.basis = basis == "seen"    ? Keepsake::Basis::Seen
            : basis == "heard" ? Keepsake::Basis::Heard
                               : Keepsake::Basis::Said;
  s.weight = rounded(number_of(k, "weight", 0.5));
  s.about = text_of(k, "about", "tarnished").value_or("tarnished");
  if (k.contains("check_key") && k["check_key"].is_string()) s.check_key = k["check_key"].get<std::string>();
  const auto strings = [&](const char* key, std::vector<std::string>& out) {
    if (!k.contains(key) || !k[key].is_array()) return;
    for (const json& r : k[key]) {
      if (r.is_string()) out.push_back(r.get<std::string>());
    }
  };
  strings("refs", s.refs);
  s.emotion = text_of(k, "emotion").value_or("");
  strings("tags", s.tags);
  s.type = text_of(k, "type", "talk").value_or("talk");
  strings("actors", s.actors);
  if (k.contains("place") && k["place"].is_number_integer()) s.place = k["place"].get<std::int64_t>();
  strings("keys", s.keys);
  s.since_pt = number_of(k, "since_pt", std::int64_t{0});
  s.updated_pt = number_of(k, "updated_pt", std::int64_t{0});
  strings("subjects", s.subjects);
  return s;
}

std::optional<Journal> journal_of(const proto::JournalVersion& v) {
  Journal j;
  j.version = v.version;
  j.summary = v.summary;
  j.disposition = static_cast<std::int8_t>(std::clamp<int>(v.disposition, -2, 2));
  j.told_name = v.told_name;
  j.told_name_verified = v.told_name_verified;
  j.told_name_heard = v.told_name_heard;
  j.feeling = v.feeling.value_or(std::string());
  j.as_of_pt = v.as_of_pt;
  j.upto_event = v.upto_event_id;
  j.next_keepsake = v.next_keepsake;
  const json a = json::parse(v.keepsakes, nullptr, false);
  if (!a.is_array()) return std::nullopt;
  for (const json& k : a) {
    auto s = keepsake_of(k);
    if (!s) return std::nullopt;
    j.keepsakes.push_back(std::move(*s));
  }
  return j;
}

const char* to_string(Keepsake::Basis b) noexcept {
  switch (b) {
    case Keepsake::Basis::Seen:
      return "seen";
    case Keepsake::Basis::Heard:
      return "heard";
    case Keepsake::Basis::Said:
      break;
  }
  return "said";
}

std::string_view persona_of(std::string_view actor) noexcept {
  constexpr std::string_view kPersona = "persona:";
  return actor.starts_with(kPersona) ? actor.substr(kPersona.size()) : std::string_view();
}

std::string_view about_npc(const Keepsake& k) noexcept {
  constexpr std::string_view kNpc = "npc:";
  const std::string_view about = k.about;
  return about.starts_with(kNpc) ? about.substr(kNpc.size()) : std::string_view();
}

std::string keepsakes_json(const std::vector<Keepsake>& keepsakes) {
  json a = json::array();
  for (const Keepsake& k : keepsakes) {
    json o = {{"id", k.id},
              {"text", k.text},
              {"basis", to_string(k.basis)},
              {"weight", rounded(k.weight)},
              {"about", k.about},
              {"refs", k.refs},
              {"emotion", k.emotion},
              {"tags", k.tags},
              {"type", k.type},
              {"actors", k.actors},
              {"keys", k.keys},
              {"since_pt", k.since_pt},
              {"updated_pt", k.updated_pt}};
    o["check_key"] = k.check_key ? json(*k.check_key) : json(nullptr);
    o["place"] = k.place ? json(*k.place) : json(nullptr);
    if (!k.subjects.empty()) o["subjects"] = k.subjects;  // none: the text as it was before they were asked for
    a.push_back(std::move(o));
  }
  return a.dump();
}

GearSeen gear_seen(std::string_view shown_context) {
  const json a = json::parse(shown_context, nullptr, false);
  if (!a.is_array()) return {};
  for (const json& e : a) {
    if (!e.is_object() || !e.contains("gear")) continue;
    const json& g = e["gear"];
    if (!g.is_array() || g.size() != 2 || !g[0].is_number_unsigned() || !g[1].is_number_unsigned()) return {};
    return {g[0].get<std::uint32_t>(), g[1].get<std::uint32_t>()};
  }
  return {};
}

std::vector<std::string> settled_of(std::string_view shown_context) {
  const json a = json::parse(shown_context, nullptr, false);
  std::vector<std::string> out;
  if (!a.is_array()) return out;
  for (const json& e : a) {
    if (!e.is_object() || !e.contains("talked") || !e["talked"].is_array()) continue;
    for (const json& id : e["talked"]) {
      if (id.is_string()) settle(out, std::array{id.get<std::string>()});
    }
  }
  return out;
}

std::vector<std::uint32_t> told_marks(std::string_view shown_context) {
  const json a = json::parse(shown_context, nullptr, false);
  std::vector<std::uint32_t> out;
  if (!a.is_array()) return out;
  for (const json& e : a) {
    if (!e.is_object() || !e.contains("told") || !e["told"].is_array()) continue;
    for (const json& mark : e["told"]) {
      if (!mark.is_string()) continue;
      const std::string& text = mark.get_ref<const std::string&>();
      std::uint32_t n = 0;
      const auto r = std::from_chars(text.data(), text.data() + text.size(), n, 16);
      if (text.size() == 8 && r.ec == std::errc() && r.ptr == text.data() + text.size()) out.push_back(n);
    }
  }
  if (out.size() > kToldKept) out.erase(out.begin(), out.end() - static_cast<std::ptrdiff_t>(kToldKept));
  return out;
}

std::string told_mark_text(std::uint32_t mark) {
  std::string out(8, '0');
  for (std::size_t i = 0; i < 8; ++i) out[7 - i] = "0123456789abcdef"[(mark >> (4 * i)) & 0xF];
  return out;
}

void settle(std::vector<std::string>& list, std::span<const std::string> more) {
  for (const std::string& id : more) {
    if (id.empty()) continue;
    std::erase(list, id);
    list.push_back(id);
    if (list.size() > kSettledKept) list.erase(list.begin());
  }
}

std::span<const proto::StoredEvent> fresh_tail(const MemoryBundle& b, proto::Pt now) noexcept {
  if (b.prev_tail.empty()) return {};
  const proto::StoredEvent& last = b.prev_tail.back();
  const bool taken_in = b.journal && !b.journal->summary.empty() && b.journal->upto_event >= last.id;
  // A play time behind the talk's own is a save gone back: nothing of it is old.
  if (taken_in && now >= last.t_play_ms + kTailFreshMs) return {};
  return b.prev_tail;
}

std::string_view weight_word(double weight) noexcept {
  std::string_view word = kWeightWords.front().word;
  for (const WeightWord& w : kWeightWords) {
    if (weight >= w.from - 1e-9) word = w.word;
  }
  return word;
}

std::optional<double> weight_of(std::string_view word) noexcept {
  for (const WeightWord& w : kWeightWords) {
    if (w.word == word) return w.written;
  }
  return std::nullopt;
}

std::optional<std::size_t> protected_keepsake(const Journal& j) noexcept {
  std::optional<std::size_t> best;
  for (std::size_t i = 0; i < j.keepsakes.size(); ++i) {
    const Keepsake& k = j.keepsakes[i];
    if (k.about != "tarnished" || k.basis == Keepsake::Basis::Heard || k.weight < 0.7 - 1e-9) continue;
    if (!best) {
      best = i;
      continue;
    }
    const Keepsake& b = j.keepsakes[*best];
    if (k.weight > b.weight + 1e-9 || (std::abs(k.weight - b.weight) < 1e-9 && k.since_pt < b.since_pt)) best = i;
  }
  return best;
}

namespace {

constexpr std::string_view kOthersHead = "[Others, as you remember them]";

// Keepsakes by weight descending, then the newer first (MEM §4.3).
void heaviest_first(std::vector<const Keepsake*>& of) {
  std::ranges::stable_sort(of, [](const Keepsake* a, const Keepsake* c) {
    if (std::abs(a->weight - c->weight) > 1e-9) return a->weight > c->weight;
    return a->updated_pt > c->updated_pt;
  });
}

std::vector<const Keepsake*> heaviest_first(const Journal& j) {
  std::vector<const Keepsake*> out;
  for (const Keepsake& k : j.keepsakes) out.push_back(&k);
  heaviest_first(out);
  return out;
}

}  // namespace

// The template's words around the feeling, for the estimate.
static constexpr std::string_view kSettledHead = "You two have already talked of these: ";
static constexpr std::string_view kSettledTail =
    ". Don't bring them up again yourself unless something new has come of them.";
static constexpr std::string_view kFeelingHead = "What your last talk left you with, in your own words:";
static constexpr std::string_view kFeelingTail =
    "Let it show as strongly as it truly takes you, even where it breaks your manner.";

std::uint32_t block_tokens(const TarnishedBlock& b) noexcept {
  std::size_t bytes = std::string_view("[The Tarnished, as you know them]\n").size();
  if (!b.looks.empty()) bytes += b.looks.size() + std::string_view("As anyone sees them: \n").size();
  for (const std::string& f : b.facts) bytes += f.size() + 1;
  if (!b.disposition.empty()) bytes += b.disposition.size() + 1;
  if (!b.feeling.empty()) bytes += b.feeling.size() + kFeelingHead.size() + kFeelingTail.size() + 3;
  if (!b.lived.empty()) bytes += std::string_view("Since then, in your own words:\n").size();
  for (const std::string& l : b.lived) bytes += l.size() + 1;
  if (!b.summary.empty()) bytes += b.summary.size() + std::string_view("In your own words: \"\"\n").size();
  if (!b.settled.empty()) bytes += kSettledHead.size() + kSettledTail.size() + 1;
  for (const std::string& t : b.settled) bytes += t.size() + 2;
  const auto group = [&](const std::vector<TarnishedBlock::Line>& g, std::string_view header) {
    if (g.empty()) return;
    bytes += header.size() + 1;
    for (const auto& l : g) bytes += l.text.size() + 3;
  };
  group(b.seen, "You saw for yourself:");
  group(b.proved, b.spoken ? "The Tarnished told you, and it has proved true:"
                           : "You overheard the Tarnished say, and it has proved true:");
  group(b.said, b.spoken ? "The Tarnished told you (their word only, not proof):"
                         : "You overheard the Tarnished say (their word only, not proof):");
  group(b.heard, "Others told you of the Tarnished (their word only, not proof):");
  group(b.others, kOthersHead);
  group(b.reminded, "You remember of this:");
  for (const auto& l : b.reminded) bytes += l.whose.empty() ? 0 : l.whose.size() + 3;
  return estimate_tokens(bytes);
}

bool drop_lightest(TarnishedBlock& b) {
  std::vector<TarnishedBlock::Line>* group = nullptr;
  std::size_t at = 0;
  for (auto* g : {&b.seen, &b.proved, &b.said, &b.heard}) {
    for (std::size_t i = g->size(); i-- > 0;) {
      if ((*g)[i].protect) continue;
      if (group == nullptr || (*g)[i].weight < (*group)[at].weight) {
        group = g;
        at = i;
      }
      break;
    }
  }
  if (group == nullptr) return false;
  group->erase(group->begin() + static_cast<std::ptrdiff_t>(at));
  return true;
}

TarnishedBlock tarnished_block(const proto::PersonaFacts* facts, const Journal* journal, const BlockNow& now,
                               std::vector<std::string> lived) {
  TarnishedBlock b;
  b.looks = now.looks;
  b.lived = std::move(lived);
  std::size_t kept_core = 0;
  b.facts = fact_words(facts, journal, now, kept_core);
  const std::int64_t met = num(facts, fact::kMetCount).value_or(0);
  b.spoken = met > 0;
  if (journal != nullptr) {
    b.disposition = disposition_words(journal->disposition, met);
    b.summary = journal->summary;
    if (now.pt - journal->as_of_pt <= kFeelingMs) b.feeling = journal->feeling;
    const auto prot = protected_keepsake(*journal);
    for (const Keepsake* kept : heaviest_first(*journal)) {
      const Keepsake& k = *kept;
      if (!about_npc(k).empty()) continue;  // the others' own part (add_others)
      TarnishedBlock::Line line{k.text, k.weight, prot && kept == &journal->keepsakes[*prot], k.check_key.value_or(std::string()), {}, k.id, {}};
      if (k.basis == Keepsake::Basis::Seen) {
        b.seen.push_back(std::move(line));
      } else if (k.basis == Keepsake::Basis::Heard) {
        b.heard.push_back(std::move(line));
      } else if (k.check_key && verified(facts, *k.check_key, now)) {
        b.proved.push_back(std::move(line));
      } else {
        b.said.push_back(std::move(line));
      }
    }
  }
  // The 6 heaviest and the protected one, at most 7 (MEM §4.2).
  while (b.seen.size() + b.proved.size() + b.said.size() + b.heard.size() > 7 && drop_lightest(b)) {
  }
  // MEM §4.4: keepsakes by lowest weight down to the protected one, then the fact sentences other than the core ones.
  while (block_tokens(b) > kBlock8Cap) {
    if (drop_lightest(b)) continue;
    if (b.facts.size() > kept_core) {
      b.facts.pop_back();
      continue;
    }
    break;
  }
  return b;
}

void add_settled(TarnishedBlock& b, std::span<const std::string> titles) {
  b.settled.clear();
  for (const std::string& t : titles) {
    if (b.settled.size() >= kSettledShown) break;
    if (t.empty()) continue;
    b.settled.push_back(t);
    if (block_tokens(b) > (b.cap != 0 ? b.cap : kBlock8Cap)) b.settled.pop_back();
  }
}

void add_others(TarnishedBlock& b, const Journal& journal, std::span<const std::string> people,
                std::span<const std::string> towards, std::span<const Memory> all) {
  b.others.clear();
  const auto add = [&b](const std::string& text, double weight, std::string id) {
    if (b.others.size() >= kOthersShown) return;
    b.others.push_back(TarnishedBlock::Line{text, weight, false, {}, {}, std::move(id), {}});
    if (block_tokens(b) > (b.cap != 0 ? b.cap : kBlock8Cap)) b.others.pop_back();  // a shorter one may still fit
  };
  for (const std::string& t : towards) add(t, 1.0, {});
  std::vector<const Keepsake*> of;
  const auto take = [&](const Keepsake& k) {
    const std::string_view who = about_npc(k);
    const bool told = std::ranges::any_of(b.reminded, [&](const TarnishedBlock::Line& l) { return l.id == k.id; });
    if (!who.empty() && !told && std::find(people.begin(), people.end(), who) != people.end()) of.push_back(&k);
  };
  for (const Memory& m : all) take(m.k);
  if (all.empty()) std::ranges::for_each(journal.keepsakes, take);
  heaviest_first(of);
  for (const Keepsake* k : of) add(k->text, k->weight, k->id);
}

}  // namespace en::core
