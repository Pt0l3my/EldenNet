#pragma once
// Whose talk is which, and where its script lies: the talk's number out of a map's placement file, by the body, and the
// script by that number out of the maps' binders of them. Used by one thread; what was found stays known.
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/talk.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// A map's number as the game's memory has it, 0x3c2a2400 for m60_42_36_00.
[[nodiscard]] constexpr MapId map_of_block(std::uint32_t block) noexcept {
  return {static_cast<std::uint8_t>(block >> 24), static_cast<std::uint8_t>(block >> 16 & 0xff),
          static_cast<std::uint8_t>(block >> 8 & 0xff), static_cast<std::uint8_t>(block & 0xff)};
}

class TalkScripts {
 public:
  // The script with this number, which stays until the next call. A script lies with some map or other, and which it is
  // only the binders tell: `near` is looked at first, then its area's first number, the larger squares over it and, below
  // the open worlds, its area's other blocks, and then one number of a map after the other until the talk is found, and
  // after the maps' the numbers that no map has, where the talks lie that many maps share. So a talk that has no script
  // takes a look at all 47,015 of them, once: call Install::keep_rows() before the first.
  // Faults: NotFound, when no binder has it and all could be read; else what kept one from being read; those of Talk::open.
  [[nodiscard]] proto::Expected<const Talk*, Fault> script(const GameFiles& files, std::uint32_t talk,
                                                           std::optional<MapId> near = std::nullopt);
  // Every script there is, each once, for as long as `take` runs. How many of them, or whole binders, can't be read.
  std::uint32_t each(const GameFiles& files, const std::function<void(std::uint32_t, const Talk&)>& take);

 private:
  struct Place {
    MapId map;
    std::size_t file = 0;  // in the map's binder
  };
  struct One {  // the script points into the binder's bytes, which stay where they are
    std::uint32_t talk = 0;
    std::vector<std::byte> binder;
    Talk script;
  };
  // The map's binder, whose bytes are put in `bytes`: none for a map without one, or when it can't be read.
  std::optional<Binder> open(const GameFiles& files, MapId map, std::vector<std::byte>& bytes);
  // Whether the map's binder has the talk; if so, it is the one kept.
  bool look(const GameFiles& files, MapId map, std::uint32_t talk);
  bool look_near(const GameFiles& files, MapId map, std::uint32_t talk);
  void keep(std::vector<std::byte> binder, std::size_t file, std::uint32_t talk);

  std::vector<MapId> maps_;  // all, and the numbers that no map has, once they are needed
  std::size_t next_ = 0;     // of `maps_`, the first that wasn't looked at in its turn
  std::set<std::uint32_t> looked_;  // those that were, out of their turn
  std::map<std::uint32_t, Place> places_;
  std::optional<Fault> refused_;  // the first binder's that couldn't be read
  std::uint32_t unread_binders_ = 0;
  std::optional<One> one_;
  std::optional<Fault> unread_;  // why the script last asked for isn't kept
};

// Somebody who stands on a map and has a talk.
struct TalkingBody {
  std::uint32_t talk = 0;
  std::int32_t row = 0;  // of the table of characters, as the map has it
  friend auto operator<=>(const TalkingBody&, const TalkingBody&) = default;
};
struct TalkingBodies {
  std::vector<TalkingBody> bodies;  // rising, each pair once, however many maps have it
  std::uint32_t maps = 0, unread = 0;  // placement files that were read, and that could not be
};
// Of every map there is: call Install::keep_rows() first, for it looks up 32,216 paths.
[[nodiscard]] TalkingBodies talking_bodies(const GameFiles& files);

class Standing {
 public:
  // The talk of the body on that map with this entity's number and this row of the table of characters, 0 for one that
  // isn't told. An entity's number is looked for in the larger squares over an open-world square too; without one, the
  // map may have only one body with the row. None: no such body, or more than one; 0: it has no talk.
  // Faults: those of reading a placement file; a map without one has no bodies.
  [[nodiscard]] proto::Expected<std::optional<std::uint32_t>, Fault> talk_of(const GameFiles& files, MapId map,
                                                                             std::uint32_t entity, std::uint32_t row);

 private:
  struct Body {
    std::uint32_t entity = 0;
    std::int32_t row = 0, talk = 0;
  };
  [[nodiscard]] proto::Expected<const std::vector<Body>*, Fault> bodies(const GameFiles& files, MapId map);

  std::map<std::uint32_t, std::vector<Body>> maps_;  // a few
};

}  // namespace en::dk
