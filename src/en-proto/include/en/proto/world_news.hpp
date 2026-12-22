#pragma once
// History › World (PAGES §4.6.5; roadmap S14.3.a): what has changed in the land, and who among the people met has heard,
// in plain data the core fills (Core::world_news) and en-overlay's memory pages word (memory.hpp).
//
// - **What holds, and nothing else** (SP1, SP6): a change is here only while its world stage reads true from the
//   game's own flags. What has not come to pass is never listed, counted or hinted at.
// - **Our words.** A change's title and line are the stage's own, impersonal: they name no doer and nobody who saw it.
// - **Who has heard** is told of the people asked for alone, the ones the Tarnished has met (SP4), by profile id.
#include <cstdint>
#include <string>
#include <vector>

namespace en::proto {

enum class HeardAs : std::uint8_t { Rumour, Belief, Fact };  // how sure of it they are

struct WorldChange {
  std::string title;  // "The fall of the red general"
  std::string line;   // one sentence

  friend bool operator==(const WorldChange&, const WorldChange&) = default;
};

struct WorldHeard {
  std::string person;  // a profile's id
  std::string title;   // the change's
  HeardAs as = HeardAs::Rumour;

  friend bool operator==(const WorldHeard&, const WorldHeard&) = default;
};

struct WorldNews {
  std::vector<WorldChange> changes;  // the weightiest first; one that another makes redundant is left out
  std::vector<WorldHeard> heard;     // by change, in the same order, then in the order of the people asked for

  friend bool operator==(const WorldNews&, const WorldNews&) = default;
};

}  // namespace en::proto
