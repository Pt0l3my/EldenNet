#pragma once
// Home's Happening now and Recent events (PAGES §4.6.1; SP5, SP7; roadmap S13.3.b): what the Tarnished perceived
// lately, in plain data the core fills (Core::seen) and en-overlay's memory pages word (memory.hpp).
//
// - **Perceived only** (SP7): an event is here only when Augur marked it `seen` (DESIGN §5.4), the Tarnished's own
//   audience. Nothing is counted or listed for the others.
// - **No names.** An actor is the Tarnished, a persona by its profile id, or anyone else, with a card's own words when
//   it has one. The page names a persona the Tarnished has met; one not met reads as any stranger does, and a kind of
//   event only a persona has is left out for it (SP5), so that nothing tells a stranger with a profile from another.
#include <cstdint>
#include <string>
#include <vector>

namespace en::proto {

// The kinds shown. Left out, each for its reason: a death others witnessed (KilledNear) tells of a persona near; the
// place entered has no name to show before the game's text is read (S14.3.a); a new journey and the engine's own
// bookkeeping are nobody's to perceive; talk is on Lines; a stage is never told.
enum class SeenKind : std::uint8_t {
  // short-lived (Augur's K events)
  Struck, LowHp, Engaged, Disengaged, Fell, CritLanded, Mounted, Dismounted,
  // stored (its P events)
  GraceRested, GraceLit, GreatFightBegan, GreatFightWon, GreatFightLeft, PersonaSeen, PersonaAttacked, PersonaDied,
  FoughtBeside, NativeTalk, PlayerDied,
};

struct SeenActor {
  enum class Kind : std::uint8_t { None, Tarnished, Persona, Other };
  Kind kind = Kind::None;
  std::string persona;  // a Persona's profile id
  std::string label;    // Other's: its card's own words, or empty

  friend bool operator==(const SeenActor&, const SeenActor&) = default;
};

struct SeenEvent {
  SeenKind kind = SeenKind::Struck;
  SeenActor who;    // the one it happened to or who did it, as the kind says
  SeenActor other;  // the other side: who struck, or whom they fight
  bool hard = false;        // Struck: a hard blow
  bool unseen = false;      // Struck: by someone too far off to be seen; without it, no `other` means not known
  bool by_tarnished = false;  // PersonaDied: at the Tarnished's hand
  bool fled = false;        // Disengaged: they ran
  std::uint16_t journey = 0;  // from 1, as the store and the pages number them; an event of Augur's counts from 0
  std::uint64_t t_play_ms = 0;

  friend bool operator==(const SeenEvent&, const SeenEvent&) = default;
};

struct SeenEvents {
  std::vector<SeenEvent> now;     // short-lived ones still live, newest first
  std::vector<SeenEvent> recent;  // stored ones of this session, newest first
  std::vector<SeenEvent> all;     // both kinds of this session, newest first: Tools › Event monitor

  friend bool operator==(const SeenEvents&, const SeenEvents&) = default;
};

}  // namespace en::proto
