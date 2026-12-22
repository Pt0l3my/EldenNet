// Whom the Tarnished has met (NPC §4.7, §1.4; MEM §8.7's `sightings`; S15.1.c): who becomes a row of the journey, and
// what a page may show of them. The rows are numbers alone (proto::SightingRow), kept by the store path; the name is
// read from the game each time it is shown (names.hpp), and one whose name the game has not given is shown nowhere.
//
// - Someone who can be talked to: alive, no foe, within the talk key's reach for kStayMs without a break, and with a
//   name of their own in the game. A soldier has none (the ordinary rows' name number is 0), so none is ever met.
// - A great foe: as its bar shows, for the game names it there; its row's own name id with it once that is read.
// - An invader: once it fights, named by its row, as the game announces it by name.
// Never a spirit summon or the mount, the dead, or anyone while the content is not loaded.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/core/gate.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/store.hpp"

namespace en::core {

// How long each character has stood in reach without a break, by handle.
class MeetWatch {
 public:
  static constexpr float kReachM = 8.0f;   // target rule 4's (NPC §5.2)
  static constexpr Mono kStayMs = 2000;    // as a persona is seen (PersonaSeen)
  static constexpr std::size_t kMax = 32;  // watched at once; past them no new one is

  // One in reach in this snapshot; true once they have stayed.
  [[nodiscard]] bool stayed(proto::ChrHandle h, Mono now);
  // The snapshot is read: whoever it did not find in reach begins again.
  void swept(Mono now);
  void clear() noexcept { near_.clear(); }

 private:
  struct Near {
    proto::ChrHandle handle;
    Mono since = 0, last = 0;
  };
  std::vector<Near> near_;
};

// A row of the journey as a page may show it.
struct MetPerson {
  proto::SightingRow seen;
  std::string name;                    // the game's own: a great foe's by its bar, else the row's; never empty
  std::optional<std::size_t> persona;  // whose profile of ours binds them now (an index of the directory)
  friend bool operator==(const MetPerson&, const MetPerson&) = default;
};

}  // namespace en::core
