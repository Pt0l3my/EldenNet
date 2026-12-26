// Augur's step: the rule evaluator, the modifiers, the payload builders and the audience (augur.hpp; ARCH §8.4,
// §8.5, §8.8, §8.9).
#include "en/augur/augur.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace en::augur {

namespace {

constexpr Mono kBossOutcomeWindowMs = 10000;  // Left or Unknown only once 10 s pass without either (§8.5)

// Who felled one that died, the Tarnished or anyone else: the death's own mark where the build tells it, else who
// struck last. (last_hit_by is a blow's: a second foe's late blow may stand there after the first one's killed.)
template <class Fallen>
std::optional<ChrHandle> feller(const Fallen& c) {
  return c.felled_by ? c.felled_by : c.last_hit_by;
}

std::string hex(std::uint64_t v) {
  char buf[24];
  std::snprintf(buf, sizeof buf, "%llx", static_cast<unsigned long long>(v));
  return buf;
}

// An actor as a key writes it: handles as #<hex>, which the golden files normalise.
std::string key_text(const ActorRef& a) {
  switch (a.kind) {
    case ActorRef::Kind::Player:
      return "player";
    case ActorRef::Kind::Persona:
      return "persona:" + std::to_string(a.id);
    case ActorRef::Kind::Card:
      return "card:" + std::to_string(a.id) + "#" + hex(a.handle.raw);
    case ActorRef::Kind::Mute:
      break;
  }
  return "#" + hex(a.handle.raw);
}

constexpr std::array<std::string_view, 11> kGroupWords = {"session", "world", "combat", "player", "flags", "text",
                                                          "ui",      "place", "camera", "params", "status"};
constexpr std::array<std::string_view, 5> kLevelWords = {"starting", "L1", "L2", "L3", "L4"};

struct Placeholders {
  std::array<std::pair<std::string_view, std::string>, 3> items{};
  std::size_t n = 0;
  void add(std::string_view name, std::string value) {
    if (n < items.size()) items[n++] = {name, std::move(value)};
  }
  [[nodiscard]] const std::string* find(std::string_view name) const {
    for (std::size_t i = 0; i < n; ++i) {
      if (items[i].first == name) return &items[i].second;
    }
    return nullptr;
  }
};

std::string render_key(const std::string& tmpl, const Placeholders& ph) {
  std::string out;
  std::size_t at = 0;
  while (at < tmpl.size()) {
    const std::size_t open = tmpl.find('{', at);
    if (open == std::string::npos) {
      out.append(tmpl, at, std::string::npos);
      break;
    }
    out.append(tmpl, at, open - at);
    const std::size_t close = tmpl.find('}', open);
    if (close == std::string::npos) break;  // the loader refused such a key
    const std::string* v = ph.find(std::string_view(tmpl).substr(open + 1, close - open - 1));
    out += v != nullptr ? *v : std::string("none");
    at = close + 1;
  }
  return out;
}

std::uint64_t subject_key(const SubjectRef& s) {
  switch (s.kind) {
    case SubjectRef::Kind::Chr:
      return s.handle.raw;
    case SubjectRef::Kind::Player:
      return 1ull << 63;
    case SubjectRef::Kind::World:
      break;
  }
  return (1ull << 63) | 1u;
}

float dist3(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

}  // namespace

Augur::Augur(WorldFacts facts) : world_(std::move(facts)), sources_(make_sources(SignalSet{})) {}

void Augur::set_rules(std::shared_ptr<const RuleSet> rules) {
  rules_ = std::move(rules);
  for (auto& v : by_signal_) v.clear();
  SignalSet used;
  if (rules_) {
    for (const Rule& r : rules_->rules()) {
      by_signal_[static_cast<std::size_t>(r.signal)].push_back(r.index);
      used.set(static_cast<std::size_t>(r.signal));
    }
  }
  world_.set_rule_count(rules_ ? rules_->rules().size() : 0);
  sources_ = make_sources(used);
  cooldowns_.clear();
  deferred_.clear();
}

void Augur::step(const AugurInput& input, Mono now, const AugurCtx& ctx, EventBatch& out) {
  ++step_;
  ++stats_.steps;
  next_index_ = 0;
  const std::size_t first = out.size();
  // 1. The world model takes the input. A loading screen first clears what §9 clears: engagements, squads, the K
  // store (barks and the conversation are the subscribers'). So does the title, where no loading screen was seen before.
  const bool loading = std::any_of(input.life.begin(), input.life.end(), [](const LifeFact& f) {
    return f.kind == FactKind::LoadingStarted || f.kind == FactKind::TitleReached;
  });
  if (loading) {
    world_.loading(rules_ ? rules_->rules() : std::span<const Rule>{});
    kstore_.clear();
  }
  kstore_.expire(now);
  if (input.snapshot != nullptr) world_.update(*input.snapshot, ctx);
  // 2 and 3. Each source in its order; its fires sorted and through the modifiers.
  Observations obs;
  std::vector<Pending> fires;
  for (const auto& src : sources_) {
    obs.clear();
    fires.clear();
    src->poll(input, now, world_, obs);
    if (rules_) evaluate(obs, now, ctx, fires);
    for (Pending& p : fires) p.source = src->id();
    emit_batch(fires, now, ctx, out);
    if (src->id() == SourceId::SnapshotDiff) resolve_deferred(now, false, ctx, out);
    if (src->id() == SourceId::Timer && !obs.facts.empty()) resolve_deferred(now, true, ctx, out);
  }
  // 4. Ids in dispatch order, and the audiences resolved and frozen.
  for (std::size_t i = first; i < out.size(); ++i) {
    out[i].id = EventId{step_, next_index_++};
    resolve_audience(out[i], ctx);
    if (out[i].event_class == Class::K) kstore_.freeze(out[i]);
  }
}

void Augur::evaluate(const Observations& obs, Mono now, const AugurCtx& ctx, std::vector<Pending>& fires) {
  (void)ctx;
  const auto rules = rules_->rules();
  for (const Sample& s : obs.samples) {
    for (const std::size_t ri : by_signal_[static_cast<std::size_t>(s.signal)]) {
      const Rule& r = rules[ri];
      DetState* st = nullptr;
      Pending p;
      p.rule = ri;
      p.subject = s.subject;
      switch (s.subject.kind) {
        case SubjectRef::Kind::Chr: {
          Tracker* tr = world_.find(s.subject.handle);
          if (tr == nullptr) continue;
          const std::uint8_t kind = tr->subject.kind == Subject::Kind::Persona ? kKindPersona : kKindGeneric;
          if ((r.subjects & kind) == 0 || tr->subject.kind == Subject::Kind::Player) continue;
          if (r.alive && tr->chr.dead) continue;
          if (r.in_combat && !WorldModel::combatant(*tr)) continue;
          st = &tr->det[ri];
          p.distance = std::isfinite(tr->chr.dist_m) ? tr->chr.dist_m : 0.0f;
          p.handle = tr->handle.raw;
          if (r.detect.kind == DetectorKind::Engagement) {
            if (!tr->transition || tr->transition->engaged != (r.detect.on == 0)) continue;
            p.transition = tr->transition;
            p.fire = Fire{s.t, s.t, s.value, s.value, 0};
            ++stats_.fires;
            fires.push_back(p);
            continue;
          }
          break;
        }
        case SubjectRef::Kind::Player: {
          if ((r.subjects & kKindPlayer) == 0) continue;
          if (r.alive && world_.player().p.dead) continue;
          if (r.in_combat && !world_.in_combat()) continue;
          st = &world_.player().det[ri];
          break;
        }
        case SubjectRef::Kind::World:
          if ((r.subjects & kKindWorld) == 0) continue;
          st = &world_.world().det[ri];
          break;
      }
      if (st == nullptr) continue;
      const DetectorSpec* spec = &r.detect;
      DetectorSpec ranged;
      if (r.detect.talk_range) {
        // CameNear's radius is the player's range.talk_m, re-armed that far plus rearm_add_m (DESIGN §6.5).
        ranged = r.detect;
        ranged.value = world_.tuning().talk_m;
        ranged.rearm = ranged.value + r.detect.rearm;
        spec = &ranged;
      }
      if (auto f = detect(*spec, r.debounce_ms, *st, s.t, s.value)) {
        p.fire = *f;
        ++stats_.fires;
        fires.push_back(p);
      }
    }
  }
  for (const Fact& f : obs.facts) {
    if (f.kind != Fact::Kind::Life) continue;
    for (const std::size_t ri : by_signal_[static_cast<std::size_t>(SignalId::Lifecycle)]) {
      const Rule& r = rules[ri];
      if (r.detect.kind != DetectorKind::Fact || r.detect.on != static_cast<std::uint8_t>(f.life.kind)) continue;
      Pending p;
      p.rule = ri;
      p.subject = SubjectRef{SubjectRef::Kind::World, {}};
      p.fire = Fire{now, now, Value::some(f.life.value), Value{}, 0};
      p.fact = f.life;
      ++stats_.fires;
      fires.push_back(p);
    }
  }
}

void Augur::emit_batch(std::vector<Pending>& fires, Mono now, const AugurCtx& ctx, EventBatch& out) {
  const auto rules = rules_ ? rules_->rules() : std::span<const Rule>{};
  // §8.9 step 3: by (priority, subject distance, handle); the rule's place in the set breaks a tie.
  std::stable_sort(fires.begin(), fires.end(), [&](const Pending& a, const Pending& b) {
    const Rule& ra = rules[a.rule];
    const Rule& rb = rules[b.rule];
    if (ra.priority != rb.priority) return ra.priority < rb.priority;
    if (a.distance != b.distance) return a.distance < b.distance;
    if (a.handle != b.handle) return a.handle < b.handle;
    return a.rule < b.rule;
  });
  for (Pending& p : fires) finish(p, now, ctx, out);
}

Event Augur::start_event(const Rule& rule, const Pending& p, Mono now) const {
  Event ev;
  ev.event_class = rule.cls;
  ev.t_mono_ms = now;
  const PlayerTrack& pl = world_.player();
  ev.t_play_ms = pl.ever ? pl.p.play_time_ms : 0;
  ev.journey = pl.ever ? pl.p.ng_lvl : 0;
  if (pl.ever) ev.place.block = pl.p.block;
  if (world_.world().place) {
    ev.place.place_id = world_.world().place->place_id;
    ev.place.region = world_.world().place->region;
  }
  switch (p.subject.kind) {
    case SubjectRef::Kind::Chr:
      if (const Tracker* tr = world_.find(p.subject.handle)) ev.subject = ActorRef::of(tr->subject, tr->handle);
      break;
    case SubjectRef::Kind::Player:
      ev.subject = ActorRef::player();
      break;
    case SubjectRef::Kind::World:
      break;
  }
  ev.confidence = rule.confidence;
  ev.source = p.source;
  ev.rule = rule.id;
  ev.priority = rule.priority;
  ev.distance_m = p.distance;
  ev.order_handle = p.handle;
  ev.radius = rule.radius;
  return ev;
}

bool Augur::finish(Pending& p, Mono now, const AugurCtx& ctx, EventBatch& out) {
  const Rule& rule = rules_->rules()[p.rule];
  Event ev = start_event(rule, p, now);
  Placeholders ph;
  ph.add("subject", ev.subject ? key_text(*ev.subject) : std::string("world"));
  const Tracker* tr = p.subject.kind == SubjectRef::Kind::Chr ? world_.find(p.subject.handle) : nullptr;
  const PlayerTrack& pl = world_.player();
  const auto actor_of = [&](ChrHandle h) -> std::optional<ActorRef> {
    if (pl.ever && h == pl.p.handle) return ActorRef::player();
    if (const Tracker* t = world_.find(h); t != nullptr && t->present) return ActorRef::of(t->subject, h);
    return std::nullopt;
  };
  const auto bars_of = [&](const proto::FixedVector<proto::BossBar, 3>& bars) {
    proto::FixedVector<BossRef, 3> out_bars;
    for (const proto::BossBar& b : bars) {
      const auto a = actor_of(b.handle);
      (void)out_bars.try_push_back(BossRef{a ? *a : ActorRef::mute(b.handle), b.name_id});
    }
    return out_bars;
  };

  // The payload, at emission (§8.5: builders registered in code).
  switch (rule.payload) {
    case PayloadId::Place: {
      if (!p.fire.x.present()) {
        ++stats_.refused;  // left for no place: nothing entered
        return false;
      }
      PlaceEntered e;
      e.place_id = static_cast<std::uint32_t>(p.fire.x.v);
      if (p.fire.prev.present()) e.prev = static_cast<std::uint32_t>(p.fire.prev.v);
      ph.add("place_id", std::to_string(e.place_id));
      ev.kind = e;
      break;
    }
    case PayloadId::BossStart: {
      ev.kind = BossFightStarted{bars_of(world_.world().boss.bars)};
      ph.add("fight_id", std::to_string(world_.fight() ? world_.fight()->ordinal : 0));
      break;
    }
    case PayloadId::BossOutcome: {
      if (!p.outcome) {
        // Victory and Death emit as soon as their evidence is seen; Left, or Unknown where a foe was lost to sight with its
        // bar still up, only when the window ends without either.
        p.fight = world_.fight() ? world_.fight()->ordinal : 0;
        deferred_.push_back(Deferred{p, p.fire.t_c + kBossOutcomeWindowMs});
        return false;
      }
      BossFightEnded e;
      e.outcome = *p.outcome;
      if (world_.fight() && world_.fight()->ordinal == p.fight) e.bars = bars_of(world_.fight()->bars);
      ph.add("fight_id", std::to_string(p.fight));
      ev.kind = e;
      break;
    }
    case PayloadId::TalkStart: {
      NativeTalkStarted e;
      if (tr != nullptr && tr->subject.kind == Subject::Kind::Persona) e.persona = tr->subject.persona;
      e.signals.popup = world_.world().ui.popup_talk_id.has_value();
      e.signals.talk_cam = world_.world().ui.talk_cam;
      e.signals.popup_menu = e.persona.has_value() && world_.world().ui.hud == proto::HudState::PopupMenu;
      e.signals.record = world_.world().ui.talk_speaker.has_value();
      e.signals.subtitle = world_.world().ui.subtitle;
      ev.kind = e;
      break;
    }
    case PayloadId::TalkEnd: {
      NativeTalkEnded e;
      if (tr != nullptr && tr->subject.kind == Subject::Kind::Persona) e.persona = tr->subject.persona;
      const auto& started = world_.world().native_talk_started;
      const Mono end = world_.world().native_talk_off.value_or(p.fire.t);
      e.held_ms = started && end >= *started ? static_cast<std::uint32_t>(end - *started) : 0;
      ev.kind = e;
      break;
    }
    case PayloadId::PlayerDied: {
      PlayerDied e;
      if (const auto by = feller(pl.p); pl.ever && by) e.killer = actor_of(*by);
      if (e.killer && e.killer->kind == ActorRef::Kind::Player) e.killer.reset();
      e.in_boss = world_.world().boss.active || std::any_of(deferred_.begin(), deferred_.end(), [&](const Deferred& d) {
                    return rules_->rules()[d.pending.rule].payload == PayloadId::BossOutcome;
                  });
      ev.kind = e;
      ev.object = e.killer;
      break;
    }
    case PayloadId::Mount:
      ev.kind = MountChanged{p.fire.x.truth()};
      break;
    case PayloadId::Struck: {
      Struck e;
      e.count = 1;
      e.frac_total = static_cast<float>(p.fire.amount);
      if (tr != nullptr) {
        e.vic = ActorRef::of(tr->subject, tr->handle);
        e.dmg_type = tr->chr.recv_dmg_type;
        e.hard = WorldModel::drop_within(tr->hist, p.fire.t, kHardWindowMs) >= kHardFraction;
        // The Tarnished's hit is read; an NPC attacker's waits for S7 (unknown, not unseen).
        if (pl.present && tr->chr.last_hit_by && *tr->chr.last_hit_by == pl.p.handle) {
          if (std::isfinite(tr->chr.dist_m) && tr->chr.dist_m > kWitnessM) {
            e.unseen = true;
          } else {
            e.att = ActorRef::player();
          }
        }
      } else if (p.subject.kind == SubjectRef::Kind::Player) {
        e.vic = ActorRef::player();
        e.hard = WorldModel::drop_within(pl.hist, p.fire.t, kHardWindowMs) >= kHardFraction;
        if (pl.p.last_hit_by) {
          // An unseen attack: last_hit_by names no tracked character, or one farther than 20 m.
          const Tracker* a = world_.find(*pl.p.last_hit_by);
          if (a == nullptr || !a->present || !std::isfinite(a->chr.dist_m) || a->chr.dist_m > kWitnessM) {
            e.unseen = true;
          } else {
            e.att = ActorRef::of(a->subject, a->handle);
          }
        }
      } else {
        return false;
      }
      ph.add("att", e.att ? key_text(*e.att) : std::string(e.unseen ? "unseen" : "none"));
      ev.object = e.att;
      ev.kind = e;
      break;
    }
    case PayloadId::LowHp:
      ev.kind = LowHp{ev.subject.value_or(ActorRef{}), static_cast<float>(p.fire.x.v)};
      break;
    case PayloadId::Healed:
      ev.kind = Healed{ev.subject.value_or(ActorRef{}), static_cast<float>(p.fire.amount)};
      break;
    case PayloadId::Engaged: {
      if (tr == nullptr || !p.transition) return false;
      ActorRef on = ActorRef::player();
      if (p.transition->foe) {
        const Tracker* foe = world_.find(*p.transition->foe);
        if (foe == nullptr) return false;
        on = ActorRef::of(foe->subject, foe->handle);
      }
      ev.kind = Engaged{ActorRef::of(tr->subject, tr->handle), on, p.transition->via, p.transition->squad};
      ev.object = on;
      ev.confidence = p.transition->conf;  // the branch's value
      ph.add("opponent", on.kind == ActorRef::Kind::Player ? std::string("player") : key_text(on));
      break;
    }
    case PayloadId::Disengaged: {
      if (tr == nullptr || !p.transition) return false;
      ev.kind = Disengaged{ActorRef::of(tr->subject, tr->handle), ActorRef::player(), p.transition->fled,
                           p.transition->why};
      ev.object = ActorRef::player();
      ev.confidence = p.transition->conf;
      ph.add("opponent", "player");
      break;
    }
    case PayloadId::AllyDied: {
      if (tr == nullptr) return false;
      // Live witnesses on its side within 20 m: the same card, or the same live team for a character that is no card
      // (the Tarnished's side holds those called to a fight, and no other character until S7).
      const SideId side = WorldModel::side_of(*tr);
      std::vector<std::pair<float, ChrHandle>> near;
      for (const Tracker& w : world_.trackers()) {
        if (!w.present || w.handle == tr->handle || w.chr.dead || WorldModel::side_of(w) != side) continue;
        if (w.subject.bodiless()) continue;
        const float d = dist3(w.chr.pos, tr->chr.pos);
        if (d <= kWitnessM) near.emplace_back(d, w.handle);
      }
      if (near.empty()) {
        ++stats_.refused;
        return false;
      }
      std::sort(near.begin(), near.end());
      AllyDied e;
      e.victim = ActorRef::of(tr->subject, tr->handle);
      e.side = side;
      for (std::size_t i = 0; i < near.size() && i < kMaxAudience; ++i) e.witnesses.push_back(near[i].second);
      ev.kind = std::move(e);
      break;
    }
    case PayloadId::Crit:
      ev.kind = CritLanded{ev.subject.value_or(ActorRef{})};
      ev.object = ActorRef::player();
      break;
    case PayloadId::Journey:
      ev.kind = JourneyChanged{static_cast<std::uint8_t>(p.fire.x.v)};
      ph.add("ng_lvl", std::to_string(static_cast<unsigned>(p.fire.x.v)));
      break;
    case PayloadId::DataReady:
      ev.kind = DataReady{};
      break;
    case PayloadId::Playthrough:
      ev.kind = PlaythroughReady{p.fact ? p.fact->key : PlaythroughKey{}};
      ph.add("slot", std::to_string(p.fact ? p.fact->key.slot : 0));
      break;
    case PayloadId::LoadingStarted:
      ev.kind = LoadingStarted{};
      break;
    case PayloadId::LoadingEnded:
      ev.kind = LoadingEnded{};
      break;
    case PayloadId::Title:
      ev.kind = TitleReached{};
      break;
    case PayloadId::Gate:
      ev.kind = GateChanged{p.fact && p.fact->value != 0};
      ph.add("active", p.fact && p.fact->value != 0 ? "open" : "closed");
      break;
    case PayloadId::Group: {
      const std::uint8_t g = p.fact ? p.fact->value : 0;
      ev.kind = GroupTripped{static_cast<proto::Group>(g < proto::kGroupCount ? g : 0)};
      ph.add("group", std::string(kGroupWords[g < kGroupWords.size() ? g : 0]));
      break;
    }
    case PayloadId::Ladder: {
      const std::uint8_t l = p.fact ? p.fact->value : 0;
      ev.kind = LadderChanged{static_cast<LadderLevel>(l < kLevelWords.size() ? l : 0)};
      ph.add("to", std::string(kLevelWords[l < kLevelWords.size() ? l : 0]));
      break;
    }
    // personas (MEM §1.1): each needs its subject to be a persona, or names it from the world.
    case PayloadId::PersonaSeen:
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Persona || tr->subject.bodiless()) return false;
      ev.kind = PersonaSeen{tr->subject.persona};
      break;
    case PayloadId::PersonaApproached:
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Persona) return false;
      ev.kind = PersonaApproached{tr->subject.persona};
      break;
    case PayloadId::PersonaAttacked:
      // The Tarnished's hit (an HP drop by the player); the hostility bits' path waits for S7's team_turned.
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Persona) return false;
      ev.kind = PersonaAttacked{tr->subject.persona, AttackVia::HpDrop};
      ev.object = ActorRef::player();
      break;
    case PayloadId::PersonaDied: {
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Persona) return false;
      if (proto::is_called(tr->chr)) return false;  // its phantom fell: the person lives
      const bool by_player = pl.ever && feller(tr->chr) == pl.p.handle;
      ev.kind = PersonaDied{tr->subject.persona, by_player};
      if (by_player) ev.object = ActorRef::player();
      break;
    }
    case PayloadId::NativeLineEnded:
    case PayloadId::NativeLineStarted: {
      // The talk record's line changed (WHY§1306): the line before has ended and the new one has started. Each half
      // has a builder and a rule of its own, so that the rules' priorities put a step's events in order (Engine's
      // K211): the end of a line before the end of its talk, the start of a talk before the start of its first
      // line. Each carries its line's id as talk_id and who spoke it: a character of this step's by its subject,
      // anyone else as a mute actor by the handle. A change with no line on this builder's side (none before the
      // first line, none after the last) is the other half's alone: no event here, and no refusal.
      const auto speaker_of = [&](const std::optional<ChrHandle>& h) -> std::optional<ActorRef> {
        if (!h) return std::nullopt;
        const auto a = actor_of(*h);
        return a ? *a : ActorRef::mute(*h);
      };
      const bool ended = rule.payload == PayloadId::NativeLineEnded;
      const Value& line = ended ? p.fire.prev : p.fire.x;
      if (!line.present()) return false;
      ev.kind = NativeLineHeard{speaker_of(ended ? world_.world().line_speaker_before : world_.world().ui.talk_speaker),
                                ended ? LinePhase::Ended : LinePhase::Started, static_cast<std::uint32_t>(line.v)};
      break;
    }
    case PayloadId::PersonaAway: {
      // The world's away_due rose (DESIGN §6.5): one event for each last-seen point come due, never twice at a point.
      // Each names its persona, who is not there to perceive it: its audience is the rule's (none, MEM §2.2).
      std::vector<PersonaId> due;
      world_.take_away_due(due);
      const std::string key = rule.key.empty() ? std::string() : render_key(rule.key, ph);
      bool any = false;
      for (const PersonaId persona : due) {
        Event one = ev;
        one.subject = ActorRef{ActorRef::Kind::Persona, ChrHandle{}, persona.index, 0};
        one.kind = PersonaAway{persona};
        const std::string k = key.empty() ? key : key + ":" + key_text(*one.subject);
        any = admit(rule, p, std::move(one), key.empty() ? nullptr : &k, now, ctx, out) || any;
      }
      return any;
    }
    case PayloadId::IdleNear:
      // A card's idle check (world.hpp's idle_due): the scheduler's gates hold its remark (NPC §9.4; O44).
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Card) return false;
      ev.kind = IdleNear{ActorRef::of(tr->subject, tr->handle)};
      break;
    case PayloadId::CameNear:
      // The persona and the Tarnished within range.talk_m for 1 s (DESIGN §6.5); the Tarnished is never concealed
      // until S7 and S8 verify crouching and invisibility (world.hpp's concealed_from), so it never waits yet.
      if (tr == nullptr || tr->subject.kind != Subject::Kind::Persona) return false;
      if (tr->subject.body == Subject::Body::WithTarnished) return false;  // always there: nobody comes near them
      if (world_.concealed_from(ActorRef::of(tr->subject, tr->handle))) return false;
      ev.kind = CameNear{ActorRef::of(tr->subject, tr->handle), ActorRef::player()};
      break;
    case PayloadId::AutonomyTick:
      // The phase second of a persona, or of a card's character at rest (world.hpp's autonomy_due): the scheduler's
      // gates decide.
      if (tr == nullptr || (tr->subject.kind != Subject::Kind::Persona && tr->subject.kind != Subject::Kind::Card)) {
        return false;
      }
      ev.kind = AutonomyTick{ActorRef::of(tr->subject, tr->handle)};
      break;
    case PayloadId::KilledNear: {
      // The Tarnished killed a character that is not a persona, and personas witnessed it within 20 m.
      if (tr == nullptr || tr->subject.kind == Subject::Kind::Persona || !pl.ever ||
          feller(tr->chr) != pl.p.handle) {
        return false;
      }
      KilledNear e;
      if (tr->subject.kind == Subject::Kind::Card) e.victim_card = tr->subject.card;
      std::vector<std::pair<float, std::uint32_t>> near;
      for (const Tracker& w : world_.trackers()) {
        if (!w.present || w.chr.dead || w.subject.kind != Subject::Kind::Persona || w.subject.bodiless()) continue;
        if (!ctx.persona_may_perceive(w.subject.persona)) continue;
        const float d = dist3(w.chr.pos, tr->chr.pos);
        if (d <= kWitnessM && world_.same_area(w.chr.block, tr->chr.block)) {
          near.emplace_back(d, w.subject.persona.index);
        }
      }
      if (near.empty()) {
        ++stats_.refused;  // no persona saw it
        return false;
      }
      std::sort(near.begin(), near.end());
      for (std::size_t i = 0; i < near.size() && i < kMaxAudience; ++i) {
        e.witnesses.push_back(PersonaId{near[i].second});
      }
      ev.kind = std::move(e);
      ev.object = ActorRef::player();
      break;
    }
    case PayloadId::FoughtBeside: {
      // Deferred with the boss's outcome; on a Victory, one event for each persona that fought there: present, alive,
      // not hostile and within 40 m of the Tarnished (DESIGN §6.5; whether it came as a summon waits for S7).
      if (!p.outcome) {
        p.fight = world_.fight() ? world_.fight()->ordinal : 0;
        deferred_.push_back(Deferred{p, p.fire.t_c + kBossOutcomeWindowMs});
        return false;
      }
      if (*p.outcome != BossOutcome::Victory || !pl.present) return false;
      std::int32_t boss = 0;
      if (world_.fight() && world_.fight()->ordinal == p.fight && !world_.fight()->bars.empty()) {
        boss = world_.fight()->bars[0].name_id;
      }
      ph.add("fight_id", std::to_string(p.fight));
      const std::string key = rule.key.empty() ? std::string() : render_key(rule.key, ph);
      bool any = false;
      for (const Tracker& w : world_.trackers()) {
        if (!w.present || w.chr.dead || w.subject.kind != Subject::Kind::Persona || world_.hostile(w.chr)) continue;
        if (w.subject.bodiless()) continue;  // there, and no part of the fight
        if (dist3(w.chr.pos, pl.p.pos) > kFoughtBesideM) continue;
        Event one = ev;
        one.subject = ActorRef::of(w.subject, w.handle);
        one.kind = FoughtBeside{w.subject.persona, boss};
        const std::string k = key.empty() ? key : key + ":" + key_text(*one.subject);
        any = admit(rule, p, std::move(one), key.empty() ? nullptr : &k, now, ctx, out) || any;
      }
      return any;
    }
  }

  // requires, the cooldown and class handling (admit), once the key's placeholders are known.
  const std::string key = rule.key.empty() ? std::string() : render_key(rule.key, ph);
  return admit(rule, p, std::move(ev), rule.key.empty() ? nullptr : &key, now, ctx, out);
}

bool Augur::admit(const Rule& rule, const Pending& p, Event ev, const std::string* key, Mono now, const AugurCtx& ctx,
                  EventBatch& out) {
  // requires, evaluated at emission: false suppresses the fire, and its edge is consumed.
  if (rule.requires_id != kAlwaysTrue && !ctx.eval(rule.requires_id, EvalScope{&ev})) {
    ++stats_.by_requires;
    return false;
  }
  // One death is told once: its other signs come before the Tarnished lives again.
  if (std::holds_alternative<PlayerDied>(ev.kind) && world_.death_told()) {
    ++stats_.by_dedup;
    return false;
  }
  // cooldown, per (rule, subject), in mono time: suppressed, never deferred.
  if (cooldowns_.cooling(rule.index, subject_key(p.subject), now, rule.cooldown_s)) {
    ++stats_.by_cooldown;
    return false;
  }
  if (key != nullptr) ev.key = std::make_shared<const std::string>(*key);
  // class handling.
  switch (rule.cls) {
    case Class::P:
      if (rule.dedup_s > 0 && ev.key && dedup_.duplicate(*ev.key, ev.t_play_ms, rule.dedup_s)) {
        ++stats_.by_dedup;
        return false;
      }
      break;
    case Class::K: {
      const KStore::Result r = kstore_.put(ev, rule.index, now, rule.merge_ms, rule.ttl_s);
      if (r.merged) ++stats_.merged;
      if (!r.emit) return false;
      break;
    }
    case Class::T:
      break;
  }
  ev.interrupts = rule.interrupts | kind_interrupts(ev);
  if (std::holds_alternative<PlayerDied>(ev.kind)) world_.note_player_died(now);
  ++stats_.emitted;
  out.push_back(std::move(ev));
  return true;
}

void Augur::resolve_deferred(Mono now, bool timer, const AugurCtx& ctx, EventBatch& out) {
  for (std::size_t i = 0; i < deferred_.size();) {
    Deferred& d = deferred_[i];
    std::optional<BossOutcome> outcome;
    const auto& f = world_.fight();
    if (f && f->ordinal == d.pending.fight) {
      const std::optional<Mono> won =
          f->victory_at && f->fell_at ? std::min(f->victory_at, f->fell_at) : f->victory_at ? f->victory_at : f->fell_at;
      if (won && (!f->died_at || *won <= *f->died_at)) {
        outcome = BossOutcome::Victory;
      } else if (f->died_at) {
        outcome = BossOutcome::Death;
      }
    }
    if (!outcome && timer && now >= d.deadline) {
      const bool unseen = f && f->ordinal == d.pending.fight && std::any_of(f->foes.begin(), f->foes.end(), [](const Barred& b) {
                            return b.lost && !b.fell;
                          });
      outcome = unseen ? BossOutcome::Unknown : BossOutcome::Left;
    }
    if (!outcome) {
      ++i;
      continue;
    }
    Pending p = d.pending;
    p.outcome = outcome;
    p.source = timer ? SourceId::Timer : SourceId::SnapshotDiff;
    deferred_.erase(deferred_.begin() + static_cast<std::ptrdiff_t>(i));
    finish(p, now, ctx, out);
  }
}

std::vector<PersonaId> Augur::in_hearing(const std::optional<ActorRef>& partner, const AugurCtx& ctx) const {
  Event ev;
  ev.event_class = Class::P;
  ev.subject = ActorRef::player();
  ev.object = partner;
  ev.radius = Radius::Speech;
  resolve_audience(ev, ctx);
  std::vector<PersonaId> out;
  out.reserve(ev.audience.size());
  for (const AudienceEntry& a : ev.audience) out.push_back(a.persona);
  return out;
}

void Augur::resolve_audience(Event& ev, const AugurCtx& ctx) const {
  ev.audience.clear();
  // Where the persona it names stands, if present (MEM §2.2's last-seen point): its subject's. Not where a phantom of
  // it was called to: nobody would look for it there. Nor where one with no body is: nobody would find it there.
  ev.spot.reset();
  const Tracker* named = ev.subject ? world_.find(ev.subject->handle) : nullptr;
  if (ev.subject && ev.subject->kind == ActorRef::Kind::Persona &&
      (named == nullptr || (!proto::is_called(named->chr) && !named->subject.bodiless()))) {
    const auto pos = world_.position(*ev.subject);
    const auto block = world_.block(*ev.subject);
    if (pos && block) ev.spot = Spot{*pos, *block};
  }
  // The Tarnished's audience (DESIGN §5.4), with no row of its own: a party to the event (its subject or object), or
  // within the kind's radius of its origin and in the same area, as a persona would be.
  const bool party = (ev.subject && ev.subject->kind == ActorRef::Kind::Player) ||
                     (ev.object && ev.object->kind == ActorRef::Kind::Player);
  ev.seen = false;
  if (std::holds_alternative<PlaceEntered>(ev.kind)) {  // a place reached: those who travel along with no body (O242)
    for (const PersonaId id : ctx.travelling()) {
      if (ctx.persona_may_perceive(id)) ev.audience.push_back(AudienceEntry{id, How::Witnessed});
    }
  }
  if (ev.radius == Radius::None) return;
  if (ev.radius == Radius::Subject) {
    // "The persona only" (MEM §1.1): the subject, direct, when it is a persona that may perceive.
    ev.seen = party;
    if (ev.subject && ev.subject->kind == ActorRef::Kind::Persona) {
      const PersonaId id{ev.subject->id};
      if (ctx.persona_may_perceive(id)) ev.audience.push_back(AudienceEntry{id, How::Direct});
    }
    return;
  }
  // Origin: the subject's position; the Tarnished's for the Tarnished's and the world's events.
  const ActorRef origin_actor = ev.subject && ev.subject->kind != ActorRef::Kind::Player ? *ev.subject : ActorRef::player();
  auto origin = world_.position(origin_actor);
  auto origin_block = world_.block(origin_actor);
  if (!origin || !origin_block) {
    origin = world_.position(ActorRef::player());
    origin_block = world_.block(ActorRef::player());
  }
  ev.seen = party;
  if (!ev.seen && origin && origin_block) {
    const auto me = world_.position(ActorRef::player());
    const auto my_block = world_.block(ActorRef::player());
    ev.seen = me && my_block && dist3(*me, *origin) <= radius_m(ev.radius) && world_.same_area(*my_block, *origin_block);
  }
  // Those with no body (O242). What one says, and what is said to one, reaches it and the Tarnished, and no one else.
  const auto without_body = [this](const std::optional<ActorRef>& who) -> const Tracker* {
    if (!who || who->kind != ActorRef::Kind::Persona) return nullptr;
    const Tracker* t = world_.find(who->handle);
    return t != nullptr && t->present && t->subject.bodiless() ? t : nullptr;
  };
  if (const Tracker* t = without_body(ev.subject) != nullptr ? without_body(ev.subject) : without_body(ev.object)) {
    if (ctx.persona_may_perceive(t->subject.persona)) ev.audience.push_back(AudienceEntry{t->subject.persona, How::Direct});
    return;
  }
  // The addressee of speech hears it directly, wherever the Tarnished's place reads (MEM §1.1: "direct for the
  // addressee"): a conversation's partner is spoken to, whatever block the snapshot gives the Tarnished.
  if (ev.radius == Radius::Speech && ev.object && ev.object->kind == ActorRef::Kind::Persona) {
    for (const Tracker& t : world_.trackers()) {
      if (!t.present || t.chr.dead || t.subject.kind != Subject::Kind::Persona) continue;
      if (!(ActorRef::of(t.subject, t.handle) == *ev.object) || !ctx.persona_may_perceive(t.subject.persona)) continue;
      ev.audience.push_back(AudienceEntry{t.subject.persona, How::Direct});
      break;
    }
  }
  if (!origin || !origin_block) return;
  const float radius = radius_m(ev.radius);
  // The Tarnished's own words reach whoever may notice them from where they stand, in view (the owner, 2026-12-26).
  const bool call = ev.radius == Radius::Speech && ev.subject && *ev.subject == ActorRef::player();
  struct Cand {
    float d;
    std::uint64_t handle;
    AudienceEntry entry;
  };
  std::vector<Cand> cands;
  for (const Tracker& t : world_.trackers()) {
    if (!t.present || t.chr.dead || t.subject.kind != Subject::Kind::Persona) continue;  // alive (MEM §1.2)
    if (!ctx.persona_may_perceive(t.subject.persona)) continue;
    if (t.subject.bodiless() && ev.radius != Radius::Speech) continue;  // a deed is travelled with, below
    if (t.subject.shut_in) continue;  // what is said to it, it was given above
    const float d = dist3(t.chr.pos, *origin);
    const bool called = call && t.chr.on_screen && d <= world_.tuning().talk_m;
    if ((d > radius && !called) || !world_.same_area(t.chr.block, *origin_block)) continue;
    const ActorRef me = ActorRef::of(t.subject, t.handle);
    How how = How::Witnessed;
    if ((ev.subject && *ev.subject == me) || (ev.object && *ev.object == me)) {
      how = How::Direct;
    } else if (ev.radius == Radius::Speech) {
      how = How::Overheard;
    }
    cands.push_back(Cand{d, t.handle.raw, AudienceEntry{t.subject.persona, how}});
  }
  std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
    return a.d != b.d ? a.d < b.d : a.handle < b.handle;
  });
  for (const Cand& c : cands) {
    if (ev.audience.size() >= kMaxAudience) break;
    if (std::any_of(ev.audience.begin(), ev.audience.end(),
                    [&](const AudienceEntry& a) { return a.persona == c.entry.persona; })) {
      continue;
    }
    ev.audience.push_back(c.entry);
  }
  // A deed, and a place reached: whoever travels with the Tarnished without a body took it in if the Tarnished did,
  // near a grace or not (O242). It stands after everyone who was there.
  if (ev.radius == Radius::Speech || !ev.seen) return;
  for (const PersonaId id : ctx.travelling()) {
    if (ev.audience.size() >= kMaxAudience) break;
    if (!ctx.persona_may_perceive(id)) continue;
    if (std::any_of(ev.audience.begin(), ev.audience.end(), [&](const AudienceEntry& a) { return a.persona == id; })) continue;
    ev.audience.push_back(AudienceEntry{id, How::Witnessed});
  }
}

}  // namespace en::augur
