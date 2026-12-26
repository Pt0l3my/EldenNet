// The devkit's material reader (en/dk/material.hpp) and what follows from a picture's path (en/dk/picture_packs.hpp) over
// arbitrary bytes: the limits hold, the picture of colours is one of the material's, and a name is in small letters and
// holds no folder.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/material.hpp"
#include "en/dk/picture_packs.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr en::dk::MaterialLimits kLimits{.max_numbers = 256, .max_pictures = 32, .max_name = 64};
  const auto pictures = en::dk::read_material(bytes, kLimits);
  if (!pictures) return 0;
  if (!en::dk::looks_like_material(bytes) || pictures->size() > kLimits.max_pictures) std::abort();
  for (const en::dk::MaterialPicture& p : *pictures) {
    const auto aim = en::dk::aim_of(p.path);
    if (aim.name.find_first_of("/\\") != aim.name.npos) std::abort();
    if (std::any_of(aim.name.begin(), aim.name.end(), [](char c) { return c >= 'A' && c <= 'Z'; })) std::abort();
    if (aim.character != 0 && aim.home != en::dk::PictureHome::Character) std::abort();
  }
  if (const auto one = en::dk::colour_picture(*pictures)) {
    if (*one >= pictures->size()) std::abort();
    const auto signs = en::dk::colour_signs((*pictures)[*one]);
    if (!signs.by_kind && !signs.by_name) std::abort();
  }
  return 0;
}
