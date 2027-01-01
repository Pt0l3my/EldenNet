// The devkit's reading of a character's movements (en/dk/movements.hpp, en/dk/turnings.hpp, en/dk/paths.hpp) over arbitrary
// bytes, taken as a table, as a movement's own file and as a name: only the movements asked about are told, each once, an
// entry that is another or takes one's says which, how long a file lasts doesn't hang on where in it that stands, and the
// way of a body is told with numbers that are some, or not at all.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>
#include <vector>

#include "en/dk/movements.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/turnings.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using en::dk::Movement;
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr std::array<std::uint32_t, 7> kWanted = {0, 7, 5010, 90'000, 320'005'010, 320'000'007, 999'999'999};
  for (const std::uint32_t set : {0u, 320u, 999u}) {
    const auto table = en::dk::read_movement_table(bytes, set, kWanted);
    if (!table) continue;
    if (!en::dk::looks_like_movement_table(bytes) || std::uint64_t{table->entries} * 16 > size) std::abort();
    std::vector<std::uint32_t> told;
    for (const auto& of : table->found) {
      if (std::find(kWanted.begin(), kWanted.end(), of.number) == kWanted.end()) std::abort();
      told.push_back(of.number);
      if (of.entry == Movement::Entry::None) std::abort();
      if (of.other != 0 && of.entry != Movement::Entry::Takes && of.entry != Movement::Entry::Another) std::abort();
    }
    if (told.size() > table->entries) std::abort();
  }
  const auto lasts = en::dk::movement_length(bytes);
  if (lasts && *lasts == 0) std::abort();
  std::vector<std::byte> moved(4);
  moved.insert(moved.end(), bytes.begin(), bytes.end());
  if (en::dk::movement_length(moved) != lasts) std::abort();

  using Says = en::dk::MovementWay::Says;
  const auto way = en::dk::read_movement_way(bytes);
  if (way.says == Says::None || !std::isfinite(way.turned) || !std::isfinite(way.moved) || way.moved < 0) std::abort();
  const bool told = way.turned != 0 || way.moved != 0 || way.lasts != 0 || way.agrees;
  if (told != (way.says == Says::Read) || way.lasts > 10'000'000) std::abort();
  // Not more than half round from one moment to the next, and each takes sixteen bytes of the file.
  if (std::abs(way.turned) > 180.0001 * static_cast<double>(size / 16)) std::abort();

  const std::string_view name(reinterpret_cast<const char*>(data), size);
  if (const auto number = en::dk::movement_number(name); number && *number >= 1'000'000'000) std::abort();
  if (const auto set = en::dk::movement_table_set(name); set && *set >= 1'000) std::abort();
  return 0;
}
