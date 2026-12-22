// The player's own characters as the profile editor lists them (NPC §4.7; S15.1.c): each file of theirs, whatever this
// journey has met, and everyone met on this journey whom no profile of EldenNet's binds, for whom one may be written.
// Pure: read from the overrides' files (profile.hpp) and the journey's people (met.hpp).
#pragma once

#include <span>
#include <string>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/met.hpp"

namespace en::core {

class Directory;

struct OwnListed {
  std::string id;                // own_id: "p<param>"
  std::string name;              // the game's own name for them; empty while it is not known, or not met here
  std::vector<SeenRecord> seen;  // what a save writes: the file's records, then this journey's, at most kOwnSeenMax
  bool written = false;          // the player has a file for them, one that is refused among them
  bool met = false;              // met on this journey
  bool again = false;            // met since the last save as someone the file's records do not bind: a save adds them

  friend bool operator==(const OwnListed&, const OwnListed&) = default;
};

// By id. Someone met in a fight alone (SightingRow::foe) is not offered: a character of the player's own talks, and has
// no lines for a fight. Two met by one row are one entry: the game has one name for them.
[[nodiscard]] std::vector<OwnListed> own_list(std::span<const ContentFile> files, std::span<const MetPerson> met,
                                              const Directory& directory);

}  // namespace en::core
