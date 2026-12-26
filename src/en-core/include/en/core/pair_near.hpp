#pragma once
// Two NPCs come near each other (DESIGN §6.5's `CameNear{subject, other}` in its pair form; NPC §9.8's `greet_npc`;
// WHY§1380). Augur's CameNear is a persona and the Tarnished, one tracker per subject; a pair of NPCs is read here, off
// the bark world the scheduler already holds (positions, sides, life), and never reaches Augur's bus or the store: it
// is T-class, RAM only, heard by no one.
//
// Within kPairNearM, or `range.talk_m` where that is less, for 1 s, re-armed 4 m beyond it: the Tarnished may be greeted
// from afar, but these two are to have met. Two things differ, because a pair, unlike the Tarnished, does not arrive by the player's doing: a pair first seen
// together is not armed (two NPCs who stand side by side at a hub never "came near"), and a loading screen forgets
// every pair, so a pair arms only once both were seen on an earlier step and the two were beyond the re-arm distance.
// Only pairs within the re-arm distance are held, so the state stays small. Each arrival is one CameNear{X, Y}: X the
// one nearer the Tarnished (the one the player overhears best; ties by handle), Y the other.
//
// Which actors may pair is the caller's: two personas, or two cards, on the same side (the same live team, or the same
// card; NPC §9.8). Pure: it reads no clock but the world's.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_world.hpp"

namespace en::core {

inline constexpr float kPairNearM = 8.0f;
inline constexpr Mono kPairDwellMs = 1000;      // near each other this long (DESIGN §6.5)
inline constexpr float kPairRearmAddM = 4.0f;   // re-armed that much farther apart (DESIGN §6.5)

class PairNear {
 public:
  using Admits = std::function<bool(const BarkActor&, const BarkActor&)>;

  // One step: the arrivals among `w.actors` that `admits` lets pair, each a CameNear{X, Y} event at the step's time.
  // An inactive world (loading, dormant) forgets every pair and every actor seen.
  [[nodiscard]] std::vector<augur::Event> step(const BarkWorld& w, float near_m, const Admits& admits);
  void clear() noexcept;
  [[nodiscard]] std::size_t held() const noexcept { return pairs_.size(); }

 private:
  struct State {
    bool armed = false;
    bool inside = false;
    Mono inside_since = 0;
  };
  std::map<std::pair<std::uint64_t, std::uint64_t>, State> pairs_;  // by handle, the lower first
  std::set<std::uint64_t> seen_;                                     // the handles present on the last step
};

}  // namespace en::core
