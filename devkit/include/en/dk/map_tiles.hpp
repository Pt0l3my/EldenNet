#pragma once
// The map's pictures by their numbers (WHY§73; 0013 §12.3): the binder in two that holds every tile of every sheet, its
// list read once and sorted, and one tile at a time out of its bytes.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/texture.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// A tile's numbers as one that sorts by sheet, level, column, row and variant. The place alone is all but its lowest 32
// bits.
[[nodiscard]] constexpr std::uint64_t tile_key(const TileName& t) noexcept {
  return std::uint64_t{t.sheet} << 56 | std::uint64_t{t.level} << 48 | std::uint64_t{t.column} << 40 |
         std::uint64_t{t.row} << 32 | t.variant;
}

struct TilePicture {             // moved, never copied: the image points into the bytes
  std::vector<std::byte> bytes;  // the unpacked file
  Image image;
};

class MapTiles {
 public:
  struct Place {
    std::uint64_t key = 0;     // tile_key
    std::uint32_t number = 0;  // its place in the list
  };

  // Faults: those of the files and of the binder.
  [[nodiscard]] static proto::Expected<MapTiles, Fault> open(const GameFiles& files);

  [[nodiscard]] const Binder& list() const noexcept { return list_; }
  [[nodiscard]] std::span<const Place> places() const noexcept { return places_; }  // sorted; the names that are tiles'
  [[nodiscard]] bool has(const TileName& tile) const noexcept { return find(tile).has_value(); }

  // `files` as in open(). A tile there is none of is NotFound.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> bytes(const GameFiles& files,
                                                                     std::uint32_t number) const;
  [[nodiscard]] proto::Expected<TilePicture, Fault> read(const GameFiles& files, const TileName& tile) const;

  MapTiles(MapTiles&&) noexcept = default;  // the list points into its own bytes, which stay where they are
  MapTiles(const MapTiles&) = delete;
  MapTiles& operator=(const MapTiles&) = delete;

 private:
  MapTiles(std::vector<std::byte> first, Entry second) noexcept
      : first_(std::move(first)), second_(std::move(second)) {}
  [[nodiscard]] std::optional<std::uint32_t> find(const TileName& tile) const noexcept;

  std::vector<std::byte> first_;  // what the list lies in
  Binder list_;
  Entry second_;
  std::vector<Place> places_;
};

}  // namespace en::dk
