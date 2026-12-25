// The devkit's placement reader (en/dk/placement.hpp) over arbitrary bytes: every part's model is there or none, and
// the limits hold.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/placement.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr en::dk::PlacementLimits kLimits{.max_models = 256, .max_parts = 1024, .max_name = 32};
  const auto known = en::dk::read_placement(bytes, kLimits);
  auto any = kLimits;
  any.any_version = true;  // reads all that the other does, and more
  const auto map = en::dk::read_placement(bytes, any);
  if (known && !map) std::abort();
  if (known && known->version != 73 && known->version != 74 && !known->borne_out()) std::abort();
  if (!map) return 0;
  if (!en::dk::looks_like_placement(bytes) || map->version != en::dk::placement_version(bytes)) std::abort();
  if (map->models.size() > kLimits.max_models || map->parts.size() > kLimits.max_parts) std::abort();
  for (const auto& m : map->models) {
    if (m.name.size() > 3 * std::size_t{kLimits.max_name}) std::abort();  // a letter of 16 bits is three bytes at most
  }
  for (const auto& p : map->parts) {
    if (p.model < -1 || (p.model >= 0 && static_cast<std::size_t>(p.model) >= map->models.size())) std::abort();
    if (p.character && p.type != 2 && p.type != 10) std::abort();  // another part's block is another thing
  }
  return 0;
}
