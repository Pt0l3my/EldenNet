#pragma once
// The turn's situation for the pick (proposal 0010 §2.2 points 1 and 4, §2.3): what the engine hands the knowledge
// model, in the game's own ids (knowledge.hpp's TurnSituation). RecentEvents keeps what each persona perceived lately,
// from each step's events and their frozen audiences; situation_of() gathers, for one speaker, the place, the named
// ones near and those events. The knowledge model maps them to subject keys; nothing here is text. Pure.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/gate.hpp"
#include "en/core/identity.hpp"
#include "en/core/knowledge.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr Mono kRecentWindowMs = 120000;  // what a speaker perceived within the last two minutes
inline constexpr std::size_t kRecentMax = 4;     // at most four of them a turn, the newest
inline constexpr std::size_t kRecentKept = 64;   // the events kept for every persona together
inline constexpr std::size_t kNearMax = 4;       // the named ones near: at most four, as block 9's near list
inline constexpr float kNearM = 20.0f;           // within the witness radius of the Tarnished (augur's Radius::Witness)

// An actor as the store's rows name it: "player", "persona:<id>", "card:<index>/<variant>", or "mute" (a character
// with no profile, or a persona index outside the directory).
[[nodiscard]] std::string actor_key(const augur::ActorRef& a, const Directory& cast);

// A stored fight's bars (the store path's payload, `bars`: the name id each boss bar showed), a bar whose name was not
// read left out; empty for any other payload. For a memory's keys (O202; Knowledge::event_keys).
[[nodiscard]] std::vector<std::int32_t> stored_bars(std::string_view payload);

// Whether an event of this kind is something a speaker perceives of the world, and so may be among its recent
// events: not the talk (the turn reads it already), not a stage (the speaker's own is given apart, another's is never
// told), and not the engine's own bookkeeping.
[[nodiscard]] bool perceived_kind(std::string_view kind) noexcept;

class RecentEvents {
 public:
  // An event of the step: kept when it is persistent or keyed (never transient), of a perceived kind, and visible to
  // a persona of `cast` (augur's visible_to, asked once per persona); the oldest goes past kRecentKept. A mute actor
  // is left out of the event.
  void note(const augur::Event& e, const Directory& cast);
  // What `persona` (its index in the directory) perceived within kRecentWindowMs before `now`, newest first, each
  // event once (a keyed event noted again counts as its newest), at most kRecentMax.
  [[nodiscard]] std::vector<SituationEvent> of(std::size_t persona, Mono now) const;
  void clear() noexcept { kept_.clear(); }
  void forget(std::size_t persona);  // it has been made to forget (MEM §9.5): it perceived none of them
  [[nodiscard]] std::size_t size() const noexcept { return kept_.size(); }

 private:
  struct Kept {
    SituationEvent event;
    Mono at = 0;
    std::vector<std::uint32_t> perceivers;  // persona indexes, as augur's visible_to answered at the note
  };
  std::deque<Kept> kept_;  // oldest first
};

// The situation of a turn of `speaker` (a persona's index): the snapshot's place and region; the named ones near the
// Tarnished (within kNearM, nearest first, at most kNearMax, each persona once, the speaker, the dead and the Tarnished
// left out); and what the speaker perceived lately (none when `recent` is null). With no snapshot, the events alone.
[[nodiscard]] TurnSituation situation_of(const proto::WorldSnapshot* snap, const Directory& cast, std::size_t speaker,
                                         const RecentEvents* recent, Mono now);

}  // namespace en::core
