// The speaker rules and the gates (bark_world.hpp; NPC §9.2, §9.4; DESIGN §9.4).
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <type_traits>
#include <variant>

#include "en/core/bark_world.hpp"
#include "en/core/witnessed.hpp"

namespace en::core {

namespace {

constexpr std::array<std::string_view, kHeldCount> kHeldNames = {
    "none",          "inactive", "hud",          "banner",     "epoch",       "conversation", "speaker",
    "voice",         "allowed",  "boss",         "sleep",      "native_talk", "before_s3",    "persona_near",
    "scripted_near", "scripted", "not_in_fight", "idle_range", "concealed",   "confidence",   "stage",
    "hostile",       "fight",    "game_first"};

bool passed(const BarkContext& ctx, std::string_view check) {
  return ctx.checks != nullptr && core::passed(*ctx.checks, check, ctx.realm);
}

bool detector(const BarkContext& ctx, const BarkActor& a) {
  return !a.kind_key.empty() && passed(ctx, "s3.detector." + a.kind_key);
}

// A non-persona named, merchant, summoned-NPC or invader NPC: what the 15 m rule before S3 keeps generic lines from.
bool suppressor(const BarkActor& a) {
  if (a.bodiless()) return false;  // no one there to be talked over
  return a.is_persona() || a.voicer == Voicer::Named || a.voicer == Voicer::Merchant || a.voicer == Voicer::SummonNpc ||
         a.voicer == Voicer::Invader;
}

// The player's settings, or the defaults where the context has none (the scheduler's own tests), made in `none`: no
// static object, which the DLL's modules may not hold with a destructor (en_dll_module).
const Behaviour& settings(const BarkContext& ctx, std::optional<Behaviour>& none) {
  return ctx.behaviour != nullptr ? *ctx.behaviour : none.emplace();
}

// Autonomy's switches: `autonomy.enabled` and the `autonomy` key.
bool autonomy_allowed(const BarkActor& sp, const Behaviour& b, const BarkContext& ctx) {
  return b.autonomy.enabled && ctx.types != nullptr && allowed(*ctx.types, b.allow, sp.slots, Allow::Dialogue) &&
         allowed(*ctx.types, b.allow, sp.slots, Allow::Autonomy);
}

// An own line's switches (NPC §9.4, DESIGN §8.9): `features.speak_up`, then the motive's allowance.
bool own_allowed(const BarkActor& sp, const Trigger& t, const Behaviour& b, const BarkContext& ctx) {
  if (!b.features.speak_up) return false;
  return t.reaction ? speaker_allowed(sp, *t.reaction, ctx) : autonomy_allowed(sp, b, ctx);
}

// Somebody named, or a merchant, at peace: whatever the game says for them is a talk, and S3's observer tells every talk
// (`native_talk`). A foe's shouts it may not, which is what a kind's own detector is for (WHY§1748).
bool told_by_the_observer(const BarkActor& a) {
  return (a.voicer == Voicer::Named || a.voicer == Voicer::Merchant) && !a.hostile && !a.engaged;
}

// The scripted-line rule (DESIGN §8.7): no line of ours over the game's own talk, nor, before S3 can tell, near anyone
// who may be voicing it.
Held beside_scripted(const BarkActor& sp, const BarkWorld& w, const BarkContext& ctx) {
  if (w.player_pos) {
    const bool talk_near = dist3(sp.pos, *w.player_pos) <= kScriptedNearM;
    if (talk_near && w.native_talk) return Held::NativeTalk;
    if (talk_near && sp.is_persona() && w.native_talk_ended &&
        w.now.mono < *w.native_talk_ended + kPersonaTalkAfterMs) {
      return Held::NativeTalk;
    }
  }
  const bool observer = passed(ctx, "s3.observer");
  if (!observer && sp.is_persona()) return Held::BeforeS3;
  for (const BarkActor& a : w.actors) {
    if (!a.present || a.dead) continue;
    const float d = dist3(a.pos, sp.pos);
    if (!observer && a.handle != sp.handle && suppressor(a) && d <= ctx.limits.persona_suppress_m) {
      return Held::PersonaNear;
    }
    if (a.voicer == Voicer::None || (observer && told_by_the_observer(a))) continue;
    if (d <= kScriptedNearM && !scripted_ok(a, ctx)) return Held::ScriptedNear;
  }
  return Held::None;
}

}  // namespace

std::string why_word(PaceHold h) { return std::string("pace:") + to_string(h); }

const char* to_string(Held h) noexcept { return kHeldNames[static_cast<std::size_t>(h)].data(); }

float dist3(const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

const BarkActor* BarkWorld::find(proto::ChrHandle h) const noexcept {
  for (const BarkActor& a : actors) {
    if (a.handle == h) return &a;
  }
  return nullptr;
}

BarkActor* BarkWorld::find(proto::ChrHandle h) noexcept {
  for (BarkActor& a : actors) {
    if (a.handle == h) return &a;
  }
  return nullptr;
}

bool scripted_ok(const BarkActor& a, const BarkContext& ctx) {
  // The detector, once verified, reports the NPC silent unless a NativeLineHeard says otherwise: no source emits one
  // before S3, so a verified detector reads silent here.
  return a.scripted == Scripted::None || detector(ctx, a);
}

bool concealed(const BarkActor&, const BarkWorld&, const BarkContext& ctx) {
  // Neither read is in the snapshot yet (Lodestar's GAL): even once a check passes there is nothing to read, so the
  // Tarnished is never concealed. The reads join here, each behind its check.
  (void)passed(ctx, "conceal.crouching");
  (void)passed(ctx, "conceal.invisible");
  return false;
}

bool speaker_allowed(const BarkActor& speaker, Reaction r, const BarkContext& ctx) {
  std::optional<Behaviour> none;
  const Behaviour& b = settings(ctx, none);
  if (!b.reactions.at(r).on) return false;
  // NPC §9.8: `features.npc_to_npc` switches every greeting between NPCs and every answer off, before the allowance.
  if (allowance_of(r) == Allow::NpcToNpc && !b.features.npc_to_npc) return false;
  if (ctx.types == nullptr) return false;  // no types loaded: nothing is allowed
  // `dialogue` off silences a type or a slot entirely (DESIGN §7.6).
  if (!allowed(*ctx.types, b.allow, speaker.slots, Allow::Dialogue)) return false;
  return allowed(*ctx.types, b.allow, speaker.slots, allowance_of(r), r);
}

Held gate(const LineAsk& ask, const BarkActor& sp, const BarkWorld& w, const BarkContext& ctx, GateAt at) {
  const Trigger& t = *ask.trigger;
  std::optional<Behaviour> none;
  const Behaviour& b = settings(ctx, none);
  const bool combat = t.cls == LineClass::Combat;
  const bool gloat = t.reaction == Reaction::PlayerFell;
  const bool own = t.lines == LineSource::LiveThenSeed && sp.is_persona();  // a persona's own line (own_lines.hpp)
  // A common fighter's own live line (live_lines.hpp): autonomy, the one trigger of no reaction a card has.
  const bool live = t.lines == LineSource::LiveThenSeed && !t.reaction && sp.is_card();
  // The line's world.
  if (!w.active) return Held::Inactive;
  if (!w.hud_default) return Held::Hud;
  // The Tarnished has fallen: the gloat alone, from the blow on and not only once the banner shows (DESIGN §6.5).
  if (w.player_dead && !gloat) return Held::Banner;
  if (w.banner && (!gloat || (t.until_banner && *w.banner == *t.until_banner))) return Held::Banner;
  if (ask.epoch != w.epoch) return Held::Epoch;
  if (w.conversation_open || (w.quiet_until && w.now.mono < *w.quiet_until)) return Held::Conversation;
  // The speaker: present, alive and conscious, with a voice, allowed.
  if (!sp.present || sp.dead || sp.asleep == true) return Held::Speaker;
  if (!sp.voice || (!combat && sp.combat_only)) return Held::Voice;
  if (own) {
    if (!own_allowed(sp, t, b, ctx)) return Held::Allowed;
  } else if (!b.features.barks ||
             !(live ? autonomy_allowed(sp, b, ctx) : t.reaction && speaker_allowed(sp, *t.reaction, ctx))) {
    return Held::Allowed;
  }
  // A boss fight: only combat lines, the speaker's `boss_fight`, every bar holder past the scripted rule.
  if (w.boss_active) {
    if (!combat) return Held::Boss;
    if (ctx.types == nullptr || !allowed(*ctx.types, b.allow, sp.slots, Allow::BossFight)) return Held::Boss;
    for (const proto::ChrHandle h : w.bar_holders) {
      const BarkActor* holder = w.find(h);
      if (holder == nullptr || !scripted_ok(*holder, ctx)) return Held::Boss;
    }
  }
  // An own line: the persona's stage lets it speak up, it is not hostile, and no fight is on (DESIGN §8.9).
  if (own) {
    if (!sp.ambient && t.id == "autonomy") return Held::Voice;
    if (sp.stage_hold != StageHold::None) return Held::Stage;
    if (sp.hostile) return Held::Hostile;
    // The game speaks first (approach.hpp): a line may be asked for meanwhile, and waits.
    if (sp.game_first && (at == GateAt::Display || sp.calls_again)) return Held::GameFirst;
    if (w.player_engaged) return Held::Fight;
    for (const BarkActor& a : w.actors) {
      if (a.present && !a.dead && a.hostile && a.engaged && dist3(a.pos, sp.pos) <= kIdleCalmM) return Held::Fight;
    }
  }
  // A line between cards (NPC §9.8), and a card's own live line (§9.9), are for a camp at rest: a kind with no ambient
  // lines says none, and no fight is on.
  if (!own && !combat && (live || t.reaction == Reaction::Answer || t.reaction == Reaction::GreetNpc)) {
    if (sp.card != nullptr && !sp.card->ambient) return Held::Voice;
    if (sp.engaged || w.player_engaged) return Held::Fight;
    for (const BarkActor& a : w.actors) {
      if (a.present && !a.dead && a.hostile && a.engaged && dist3(a.pos, sp.pos) <= kIdleCalmM) return Held::Fight;
    }
  }
  // A calm line of a card or a character: S8's sleep signal for its kind, reading it awake (O44).
  if (!combat && (!sp.is_persona() || sp.character) && (!passed(ctx, "s8.sleep." + sp.kind_key) || sp.asleep != false)) {
    return Held::Sleep;
  }
  if (const Held h = beside_scripted(sp, w, ctx); h != Held::None) return h;
  if (combat) {
    if (!scripted_ok(sp, ctx)) return Held::Scripted;
    // The speaker of the death gloat, and of a line on a foe's fall, was in the fight within the last 30 s (their rules):
    // the last foe's fall is the fight's end. Every other combat line's is in it.
    const bool after = gloat || t.reaction == Reaction::FoeFell;
    const bool lately = after && sp.engaged_last != 0 && w.now.mono - sp.engaged_last <= kEngagedRecentMs;
    if ((!sp.engaged && !lately) || sp.dist_m > b.range.fight_m) return Held::NotInFight;
  }
  if (t.reaction == Reaction::Idle) {
    if (sp.card != nullptr && !sp.card->ambient) return Held::Voice;
    if (sp.engaged || sp.dist_m < kIdleNearM || sp.dist_m > b.range.hear_m || !sp.on_screen) return Held::IdleRange;
    for (const BarkActor& a : w.actors) {
      if (a.present && !a.dead && a.hostile && a.engaged && dist3(a.pos, sp.pos) <= kIdleCalmM) return Held::IdleRange;
    }
  }
  if (ask.to_tarnished && concealed(sp, w, ctx)) return Held::Concealed;
  if (at == GateAt::Request && ask.confidence + 1e-6f < t.min_confidence) return Held::Confidence;
  return Held::None;
}

Held callout_gate(const BarkActor& sp, const BarkWorld& w, const BarkContext& ctx) {
  if (!w.active) return Held::Inactive;
  if (!w.hud_default) return Held::Hud;
  if (w.banner) return Held::Banner;
  if (!sp.present || sp.dead || sp.asleep == true) return Held::Speaker;
  if (!sp.is_card() || sp.card == nullptr || !sp.card->replies || !sp.voice || sp.combat_only) return Held::Voice;
  std::optional<Behaviour> none;
  const Behaviour& b = settings(ctx, none);
  if (!b.features.callout || ctx.types == nullptr || !allowed(*ctx.types, b.allow, sp.slots, Allow::Dialogue)) {
    return Held::Allowed;
  }
  if (w.boss_active) return Held::Boss;
  if (sp.engaged || w.player_engaged) return Held::Fight;
  return beside_scripted(sp, w, ctx);
}

// ---- The speaker rules ----

namespace {

std::optional<augur::ActorRef> named_actor(SpeakerRule r, const augur::EventKind& k) {
  using namespace augur;
  return std::visit(
      [&](const auto& e) -> std::optional<ActorRef> {
        using E = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<E, LowHp> || std::is_same_v<E, Healed> || std::is_same_v<E, IdleNear> ||
                      std::is_same_v<E, StatusStarted> || std::is_same_v<E, StatusBurst> ||
                      std::is_same_v<E, AutonomyTick> || std::is_same_v<E, CameNear>) {
          return e.subject;
        } else if constexpr (std::is_same_v<E, Engaged> || std::is_same_v<E, Disengaged>) {
          return e.subject;
        } else if constexpr (std::is_same_v<E, Struck>) {
          return e.vic;
        } else if constexpr (std::is_same_v<E, AllyDied> || std::is_same_v<E, CritLanded>) {
          return e.victim;
        } else if constexpr (std::is_same_v<E, FoeKilled>) {
          return r == SpeakerRule::Killer ? e.by : e.victim;
        } else if constexpr (std::is_same_v<E, CalloutSent>) {
          return e.target;
        } else if constexpr (std::is_same_v<E, NpcSaid>) {
          return e.speaker;
        } else {
          return std::nullopt;
        }
      },
      k);
}

// The nearest to `at` among the candidates; ties within 2 m prefer on screen, then the lower handle.
std::optional<proto::ChrHandle> nearest(const std::vector<const BarkActor*>& cands, const std::array<float, 3>& at) {
  if (cands.empty()) return std::nullopt;
  float best = 1e30f;
  for (const BarkActor* a : cands) best = std::min(best, dist3(a->pos, at));
  const BarkActor* pick = nullptr;
  for (const BarkActor* a : cands) {
    if (dist3(a->pos, at) > best + kTieM) continue;
    if (pick == nullptr || (a->on_screen && !pick->on_screen) ||
        (a->on_screen == pick->on_screen && a->handle.raw < pick->handle.raw)) {
      pick = a;
    }
  }
  if (pick == nullptr) return std::nullopt;  // each further off than a distance can say
  return pick->handle;
}

}  // namespace

std::optional<proto::ChrHandle> pick_speaker(const Trigger& t, const augur::Event& ev, const BarkWorld& w,
                                             const Eligible& eligible) {
  using augur::ActorRef;
  const auto ok = [&](const BarkActor& a) { return a.present && !a.dead && !a.bodiless() && eligible(a); };
  const auto recent = [&](const BarkActor& a) {
    return a.engaged || (a.engaged_last != 0 && w.now.mono - a.engaged_last <= kEngagedRecentMs);
  };
  std::vector<const BarkActor*> cands;
  switch (t.speaker) {
    case SpeakerRule::Subject:
    case SpeakerRule::Victim:
    case SpeakerRule::Target:
    case SpeakerRule::Killer: {
      const auto who = named_actor(t.speaker, ev.kind);
      if (!who || who->kind == ActorRef::Kind::Player) return std::nullopt;
      const BarkActor* a = w.find(who->handle);
      if (a == nullptr || !ok(*a)) return std::nullopt;
      return a->handle;
    }
    case SpeakerRule::NearestEngagedRecent: {
      if (!w.player_pos) return std::nullopt;
      for (const BarkActor& a : w.actors) {
        if (ok(a) && a.hostile && recent(a) && dist3(a.pos, *w.player_pos) <= t.speaker_max_m) cands.push_back(&a);
      }
      return nearest(cands, *w.player_pos);
    }
    case SpeakerRule::NearestSideWitness:
    case SpeakerRule::NearestSubjectSideWitness: {
      const auto who = named_actor(t.speaker, ev.kind);
      if (!who || who->kind == ActorRef::Kind::Player) return std::nullopt;
      const BarkActor* v = w.find(who->handle);
      if (v == nullptr) return std::nullopt;
      std::optional<augur::SideId> side = v->side;
      if (const auto* d = std::get_if<augur::AllyDied>(&ev.kind)) side = d->side;
      for (const BarkActor& a : w.actors) {
        if (a.handle == v->handle || !ok(a) || a.side != *side) continue;
        if (dist3(a.pos, v->pos) <= std::min(t.speaker_max_m, kWitnessM)) cands.push_back(&a);
      }
      return nearest(cands, v->pos);
    }
    case SpeakerRule::NearestEngagedWithSubject: {
      // Until S7 a foe's engagement is with the Tarnished alone, so only a Tarnished subject has opponents to read.
      const auto who = named_actor(t.speaker, ev.kind);
      if (!who || who->kind != ActorRef::Kind::Player || !w.player_pos) return std::nullopt;
      for (const BarkActor& a : w.actors) {
        if (ok(a) && a.hostile && a.engaged && dist3(a.pos, *w.player_pos) <= t.speaker_max_m) cands.push_back(&a);
      }
      return nearest(cands, *w.player_pos);
    }
    case SpeakerRule::NearestSideEngaged: {
      if (!w.player_pos) return std::nullopt;
      for (const BarkActor& a : w.actors) {
        if (ok(a) && a.side.kind == augur::SideId::Kind::Tarnished && recent(a)) cands.push_back(&a);
      }
      return nearest(cands, *w.player_pos);
    }
    case SpeakerRule::AddresseeOrSideListener: {
      const auto* said = std::get_if<augur::NpcSaid>(&ev.kind);
      if (said == nullptr) return std::nullopt;
      // A line with an addressee is answered by that addressee alone, and one to the Tarnished by no NPC (NPC §9.8:
      // the rule that ends a chain).
      if (said->to) {
        if (said->to->kind == ActorRef::Kind::Player) return std::nullopt;
        if (const BarkActor* a = w.find(said->to->handle); a != nullptr && ok(*a)) return a->handle;
        return std::nullopt;
      }
      const BarkActor* sp = w.find(said->speaker.handle);
      if (sp == nullptr) return std::nullopt;
      for (const BarkActor& a : w.actors) {
        if (a.handle == sp->handle || !ok(a)) continue;
        if (t.cls != LineClass::Combat && a.side != sp->side) continue;
        if (dist3(a.pos, sp->pos) <= kSpeechM) cands.push_back(&a);
      }
      return nearest(cands, sp->pos);
    }
    case SpeakerRule::NearestWitness: {
      if (!w.player_pos) return std::nullopt;
      for (const BarkActor& a : w.actors) {
        if (a.is_persona() && ok(a) && augur::seen_by(ev, augur::PersonaId{static_cast<std::uint32_t>(a.persona)})) {
          cands.push_back(&a);
        }
      }
      return nearest(cands, *w.player_pos);
    }
  }
  return std::nullopt;
}

}  // namespace en::core
