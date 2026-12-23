// The ground evened out for the map's relief (0013 §14.2): the gaps filled and the sea's straight ends led over.
//
// What is not known takes the mean of what lies round it, which is what a stretched skin does. The answer is found on
// ever finer grids, each beginning with the coarser one's, so that a gap of kilometres takes no longer than a crack.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>
#include <vector>

#include "en/dk/heights.hpp"
#include "level_piece.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kTile = kHeightSamples - 1;
constexpr std::uint32_t kReach = 256;                // samples from an end of the sea to where it is itself again
constexpr std::uint32_t kStraight = 5, kSlant = 7;   // the way to a neighbour, in fifths of a sample
constexpr std::uint32_t kFar = kReach * kStraight;
constexpr float kFirm = 3;                           // samples that the sea gives way over, where it is itself again
constexpr int kSweeps = 10;

// What holds a sample: its own height in decimetres, and how strongly. Nothing holds a gap.
struct Hold {
  float to = 0, pull = 0;
};
constexpr float kFixed = std::numeric_limits<float>::infinity();

struct Grid {
  std::uint32_t side = 0;
  std::vector<Hold> holds;
};

// Half as fine: one sample for each two by two.
Grid halved(const Grid& fine) {
  Grid out{(fine.side + 1) / 2, {}};
  out.holds.reserve(std::size_t{out.side} * out.side);
  for (std::uint32_t row = 0; row < fine.side; row += 2) {
    for (std::uint32_t column = 0; column < fine.side; column += 2) {
      float fixed = 0, sum = 0, pull = 0, pulled = 0;
      for (std::uint32_t r = row; r < std::min(row + 2, fine.side); ++r) {
        for (std::uint32_t c = column; c < std::min(column + 2, fine.side); ++c) {
          const Hold& h = fine.holds[std::size_t{r} * fine.side + c];
          if (h.pull == kFixed) {
            fixed += 1;
            sum += h.to;
          } else {
            pull += h.pull;
            pulled += h.pull * h.to;
          }
        }
      }
      out.holds.push_back(fixed > 0 ? Hold{sum / fixed, kFixed} : pull > 0 ? Hold{pulled / pull, pull} : Hold{});
    }
  }
  return out;
}

// Where a finer grid's sample lies among a coarser one's: between two of them, and how near the second.
struct Between {
  std::uint32_t first = 0, second = 0;
  float part = 0;
};
Between between(std::uint32_t fine, std::uint32_t side) noexcept {
  const std::uint32_t half = fine / 2;
  if (fine % 2 == 0) return half == 0 ? Between{0, 0, 0} : Between{half - 1, half, 0.75F};
  return {half, std::min(half + 1, side - 1), 0.25F};
}

// The finer grid's heights: its own where they are fixed, and to begin with the coarser grid's elsewhere.
std::vector<float> spread(const std::vector<float>& coarse, std::uint32_t side, const Grid& fine) {
  std::vector<float> out;
  out.reserve(fine.holds.size());
  std::vector<Between> columns;
  for (std::uint32_t column = 0; column < fine.side; ++column) columns.push_back(between(column, side));
  for (std::uint32_t row = 0; row < fine.side; ++row) {
    const Between r = between(row, side);
    const float* const above = coarse.data() + std::size_t{r.first} * side;
    const float* const below = coarse.data() + std::size_t{r.second} * side;
    for (const Between& c : columns) {
      const Hold& hold = fine.holds[out.size()];
      if (hold.pull == kFixed) {
        out.push_back(hold.to);
        continue;
      }
      const float a = above[c.first] + (above[c.second] - above[c.first]) * c.part;
      const float b = below[c.first] + (below[c.second] - below[c.first]) * c.part;
      out.push_back(a + (b - a) * r.part);
    }
  }
  return out;
}

// Each sample that isn't fixed moves to the mean of its four neighbours, drawn towards its own height by what holds it.
void settle(const Grid& grid, std::vector<float>& heights) {
  const std::uint32_t side = grid.side;
  const auto one = [&](std::uint32_t row, std::uint32_t column) {
    const std::size_t at = std::size_t{row} * side + column;
    const Hold& hold = grid.holds[at];
    if (hold.pull == kFixed) return;
    const float sum = heights[column > 0 ? at - 1 : at] + heights[column + 1 < side ? at + 1 : at] +
                      heights[row > 0 ? at - side : at] + heights[row + 1 < side ? at + side : at];
    heights[at] = hold.pull > 0 ? (sum + hold.pull * hold.to) / (4 + hold.pull) : sum / 4;
  };
  for (int sweep = 0; sweep < kSweeps; ++sweep) {
    for (std::uint32_t r = 0; r < side; ++r) {
      // There and back, so that no direction is favoured.
      for (std::uint32_t c = 0; c < side; ++c) sweep % 2 == 0 ? one(r, c) : one(side - 1 - r, side - 1 - c);
    }
  }
}

}  // namespace

Evened even_out(std::span<std::int16_t> samples, std::uint32_t side) {
  const std::uint32_t all = side * side, tiles = side / kTile;
  if (side > SheetHeights::kSide || samples.size() != all) return {};
  std::vector<bool> seen(all), sea(all);
  std::vector<std::uint32_t> piece;
  for (std::uint32_t start = 0; start < all; ++start) {
    if (seen[start] || samples[start] == kNoGround) continue;
    level::gather(samples, side, start, seen, piece, [](std::uint32_t, bool, int, bool) {});
    if (piece.size() < level::kLeastSea) continue;
    for (const std::uint32_t at : piece) sea[at] = true;
  }

  // Where the sea ends along a tile's edge, for at least half of it: at nothing, or at a step.
  std::vector<std::uint16_t> way(all, kFar);  // from such an end, over the sea alone
  std::array<std::vector<std::uint32_t>, kSlant + 1> next;
  const auto ends = [&](std::uint32_t from, std::uint32_t to) {
    return sea[from] && (samples[to] == kNoGround || std::abs(samples[from] - samples[to]) > level::kMeets);
  };
  const auto look = [&](std::uint32_t along, std::uint32_t across) {
    for (std::uint32_t edge = kTile; edge + 1 < side; edge += kTile) {
      for (std::uint32_t tile = 0; tile < tiles; ++tile) {
        const std::uint32_t first = edge * across + tile * kTile * along;
        std::uint32_t before = 0, after = 0;
        for (std::uint32_t at = first; at < first + kTile * along; at += along) {
          before += ends(at - across, at) || ends(at, at + across) ? 1 : 0;
          after += ends(at + across, at) || ends(at, at - across) ? 1 : 0;
        }
        for (std::uint32_t at = first; at < first + kTile * along; at += along) {
          for (const auto& [end, inside] : {std::pair{before, at - across}, std::pair{after, at + across}}) {
            if (2 * end < kTile || !sea[inside] || way[inside] == 0) continue;
            way[inside] = 0;
            next[0].push_back(inside);
          }
        }
      }
    }
  };
  look(1, side);
  look(side, 1);
  for (std::uint32_t so_far = 0; so_far < kFar; ++so_far) {
    const std::vector<std::uint32_t> here = std::exchange(next[so_far % next.size()], {});
    for (const std::uint32_t at : here) {
      if (way[at] != so_far) continue;  // a shorter way was found since
      const std::uint32_t column = at % side, row = at / side;
      for (std::uint32_t r = row - (row > 0 ? 1 : 0); r <= std::min(row + 1, side - 1); ++r) {
        for (std::uint32_t c = column - (column > 0 ? 1 : 0); c <= std::min(column + 1, side - 1); ++c) {
          const std::uint32_t to = r * side + c, then = so_far + (r != row && c != column ? kSlant : kStraight);
          if (!sea[to] || then >= way[to] || std::abs(samples[to] - samples[at]) > level::kMeets) continue;
          way[to] = static_cast<std::uint16_t>(then);
          next[then % next.size()].push_back(to);
        }
      }
    }
  }

  // At an end the sea gives way over a kilometre, and ever less further in.
  std::vector<float> pulls;
  for (std::uint32_t w = 0; w < kFar; ++w) {
    const float over = std::pow(static_cast<float>(kReach) / kFirm, 1 - static_cast<float>(w) / kFar) * kFirm;
    pulls.push_back(1 / (over * over));
  }
  Evened out;
  std::vector<Grid> grids(1);
  grids[0].side = side;
  grids[0].holds.reserve(all);
  for (std::uint32_t at = 0; at < all; ++at) {
    const bool ground = samples[at] != kNoGround;
    out.filled += ground ? 0 : 1;
    out.sloped += way[at] < kFar ? 1 : 0;
    const float pull = way[at] < kFar ? pulls[way[at]] : kFixed;
    grids[0].holds.push_back(ground ? Hold{static_cast<float>(samples[at]), pull} : Hold{});
  }
  if (out.filled == all) return {};
  while (grids.back().side > 1) grids.push_back(halved(grids.back()));
  std::vector<float> heights{grids.back().holds[0].to};
  while (grids.size() > 1) {
    const std::uint32_t coarse = grids.back().side;
    grids.pop_back();
    heights = spread(heights, coarse, grids.back());
    settle(grids.back(), heights);
  }
  for (std::uint32_t at = 0; at < all; ++at) {
    if (grids[0].holds[at].pull != kFixed) samples[at] = static_cast<std::int16_t>(std::lround(heights[at]));
  }
  return out;
}

}  // namespace en::dk
