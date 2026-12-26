// Who is there of the characters the game has loaded. A person of a long road has a body in each of its places, and the
// game keeps all but one of them switched off; it asks after that mark itself before it offers a talk (ER03). The
// snapshot can't say it yet (`Chr::off` is empty where no reader reads it), so the core tells it here by what it can
// see: whom the game has not drawn once since they came into the list is not there, unless something else shows that
// they are: the game's own offer, a blow given or taken, the lock, a boss's bar, a call to its fight.
//
// It fails towards "there": where nothing has ever been drawn, the mark is not read, and nobody is marked.
#pragma once

#include <cstdint>
#include <unordered_map>

#include "en/core/gate.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

class There {
 public:
  // Whoever leaves the list for longer than this is looked at anew when they come back.
  static constexpr Mono kForgetMs = 10'000;
  // The game's own switch may read off for a moment of somebody who stands there (WHY§1961): nothing is to end by that,
  // so whoever was there stays so until it has read off for this long.
  static constexpr Mono kOffHoldMs = 1'000;

  // Fills `off` for everyone it is empty for; a reader's own answer stands, one of "off" once it has held.
  void mark(proto::WorldSnapshot& s);
  // Another load: its handles name other bodies.
  void clear() noexcept {
    shown_.clear();
    on_.clear();
  }

 private:
  bool drawn_read_ = false;                          // somebody was drawn once: the build reads the mark
  std::unordered_map<std::uint64_t, Mono> shown_;    // who has shown themselves, and when they were last in the list
  std::unordered_map<std::uint64_t, Mono> on_;       // whom the reader has told as there, and when it last did
};

}  // namespace en::core
