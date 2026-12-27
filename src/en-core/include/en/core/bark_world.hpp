#pragma once
// What the bark scheduler sees of the world, and the two things it decides from it alone (NPC §9.2, §9.4; v0.4 slice
// 2): who speaks for an event (the speaker rules), and whether a line may be requested or shown now (the gates). Pure.
// The core builds a BarkWorld on every step from Augur's world model and who.hpp's resolution; the tests build their
// own, so that a fight Augur cannot stage yet (NPC pairs, before S7) still runs the scheduler line for line.
//
// **Unknown means held.** Every gate that rests on a spike reads the checks record (checks.hpp) and holds its lines
// until the check passes, for the realm (a `ci:` record holds in the eval's realm alone):
// - the scripted-line rule (S3): no native talk within 20 m of the Tarnished; no NPC within 20 m of the speaker that
//   may voice scripted lines without a verified detector for its kind (a non-persona named NPC, a merchant, an invader,
//   a summoned NPC, or a card NPC whose card is not recorded `scripted = "none"`, the fallback included); before S3's
//   observer passes, no persona own-initiative line, and no generic line within `persona_suppress_m` (15 m) of a
//   persona or of a non-persona named, merchant, summoned-NPC or invader NPC;
// - the speaker's own scripted gate (S3, or S7's camps), for every combat line: its kind recorded `scripted = "none"`,
//   or its detector verified and not reporting it speaking;
// - the calm gate (S8, O44): a card or a character speaking a calm line needs its kind's sleep signal verified and
//   the snapshot reading it awake;
// - the concealed gate (ARCH §8.7): a line addressed to the Tarnished, and a greeting, wait while the Tarnished is
//   concealed from the speaker, which it never is until crouching and invisibility are verified (`concealed()`).
// A persona's own lines (own_lines.hpp; v0.4 slice 4) have gates of their own besides: `features.speak_up` and the
// motive's allowance (`greet_player`, `stage_talk`; autonomy's `autonomy.enabled` and `autonomy`), the persona's stage
// holds (`StageHold`: not awake, `chat` not allowed, an open sleep lead), the game first (approach.hpp), not hostile,
// not in a fight (the Tarnished engaged, or an engaged hostile within 25 m of the speaker).
// The rest are not counts: the speaker present, alive and conscious, with a voice and allowed (the feature switch,
// `reactions.<id>.on`, its allowance); not loading or dormant, the HUD as in play, no banner (but the death gloat's
// before banner 5), the input epoch; no conversation open, none ended in the last 3 s; a boss fight's own rule (only
// combat lines, the `boss_fight` allowance, every bar holder past the scripted rule); the event's confidence; a combat
// line's fight and range; an idle remark's ring and calm.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/behaviour.hpp"
#include "en/core/cards.hpp"
#include "en/core/checks.hpp"
#include "en/core/npc_types.hpp"
#include "en/core/schedule.hpp"
#include "en/core/triggers.hpp"

namespace en::core {

// Who may voice scripted lines, for the 20 m rule: no one, or a kind the rule names.
enum class Voicer : std::uint8_t { None, Named, Merchant, Invader, SummonNpc, Card };

inline constexpr Mono kEngagedRecentMs = 30000;  // "engaged in the last 30 s" (NPC §9.2)
inline constexpr float kScriptedNearM = 20.0f;   // the scripted-line rule's reach
inline constexpr float kIdleNearM = 8.0f;        // an idle remark's inner ring
inline constexpr float kIdleCalmM = 25.0f;       // no engaged hostile within it
inline constexpr float kWitnessM = 20.0f;
inline constexpr float kSpeechM = 16.0f;           // a heard line's reach (DESIGN §5.4)
inline constexpr float kTieM = 2.0f;               // ties within 2 m prefer on screen, then the lower handle
inline constexpr Mono kPersonaTalkAfterMs = 3000;  // persona lines: no native talk now or in the last 3 s

// Why a persona's stage holds its own lines (NPC §5.8, §9.4; DESIGN §8.9): its state not `awake` (unknown included),
// its `chat` not `allowed`, an open sleep lead in its awareness, or a stage that hangs on a step while no step of the
// journey has been read. Its `approach` holds for a while alone (BarkActor::game_first).
enum class StageHold : std::uint8_t { None, State, Chat, SleepLead, Away, Unread };  // Away: O219's guard

// The scheduler's record of one line, for the scenarios, the eval and the debug view. It holds the line's text (our
// seeds now, model text with the pools): never for a log file, a recording or a numbers-only report (PV rules).
struct BarkNote {
  enum class What : std::uint8_t { Admitted, Shown, Dropped };
  What what = What::Admitted;
  std::uint32_t id = 0;  // the BarkView's
  std::string trigger;
  proto::ChrHandle speaker;
  std::string kind_key;
  augur::ActorRef who;  // Admitted: the speaker as Augur classified it, and whether it was on screen (the event monitor)
  bool on_screen = false;
  LineClass cls = LineClass::Combat;
  std::uint64_t group = 0;
  Mono event_mono = 0;
  Mono deadline = 0;
  Mono at = 0;
  std::string text;
  bool seed = true;
  bool live = false;  // a card's own live line (live_lines.hpp)
  float dist_m = 0;   // an own line's: how far its speaker stood from the Tarnished
  std::string why;  // Dropped: "late", "offscreen", "epoch", "interrupted", "gone", "gate:<held>"; an own line's
                    // also "silence", "failed", "expired", "ring", "motive", "conversation", "native_talk", "gap"

  friend bool operator==(const BarkNote&, const BarkNote&) = default;
};
[[nodiscard]] const char* to_string(BarkNote::What w) noexcept;  // "admitted", "shown", "dropped"

// A line somebody was about to say, refused before it was asked for or shown (Tools › Event monitor, PAGES §4.6.8).
// Ids and words of ours alone, never a line's text.
struct Refused {
  std::string trigger;  // the reaction's or the motive's id
  proto::ChrHandle speaker;
  augur::ActorRef who;  // the speaker as Augur classified it
  std::string why;   // "gate:<held>", "pace:<hold>", "late" or "another" (another line came first)
  PlayMs until = 0;  // the play time a pacing rule lets go at by itself; 0: not known
  Mono at = 0;
  bool on_screen = false;  // the speaker was on screen: SP7, no page tells of one who was not

  friend bool operator==(const Refused&, const Refused&) = default;
};
[[nodiscard]] std::string why_word(PaceHold h);  // "pace:<hold>"

struct BarkActor {
  proto::ChrHandle handle;
  augur::ActorRef ref;  // as Augur classified it: Persona, Card or Mute
  std::array<float, 3> pos{};
  float dist_m = 0;  // from the Tarnished
  bool present = true;
  bool dead = false;
  std::optional<bool> asleep;  // S8's reading; empty before it
  std::optional<float> hp;     // of its maximum, 0 to 1; empty when no maximum was read
  bool on_screen = false;
  // Whether it is there with a body (O242; companions.hpp). One without is heard by the Tarnished alone and speaks to
  // them alone, in the lower third; no one greets it, answers it or is held back by it, and no reaction is its own.
  augur::Subject::Body body = augur::Subject::Body::Own;
  bool shut_in = false;   // one of those who takes in nothing (O252; Presence::witnesses): a thought is all it begins with
  bool visiting = false;  // one of those, come for a while (O245; visits.hpp): its visit's line is its only one unasked
  bool hostile = false;   // to the Tarnished (teams.toml)
  bool sideless = false;  // its live team names no side: some soldiers' until they notice somebody (WHY§1771)
  augur::SideId side;     // the Tarnished's (none but the Tarnished before S7), its card, or its live team
  bool engaged = false;   // in a fight: an engagement's subject or opponent at 0.6 or more
  Mono engaged_last = 0;  // the last time it was (0: never), kept by the scheduler
  augur::SquadId squad = 0;
  bool voice = false;        // a voice source: a card with `speech = barks`, a persona whose stage lets it speak
  bool combat_only = false;  // built-in rules (a), (b) and (c): no calm line
  bool character = false;    // a character profile's (NPC §4.5): a persona's record, whose calm lines wait for S8 (O44)
  bool ambient = true;       // false: its file gives it no idle remark of its own; it still greets and answers
  AllowSlots slots;
  std::string kind_key;  // the checks record's: "card:<id>", "persona:<id>", "boss:<row>", "merchant", ...
  Scripted scripted = Scripted::Unknown;  // its kind's S3 record (card file, form row, types.toml's [[boss]])
  Voicer voicer = Voicer::None;
  const Card* card = nullptr;  // a card speaker's card
  std::size_t persona = 0;     // a persona's index (ref.kind == Persona)
  std::string name;            // the feed's and the chevron's name: a persona's, or a card's label_fallback (an
                               // on-screen label carries none, ER03 §3.2)
  StageHold stage_hold = StageHold::None;  // a persona's: what holds its own lines at its active stage
  std::size_t stage = 0;                   // a persona's active stage, and whether the game has a line of its own there
  Approach approach = Approach::None;
  bool calls_again = false;  // the game speaks for it again and again: a line asked for now would only be dropped
                             // (approach.hpp), set by the scheduler
  bool game_first = false;  // the game may be about to speak for it: its calm lines wait (approach.hpp), set by the
                            // scheduler

  [[nodiscard]] bool is_persona() const noexcept { return ref.kind == augur::ActorRef::Kind::Persona; }
  [[nodiscard]] bool is_card() const noexcept { return ref.kind == augur::ActorRef::Kind::Card; }
  [[nodiscard]] bool bodiless() const noexcept { return body != augur::Subject::Body::Own; }
};

// Two bodies of one persona (a profile binds many rows, and two of them may be loaded side by side): one person, who
// neither greets, answers nor hears themselves.
[[nodiscard]] inline bool same_person(const BarkActor& x, const BarkActor& y) noexcept {
  return x.is_persona() && y.is_persona() && x.persona == y.persona;
}

struct BarkWorld {
  PaceClock now;
  bool active = false;  // in a world, not loading, not dormant
  bool hud_default = true;
  bool hud_hidden = false;  // the game shows none of its own, as in a filmed scene (scene.hpp): a line that is up goes
  std::optional<std::uint16_t> banner;
  std::optional<std::array<float, 3>> player_pos;
  bool player_dead = false;
  bool boss_active = false;
  std::vector<proto::ChrHandle> bar_holders;
  bool conversation_open = false;
  std::optional<Mono> quiet_until;  // the conversation's quiet after it ended (3 s)
  bool native_talk = false;
  std::optional<Mono> native_talk_ended;
  std::optional<proto::ChrHandle> native_speaker;  // whom the game's talk record names as speaking now
  std::uint64_t epoch = 0;  // the input epoch now
  bool player_engaged = false;  // the Tarnished in a fight (an own line's gate)
  std::uint16_t journey = 0;
  proto::RegionKey region;  // the Tarnished's, for the idle bucket
  std::optional<proto::Clock> clock;
  std::vector<BarkActor> actors;

  [[nodiscard]] const BarkActor* find(proto::ChrHandle h) const noexcept;
  [[nodiscard]] BarkActor* find(proto::ChrHandle h) noexcept;
};

// What the gates read besides the world: the player's settings, the types (allowances), the checks record and the
// realm, and the triggers' limits.
struct BarkContext {
  const Behaviour* behaviour = nullptr;
  const TypeTable* types = nullptr;
  const ChecksRecord* checks = nullptr;
  Realm realm = Realm::Game;
  TriggerLimits limits;
};

// Which gate held a line (None: every gate passed), for the notes, the tests and the eval's C8.
enum class Held : std::uint8_t {
  None,
  Inactive,      // loading, dormant, or not in a world
  Hud,           // the HUD not as in play
  Banner,        // a banner up, or the Tarnished fallen (the death gloat: banner 5)
  Epoch,         // an older input epoch
  Conversation,  // a conversation open, or ended within the quiet
  Speaker,       // gone, dead or asleep
  Voice,         // no voice source, or a combat-only speaker's calm line, or a card with no ambient lines
  Allowed,       // the feature switch, the reaction's switch or the allowance
  Boss,          // a boss fight's rule
  Sleep,         // S8's calm gate
  NativeTalk,    // a native talk within 20 m (persona lines: or ended within 3 s)
  BeforeS3,      // a persona own-initiative line before S3's observer passes
  PersonaNear,   // the 15 m rule before S3
  ScriptedNear,  // an NPC within 20 m that may voice scripted lines, with no verified detector for its kind
  Scripted,      // the speaker's own scripted gate (combat lines)
  NotInFight,    // a combat line's speaker not in a fight, or beyond range.fight_m
  IdleRange,     // an idle remark's ring, screen and calm
  Concealed,     // the Tarnished concealed from the speaker (a line addressed to it)
  Confidence,    // the event's confidence below the type's
  Stage,         // an own line: the persona's stage holds it (StageHold)
  Hostile,       // an own line: the persona is hostile to the Tarnished
  Fight,         // an own line: the Tarnished engaged, or an engaged hostile within 25 m of the speaker
  GameFirst,     // an own line about to show: the game may be about to speak for the speaker (it waits)
};
inline constexpr std::size_t kHeldCount = 24;
[[nodiscard]] const char* to_string(Held h) noexcept;  // "none", "inactive", ...

enum class GateAt : std::uint8_t { Request, Display };

struct LineAsk {
  const Trigger* trigger = nullptr;
  float confidence = 1.0f;
  std::uint64_t epoch = 0;
  bool to_tarnished = false;  // addressed to the Tarnished (greetings and lines to it: the concealed gate)
};

// The first gate that holds the line, or None.
[[nodiscard]] Held gate(const LineAsk& ask, const BarkActor& speaker, const BarkWorld& w, const BarkContext& ctx,
                        GateAt at = GateAt::Request);
// The first gate that keeps a common character from answering a call-out (callout.hpp; NPC §9.7), or None: the world in
// play, the speaker there, awake and with a voice, a card with `replies`, `features.callout` and the speaker's
// `dialogue` allowance, no boss fight, no fight of the speaker's or the Tarnished's, and nothing the game may be saying
// near. A sleep signal not verified yet does not hold it (O44: call-outs follow DESIGN §9.6), a known sleeper does.
[[nodiscard]] Held callout_gate(const BarkActor& speaker, const BarkWorld& w, const BarkContext& ctx);
// Whether a kind's lines may play beside scripted ones: recorded `scripted = "none"`, or its detector verified.
[[nodiscard]] bool scripted_ok(const BarkActor& a, const BarkContext& ctx);
// Whether the Tarnished is concealed from the viewer (ARCH §8.7): never, until `conceal.crouching` or
// `conceal.invisible` is verified, and the snapshot has no reading of either yet.
[[nodiscard]] bool concealed(const BarkActor& viewer, const BarkWorld& w, const BarkContext& ctx);
// Whether the speaker's allowances let it say the reaction (and, in a boss fight, `boss_fight`).
[[nodiscard]] bool speaker_allowed(const BarkActor& speaker, Reaction r, const BarkContext& ctx);

// The speaker for an event, by the trigger's rule (NPC §9.2): among the actors `eligible` accepts, the one the rule
// names, or the nearest it allows; ties within 2 m prefer an on-screen candidate, then the lower handle.
using Eligible = std::function<bool(const BarkActor&)>;
[[nodiscard]] std::optional<proto::ChrHandle> pick_speaker(const Trigger& t, const augur::Event& ev, const BarkWorld& w,
                                                           const Eligible& eligible);

// Distance between two points, in metres.
[[nodiscard]] float dist3(const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept;

}  // namespace en::core
