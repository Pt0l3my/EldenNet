#pragma once
// A level piece of a sheet's ground: the samples that hang together, side by side, and lie within a decimetre of the
// first. The sea is made of such pieces, and so is a lake.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

#include "en/dk/heights.hpp"

namespace en::dk::level {

inline constexpr std::size_t kTileSamples = std::size_t{kHeightSamples - 1} * (kHeightSamples - 1);
inline constexpr std::size_t kLeastSea = kTileSamples / 2;  // samples of a piece that can be the sea
inline constexpr int kLevel = 1, kMeets = 29;  // decimetres: what counts as level, and the step that WHY§94 has

// Gathers the piece round `start` and marks it in `seen`; the grid is `side` samples across. For every border between a
// sample of it and one beside it that isn't, `border` is told the sample, whether there is ground beyond, how far off
// that lies, and whether the way there runs across.
template <class Border>
void gather(std::span<const std::int16_t> samples, std::uint32_t side, std::uint32_t start, std::vector<bool>& seen,
            std::vector<std::uint32_t>& piece, Border&& border) {
  const int height = samples[start];
  piece.assign(1, start);
  seen[start] = true;
  const auto look = [&](std::uint32_t from, bool there, std::uint32_t at, bool across) {
    const bool ground = there && samples[at] != kNoGround;
    const int off = ground ? std::abs(samples[at] - height) : 0;
    if (!ground || off > kLevel) return border(from, ground, off, across);
    if (!seen[at]) piece.push_back(at);
    seen[at] = true;
  };
  for (std::size_t i = 0; i < piece.size(); ++i) {
    const std::uint32_t at = piece[i], column = at % side, row = at / side;
    look(at, column > 0, at - 1, true);
    look(at, column + 1 < side, at + 1, true);
    look(at, row > 0, at - side, false);
    look(at, row + 1 < side, at + side, false);
  }
}

}  // namespace en::dk::level
