// settings.toml for the first in-game build (settings.hpp; ARCH §11.5).
#include "en/shell/settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <sstream>
#include <toml.hpp>

#include "en/proto/toml_check.hpp"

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

// ARCH §11.5's top-level tables and keys for later increments: accepted, not read in this build.
constexpr std::array<std::string_view, 5> kLater = {"ui", "budget", "safety", "hotkeys", "augur"};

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

std::string whole(float v) { return std::to_string(static_cast<long long>(v)); }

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
void read_chat(Reader& r, const toml::table& t, Settings& s) {
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "chat." + key;
    if (key == "width") {
      if (const auto n = r.count(v, where, kChatWidth)) s.chat.width = *n;
    } else if (key == "rows") {
      if (const auto n = r.count(v, where, kChatRows)) s.chat.rows = *n;
    } else if (key == "text_size") {
      if (const auto w = r.word(v, where, kChatTextSizes)) s.chat.text_size = static_cast<std::uint8_t>(*w);
    } else if (key == "opacity") {
      if (const auto n = r.count(v, where, kChatOpacity)) s.chat.opacity = *n;
    } else if (key == "times") {
      if (const auto b = r.boolean(v, where)) s.chat.times = *b;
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

// pacing (NPC §9.4): the two gaps in seconds, the window and the caps in whole numbers, within the core's bounds.
void read_pacing(Reader& r, const toml::table& t, Settings& s) {
  core::Pacing& p = s.behaviour.pacing;
  for (const auto& [k, v] : t) {
    const std::string key(k.str());
    const std::string where = "pacing." + key;
    if (key == "gap_s") {
      if (const auto n = r.number(v, where, core::Pacing::kGap)) p.gap_s = *n;
    } else if (key == "group_gap_s") {
      if (const auto n = r.number(v, where, core::Pacing::kGroupGap)) p.group_gap_s = *n;
    } else if (key == "window_s") {
      if (const auto n = r.count(v, where, core::Pacing::kWindow)) p.window_s = *n;
    } else if (key == "fight_max") {
      if (const auto n = r.count(v, where, core::Pacing::kFightMax)) p.fight_max = *n;
    } else if (key == "idle_max") {
      if (const auto n = r.count(v, where, core::Pacing::kIdleMax)) p.idle_max = *n;
    } else if (key == "talk_max") {
      if (const auto n = r.count(v, where, core::Pacing::kTalkMax)) p.talk_max = *n;
    } else {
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
        if (const auto n = r.count(rv, at, core::Reactions::kCooldown)) set.cooldown_s = *n;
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
    s.behaviour.allow[key] = std::move(set);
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
    } else {
      r.problem(where, "is not a key of settings.toml");
    }
  }
}

}  // namespace

LoadedSettings parse_settings(std::string_view text, bool probe_build) {
  LoadedSettings out;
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
    out.notes.clear();
  }
  return out;
}

bool is_behaviour_key(std::string_view key) noexcept {
  core::Behaviour b;
  if (key.rfind("features.", 0) == 0) return feature(b.features, key.substr(9)) != nullptr;
  if (key.rfind("range.", 0) == 0) return range_key(b.range, key.substr(6)).has_value();
  return key == kPoolJobsKey;
}

bool edit_behaviour(core::Behaviour& b, const SettingsEdit& e) {
  const std::string_view key = e.key;
  if (key.rfind("features.", 0) == 0) {
    bool* f = feature(b.features, key.substr(9));
    if (f == nullptr || e.is_text || e.is_number) return false;
    *f = e.flag;
    return true;
  }
  if (key.rfind("range.", 0) == 0) {
    const std::optional<RangeKey> rk = range_key(b.range, key.substr(6));
    if (!rk || !e.is_number) return false;
    *rk->value = static_cast<float>(e.number);
    return true;
  }
  // The Prepared lines card's batches per session (PAGES §4.5, §4.6.2): a whole number; check_behaviour holds its
  // bounds. The core reads it at its next step, so the next batch is held to it (NPC §9.5).
  if (key == kPoolJobsKey) {
    if (!e.is_number || !(e.number >= 0) || e.number != std::floor(e.number) || e.number > 1e9) return false;
    b.pools.max_jobs_per_session = static_cast<std::uint32_t>(e.number);
    return true;
  }
  return false;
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
  for (const SettingsEdit& e : edits) {
    const std::size_t dot = e.key.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == e.key.size() ||
        e.key.find('.', dot + 1) != std::string::npos) {
      out.why = "unknown_key";
      return out;
    }
    const std::string head = e.key.substr(0, dot);
    const std::string leaf = e.key.substr(dot + 1);
    toml::node* node = table.get(head);
    if (node == nullptr) {
      table.insert_or_assign(head, toml::table{});
      node = table.get(head);
    }
    toml::table* sub = node->as_table();
    if (sub == nullptr) {
      out.why = "not_a_table";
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
  std::ostringstream written;
  written << table << "\n";
  if (parse_settings(written.str(), probe_build).refused) {
    out.why = "result_refused";
    return out;
  }
  out.ok = true;
  out.text = written.str();
  return out;
}

}  // namespace en::shell
