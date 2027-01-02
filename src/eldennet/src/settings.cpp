// settings.toml for the first in-game build (settings.hpp; ARCH §11.5).
#include "en/shell/settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <toml.hpp>
#include <utility>

#include "en/overlay/search_model.hpp"
#include "en/proto/toml_check.hpp"
#include "en/proto/toml_keep.hpp"

namespace en::shell {

const char* to_string(LogLevel l) noexcept {
  switch (l) {
    case LogLevel::Error: return "error";
    case LogLevel::Warn: return "warn";
    case LogLevel::Info: return "info";
    case LogLevel::Debug: return "debug";
  }
  return "info";
}

const char* to_string(CopyMode c) noexcept { return c == CopyMode::Rpm ? "rpm" : "seh"; }

const char* to_string(ProbeRound r) noexcept { return r == ProbeRound::Read ? "read" : "none"; }

namespace {

constexpr std::string_view kSafetyKey = "safety.level";  // the behaviour's one word (O17)

// ARCH §11.5's top-level tables and keys for later increments: accepted, not read in this build.
constexpr std::array<std::string_view, 4> kLater = {"ui", "budget", "hotkeys", "augur"};
constexpr std::array<std::string_view, 4> kGameTalk = {"off", "dry", "after", "over"};  // core::TakenWay's order

// The behaviour's switches and ranges by their keys (ARCH §11.5; en-core's behaviour.hpp).
bool* feature(core::Features& f, std::string_view key) noexcept {
  if (key == "chat") return &f.chat;
  if (key == "barks") return &f.barks;
  if (key == "speak_up") return &f.speak_up;
  if (key == "callout") return &f.callout;
  if (key == "memory") return &f.memory;
  if (key == "labels") return &f.labels;
  if (key == "npc_to_npc") return &f.npc_to_npc;
  if (key == "self_awareness") return &f.self_awareness;
  if (key == "status_awareness") return &f.status_awareness;
  if (key == "light_check") return &f.light_check;
  if (key == "at_graces") return &f.at_graces;
  if (key == "in_doll") return &f.in_doll;
  if (key == "in_ashes") return &f.in_ashes;
  if (key == "in_stone") return &f.in_stone;
  if (key == "fight_lines") return &f.fight_lines;
  if (key == "game_talks") return &f.game_talks;
  if (key == "offers") return &f.offers;
  if (key == "game_answers") return &f.game_answers;
  if (key == "buy_here") return &f.buy_here;
  if (key == "turns") return &f.turns;
  return nullptr;
}

struct RangeKey {
  float* value;
  core::Bounds bounds;
};
std::optional<RangeKey> range_key(core::Ranges& r, std::string_view key) noexcept {
  if (key == "talk_m") return RangeKey{&r.talk_m, core::Ranges::kTalk};
  if (key == "hear_m") return RangeKey{&r.hear_m, core::Ranges::kHear};
  if (key == "fight_m") return RangeKey{&r.fight_m, core::Ranges::kFight};
  return std::nullopt;
}
// pacing's two gaps in seconds (NPC §9.4), and its caps in whole numbers.
std::optional<RangeKey> pacing_gap(core::Pacing& p, std::string_view key) noexcept {
  if (key == "gap_s") return RangeKey{&p.gap_s, core::Pacing::kGap};
  if (key == "group_gap_s") return RangeKey{&p.group_gap_s, core::Pacing::kGroupGap};
  return std::nullopt;
}
struct CountKey {
  std::uint32_t* value;
  core::WholeBounds bounds;
};
std::optional<CountKey> pacing_count(core::Pacing& p, std::string_view key) noexcept {
  if (key == "fight_max") return CountKey{&p.fight_max, core::Pacing::kFightMax};
  if (key == "idle_max") return CountKey{&p.idle_max, core::Pacing::kIdleMax};
  if (key == "talk_max") return CountKey{&p.talk_max, core::Pacing::kTalkMax};
  return std::nullopt;
}
// `prefix.rest`'s rest, or nothing for a key of another table.
std::optional<std::string_view> under(std::string_view key, std::string_view prefix) noexcept {
  if (key.size() <= prefix.size() + 1 || key.substr(0, prefix.size()) != prefix || key[prefix.size()] != '.') {
    return std::nullopt;
  }
  return key.substr(prefix.size() + 1);
}
// `reactions.<id>.<leaf>`'s setting, for one of the catalogue's ids.
core::ReactionSetting* reaction_key(core::Behaviour& b, std::string_view key, std::string_view leaf) noexcept {
  const std::optional<std::string_view> rest = under(key, "reactions");
  if (!rest || rest->size() <= leaf.size() + 1 || !rest->ends_with(leaf)) return nullptr;
  const std::string_view id = rest->substr(0, rest->size() - leaf.size() - 1);
  if ((*rest)[id.size()] != '.') return nullptr;
  const std::optional<core::Reaction> r = core::reaction_of(id);
  return r ? &b.reactions.at(*r) : nullptr;
}
// A behaviour key by the type of its value: a switch, a number or a whole number. A key is in one of them at most.
bool* flag_key(core::Behaviour& b, std::string_view key) noexcept {
  if (const auto k = under(key, "features")) return feature(b.features, *k);
  if (key == "autonomy.enabled") return &b.autonomy.enabled;
  core::ReactionSetting* set = reaction_key(b, key, "on");
  return set != nullptr ? &set->on : nullptr;
}
std::optional<RangeKey> number_key(core::Behaviour& b, std::string_view key) noexcept {
  if (const auto k = under(key, "range")) return range_key(b.range, *k);
  if (const auto k = under(key, "pacing")) return pacing_gap(b.pacing, *k);
  return std::nullopt;
}
std::optional<CountKey> count_key(core::Behaviour& b, std::string_view key) noexcept {
  if (const auto k = under(key, "pacing")) return pacing_count(b.pacing, *k);
  if (key == "autonomy.period_s") return CountKey{&b.autonomy.period_s, core::Autonomy::kPeriod};
  if (key == "autonomy.with_you_s") return CountKey{&b.autonomy.with_you_s, core::Autonomy::kWithYou};
  if (key == kPoolJobsKey) return CountKey{&b.pools.max_jobs_per_session, core::Pools::kMaxJobs};
  if (key == "knowledge.lines") return CountKey{&b.knowledge.lines, core::KnowledgeLimits::kLines};
  if (key == "memory.lines") return CountKey{&b.memory.lines, core::MemoryLimits::kLines};
  if (key == "replies.words_max") return CountKey{&b.replies.words_max, core::ReplyLimits::kWords};
  if (core::ReactionSetting* set = reaction_key(b, key, "cooldown_s")) {
    const auto at = static_cast<core::Reaction>(set - b.reactions.by_id.data());
    return CountKey{&set->cooldown_s, core::Reactions::cooldown(at)};
  }
  return std::nullopt;
}
// A page's number for a whole-number key: whole, and none below 0.
// `allow.<slot>`, a kind's, a type's or a slot's own table (NPC §1.4): the slot, or empty for any other key.
std::string_view allow_slot(std::string_view key) noexcept {
  constexpr std::string_view kAllow = "allow.";
  if (key.rfind(kAllow, 0) != 0 || !core::allow_key_form(key.substr(kAllow.size()))) return {};
  return key.substr(kAllow.size());
}

// A slot's set as settings.toml holds it: `reactions` a boolean, or a table by id when any is set by itself. A set
// that holds both (the file's form cannot) writes every reaction out.
toml::table allow_table(const core::AllowSet& set) {
  toml::table out;
  for (std::size_t i = 0; i < core::kAllowCount; ++i) {
    if (static_cast<core::Allow>(i) == core::Allow::Reactions && !set.reactions.empty()) continue;
    if (set.keys[i]) out.insert_or_assign(core::kAllowKeys[i], *set.keys[i]);
  }
  if (!set.reactions.empty()) {
    toml::table by_id;
    const std::optional<bool> all = set.keys[static_cast<std::size_t>(core::Allow::Reactions)];
    for (std::size_t i = 0; i < core::kReactionCount; ++i) {
      const auto it = set.reactions.find(static_cast<core::Reaction>(i));
      if (it != set.reactions.end()) {
        by_id.insert_or_assign(core::kReactionIds[i], it->second);
      } else if (all) {
        by_id.insert_or_assign(core::kReactionIds[i], *all);
      }
    }
    out.insert_or_assign("reactions", std::move(by_id));
  }
  return out;
}

std::optional<std::uint32_t> whole_of(const SettingsEdit& e) noexcept {
  if (!e.is_number || !(e.number >= 0) || e.number != std::floor(e.number) || e.number > 1e9) return std::nullopt;
  return static_cast<std::uint32_t>(e.number);
}

std::string whole(float v) { return std::to_string(static_cast<long long>(v)); }

bool one_line(std::string_view s, std::size_t most) noexcept {
  return s.size() <= most &&
         std::none_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
}

class Reader {
 public:
  explicit Reader(LoadedSettings& out) : out_(out) {}

  void problem(std::string where, std::string what) {
    if (out_.problems.size() < 32) out_.problems.push_back(SettingsProblem{std::move(where), std::move(what)});
  }

  std::optional<bool> boolean(const toml::node& n, const std::string& where) {
    if (const auto v = n.value<bool>(); n.is_boolean() && v) return *v;
    problem(where, "must be true or false");
    return std::nullopt;
  }

  std::optional<std::int64_t> integer(const toml::node& n, const std::string& where, std::int64_t lo, std::int64_t hi) {
    if (n.is_integer()) {
      const std::int64_t v = *n.value<std::int64_t>();
      if (v >= lo && v <= hi) return v;
    }
    problem(where, "must be a whole number from " + std::to_string(lo) + " to " + std::to_string(hi));
    return std::nullopt;
  }

  template <std::size_t N>
  std::optional<std::size_t> word(const toml::node& n, const std::string& where,
                                  const std::array<std::string_view, N>& words) {
    if (n.is_string()) {
      const std::string_view s = *n.value<std::string_view>();
      for (std::size_t i = 0; i < N; ++i) {
        if (s == words[i]) return i;
      }
    }
    std::string list;
    for (const std::string_view w : words) list += (list.empty() ? "" : ", ") + std::string(w);
    problem(where, "must be one of " + list);
    return std::nullopt;
  }

  // A number (a TOML integer or float) within `b`, both ends included.
  std::optional<float> number(const toml::node& n, const std::string& where, core::Bounds b) {
    std::optional<double> v;
    if (n.is_floating_point()) v = *n.value<double>();
    if (n.is_integer()) v = static_cast<double>(*n.value<std::int64_t>());
    if (v && std::isfinite(*v) && *v >= b.lo && *v <= b.hi) return static_cast<float>(*v);
    problem(where, "must be a number from " + whole(b.lo) + " to " + whole(b.hi));
    return std::nullopt;
  }

  // A whole number within `b`, both ends included.
  std::optional<std::uint32_t> count(const toml::node& n, const std::string& where, core::WholeBounds b) {
    if (const auto v = integer(n, where, b.lo, b.hi)) return static_cast<std::uint32_t>(*v);
    return std::nullopt;
  }

  // A line of the player's own words, of at most `most` bytes.
  std::optional<std::string> line(const toml::node& n, const std::string& where, std::size_t most) {
    if (n.is_string()) {
      const std::string_view s = *n.value<std::string_view>();
      if (one_line(s, most)) return std::string(s);
    }
    problem(where, "must be one line of at most " + std::to_string(most) + " letters");
    return std::nullopt;
  }

  const toml::table* table(const toml::node& n, const std::string& where) {
    if (const toml::table* t = n.as_table()) return t;
    problem(where, "must be a table");
    return nullptr;
  }

 private:
  LoadedSettings& out_;
};

void read_debug(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "debug." + key;
    if (key == "record_sessions") {
      if (const auto b = r.boolean(v, where)) s.record_sessions = *b;
    } else if (key == "log_level") {
      if (const auto w = r.word(v, where, std::array<std::string_view, 4>{"error", "warn", "info", "debug"})) {
        s.log_level = static_cast<LogLevel>(*w);
      }
    } else if (key == "panel") {
      if (const auto b = r.boolean(v, where)) s.debug_panel = *b;  // the F11 view (part 12)
    } else if (key == "game_talk") {
      // O267, before it is on a page: the game's own talk in the person's own words, and how much of it is done.
      if (const auto w = r.word(v, where, kGameTalk)) {
        s.behaviour.game_talk = static_cast<core::TakenWay>(*w);
      }
    } else if (key == "record_redact_text") {
      (void)r.boolean(v, where);  // the text redaction comes with S10.2.d's keyed hashes
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// journey (S14.3.e; WHY§1129): the pictures each journey keeps, within kJourneyPictures.
void read_journey(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "journey." + std::string(k.str());
    if (k.str() == "pictures") {
      if (const auto n = r.count(v, where, kJourneyPictures)) s.journey_pictures = *n;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// chat (proposal 0012 §3.6, §3.9): the chat box's width, rows, text size, ground and times, within their bounds, and
// where the player left it.
// A width kept before the box had a size was chosen on the larger box: the same three quarters of it that everything
// else of the box has now (surfaces::kBoxAtFirst; the owner, 2027-01-01).
std::uint32_t width_before_size(std::int64_t width) {
  return static_cast<std::uint32_t>(std::max<std::int64_t>((width * 3 + 2) / 4, kChatWidth.lo));
}
void read_chat(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "chat." + key;
    if (key == "size") {
      if (const auto n = r.count(v, where, kChatSize)) s.chat.size = *n;
    } else if (key == "width") {
      if (const auto n = r.count(v, where, kChatWidth)) s.chat.width = t.contains("size") ? *n : width_before_size(*n);
    } else if (key == "rows") {
      if (const auto n = r.count(v, where, kChatRows)) s.chat.rows = *n;
    } else if (key == "text_size") {
      if (v.is_string()) {
        if (const auto w = r.word(v, where, kChatTextWords)) s.chat.text_size = kChatTextOfWord[*w];
      } else if (const auto n = r.count(v, where, kChatTextSize)) {
        s.chat.text_size = *n;
      }
    } else if (key == "opacity") {
      if (const auto n = r.count(v, where, kChatOpacity)) s.chat.opacity = *n;
    } else if (key == "times") {
      if (const auto b = r.boolean(v, where)) s.chat.times = *b;
    } else if (key == "stay") {
      if (const auto b = r.boolean(v, where)) s.chat.stay = *b;
    } else if (key == "x") {
      if (const auto n = r.number(v, where, kChatFraction)) s.chat.x = *n;
    } else if (key == "y") {
      if (const auto n = r.number(v, where, kChatFraction)) s.chat.y = *n;
    } else if (key == "attach_x") {
      if (const auto w = r.word(v, where, kChatAttachX)) s.chat.attach_x = static_cast<std::uint8_t>(*w);
    } else if (key == "attach_y") {
      if (const auto w = r.word(v, where, kChatAttachY)) s.chat.attach_y = static_cast<std::uint8_t>(*w);
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// offers (proposal 0024 §4): when the screen with what somebody can be asked stands beside them, how large, and whether
// it turns to the Tarnished wherever they stand.
void read_offers(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "offers." + std::string(k.str());
    if (k.str() == "screen") {
      if (v.value<std::string>() == "talk") continue;  // "key", the default now (kOffersScreen)
      if (const auto w = r.word(v, where, kOffersScreen)) s.offers_screen = static_cast<std::uint8_t>(*w);
    } else if (k.str() == "size") {
      if (const auto n = r.count(v, where, kOffersSize)) s.offers_size = *n;
    } else if (k.str() == "faces_me") {
      if (const auto b = r.boolean(v, where)) s.offers_faces_me = *b;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// floating (O257): Floating Text's size, height, names and boldness.
void read_floating(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "floating." + key;
    if (key == "size") {
      if (const auto n = r.count(v, where, kFloatingSize)) s.floating.size = *n;
    } else if (key == "height") {
      if (const auto n = r.number(v, where, kFloatingHeight)) s.floating.height = *n;
    } else if (key == "name") {
      if (const auto b = r.boolean(v, where)) s.floating.name = *b;
    } else if (key == "bold") {
      if (const auto b = r.boolean(v, where)) s.floating.bold = *b;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// voice (O260): the spoken voices.
void read_voice(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "voice." + key;
    if (key == "on") {
      if (const auto b = r.boolean(v, where)) s.voice.on = *b;
    } else if (key == "own") {
      if (const auto b = r.boolean(v, where)) s.voice.own = *b;
    } else if (key == "volume") {
      if (const auto n = r.count(v, where, kVoiceVolume)) s.voice.volume = *n;
    } else if (key == "server") {
      if (auto w = r.line(v, where, kVoiceTextMax)) s.voice.server = std::move(*w);
    } else if (key == "everyone") {
      if (auto w = r.line(v, where, kVoiceTextMax)) s.voice.everyone = std::move(*w);
    } else if (key == "model") {
      if (auto w = r.line(v, where, kVoiceTextMax)) s.voice.model = std::move(*w);
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// features (the switches) and range (metres, within the core's bounds): ARCH §11.5.
void read_features(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "features." + std::string(k.str());
    if (bool* f = feature(s.behaviour.features, k.str())) {
      if (const auto b = r.boolean(v, where)) *f = *b;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

void read_range(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "range." + std::string(k.str());
    if (const std::optional<RangeKey> rk = range_key(s.behaviour.range, k.str())) {
      if (const auto m = r.number(v, where, rk->bounds)) *rk->value = *m;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// pacing (NPC §9.4): the two gaps in seconds and the caps in whole numbers, within the core's bounds. `window_s`, a
// setting until 2026-12-23, is let be: the window is a minute.
void read_pacing(Reader& r, const toml::table& t, Settings& s) {
  core::Pacing& p = s.behaviour.pacing;
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "pacing." + key;
    if (const std::optional<RangeKey> gap = pacing_gap(p, key)) {
      if (const auto n = r.number(v, where, gap->bounds)) *gap->value = *n;
    } else if (const std::optional<CountKey> count = pacing_count(p, key)) {
      if (const auto n = r.count(v, where, count->bounds)) *count->value = *n;
    } else if (key != "window_s") {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// [reactions] (NPC §9.1): every catalogue id but autonomy, each { on, cooldown_s } in seconds of play.
void read_reactions(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "reactions." + std::string(k.str());
    const std::optional<core::Reaction> id = core::reaction_of(k.str());
    if (!id) {
      r.problem(where, "is not a key of settings.toml");
      continue;
    }
    const toml::table* rt = r.table(v, where);
    if (rt == nullptr) continue;
    core::ReactionSetting& set = s.behaviour.reactions.at(*id);
    for (const auto& [rk, rv] : *rt) {
      const std::string at = where + "." + std::string(rk.str());
      if (rk.str() == "on") {
        if (const auto b = r.boolean(rv, at)) set.on = *b;
      } else if (rk.str() == "cooldown_s") {
        if (const auto n = r.count(rv, at, core::WholeBounds{0, core::Reactions::kCooldownOnce})) {
          set.cooldown_s = std::min(*n, core::Reactions::cooldown(*id).hi);
        }
      } else {
        r.problem(at, "is not a key of settings.toml");
      }
    }
  }
}

void read_autonomy(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "autonomy." + std::string(k.str());
    if (k.str() == "enabled") {
      if (const auto b = r.boolean(v, where)) s.behaviour.autonomy.enabled = *b;
    } else if (k.str() == "period_s") {
      if (const auto n = r.count(v, where, core::Autonomy::kPeriod)) s.behaviour.autonomy.period_s = *n;
    } else if (k.str() == "with_you_s") {
      if (const auto n = r.count(v, where, core::Autonomy::kWithYou)) s.behaviour.autonomy.with_you_s = *n;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

void read_pools(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "pools." + std::string(k.str());
    if (k.str() == "max_jobs_per_session") {
      if (const auto n = r.count(v, where, core::Pools::kMaxJobs)) s.behaviour.pools.max_jobs_per_session = *n;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// memory: how many memories a line brings back (O283), and which model finds them by their meaning (O284).
void read_memory(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "memory." + std::string(k.str());
    if (k.str() == "lines") {
      if (const auto n = r.count(v, where, core::MemoryLimits::kLines)) s.behaviour.memory.lines = *n;
    } else if (where == overlay::kSearchModelKey) {
      if (const auto w = r.word(v, where, kSearchModels)) s.bigger_search = *w == 1;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// replies: the most words of a reply, for everybody without a limit of their own.
void read_replies(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "replies." + std::string(k.str());
    if (k.str() == "words_max") {
      if (const auto n = r.count(v, where, core::ReplyLimits::kWords)) s.behaviour.replies.words_max = *n;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

void read_knowledge(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "knowledge." + std::string(k.str());
    if (k.str() == "lines") {
      if (const auto n = r.count(v, where, core::KnowledgeLimits::kLines)) s.behaviour.knowledge.lines = *n;
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

void read_safety(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string where = "safety." + std::string(k.str());
    if (k.str() == "level") {
      if (const auto w = r.word(v, where, core::kSafetyLevels)) s.behaviour.safety = static_cast<core::Safety>(*w);
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

// [allow."<kind|type|slot>"] (NPC §1.4): each allowance key a boolean, `reactions` a boolean or a table of catalogue
// ids; `actions` and `gestures` cannot be turned on. A key of the right form that names nothing of the content changes
// nothing (the core's to see); one of the wrong form is refused, worded without itself.
void read_allow(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    if (!core::allow_key_form(key)) {
      r.problem("allow", "has a key that is no kind, type or slot (kind:<kind>, card:<id>, persona:<id>, ...)");
      continue;
    }
    const std::string where = "allow.\"" + key + "\"";
    const toml::table* at = r.table(v, where);
    if (at == nullptr) continue;
    core::AllowSet set;
    for (const auto& [ak, av] : *at) {
      const std::string akey(ak.str());
      const std::string path = where + "." + akey;
      const std::optional<core::Allow> a = core::allow_of(akey);
      if (!a) {
        r.problem(path, "is not a key of settings.toml");
        continue;
      }
      if (*a == core::Allow::Reactions && av.is_table()) {
        for (const auto& [rk, rv] : *av.as_table()) {
          const std::string rpath = path + "." + std::string(rk.str());
          const std::optional<core::Reaction> id = core::reaction_of(rk.str());
          if (!id) {
            r.problem(rpath, "is not a key of settings.toml");
          } else if (const auto b = r.boolean(rv, rpath)) {
            set.reactions[*id] = *b;
          }
        }
        continue;
      }
      const auto b = r.boolean(av, path);
      if (!b) continue;
      if ((*a == core::Allow::Actions || *a == core::Allow::Gestures) && *b) {
        r.problem(path, "cannot be turned on in this version");
        continue;
      }
      set.keys[static_cast<std::size_t>(*a)] = *b;
    }
    if (!set.empty()) s.behaviour.allow[key] = std::move(set);  // a table that says nothing is as good as none
  }
}

void read_probe(Reader& r, const toml::table& t, Settings& s) {
  ProbeSettings& p = s.probe;
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "probe." + key;
    if (key == "round") {
      if (const auto w = r.word(v, where, std::array<std::string_view, 2>{"none", "read"})) {
        p.round = static_cast<ProbeRound>(*w);
      }
    } else if (key == "settle_s") {
      if (const auto n = r.integer(v, where, 0, 120)) p.settle_s = static_cast<std::uint32_t>(*n);
    } else if (key == "fault_group") {
      if (const auto w = r.word(v, where, std::array<std::string_view, proto::kGroupCount>{
                                              "session", "world", "combat", "player", "flags", "text", "ui", "place",
                                              "camera", "params", "status"})) {
        p.fault_group = static_cast<proto::Group>(*w);
      }
    } else if (key == "fault_every") {
      if (const auto n = r.integer(v, where, 0, 1'000'000)) p.fault_every = static_cast<std::uint32_t>(*n);
    } else if (key == "fault_after_s") {
      if (const auto n = r.integer(v, where, 0, 3600)) p.fault_after_s = static_cast<std::uint32_t>(*n);
    } else if (key == "quiet_from_s") {
      if (const auto n = r.integer(v, where, 0, 3600)) p.quiet_from_s = static_cast<std::uint32_t>(*n);
    } else if (key == "quiet_s") {
      if (const auto n = r.integer(v, where, 0, 3600)) p.quiet_s = static_cast<std::uint32_t>(*n);
    } else if (key == "throw_in") {
      if (const auto w = r.word(v, where, std::array<std::string_view, 6>{"none", "conversation", "remarks", "memories",
                                                                         "lines", "core"})) {
        p.throw_in = static_cast<ProbeThrow>(*w);
      }
    } else if (key == "throw_after_s") {
      if (const auto n = r.integer(v, where, 0, 3600)) p.throw_after_s = static_cast<std::uint32_t>(*n);
    } else if (key == "throw_times") {
      if (const auto n = r.integer(v, where, 1, 10)) p.throw_times = static_cast<std::uint32_t>(*n);
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

}  // namespace

core::TakenWay game_talk_of(std::string_view word) noexcept {
  for (std::size_t i = 0; i < kGameTalk.size(); ++i) {
    if (kGameTalk[i] == word) return static_cast<core::TakenWay>(i);
  }
  return core::TakenWay::Off;
}

std::string_view word_of(core::TakenWay way) noexcept { return kGameTalk[static_cast<std::size_t>(way)]; }

LoadedSettings parse_settings(std::string_view text, bool probe_build, core::TakenWay game_talk) {
  LoadedSettings out;
  out.settings.behaviour.game_talk = game_talk;
  Reader r(out);
  if (text.size() > kMaxSettingsBytes) {
    r.problem("", "the file is larger than 64 KiB");
  } else if (const std::optional<proto::TomlRefusal> unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    r.problem("line " + std::to_string(unsafe->line), unsafe->problem);
  } else {
    toml::parse_result parsed = toml::parse(text, std::string_view{"settings.toml"});
    if (!parsed) {
      const toml::source_position at = parsed.error().source().begin;
      r.problem("line " + std::to_string(at.line), "is not valid TOML");
    } else {
      Settings& s = out.settings;
      for (const auto& [k, v] : parsed.table()) {
        const std::string key(k.str());
        if (key == "schema") {
          (void)r.integer(v, key, 1, 2);  // 1 is migrated in memory, 2 is this schema; a newer one is refused
        } else if (key == "enabled") {
          if (const auto b = r.boolean(v, key)) s.enabled = *b;
        } else if (key == "debug") {
          if (const toml::table* t = r.table(v, key)) read_debug(r, *t, s);
        } else if (key == "overlay") {
          if (const toml::table* t = r.table(v, key)) {
            for (const auto& [ok, ov] : *t) {
              if (ok.str() != "connect") {
                r.problem("overlay." + std::string(ok.str()), "is not a key of settings.toml");
              } else if (const auto b = r.boolean(ov, "overlay.connect")) {
                s.overlay_connect = *b;
              }
            }
          }
        } else if (key == "gal") {
          if (const toml::table* t = r.table(v, key)) {
            for (const auto& [gk, gv] : *t) {
              if (gk.str() != "copy") {
                r.problem("gal." + std::string(gk.str()), "is not a key of settings.toml");
              } else if (const auto w = r.word(gv, "gal.copy", std::array<std::string_view, 2>{"seh", "rpm"})) {
                s.copy = static_cast<CopyMode>(*w);
              }
            }
          }
        } else if (key == "journey") {
          if (const toml::table* t = r.table(v, key)) read_journey(r, *t, s);
        } else if (key == "chat") {
          if (const toml::table* t = r.table(v, key)) read_chat(r, *t, s);
        } else if (key == "floating") {
          if (const toml::table* t = r.table(v, key)) read_floating(r, *t, s);
        } else if (key == "offers") {
          if (const toml::table* t = r.table(v, key)) read_offers(r, *t, s);
        } else if (key == "voice") {
          if (const toml::table* t = r.table(v, key)) read_voice(r, *t, s);
        } else if (key == "encyclopedia") {  // the whole book's switch (en-overlay's encyclopedia.hpp)
          if (const toml::table* t = r.table(v, key)) {
            for (const auto& [ek, ev] : *t) {
              if (ek.str() != "whole") {
                r.problem("encyclopedia." + std::string(ek.str()), "is not a key of settings.toml");
              } else if (const auto b = r.boolean(ev, "encyclopedia.whole")) {
                s.book_whole = *b;
              }
            }
          }
        } else if (key == "setup") {  // First light's mark (en-overlay's setup.hpp)
          if (const toml::table* t = r.table(v, key)) {
            for (const auto& [sk, sv] : *t) {
              if (sk.str() != "done") {
                r.problem("setup." + std::string(sk.str()), "is not a key of settings.toml");
              } else if (const auto b = r.boolean(sv, "setup.done")) {
                s.setup_done = *b;
              }
            }
          }
        } else if (key == "features") {
          if (const toml::table* t = r.table(v, key)) read_features(r, *t, s);
        } else if (key == "range") {
          if (const toml::table* t = r.table(v, key)) read_range(r, *t, s);
        } else if (key == "pacing") {
          if (const toml::table* t = r.table(v, key)) read_pacing(r, *t, s);
        } else if (key == "reactions") {
          if (const toml::table* t = r.table(v, key)) read_reactions(r, *t, s);
        } else if (key == "autonomy") {
          if (const toml::table* t = r.table(v, key)) read_autonomy(r, *t, s);
        } else if (key == "pools") {
          if (const toml::table* t = r.table(v, key)) read_pools(r, *t, s);
        } else if (key == "knowledge") {
          if (const toml::table* t = r.table(v, key)) read_knowledge(r, *t, s);
        } else if (key == "replies") {
          if (const toml::table* t = r.table(v, key)) read_replies(r, *t, s);
        } else if (key == "memory") {
          if (const toml::table* t = r.table(v, key)) read_memory(r, *t, s);
        } else if (key == "safety") {
          if (const toml::table* t = r.table(v, key)) read_safety(r, *t, s);
        } else if (key == "allow") {
          if (const toml::table* t = r.table(v, key)) read_allow(r, *t, s);
        } else if (key == "probe" && probe_build) {
          if (const toml::table* t = r.table(v, key)) read_probe(r, *t, s);
        } else if (std::find(kLater.begin(), kLater.end(), key) != kLater.end()) {
          (void)r.table(v, key);
        } else {
          r.problem(key, key == "probe" ? "is a probe build's (EN_PROBE) only" : "is not a key of settings.toml");
        }
      }
    }
  }
  if (!out.problems.empty()) {
    out.refused = true;
    out.settings = Settings{};
    out.settings.behaviour.game_talk = game_talk;
    out.notes.clear();
  }
  return out;
}

bool is_behaviour_key(std::string_view key) noexcept {
  core::Behaviour b;
  return key == kSafetyKey || !allow_slot(key).empty() || flag_key(b, key) != nullptr ||
         number_key(b, key).has_value() || count_key(b, key).has_value();
}

std::vector<SettingsEdit> behaviour_values(const core::Behaviour& b) {
  core::Behaviour held = b;
  std::vector<std::string> keys;
  for (const char* k : {"chat",       "barks",      "speak_up",       "callout",          "memory",
                        "labels",     "npc_to_npc", "self_awareness", "status_awareness", "light_check",
                        "at_graces",  "in_doll",    "in_ashes",       "in_stone",         "fight_lines",
                        "game_talks", "offers",     "game_answers",   "buy_here",         "turns"}) {
    keys.push_back(std::string("features.") + k);
  }
  for (const char* k : {"range.talk_m", "range.hear_m", "range.fight_m", "pacing.gap_s", "pacing.group_gap_s",
                        "pacing.fight_max", "pacing.idle_max", "pacing.talk_max", "autonomy.enabled",
                        "autonomy.period_s", "autonomy.with_you_s"}) {
    keys.emplace_back(k);
  }
  keys.emplace_back(kPoolJobsKey);
  keys.emplace_back("knowledge.lines");
  keys.emplace_back("memory.lines");
  keys.emplace_back("replies.words_max");
  keys.emplace_back(kSafetyKey);
  for (const std::string_view id : core::kReactionIds) {
    keys.push_back("reactions." + std::string(id) + ".on");
    keys.push_back("reactions." + std::string(id) + ".cooldown_s");
  }
  std::vector<SettingsEdit> out;
  for (std::string& key : keys) {
    SettingsEdit e;
    if (const bool* flag = flag_key(held, key)) {
      e.flag = *flag;
    } else if (const auto number = number_key(held, key)) {
      e.is_number = true;
      // A float as the page's steps have it: 0.1 is 0.1, not the float's nearest.
      e.number = std::round(static_cast<double>(*number->value) * 1e4) / 1e4;
    } else if (const auto count = count_key(held, key)) {
      e.is_number = true;
      e.number = *count->value;
    } else if (key == kSafetyKey) {
      e.is_text = true;
      e.text = core::kSafetyLevels[static_cast<std::size_t>(held.safety)];
    }
    e.key = std::move(key);
    out.push_back(std::move(e));
  }
  return out;
}

bool voice_edit(VoiceSettings& v, const SettingsEdit& e) {
  if (e.key == "voice.on" || e.key == "voice.own") {
    if (e.is_text || e.is_number) return false;
    (e.key == "voice.on" ? v.on : v.own) = e.flag;
    return true;
  }
  if (e.key == "voice.volume") {
    const std::optional<std::uint32_t> n = whole_of(e);
    if (!n || *n < kVoiceVolume.lo || *n > kVoiceVolume.hi) return false;
    v.volume = *n;
    return true;
  }
  std::string* line = e.key == "voice.server"     ? &v.server
                      : e.key == "voice.everyone" ? &v.everyone
                      : e.key == "voice.model"    ? &v.model
                                                  : nullptr;
  if (line == nullptr || !e.is_text || !one_line(e.text, kVoiceTextMax)) return false;
  *line = e.text;
  return true;
}

std::vector<SettingsEdit> page_values(const Settings& s) {
  std::vector<SettingsEdit> out = behaviour_values(s.behaviour);
  const auto flag = [&](const char* key, bool v) {
    SettingsEdit e;
    e.key = key;
    e.flag = v;
    out.push_back(std::move(e));
  };
  const auto text = [&](const char* key, std::string_view v) {
    SettingsEdit e;
    e.key = key;
    e.is_text = true;
    e.text = v;
    out.push_back(std::move(e));
  };
  const auto number = [&](const char* key, std::uint32_t v) {
    SettingsEdit e;
    e.key = key;
    e.is_number = true;
    e.number = v;
    out.push_back(std::move(e));
  };
  flag("enabled", s.enabled);
  flag("debug.panel", s.debug_panel);
  flag("debug.record_sessions", s.record_sessions);
  text("debug.log_level", to_string(s.log_level));
  number("journey.pictures", s.journey_pictures);
  text(overlay::kSearchModelKey.data(), kSearchModels[s.bigger_search ? 1 : 0]);
  number("chat.size", s.chat.size);
  number("chat.width", s.chat.width);
  number("chat.rows", s.chat.rows);
  number("chat.text_size", s.chat.text_size);
  number("chat.opacity", s.chat.opacity);
  flag("chat.times", s.chat.times);
  flag("chat.stay", s.chat.stay);
  number("floating.size", s.floating.size);
  SettingsEdit height;
  height.key = "floating.height";
  height.is_number = true;
  height.number = std::round(static_cast<double>(s.floating.height) * 1e4) / 1e4;  // as the page's steps have it
  out.push_back(std::move(height));
  flag("floating.name", s.floating.name);
  flag("floating.bold", s.floating.bold);
  text(kOffersKey.data(), kOffersScreen[s.offers_screen % kOffersScreen.size()]);
  number(kOffersSizeKey.data(), s.offers_size);
  flag(kOffersFacesKey.data(), s.offers_faces_me);
  flag("voice.on", s.voice.on);
  text("voice.server", s.voice.server);
  number("voice.volume", s.voice.volume);
  text("voice.everyone", s.voice.everyone);
  text("voice.model", s.voice.model);
  flag("voice.own", s.voice.own);
  for (const auto& [slot, set] : s.behaviour.allow) {
    SettingsEdit e;
    e.key = "allow." + slot;
    e.allow = set;
    out.push_back(std::move(e));
  }
  return out;
}

std::vector<SettingsEdit> changed_by_hand(const Settings& before, const Settings& now) {
  std::vector<SettingsEdit> was = page_values(before);
  const std::vector<SettingsEdit> is = page_values(now);
  std::vector<SettingsEdit> out;
  for (const SettingsEdit& e : is) {
    if (std::find(was.begin(), was.end(), e) == was.end()) out.push_back(e);
  }
  for (SettingsEdit& e : was) {
    if (!e.allow || std::any_of(is.begin(), is.end(), [&](const SettingsEdit& i) { return i.key == e.key; })) continue;
    e.allow = core::AllowSet{};
    out.push_back(std::move(e));
  }
  return out;
}

bool edit_behaviour(core::Behaviour& b, const SettingsEdit& e) {
  if (const std::string_view slot = allow_slot(e.key); !slot.empty()) {
    if (!e.allow) return false;
    if (e.allow->empty()) {
      b.allow.erase(std::string(slot));
    } else {
      b.allow[std::string(slot)] = *e.allow;
    }
    return true;
  }
  if (e.allow) return false;
  if (e.key == kSafetyKey) {
    const auto at = std::find(core::kSafetyLevels.begin(), core::kSafetyLevels.end(), e.text);
    if (!e.is_text || at == core::kSafetyLevels.end()) return false;
    b.safety = static_cast<core::Safety>(at - core::kSafetyLevels.begin());
    return true;
  }
  if (bool* flag = flag_key(b, e.key)) {
    if (e.is_text || e.is_number) return false;
    *flag = e.flag;
    return true;
  }
  if (const std::optional<RangeKey> number = number_key(b, e.key)) {
    if (!e.is_number) return false;
    *number->value = static_cast<float>(e.number);
    return true;
  }
  const std::optional<CountKey> count = count_key(b, e.key);
  const std::optional<std::uint32_t> n = whole_of(e);
  if (!count || !n) return false;
  *count->value = *n;
  return true;
}

constexpr std::string_view kEnabledKey = "enabled";

// The box's size stands in the file beside its width from the first edit on, so that a width is taken over once.
void keep_chat_size(toml::table& table, bool before) {
  toml::table* chat = table.get("chat") != nullptr ? table.get("chat")->as_table() : nullptr;
  if (chat == nullptr || chat->contains("size")) return;
  const auto width = (*chat)["width"].value<std::int64_t>();
  if (!width) return;
  if (before) chat->insert_or_assign("width", std::int64_t{width_before_size(*width)});
  chat->insert_or_assign("size", std::int64_t{ChatBoxSettings{}.size});
}

EditedSettings edit_settings(std::string_view text, const std::vector<SettingsEdit>& edits, bool probe_build) {
  EditedSettings out;
  toml::table table;
  if (!text.empty()) {
    if (parse_settings(text, probe_build).refused) {
      out.why = "refused";
      return out;
    }
    toml::parse_result parsed = toml::parse(text, std::string_view{"settings.toml"});
    if (!parsed) {
      out.why = "refused";
      return out;
    }
    table = std::move(parsed).table();
  } else {
    table.insert_or_assign("schema", 2);
  }
  keep_chat_size(table, true);
  for (const SettingsEdit& e : edits) {
    if (const std::string_view slot = allow_slot(e.key); !slot.empty() && e.allow) {
      // A slot's whole set, in place of the file's own (Characters › NPC types); an empty one leaves the file.
      if (table.get("allow") == nullptr) table.insert_or_assign("allow", toml::table{});
      toml::table* allow = table.get("allow")->as_table();
      if (allow == nullptr) {
        out.why = "not_a_table";
        return out;
      }
      if (e.allow->empty()) {
        allow->erase(slot);
      } else {
        allow->insert_or_assign(slot, allow_table(*e.allow));
      }
      if (allow->empty()) table.erase("allow");
      continue;
    }
    // `table.leaf`, or `reactions.<id>.leaf`: each table on the way is made when the file has none.
    toml::table* sub = &table;
    std::string_view leaf = e.key;
    int depth = 0;
    for (std::size_t dot = leaf.find('.'); dot != std::string_view::npos; dot = leaf.find('.')) {
      const std::string_view head = leaf.substr(0, dot);
      leaf.remove_prefix(dot + 1);
      if (head.empty() || ++depth > 2) {
        out.why = "unknown_key";
        return out;
      }
      if (sub->get(head) == nullptr) sub->insert_or_assign(head, toml::table{});
      sub = sub->get(head)->as_table();
      if (sub == nullptr) {
        out.why = "not_a_table";
        return out;
      }
    }
    if (leaf.empty() || (depth == 0 && leaf != kEnabledKey)) {  // `enabled` alone stands outside every table
      out.why = "unknown_key";
      return out;
    }
    if (e.is_text) {
      sub->insert_or_assign(leaf, e.text);
    } else if (e.is_number) {
      // A whole number goes as an integer, which a whole-number key needs (journey.pictures) and a number key reads
      // alike (range.*).
      if (std::isfinite(e.number) && e.number == std::floor(e.number) && std::fabs(e.number) < 9.0e15) {
        sub->insert_or_assign(leaf, static_cast<std::int64_t>(e.number));
      } else {
        sub->insert_or_assign(leaf, e.number);
      }
    } else {
      sub->insert_or_assign(leaf, e.flag);
    }
  }
  keep_chat_size(table, false);
  std::string written = proto::toml_keep(text, table);
  if (parse_settings(written, probe_build).refused) {
    out.why = "result_refused";
    return out;
  }
  out.ok = true;
  out.text = std::move(written);
  return out;
}

}  // namespace en::shell
