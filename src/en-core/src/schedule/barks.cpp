// The bark scheduler (barks.hpp; NPC §9, DESIGN §9.4).
#include "en/core/barks.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "en/core/fight_lines.hpp"
#include "en/core/light_check.hpp"
#include "en/core/pool_path.hpp"
#include "en/augur/golden.hpp"

namespace en::core {

namespace {

constexpr std::uint64_t kTarnishedGroup = 0xFFFF'FFFF'0000'0000ull;  // the Tarnished's side counts as one group
constexpr std::uint64_t kLoneGroup = 0x8000'0000'0000'0000ull;       // a speaker in no squad: a group of its own
constexpr std::size_t kMaxRemembered = 512;

std::string hex(std::uint64_t v) {
  char buf[20];
  std::snprintf(buf, sizeof buf, "%llx", static_cast<unsigned long long>(v));
  return buf;
}

// Whether the trigger's boolean fields hold for the event, as the golden form writes its payload.
bool matches(const Trigger& t, const augur::Event& ev) {
  if (t.match.empty()) return true;
  const augur::HandleNamer namer = [](augur::ChrHandle h) { return hex(h.raw); };
  const nlohmann::ordered_json j = augur::event_json(ev, namer);
  const auto& payload = j["payload"];
  for (const auto& [field, want] : t.match) {
    if (!payload.contains(field) || !payload[field].is_boolean() || payload[field].get<bool>() != want) return false;
  }
  return true;
}

// The actor the event's own other side is: whether it is the Tarnished (the pool key's opponent bucket).
bool against_other(const augur::Event& ev) {
  using augur::ActorRef;
  const auto other = [](const ActorRef& a) { return a.kind != ActorRef::Kind::Player; };
  if (const auto* e = std::get_if<augur::Engaged>(&ev.kind)) return other(e->opponent) && other(e->subject);
  if (const auto* e = std::get_if<augur::Struck>(&ev.kind)) return e->att && other(*e->att) && other(e->vic);
  if (const auto* e = std::get_if<augur::FoeKilled>(&ev.kind)) return other(e->by) && other(e->victim);
  return false;
}

}  // namespace

std::string_view hour_word(const std::optional<proto::Clock>& c) noexcept {
  if (!c) return "-";
  const int h = c->h;
  if (h >= 5 && h < 7) return "dawn";
  if (h >= 7 && h < 17) return "day";
  if (h >= 17 && h < 20) return "dusk";
  return "night";
}

std::uint32_t label_hold_ms(std::string_view text) noexcept {
  std::size_t chars = 0;
  for (const char c : text) {
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++chars;
  }
  const std::uint64_t ms = 1000 + 60 * chars;
  return static_cast<std::uint32_t>(std::clamp<std::uint64_t>(ms, 1800, 3500));
}

augur::Motive motive_of(Reaction r) noexcept { return static_cast<augur::Motive>(1 + static_cast<std::size_t>(r)); }

const char* to_string(BarkNote::What w) noexcept {
  switch (w) {
    case BarkNote::What::Admitted:
      return "admitted";
    case BarkNote::What::Shown:
      return "shown";
    case BarkNote::What::Dropped:
      return "dropped";
  }
  return "admitted";
}

void Barks::set_content(const Triggers* triggers, const Directory* personas) noexcept {
  triggers_ = triggers;
  personas_ = personas;
}

void Barks::clear() {
  own_.clear(pacer_);
  clear_generic();
  approach_.clear();
  pairs_.clear();
  arrivals_.clear();
  answered_.clear();
  pacer_.clear_persona();
  displays_.clear();
  state_.clear();
  engaged_at_.clear();
  squad_of_.clear();
  struck_first_.clear();
  native_was_ = false;
  native_ended_.reset();
}

void Barks::start_playthrough() {
  clear();
  pacer_.restart();
}

void Barks::clear_generic() {
  live_.clear(pacer_);
  if (asked_) cancel_.push_back(asked_->request);
  asked_.reset();
  said_.clear();
  pacer_.clear_generic();
  pending_.clear();
}

std::uint64_t Barks::group_of(const BarkActor& sp) noexcept {
  if (sp.squad != 0) return sp.squad;
  if (sp.side.kind == augur::SideId::Kind::Tarnished) return kTarnishedGroup;
  return kLoneGroup | sp.handle.raw;
}

std::string Barks::key_of(const Trigger& t, const augur::Event& ev, const BarkActor& sp) const {
  const std::string speaker = t.id + "|s:" + hex(sp.handle.raw);
  switch (t.scope) {
    case Scope::Global:
      return t.id;
    case Scope::Speaker:
      return speaker;
    case Scope::Squad: {
      // The victim's side for a death (its own squad: it has left it), else the speaker's.
      augur::SquadId squad = sp.squad;
      std::optional<augur::ChrHandle> victim;
      if (const auto* d = std::get_if<augur::AllyDied>(&ev.kind)) victim = d->victim.handle;
      if (const auto* k = std::get_if<augur::FoeKilled>(&ev.kind)) victim = k->victim.handle;
      if (victim) {
        if (const auto it = squad_of_.find(victim->raw); it != squad_of_.end()) squad = it->second;
      }
      if (const auto* e = std::get_if<augur::Engaged>(&ev.kind); e != nullptr && e->squad != 0) squad = e->squad;
      return squad != 0 ? t.id + "|q:" + std::to_string(squad) : speaker;
    }
    case Scope::SpeakerOther:
    case Scope::SpeakerSubject: {
      std::string other = "player";
      if (ev.object && ev.object->kind != augur::ActorRef::Kind::Player) other = hex(ev.object->handle.raw);
      if (ev.subject && ev.subject->handle != sp.handle && ev.subject->kind != augur::ActorRef::Kind::Player) {
        other = hex(ev.subject->handle.raw);
      }
      return speaker + "/o:" + other;
    }
    case Scope::SpeakerStatus: {
      std::string status = "-";
      if (const auto* s = std::get_if<augur::StatusStarted>(&ev.kind)) status = proto::to_string(s->status);
      if (const auto* s = std::get_if<augur::StatusBurst>(&ev.kind)) status = proto::to_string(s->status);
      return speaker + "/st:" + status;
    }
    case Scope::PersonaStage:
    case Scope::PersonaItem:
      return t.id + "|p:" + std::to_string(sp.persona);
  }
  return speaker;
}

std::string idle_ctx(const BarkWorld& w) {
  const std::string region = w.region.empty() ? std::string("-") : std::string(w.region.view());
  return region + ":" + std::string(hour_word(w.clock)) + ":-";
}

std::string answer_key(augur::Motive heard) {
  if (heard == motive_of(Reaction::Idle)) return "answer:idle";
  if (heard == motive_of(Reaction::GreetNpc)) return "answer:greet_npc";
  return "answer";
}

bool meets_others(const Trigger& t) noexcept {
  const std::string_view kind = augur::kind_name(t.kind);
  return kind == "Engaged" || kind == "Struck" || kind == "FoeKilled";  // against_other's three
}

Barks::Lines Barks::held_lines(const Trigger& t, const BarkActor& sp, bool vs_other, const BarkWorld& w,
                               std::string_view line) const {
  Lines out;
  const bool seeds = t.lines != LineSource::Pool;
  // A card has no live line: a `live_then_seed` row is its generated lines, then its seeds.
  const bool pool = t.lines == LineSource::Pool || t.lines == LineSource::PoolThenSeed || !line.empty();
  std::string ctx = vs_other ? "vs:other" : "vs:tarnished";
  if (t.reaction == Reaction::Idle) ctx = idle_ctx(w);
  if (!line.empty()) ctx = kCalmCtx;
  if (sp.card != nullptr) {
    const Card& c = *sp.card;
    const std::string variant = sp.ref.variant < c.variants.size() ? c.variants[sp.ref.variant].id : std::string("-");
    out.key = c.id + "@" + c.hash + "/" + variant + "/" + (line.empty() ? t.id : std::string(line)) + "/" + ctx;
    if (pool && pools_ != nullptr) {
      // NPC §9.5: an idle key falls back over its weather and time before the seeds; any other key is exact.
      std::span<const LineRef> found;
      if (t.reaction == Reaction::Idle) {
        auto [key, lines] = pools_->idle(out.key);
        out.key = std::move(key);
        found = lines;
      } else {
        found = pools_->lines(out.key);
      }
      out.generated.assign(found.begin(), found.end());
    }
    if (seeds) {
      if (const auto it = c.seed.find(t.id); it != c.seed.end()) {
        for (std::size_t i = 0; i < it->second.size(); ++i) {
          out.seeds.push_back(LineRef{seed_line_id(c.id, t.id, i), it->second[i], false});
        }
      }
    }
    return out;
  }
  if (sp.is_persona() && personas_ != nullptr && sp.persona < personas_->size()) {
    const Persona& p = personas_->persona(sp.persona);
    // NPC §9.5's persona key: its stage the active one (OwnHost::stage; the base stage without it), its hash covering
    // the player's layer; its generated lines (part e) before its seeds, as a card's. A persona's key is never idle.
    const std::size_t at = host_ != nullptr && host_->stage ? host_->stage(sp.persona) : 0;
    const PersonaStage* st = p.stages.empty() ? nullptr : &p.stages[std::min(at, p.stages.size() - 1)];
    const std::string stage = st == nullptr ? std::string("-") : st->id;
    out.key =
        std::string(kPersonaCardPrefix) + p.id + "@" + persona_pool_hash(p) + "/" + stage + "/" + t.id + "/" + ctx;
    if (st != nullptr && !st->fights) return out;  // K278: a stage at which it cannot fight has no combat line
    if (pool && pools_ != nullptr) {
      const std::span<const LineRef> found = pools_->lines(out.key);
      out.generated.assign(found.begin(), found.end());
    }
    if (!seeds) return out;
    // The active stage's own set where one stands, else the persona's (Persona::seed_at; Lore's S1, K278).
    // A stage's own lines take ids of their own, so the said sets never take one set's line for the other's.
    const std::vector<std::string> lines = p.seed_at(st == nullptr ? 0 : std::min(at, p.stages.size() - 1), t.id);
    const std::string source = "persona:" + p.id + (lines != p.seed_at(0, t.id) ? "@" + stage : std::string());
    for (std::size_t i = 0; i < lines.size(); ++i) {
      out.seeds.push_back(LineRef{seed_line_id(source, t.id, i), lines[i], false});
    }
  }
  return out;
}

Barks::Lines Barks::lines_of(const Trigger& t, const BarkActor& sp, bool vs_other, const BarkWorld& w,
                             std::string_view line) const {
  Lines out = held_lines(t, sp, vs_other, w, line);
  if (refused_) {
    const auto no = [&](const LineRef& l) { return refused_(l.text); };
    std::erase_if(out.generated, no);
    std::erase_if(out.seeds, no);
  }
  return out;
}

bool Barks::request(const Trigger& t, const augur::Event& ev, std::uint32_t order, const BarkWorld& w,
                    const BarkContext& ctx, BarksOut& out, const Between* between) {
  // A `live_then_seed` row is a persona's own line (OwnLines'), or here a line between cards.
  if (!t.reaction || (t.lines == LineSource::LiveThenSeed) != (between != nullptr) || !matches(t, ev)) return false;
  const bool vs_other = against_other(ev);
  const LineAsk ask{&t, ev.confidence, w.epoch, false};
  const Behaviour defaults;
  const Behaviour& b = ctx.behaviour != nullptr ? *ctx.behaviour : defaults;
  const PlayMs cooldown = PlayMs{b.reactions.at(*t.reaction).cooldown_s} * 1000;
  const auto pace_key = [&](const BarkActor& a) {
    return between != nullptr && !between->pace_key.empty() ? between->pace_key : key_of(t, ev, a);
  };
  // The nearest one a rule held back, told when nobody else spoke.
  struct Nearest {
    const BarkActor* actor = nullptr;
    Held held = Held::None;
    PaceWhy pace;
  } nearest_held;
  const auto held_back = [&](const BarkActor& a, Held h, PaceWhy pace) {
    if (nearest_held.actor == nullptr || a.dist_m < nearest_held.actor->dist_m) nearest_held = {&a, h, pace};
    return false;
  };
  const Eligible eligible = [&](const BarkActor& a) {
    // A line between cards: the Tarnished near enough to overhear it, and the one it is said to there to hear it.
    if (between != nullptr) {
      const BarkActor* to = between->to;
      if (!a.is_card() || a.dist_m > b.range.hear_m || to == nullptr || to->handle == a.handle || !to->present ||
          to->dead || to->side != a.side || dist3(to->pos, a.pos) > kSpeechM) {
        return false;
      }
    }
    if (const Held h = gate(ask, a, w, ctx); h != Held::None) return held_back(a, h, {});
    if (const PaceWhy k = pacer_.key_why(pace_key(a), w.now.play); k.hold != PaceHold::None) {
      return held_back(a, Held::None, k);
    }
    // A persona's cooldown from its record, which a reload keeps (spoke_pt).
    if (a.is_persona() && host_ != nullptr && host_->spoke) {
      if (const auto pt = host_->spoke(a.persona, t.id); pt && *pt + cooldown > w.now.play) {
        return held_back(a, Held::None, {PaceHold::Cooldown, *pt + cooldown});
      }
    }
    if (t.cls == LineClass::Combat && !t.bypass_gap) {
      if (const PaceWhy g = pacer_.group_why(group_of(a), w.now.play); g.hold != PaceHold::None) {
        return held_back(a, Held::None, g);
      }
    }
    return (between == nullptr && fighter(t, a) != nullptr) ||
           lines_of(t, a, vs_other, w, between != nullptr ? std::string_view(between->line) : std::string_view()).any();
  };
  const auto speaker = pick_speaker(t, ev, w, eligible);
  if (!speaker) {
    if (nearest_held.actor != nullptr) {
      std::string why = nearest_held.held != Held::None ? std::string("gate:") + to_string(nearest_held.held)
                                                        : std::string(why_word(nearest_held.pace.hold));
      out.refused.push_back(Refused{t.id, nearest_held.actor->handle, nearest_held.actor->ref, std::move(why),
                                    nearest_held.pace.until, w.now.mono, nearest_held.actor->on_screen});
    }
    return false;
  }
  const BarkActor* sp = w.find(*speaker);
  if (sp == nullptr) return false;
  PaceRequest r;
  r.id = next_request_++;
  r.cls = t.cls;
  r.priority = t.priority;
  r.event_mono = ev.t_mono_ms;
  r.order = order;
  r.deadline = ev.t_mono_ms + static_cast<Mono>(t.expiry_s * 1000.0f + 0.5f);
  r.key = pace_key(*sp);
  r.generic_key = !sp->is_persona();
  r.cooldown_ms = cooldown;
  r.group = group_of(*sp);
  r.speaker = sp->handle.raw;
  r.exempt = t.bypass_gap;
  r.epoch = w.epoch;
  Pending p{&t, sp->handle, ev.id, ev.t_mono_ms, ev.confidence, vs_other, {}, std::nullopt};
  if (between != nullptr) {
    p.line = between->line;
    p.to = between->to->ref;
  }
  pending_[r.id] = std::move(p);
  pacer_.add(std::move(r));
  return true;
}

// NPC §9.8's `greet_npc` between two cards of one side that have just come near each other: the one nearer the
// Tarnished greets the other, or the other way round where it may not speak; the pair's cooldown holds either way.
void Barks::greetings(const std::vector<augur::Event>* events, const BarkWorld& w, const BarkContext& ctx,
                      BarksOut& out) {
  const Trigger* t = triggers_ != nullptr ? triggers_->find(to_string(Reaction::GreetNpc)) : nullptr;
  if (t == nullptr || t->lines != LineSource::LiveThenSeed) return;
  const Mono life = static_cast<Mono>(t->expiry_s * 1000.0f + 0.5f);
  if (events != nullptr) {
    for (const augur::Event& ev : *events) {
      const auto* c = std::get_if<augur::CameNear>(&ev.kind);
      if (c == nullptr) continue;
      if (c->subject.kind == augur::ActorRef::Kind::Card && c->other.kind == augur::ActorRef::Kind::Card) {
        arrivals_.push_back(Arrival{ev, ev.t_mono_ms + life});
      }
    }
  }
  std::erase_if(arrivals_, [&](const Arrival& a) {
    if (w.now.mono >= a.until) return true;
    const auto pair = std::get<augur::CameNear>(a.ev.kind);
    const auto greet = [&](const augur::ActorRef& x, const augur::ActorRef& y) {
      augur::Event ev = a.ev;
      ev.kind = augur::CameNear{x, y};
      ev.subject = x;
      ev.object = y;
      const auto [lo, hi] = std::minmax(x.handle.raw, y.handle.raw);
      const Between between{w.find(y.handle), t->id, t->id + "|pair:" + hex(lo) + "/" + hex(hi)};
      return request(*t, ev, 0, w, ctx, out, &between);
    };
    return greet(pair.subject, pair.other) || greet(pair.other, pair.subject);
  });
}

// NPC §9.8: a card's answer to a line it heard, from its generated lines and then its seeds. The card a line was said
// to answers alone; a line to no one, the nearest card of the speaker's side, unless a persona of that side heard it.
// Each line is asked of the pacer once; until then it stays a moment while it lives.
void Barks::answers(const Heard* heard, const BarkWorld& w, const BarkContext& ctx, BarksOut& out) {
  const Trigger* t = triggers_ != nullptr ? triggers_->find(to_string(Reaction::Answer)) : nullptr;
  if (heard == nullptr || t == nullptr || t->lines != LineSource::LiveThenSeed) {
    answered_.clear();
    return;
  }
  std::erase_if(answered_, [&](const augur::EventId& id) {
    return std::none_of(heard->lines().begin(), heard->lines().end(),
                        [&](const HeardLine& l) { return l.ev.id == id; });
  });
  for (const HeardLine& hl : heard->lines()) {
    if (answered_.contains(hl.ev.id) || w.now.mono >= hl.until) continue;
    const augur::NpcSaid& s = hl.said();
    if (s.to && s.to->kind != augur::ActorRef::Kind::Card) continue;  // the Tarnished's to answer, or a persona's
    const BarkActor* sp = w.find(s.speaker.handle);
    if (sp == nullptr) continue;
    if (!s.to && std::any_of(w.actors.begin(), w.actors.end(), [&](const BarkActor& a) {
          return a.is_persona() && a.present && !a.dead && !a.bodiless() && a.handle != sp->handle && a.side == sp->side &&
                 a.stage_hold == StageHold::None && dist3(a.pos, sp->pos) <= kSpeechM;
        })) {
      continue;
    }
    const Between between{sp, answer_key(s.motive), {}};
    if (request(*t, hl.ev, 0, w, ctx, out, &between)) answered_.insert(hl.ev.id);
  }
}

void Barks::admit(const PaceRequest& r, const BarkWorld& w, const BarkContext& ctx, BarksOut& out) {
  const auto it = pending_.find(r.id);
  if (it == pending_.end()) return;
  const Pending p = it->second;
  pending_.erase(it);
  const BarkActor* sp = w.find(p.speaker);
  if (sp == nullptr) return;
  if (ask(p, r, *sp, w, out)) return;
  (void)display(p, r, *sp, {}, nullptr, w, ctx, out);
}

bool Barks::display(const Pending& p, const PaceRequest& r, const BarkActor& sp, std::string text, const Asked* from,
                    const BarkWorld& w, const BarkContext& ctx, BarksOut& out) {
  Display d;
  d.live = !text.empty();
  d.seed = false;
  if (text.empty()) {
    const Lines lines = lines_of(*p.trigger, sp, p.vs_other, w, p.line);
    LineRng rng = line_rng(p.event, sp.handle.raw, w.journey, root_);
    const auto line =
        pick_line(lines.key, sp.handle.raw, state_.squad_last(sp.squad), state_, lines.generated, lines.seeds, rng);
    if (!line) return false;
    state_.served(lines.key, sp.handle.raw, sp.squad, line->id, w.now.mono);
    text = line->text;
    d.seed = !line->generated;
  }
  d.view.id = from != nullptr ? from->view : next_view_++;
  d.view.speaker = sp.handle;
  d.view.name = sp.name;
  d.view.hold_ms = label_hold_ms(text);
  d.view.text = std::move(text);
  // A label over the speaker with its feed line, where the overlay has the camera; the feed alone when the player has
  // floating labels off (NPC §10.4; features.labels).
  d.view.surface = ctx.behaviour == nullptr || ctx.behaviour->features.labels ? proto::BarkSurface::Label
                                                                              : proto::BarkSurface::Feed;
  d.view.deadline_ms = from != nullptr ? std::max<Mono>(r.deadline, w.now.mono + kOwnDrawMs) : r.deadline;
  d.view.epoch = r.epoch;
  d.info = p;
  d.cls = r.cls;
  d.group = r.group;
  d.kind_key = sp.kind_key;
  if (from != nullptr) {
    d.request = from->request;  // its admission was told as its call went
  } else {
    out.notes.push_back(note_of(d, BarkNote::What::Admitted, w.now.mono));
    out.notes.back().who = sp.ref;
    out.notes.back().on_screen = sp.on_screen;
  }
  displays_.push_back(std::move(d));
  return true;
}

// ---- A fighter's line as the fight goes (fight_lines.hpp; O262) ----

const PersonaStage* Barks::stage_of(const BarkActor& sp) const {
  if (!sp.is_persona() || personas_ == nullptr || sp.persona >= personas_->size()) return nullptr;
  const Persona& p = personas_->persona(sp.persona);
  const std::size_t at = host_ != nullptr && host_->stage ? host_->stage(sp.persona) : 0;
  return p.stages.empty() ? nullptr : &p.stages[std::min(at, p.stages.size() - 1)];
}

const Card* Barks::fighter(const Trigger& t, const BarkActor& sp) const {
  if (fight_ == nullptr || !fight_->fight || fight_->words == nullptr || fight_->lexicon == nullptr ||
      fight_->sanitizer == nullptr || t.cls != LineClass::Combat || !t.reaction ||
      (t.lines != LineSource::Pool && t.lines != LineSource::PoolThenSeed)) {
    return nullptr;
  }
  if (sp.card != nullptr) return sp.card->may_speak() ? sp.card : nullptr;
  const PersonaStage* st = stage_of(sp);
  // K278: a stage at which it cannot fight; and one at which it says its written lines alone.
  if (st == nullptr || !st->fights || st->written || !fight_->persona_card) return nullptr;
  const Card* c = fight_->persona_card(sp.persona);
  return c != nullptr && persona_trigger(*c, t) && variant_index(*c, st->id) ? c : nullptr;
}

bool Barks::ask(const Pending& p, const PaceRequest& r, const BarkActor& sp, const BarkWorld& w, BarksOut& out) {
  const Card* card = p.line.empty() && !asked_ ? fighter(*p.trigger, sp) : nullptr;
  if (card == nullptr) return false;
  FightAsk a;
  a.card = card;
  if (sp.card != nullptr) {
    a.variant = sp.ref.variant;
  } else {
    a.persona = &personas_->persona(sp.persona);
    a.variant = variant_index(*card, stage_of(sp)->id).value_or(0);
  }
  a.key = PoolKey{card->id, card->hash, a.variant < card->variants.size() ? card->variants[a.variant].id : std::string("-"),
                  p.trigger->id, p.vs_other ? "vs:other" : "vs:tarnished"};
  a.moment = live_moment(sp, w, fight_->heard);
  a.moment.ring = live_.ring(sp.handle, w.now.mono);
  if (!p.vs_other) a.struck_first = struck_first_.of(sp.handle, w.now.mono);
  // The program's choices for this moment, which its event fixes: the same in a replay.
  LineRng rng = line_rng(p.event, ~sp.handle.raw, w.journey, root_);
  a.shape = fight_shape(*p.trigger->reaction, a.moment.mates, rng);
  if (a.shape == FightShape::Ask && a.struck_first != StruckFirst::When::No && !card->asks_when_struck) {
    a.shape = FightShape::Short;
  }
  a.may_name = !p.vs_other && a.shape != FightShape::Call && rng.below(4) == 0;
  std::erase_if(said_, [&](const auto& s) { return w.now.mono - s.second > kFightSaidMs; });
  std::vector<std::string> said;
  for (const auto& [text, at] : said_) {
    const auto& ring = a.moment.ring;  // the speaker's own stand apart
    if (std::find(ring.begin(), ring.end(), text) == ring.end() && text != a.moment.just_now) said.push_back(text);
  }
  a.said = said;
  auto messages = fight_messages(fight_->prompts, a);
  if (!messages) return false;  // a defect of the pack's prompts: a written line
  Asked run;
  run.info = p;
  run.slot = r;
  run.key = std::move(a.key);
  run.view = next_view_++;
  run.request = kFightRequests + next_ask_++;
  run.sent_at = w.now.mono;
  if (a.persona != nullptr && fight_->light != nullptr) run.light = light_for(*fight_->light, a.persona->id, *messages);
  BarkNote n;
  n.what = BarkNote::What::Admitted;
  n.id = run.view;
  n.trigger = p.trigger->id;
  n.speaker = sp.handle;
  n.kind_key = sp.kind_key;
  n.cls = r.cls;
  n.group = r.group;
  n.event_mono = p.event_mono;
  n.deadline = w.now.mono + kFightWaitMs;
  n.at = w.now.mono;
  n.seed = false;
  n.live = true;
  n.who = sp.ref;
  n.on_screen = sp.on_screen;
  out.notes.push_back(std::move(n));
  proto::ChatRequest chat;
  chat.slot = std::string(proto::kBarkFight);
  chat.purpose = proto::Purpose::OwnInitiative;
  chat.messages = std::move(*messages);
  out.calls.push_back(CallNote{CallNote::What::Sent, run.request, 0, 0, chat.slot, sp.name, {}});
  out.requests.push_back(proto::LlmRequest::chat(run.request, std::move(chat), w.epoch));
  asked_ = std::move(run);
  return true;
}

void Barks::settle(const BarkWorld& w, const BarkContext& ctx, bool new_epoch, BarksOut& out) {
  out.cancels.insert(out.cancels.end(), cancel_.begin(), cancel_.end());
  cancel_.clear();
  if (!asked_) return;
  const proto::LlmEvent* e = fight_ != nullptr ? fight_->llm : nullptr;
  const bool ended = e != nullptr && e->id == asked_->request && e->kind == proto::EventKind::Ended;
  const bool late = !ended && w.now.mono - asked_->sent_at >= kFightWaitMs;
  const BarkActor* sp = w.find(asked_->info.speaker);
  std::string why;
  if (new_epoch || asked_->slot.epoch != w.epoch) {
    why = "epoch";
  } else if (sp == nullptr || !sp->present) {
    why = "gone";
  } else if (const Held h = gate(LineAsk{asked_->info.trigger, asked_->info.confidence, asked_->slot.epoch, false}, *sp,
                                 w, ctx, GateAt::Display);
             h != Held::None) {
    why = std::string("gate:") + to_string(h);
  }
  if (why.empty() && !ended && !late) return;
  if (!ended) out.cancels.push_back(asked_->request);
  const Asked run = std::move(*asked_);
  asked_.reset();
  const auto let_go = [&](std::string word) {
    BarkNote n;
    n.what = BarkNote::What::Dropped;
    n.id = run.view;
    n.trigger = run.info.trigger->id;
    n.speaker = run.info.speaker;
    n.kind_key = sp != nullptr ? sp->kind_key : std::string();
    n.cls = run.slot.cls;
    n.group = run.slot.group;
    n.event_mono = run.info.event_mono;
    n.deadline = run.sent_at + kFightWaitMs;
    n.at = w.now.mono;
    n.seed = false;
    n.live = true;
    n.why = std::move(word);
    out.notes.push_back(std::move(n));
  };
  if (!why.empty()) return let_go(std::move(why));
  std::string text;
  const Card* card = fighter(*run.info.trigger, *sp);
  if (ended && e->chat && e->chat->error == proto::ErrorClass::None && card != nullptr && card->id == run.key.card &&
      card->hash == run.key.card_hash) {
    const std::vector<std::string> reply = {e->chat->text};
    std::vector<std::string> before;
    for (const auto& s : said_) before.push_back(s.first);
    PoolChecks checks;
    checks.card = card;
    checks.words = fight_->words;
    checks.lexicon = fight_->lexicon;
    checks.sanitizer = fight_->sanitizer;
    checks.safety = fight_->safety;
    checks.player_names = fight_->player_names;
    checks.key_lines = before;
    checks.light = run.light.get();
    checks.alone = true;
    PoolBatch line = validate_pool_batch(run.key, reply, checks);
    if (line.accepted.empty()) {
      out.calls.push_back(CallNote{CallNote::What::Withheld, run.request, 0, 0, {}, {}, {}});
    } else {
      text = std::move(line.accepted.front());
    }
  }
  if (!display(run.info, run.slot, *sp, std::move(text), &run, w, ctx, out)) let_go(late ? "late" : "failed");
}

// NPC §9.9: a card's own live line, after everything else of the step. Ready, it is displayed as any card's line; its
// slot of the pacer was reserved when its call was sent.
void Barks::remarks(const LiveIn& in, const std::vector<augur::Event>* events, const BarkWorld& w,
                    const BarkContext& ctx, BarksOut& out) {
  LiveOut l = live_.step(in, w, ctx, events, triggers_, pacer_, next_view_);
  std::move(l.requests.begin(), l.requests.end(), std::back_inserter(out.requests));
  std::move(l.calls.begin(), l.calls.end(), std::back_inserter(out.calls));
  std::move(l.cancels.begin(), l.cancels.end(), std::back_inserter(out.cancels));
  std::move(l.notes.begin(), l.notes.end(), std::back_inserter(out.notes));
  std::move(l.refused.begin(), l.refused.end(), std::back_inserter(out.refused));
  if (!l.line) return;
  const BarkActor* sp = w.find(l.line->speaker);
  if (sp == nullptr) return;
  Display d;
  d.view.id = l.line->view;
  d.view.speaker = sp->handle;
  d.view.name = sp->name;
  d.view.text = std::move(l.line->text);
  d.view.surface = ctx.behaviour == nullptr || ctx.behaviour->features.labels ? proto::BarkSurface::Label
                                                                              : proto::BarkSurface::Feed;
  d.view.deadline_ms = w.now.mono + kOwnDrawMs;
  d.view.epoch = w.epoch;
  d.view.hold_ms = label_hold_ms(d.view.text);
  d.info.trigger = triggers_->find("autonomy");
  d.info.speaker = sp->handle;
  d.info.event = l.line->event;
  d.info.event_mono = l.line->event_mono;
  d.cls = LineClass::Autonomous;
  d.seed = false;
  d.live = true;
  d.kind_key = sp->kind_key;
  d.request = l.line->request;
  displays_.push_back(std::move(d));
}

// NPC §9.7: a call-out's reply, the model's line or, with none, one of the card's written ones.
void Barks::reply(const CalledLine& c, const BarkWorld& w, const BarkContext& ctx, BarksOut& out) {
  const Trigger* t = triggers_ != nullptr ? triggers_->find(kAddressed) : nullptr;
  const BarkActor* sp = w.find(c.speaker);
  if (t == nullptr || sp == nullptr) return;
  Display d;
  d.view.text = c.text;
  if (c.text.empty()) {
    const Lines lines = lines_of(*t, *sp, false, w);
    LineRng rng = line_rng(c.event, sp->handle.raw, w.journey, root_);
    const auto line =
        pick_line(lines.key, sp->handle.raw, state_.squad_last(sp->squad), state_, lines.generated, lines.seeds, rng);
    if (!line) return;
    state_.served(lines.key, sp->handle.raw, sp->squad, line->id, w.now.mono);
    d.view.text = line->text;
  }
  d.view.id = next_view_++;
  d.view.speaker = sp->handle;
  d.view.name = sp->name;
  d.view.surface = ctx.behaviour == nullptr || ctx.behaviour->features.labels ? proto::BarkSurface::Label
                                                                              : proto::BarkSurface::Feed;
  d.view.deadline_ms = w.now.mono + kOwnDrawMs;
  d.view.epoch = w.epoch;
  d.view.hold_ms = label_hold_ms(d.view.text);
  d.info.trigger = t;
  d.info.speaker = sp->handle;
  d.info.event = c.event;
  d.info.event_mono = c.event_mono;
  d.info.to = augur::ActorRef::player();
  d.cls = LineClass::Ambient;
  d.seed = c.text.empty();
  d.live = !c.text.empty();
  d.kind_key = sp->kind_key;
  d.request = c.request;
  d.called = true;
  out.notes.push_back(note_of(d, BarkNote::What::Admitted, w.now.mono));
  out.notes.back().who = sp->ref;
  out.notes.back().on_screen = sp->on_screen;
  displays_.push_back(std::move(d));
}

BarkNote Barks::note_of(const Display& d, BarkNote::What what, Mono at) const {
  BarkNote n;
  n.what = what;
  n.id = d.view.id;
  n.trigger = d.info.trigger != nullptr ? d.info.trigger->id : std::string();
  n.speaker = d.view.speaker;
  n.kind_key = d.kind_key;
  n.cls = d.cls;
  n.group = d.group;
  n.event_mono = d.info.event_mono;
  n.deadline = d.view.deadline_ms;
  n.at = at;
  n.text = d.view.text;
  n.seed = d.seed;
  n.live = d.live;
  return n;
}

void Barks::drop(std::size_t i, Mono at, std::string why, BarksOut& out) {
  BarkNote n = note_of(displays_[i], BarkNote::What::Dropped, at);
  n.why = std::move(why);
  out.notes.push_back(std::move(n));
  displays_.erase(displays_.begin() + static_cast<std::ptrdiff_t>(i));
}

void Barks::answer(const proto::UiEvent& ui, const BarkWorld& w, BarksOut& out) {
  if (const auto* s = std::get_if<proto::UiEvent::BarkShown>(&ui.event)) {
    for (Display& d : displays_) {
      if (d.view.id != s->id || d.shown) continue;
      d.shown = true;
      d.shown_at = s->t_ms;
      d.view.shown = true;
      out.notes.push_back(note_of(d, BarkNote::What::Shown, s->t_ms));
      if (d.request != 0) {  // its row on the Requests page: the model's words, or none where a written line stands in
        out.calls.push_back(
            CallNote{CallNote::What::Shown, d.request, 0, 0, {}, {}, d.seed ? std::string() : d.view.text});
      }
      const BarkActor* sp = w.find(d.view.speaker);
      if (d.cls == LineClass::Combat) {
        said_.emplace_back(d.view.text, static_cast<Mono>(s->t_ms));
        while (said_.size() > kFightSaid) said_.pop_front();
      }
      const augur::Motive motive = d.called ? augur::Motive::Reply
                                   : d.info.trigger != nullptr && d.info.trigger->reaction
                                       ? motive_of(*d.info.trigger->reaction)
                                       : augur::Motive::Autonomy;
      if (sp != nullptr && sp->is_persona() && d.info.trigger != nullptr) {
        // A persona's line is its own NpcSaid (P), stored with its trigger as the spoken key (the core's).
        out.own.said.push_back(OwnSaid{sp->persona, sp->handle, motive, d.info.trigger->id, d.view.text, false,
                                       std::nullopt, d.seed, static_cast<Mono>(s->t_ms)});
        continue;
      }
      live_.said(d.view.speaker, d.view.text, static_cast<Mono>(s->t_ms));
      augur::Event ev;
      const augur::ActorRef who = sp != nullptr ? sp->ref : augur::ActorRef::mute(d.view.speaker);
      ev.kind = augur::NpcSaid{
          who, d.info.to, std::make_shared<const std::string>(d.view.text), std::nullopt, 1, motive, std::nullopt};
      ev.event_class = augur::Class::K;
      ev.t_mono_ms = s->t_ms;
      ev.t_play_ms = static_cast<augur::Mono>(std::max<PlayMs>(w.now.play, 0));
      ev.journey = w.journey;
      ev.subject = who;
      ev.object = d.info.to;
      ev.source = augur::SourceId::Subscriber;
      ev.key = std::make_shared<const std::string>("said:#" + hex(d.view.speaker.raw));
      ev.ttl_ms =
          triggers_ != nullptr ? static_cast<std::uint32_t>(triggers_->limits().heard_ttl_s * 1000.0f + 0.5f) : 6000u;
      ev.radius = augur::Radius::Speech;
      if (d.called) {  // T: nothing keeps it (NPC §9.7)
        augur::Event replied = ev;
        replied.kind = augur::CalloutReplied{who, d.seed};
        replied.event_class = augur::Class::T;
        replied.key.reset();
        out.said.push_back(std::move(replied));
      }
      out.said.push_back(std::move(ev));
    }
    return;
  }
  if (const auto* x = std::get_if<proto::UiEvent::BarkDropped>(&ui.event)) {
    for (std::size_t i = 0; i < displays_.size(); ++i) {
      if (displays_[i].view.id == x->id) {
        drop(i, w.now.mono, proto::to_string(x->reason), out);
        return;
      }
    }
  }
}

void Barks::sweep(const BarkWorld& w, const BarkContext& ctx, bool new_epoch, BarksOut& out) {
  for (std::size_t i = displays_.size(); i-- > 0;) {
    Display& d = displays_[i];
    const BarkActor* sp = w.find(d.view.speaker);
    if (d.shown) {
      // Once shown, a line holds for its full time (P2 §2.3): only the interrupts take it down.
      bool interrupted = !w.active || w.conversation_open || w.hud_hidden;
      if (w.native_talk && w.player_pos && sp != nullptr && dist3(sp->pos, *w.player_pos) <= kScriptedNearM) {
        interrupted = true;
      }
      if (d.cls != LineClass::Combat && sp != nullptr) {
        for (const BarkActor& a : w.actors) {
          if (a.present && !a.dead && a.hostile && a.engaged && dist3(a.pos, sp->pos) <= kIdleCalmM) interrupted = true;
        }
      }
      if (new_epoch) {
        drop(i, w.now.mono, "epoch", out);
      } else if (interrupted) {
        drop(i, w.now.mono, "interrupted", out);
      } else if (w.now.mono >= d.shown_at + kFeedHoldMs) {
        displays_.erase(displays_.begin() + static_cast<std::ptrdiff_t>(i));
      }
      continue;
    }
    if (w.now.mono >= d.view.deadline_ms + kLateGraceMs) {
      drop(i, w.now.mono, "late", out);
      continue;
    }
    if (sp == nullptr) {
      drop(i, w.now.mono, "gone", out);
      continue;
    }
    const LineAsk ask{d.info.trigger, d.info.confidence, d.view.epoch, false};
    const Held h = !d.called                 ? gate(ask, *sp, w, ctx, GateAt::Display)
                   : d.view.epoch != w.epoch ? Held::Epoch
                   : w.conversation_open     ? Held::Conversation
                                             : callout_gate(*sp, w, ctx);
    if (h != Held::None) {
      drop(i, w.now.mono, h == Held::Epoch ? std::string("epoch") : std::string("gate:") + to_string(h), out);
    }
  }
}

BarksOut Barks::step(BarksIn in, const BarkContext& ctx) {
  BarksOut out;
  BarkWorld& w = in.world;
  pacer_.set(ctx.behaviour != nullptr ? ctx.behaviour->pacing : Pacing{});
  // A native talk's end, for persona lines' 3 s.
  if (native_was_ && !w.native_talk) native_ended_ = w.now.mono;
  native_was_ = w.native_talk;
  if (!w.native_talk_ended) w.native_talk_ended = native_ended_;
  // Who has been in a fight lately, each handle's squad, and whom the Tarnished struck first.
  struck_first_.step(w.actors, w.now.mono);
  for (BarkActor& a : w.actors) {
    if (a.engaged) engaged_at_[a.handle.raw] = std::max<Mono>(w.now.mono, 1);
    if (const auto it = engaged_at_.find(a.handle.raw); it != engaged_at_.end()) {
      a.engaged_last = std::max(a.engaged_last, it->second);
    }
    if (a.squad != 0) squad_of_[a.handle.raw] = a.squad;
  }
  while (engaged_at_.size() > kMaxRemembered) engaged_at_.erase(engaged_at_.begin());
  while (squad_of_.size() > kMaxRemembered) squad_of_.erase(squad_of_.begin());
  // The input epoch.
  const bool new_epoch = w.epoch != epoch_;
  epoch_ = w.epoch;
  pacer_.set_epoch(w.epoch);
  // The Tarnished's death clears the generic keys (enemies come back); its gloat is still asked for below.
  if (in.events != nullptr) {
    for (const augur::Event& ev : *in.events) {
      if (std::holds_alternative<augur::PlayerDied>(ev.kind) || std::holds_alternative<augur::GraceRested>(ev.kind)) {
        clear_generic();
        break;
      }
    }
  }
  // Two personas, or two cards, on the same side come near each other (pair_near.hpp; greet_npc's edge, NPC §9.8):
  // their CameNear{X, Y} join this step's events, after Augur's, for the own lines and the triggers alike.
  const float talk_m = ctx.behaviour != nullptr ? ctx.behaviour->range.talk_m : Ranges{}.talk_m;
  approach_.step(w, talk_m);
  std::vector<augur::Event> arrivals = pairs_.step(w, std::min(talk_m, kPairNearM), [](const BarkActor& x, const BarkActor& y) {
    return x.side == y.side && !x.bodiless() && !y.bodiless() && ((x.is_persona() && y.is_persona() && !same_person(x, y)) || (x.is_card() && y.is_card()));
  });
  std::vector<augur::Event> joined;
  if (!arrivals.empty()) {
    if (in.events != nullptr) joined = *in.events;
    for (augur::Event& e : arrivals) joined.push_back(std::move(e));
    in.events = &joined;
  }
  // The own lines first (their own answers, cancellations and edges; one request at most), on the shared pacer.
  host_ = &in.own.host;
  fight_ = &in.live;
  if (in.own.ui == nullptr) in.own.ui = in.ui;
  out.own = own_.step(in.own, w, ctx, in.events, triggers_, personas_, pacer_);
  if (in.ui != nullptr) answer(*in.ui, w, out);
  sweep(w, ctx, new_epoch, out);
  settle(w, ctx, new_epoch, out);
  if (in.events != nullptr && triggers_ != nullptr) {
    std::uint32_t order = 0;
    for (const augur::Event& ev : *in.events) {
      for (const Trigger* t : triggers_->on(ev.kind.index())) request(*t, ev, order, w, ctx, out);
      ++order;
    }
  }
  greetings(in.events, w, ctx, out);
  answers(in.own.heard, w, ctx, out);
  std::map<std::uint64_t, Held> closed;  // the gate that closed on a waiting request
  const Pacer::Holds holds = [&](const PaceRequest& r) {
    const auto it = pending_.find(r.id);
    if (it == pending_.end()) return false;
    const BarkActor* sp = w.find(it->second.speaker);
    if (sp == nullptr) return false;
    const LineAsk ask{it->second.trigger, it->second.confidence, r.epoch, false};
    const Held h = gate(ask, *sp, w, ctx);
    if (h != Held::None) closed[r.id] = h;
    return h == Held::None;
  };
  if (const auto r = pacer_.step(w.now, holds)) admit(*r, w, ctx, out);
  // The requests the pacer let go.
  for (const Pacer::Gone& g : pacer_.gone()) {
    const auto it = pending_.find(g.id);
    if (it == pending_.end() || it->second.trigger == nullptr) continue;
    const BarkActor* sp = w.find(it->second.speaker);
    if (sp == nullptr) continue;  // its speaker is gone
    Refused no{it->second.trigger->id, sp->handle, sp->ref, "late", g.pace.until, w.now.mono, sp->on_screen};
    if (g.why == Pacer::Gone::Why::Beaten) {
      no.why = "another";
    } else if (g.why == Pacer::Gone::Why::Held) {
      const auto h = closed.find(g.id);
      if (h == closed.end()) continue;
      no.why = std::string("gate:") + to_string(h->second);
    } else if (g.pace.hold != PaceHold::None) {
      no.why = why_word(g.pace.hold);
    }
    out.refused.push_back(std::move(no));
  }
  std::erase_if(pending_, [&](const auto& p) {
    const auto& waiting = pacer_.waiting_requests();
    return std::none_of(waiting.begin(), waiting.end(), [&](const PaceRequest& r) { return r.id == p.first; });
  });
  if (in.called) reply(*in.called, w, ctx, out);
  remarks(in.live, in.events, w, ctx, out);
  for (const Display& d : displays_) out.views.push_back(d.view);
  host_ = nullptr;
  fight_ = nullptr;
  return out;
}

}  // namespace en::core
