// The own-initiative triggers (triggers.hpp; NPC §9.1).
#include "en/core/triggers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <toml.hpp>

#include "../content/schema.hpp"
#include "en/augur/events.hpp"
#include "en/augur/golden.hpp"
#include "en/augur/rules.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, kSpeakerRuleCount> kSpeakerNames = {"subject",
                                                                           "victim",
                                                                           "target",
                                                                           "nearest_engaged_recent",
                                                                           "nearest_side_witness",
                                                                           "nearest_subject_side_witness",
                                                                           "nearest_engaged_with_subject",
                                                                           "killer",
                                                                           "nearest_side_engaged",
                                                                           "addressee_or_side_listener",
                                                                           "nearest_witness"};
constexpr std::array<std::string_view, 8> kScopeNames = {"speaker",        "squad",           "speaker+other",
                                                         "speaker+status", "speaker+subject", "persona+stage",
                                                         "persona+item",   "global"};
constexpr std::array<std::string_view, 4> kLineNames = {"pool_then_seed", "seed", "pool", "live_then_seed"};
constexpr std::array<std::string_view, 3> kClassNames = {"combat", "ambient", "autonomous"};

// The kinds each speaker rule can answer: the actor it reads must be in the kind's payload (NPC §9.2).
constexpr std::array<std::string_view, 9> kSubjectKinds = {
    "LowHp", "Engaged", "Disengaged", "IdleNear", "Healed", "StatusStarted", "StatusBurst", "AutonomyTick", "CameNear"};
constexpr std::array<std::string_view, 4> kVictimKinds = {"Struck", "AllyDied", "FoeKilled", "CritLanded"};

bool rule_answers(SpeakerRule r, std::string_view kind) {
  const auto in = [&](auto&& list) { return std::find(list.begin(), list.end(), kind) != list.end(); };
  switch (r) {
    case SpeakerRule::Subject:
      return in(kSubjectKinds) || kind == "CameNear";
    case SpeakerRule::Victim:
      return in(kVictimKinds);
    case SpeakerRule::Target:
      return kind == "CalloutSent";
    case SpeakerRule::NearestEngagedRecent:
      return kind == "PlayerDied";
    case SpeakerRule::NearestSideWitness:
      return kind == "AllyDied" || kind == "FoeKilled";
    case SpeakerRule::NearestSubjectSideWitness:
      return kind == "StatusStarted" || kind == "StatusBurst";
    case SpeakerRule::NearestEngagedWithSubject:
      return kind == "Healed" || kind == "StatusStarted" || kind == "StatusBurst";
    case SpeakerRule::Killer:
      return kind == "FoeKilled";
    case SpeakerRule::NearestSideEngaged:
      return kind == "KilledNear";
    case SpeakerRule::AddresseeOrSideListener:
      return kind == "NpcSaid";
    case SpeakerRule::NearestWitness:
      return kind == "KilledNear" || kind == "BossFightEnded" || kind == "PlaceEntered" || kind == "ConversationEnded";
  }
  return false;
}

template <std::size_t N>
std::optional<std::size_t> index_of(const std::array<std::string_view, N>& names, std::string_view s) {
  const auto it = std::find(names.begin(), names.end(), s);
  if (it == names.end()) return std::nullopt;
  return static_cast<std::size_t>(it - names.begin());
}

std::string one_of_words(std::span<const std::string_view> names) {
  std::string out;
  for (const std::string_view n : names) out += (out.empty() ? "" : ", ") + std::string(n);
  return out;
}

class Reader {
 public:
  Reader(const ContentFile& f, Errors& errors) : check_(f.path, errors) {}

  std::optional<double> num(const toml::node& v, const std::string& at, double lo, double hi) {
    std::optional<double> d;
    if (const auto* f = v.as_floating_point()) d = f->get();
    if (const auto* i = v.as_integer()) d = static_cast<double>(i->get());
    if (!d || !std::isfinite(*d) || *d < lo || *d > hi) {
      check_.error(v, at, "must be a number from " + trim(lo) + " to " + trim(hi));
      return std::nullopt;
    }
    return d;
  }
  std::optional<std::int64_t> whole(const toml::node& v, const std::string& at, std::int64_t lo, std::int64_t hi) {
    const auto* i = v.as_integer();
    if (i == nullptr || i->get() < lo || i->get() > hi) {
      check_.error(v, at, "must be a whole number from " + std::to_string(lo) + " to " + std::to_string(hi));
      return std::nullopt;
    }
    return i->get();
  }
  template <std::size_t N>
  std::optional<std::size_t> word(const toml::node& v, const std::string& at,
                                  const std::array<std::string_view, N>& names) {
    const auto* s = v.as_string();
    const auto i = s != nullptr ? index_of(names, s->get()) : std::nullopt;
    if (!i) check_.error(v, at, "must be one of " + one_of_words(names));
    return i;
  }
  std::optional<bool> flag(const toml::node& v, const std::string& at) {
    const auto* b = v.as_boolean();
    if (b == nullptr) {
      check_.error(v, at, "must be true or false");
      return std::nullopt;
    }
    return b->get();
  }
  Checker& check() { return check_; }

 private:
  static std::string trim(double d) {
    std::string s = std::to_string(d);
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
  }
  Checker check_;
};

void read_limits(const toml::node& n, Reader& r, TriggerLimits& out) {
  const auto* t = n.as_table();
  if (t == nullptr) {
    r.check().error(n, "limits", "must be a table");
    return;
  }
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    const std::string at = "limits." + key;
    if (key == "squad_window_s") {
      if (const auto d = r.num(v, at, 1, 60)) out.squad_window_s = static_cast<float>(*d);
    } else if (key == "squad_radius_m") {
      if (const auto d = r.num(v, at, 1, 60)) out.squad_radius_m = static_cast<float>(*d);
    } else if (key == "max_labels") {
      if (const auto i = r.whole(v, at, 0, 8)) out.max_labels = static_cast<std::uint8_t>(*i);
    } else if (key == "quiet_after_conversation_s") {
      if (const auto d = r.num(v, at, 0, 30)) out.quiet_after_conversation_s = static_cast<float>(*d);
    } else if (key == "persona_suppress_m") {
      if (const auto d = r.num(v, at, 0, 40)) out.persona_suppress_m = static_cast<float>(*d);
    } else if (key == "heard_ttl_s") {
      if (const auto d = r.num(v, at, 1, 30)) out.heard_ttl_s = static_cast<float>(*d);
    } else {
      r.check().error(v, "limits", "has an unknown key " + shown(key));
    }
  }
}

std::optional<Trigger> read_trigger(const toml::table& t, const std::string& at, Reader& r) {
  Trigger tr;
  tr.line = line_of(t);
  bool ok = true;
  bool has_id = false, has_on = false, has_speaker = false, has_scope = false, has_prio = false, has_expiry = false,
       has_class = false, has_lines = false;
  const toml::node* match = nullptr;
  for (auto&& [k, v] : t) {
    const std::string key(k.str());
    const std::string path = at + "." + key;
    if (key == "id") {
      has_id = true;
      const auto* s = v.as_string();
      // Those of a companion who travels with the Tarnished with no body (O242), or visits them (O245), go by autonomy's
      // switch and period.
      const auto alone = [](std::string_view id) {
        return id == "autonomy" || id == "addressed" || id == "new_land" || id == "talk_ended" ||
               id == "visit";
      };
      if (s == nullptr || (!alone(s->get()) && !reaction_of(s->get()))) {
        r.check().error(v, path,
                        "must be a reaction of the catalogue (NPC 9.1), \"autonomy\", \"addressed\", \"new_land\", "
                        "\"talk_ended\" or \"visit\"");
        ok = false;
      } else {
        tr.id = s->get();
        tr.reaction = reaction_of(tr.id);
      }
    } else if (key == "on") {
      has_on = true;
      const auto* s = v.as_string();
      const auto kind = s != nullptr ? augur::kind_index(s->get()) : std::nullopt;
      if (!kind) {
        r.check().error(v, path, "must name an event kind of Augur's catalogue");
        ok = false;
      } else if (augur::waits_for(*kind).find("reserved seam") != std::string_view::npos) {
        r.check().error(v, path, "names a reserved seam, never emitted");
        ok = false;
      } else {
        tr.kind = *kind;
      }
    } else if (key == "match") {
      match = &v;
    } else if (key == "speaker") {
      has_speaker = true;
      if (const auto i = r.word(v, path, kSpeakerNames))
        tr.speaker = static_cast<SpeakerRule>(*i);
      else
        ok = false;
    } else if (key == "speaker_max_m") {
      if (const auto d = r.num(v, path, 1, 40))
        tr.speaker_max_m = static_cast<float>(*d);
      else
        ok = false;
    } else if (key == "scope") {
      has_scope = true;
      if (const auto i = r.word(v, path, kScopeNames))
        tr.scope = static_cast<Scope>(*i);
      else
        ok = false;
    } else if (key == "priority") {
      has_prio = true;
      if (const auto i = r.whole(v, path, 0, 9))
        tr.priority = static_cast<std::uint8_t>(*i);
      else
        ok = false;
    } else if (key == "expiry_s") {
      has_expiry = true;
      if (const auto d = r.num(v, path, 0.5, 30))
        tr.expiry_s = static_cast<float>(*d);
      else
        ok = false;
    } else if (key == "class") {
      has_class = true;
      if (const auto i = r.word(v, path, kClassNames))
        tr.cls = static_cast<LineClass>(*i);
      else
        ok = false;
    } else if (key == "lines") {
      has_lines = true;
      if (const auto i = r.word(v, path, kLineNames))
        tr.lines = static_cast<LineSource>(*i);
      else
        ok = false;
    } else if (key == "min_confidence") {
      if (const auto d = r.num(v, path, 0, 1))
        tr.min_confidence = static_cast<float>(*d);
      else
        ok = false;
    } else if (key == "until_banner") {
      if (const auto i = r.whole(v, path, 1, 65535))
        tr.until_banner = static_cast<std::uint16_t>(*i);
      else
        ok = false;
    } else if (key == "bypass_gap") {
      if (const auto b = r.flag(v, path))
        tr.bypass_gap = *b;
      else
        ok = false;
    } else {
      r.check().error(v, at, "has an unknown key " + shown(key));
      ok = false;
    }
  }
  const auto missing = [&](bool has, std::string_view key) {
    if (!has) {
      r.check().error(t, at, std::string(key) + " is missing");
      ok = false;
    }
  };
  missing(has_id, "id");
  missing(has_on, "on");
  missing(has_speaker, "speaker");
  missing(has_scope, "scope");
  missing(has_prio, "priority");
  missing(has_expiry, "expiry_s");
  missing(has_class, "class");
  missing(has_lines, "lines");
  if (!ok) return std::nullopt;
  const std::string_view kind = augur::kind_name(tr.kind);
  if (!rule_answers(tr.speaker, kind)) {
    r.check().error(t, at + ".speaker", "is a rule " + std::string(kind) + " cannot answer");
    ok = false;
  }
  if (match != nullptr) {
    const auto* m = match->as_table();
    if (m == nullptr) {
      r.check().error(*match, at + ".match", "must be a table of the kind's boolean fields");
      ok = false;
    } else {
      const auto fields = augur::kind_fields(tr.kind);
      for (auto&& [k, v] : *m) {
        const std::string name(k.str());
        const auto f =
            std::find_if(fields.begin(), fields.end(), [&](const augur::FieldInfo& x) { return x.name == name; });
        const auto* b = v.as_boolean();
        if (f == fields.end() || f->type != "bool" || b == nullptr) {
          r.check().error(v, at + ".match",
                          "names " + shown(name) + ", which is no boolean field of " + std::string(kind));
          ok = false;
          continue;
        }
        tr.match.emplace_back(name, b->get());
      }
    }
  }
  if (tr.bypass_gap && tr.cls != LineClass::Combat) {
    r.check().error(t, at + ".bypass_gap", "is for a Combat-class line alone");
    ok = false;
  }
  if (!ok) return std::nullopt;
  return tr;
}

}  // namespace

const char* to_string(SpeakerRule r) noexcept { return kSpeakerNames[static_cast<std::size_t>(r)].data(); }
const char* to_string(Scope s) noexcept { return kScopeNames[static_cast<std::size_t>(s)].data(); }
const char* to_string(LineSource s) noexcept { return kLineNames[static_cast<std::size_t>(s)].data(); }

proto::Expected<Triggers, std::vector<ContentError>> Triggers::parse(const ContentFile& file) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  Triggers out;
  const std::optional<toml::table> t = schema::parse(file, kContentFileMaxBytes, errors);
  if (t) {
    Reader r(file, errors);
    bool has_schema = false;
    for (auto&& [k, v] : *t) {
      const std::string key(k.str());
      if (key == "schema") {
        has_schema = true;
        if (const auto* i = v.as_integer(); i == nullptr || i->get() != 1) r.check().error(v, "schema", "must be 1");
      } else if (key == "limits") {
        read_limits(v, r, out.limits_);
      } else if (key == "trigger") {
        const auto* list = v.as_array();
        if (list == nullptr || !list->is_array_of_tables()) {
          r.check().error(v, "trigger", "must be an array of tables ([[trigger]])");
          continue;
        }
        std::size_t i = 0;
        for (const toml::node& row : *list) {
          if (auto tr = read_trigger(*row.as_table(), "trigger[" + std::to_string(i) + "]", r)) {
            out.rows_.push_back(std::move(*tr));
          }
          ++i;
        }
      } else {
        r.check().error(v, "(top)", "has an unknown key " + shown(key));
      }
    }
    if (!has_schema) errors.add(file.path, 0, "schema: is missing");
    // One row per (id, kind); the rows of an id agree on class and scope.
    for (std::size_t a = 0; a < out.rows_.size(); ++a) {
      for (std::size_t b = 0; b < a; ++b) {
        const Trigger& x = out.rows_[a];
        const Trigger& y = out.rows_[b];
        if (x.id != y.id) continue;
        if (x.kind == y.kind) {
          errors.add(file.path, x.line,
                     "trigger: " + shown(x.id) + " is on " + std::string(augur::kind_name(x.kind)) + " twice");
        } else if (x.cls != y.cls || x.scope != y.scope) {
          errors.add(file.path, x.line, "trigger: the rows of " + shown(x.id) + " differ in class or scope");
        }
      }
    }
    if (out.rows_.size() > 128) errors.add(file.path, 0, "trigger: more than 128 rows");
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  return out;
}

proto::Expected<Triggers, std::vector<ContentError>> Triggers::from(std::span<const ContentFile> others) {
  for (const ContentFile& f : others) {
    if (f.path == kTriggersPath) return parse(f);
  }
  return Triggers{};
}

std::vector<const Trigger*> Triggers::on(std::size_t kind) const {
  std::vector<const Trigger*> out;
  for (const Trigger& t : rows_) {
    if (t.kind == kind) out.push_back(&t);
  }
  return out;
}

const Trigger* Triggers::find(std::string_view id) const noexcept {
  for (const Trigger& t : rows_) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

Allow allowance_of(Reaction r) noexcept {
  switch (r) {
    case Reaction::Engaged:
    case Reaction::StruckHard:
    case Reaction::LowHp:
    case Reaction::AllyFell:
    case Reaction::FoeFell:
    case Reaction::PlayerFell:
    case Reaction::FoeFled:
    case Reaction::FoeHealed:
      return Allow::Combat;
    case Reaction::StatusSelf:
    case Reaction::StatusPlea:
    case Reaction::StatusWarn:
    case Reaction::StatusFoe:
      return Allow::StatusReactions;
    case Reaction::GreetPlayer:
      return Allow::GreetPlayer;
    case Reaction::GreetNpc:
    case Reaction::Answer:
      return Allow::NpcToNpc;
    case Reaction::StageTalk:
      return Allow::StageTalk;
    case Reaction::News:
      return Allow::News;
    case Reaction::Idle:
    case Reaction::SawKill:
    case Reaction::SawVictory:
      return Allow::Reactions;
  }
  return Allow::Reactions;
}

}  // namespace en::core
