#pragma once
// The place the player stands at, by the game's own tables (Engine's K439): the rows of two of them, the points of the
// map and the graces, each with its square of the map, its place in it, the number of its name and the number of the
// event flag that says whether it has been found. The nearest found point within reach is the place; else the nearest
// lit grace within reach; else none. A row whose flag is clear, or cannot be read, is never told: the name of a place
// not yet found would tell the player something early.
//
// Nothing here reads the game: the reader hands over the rows as it proved them, and the flags' states.
#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "en/proto/snapshot.hpp"

namespace en::gal {

struct PlaceRow {
  std::uint8_t area = 0, east = 0, north = 0;  // the map's number, byte by byte from its first
  std::array<float, 3> pos{};                  // metres, from the middle of its square
  std::int32_t name = 0;                       // the number of its name; 0 or less: none
  std::uint32_t flag = 0;                      // the event flag that is set once it has been found; 0: none
  std::int32_t area_name = 0;                  // of a grace: the number of its area's name; 0 or less: none
};

using proto::PlaceKind;

struct NearPlace {
  PlaceKind kind = PlaceKind::Point;
  std::int32_t name = 0;
  float metres = 0;
};

inline constexpr float kPlaceReach = 100.0F;       // metres (Engine's K478)
inline constexpr float kPlaceSquare = 256.0F;      // a side of one of the open country's squares (round 39)
inline constexpr std::size_t kPlaceFlagsAsked = 6;  // rows a table whose flags are asked, the nearest first

// The way from `pos` to `row` in map `map` (the character's own number: area, east, north, then one that is not
// looked at); none where the two are not on one map. In the open country, whose squares are counted by the number's
// second and third bytes, a row of a square at most `squares` steps off is measured across the border.
[[nodiscard]] std::optional<std::array<float, 3>> place_way(const PlaceRow& row, std::uint32_t map,
                                                            const std::array<float, 3>& pos, int squares = 2) noexcept;
// How far that is; none where place_way has none.
[[nodiscard]] std::optional<float> place_distance(const PlaceRow& row, std::uint32_t map, const std::array<float, 3>& pos,
                                                  int squares = 2) noexcept;

// The state of an event flag: none where it cannot be read or the game keeps no such flag.
class PlaceFlags {
 public:
  virtual ~PlaceFlags() = default;
  virtual std::optional<bool> set(std::uint32_t flag) = 0;
};

[[nodiscard]] std::optional<NearPlace> nearest_place(std::span<const PlaceRow> points, std::span<const PlaceRow> graces,
                                                     std::uint32_t map, const std::array<float, 3>& pos, PlaceFlags& flags,
                                                     float reach = kPlaceReach);

// The nearest lit grace within `reach`, whatever point of the map is nearer (O242): the row, so that the way to it can be
// measured again as the character walks, with no flag asked.
inline constexpr float kGraceReach = 40.0F;  // metres: past every ring a companion at a grace is looked for in
[[nodiscard]] std::optional<PlaceRow> nearest_lit(std::span<const PlaceRow> graces, std::uint32_t map,
                                                  const std::array<float, 3>& pos, PlaceFlags& flags,
                                                  float reach = kGraceReach);

// The area's name at the nearest grace on the same map that has one, lit or not, however far off (Engine's K478): a key
// from the game's numbers to the regions', which is never shown and says nothing of what has been found. No flag is
// asked, so nothing here can be mistaken for a found place.
struct NearArea {
  std::int32_t name = 0;
  float metres = 0;
};
[[nodiscard]] std::optional<NearArea> nearest_area(std::span<const PlaceRow> graces, std::uint32_t map,
                                                   const std::array<float, 3>& pos) noexcept;

}  // namespace en::gal
