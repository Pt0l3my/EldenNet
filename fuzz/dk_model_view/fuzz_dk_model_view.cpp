// The devkit's drawing of a model (en/dk/model_view.hpp) over any triangles, eye and tile: it ends, keeps to its tile,
// and its count is that of the pixels. The bytes: the piece, the eye, the tile, then twelve for each corner; every three
// corners in turn are a triangle, and so are corners taken from here and there.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>

#include "en/dk/model_view.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr std::size_t kHead = 8;
  if (size < kHead) return 0;
  en::dk::Model model;
  model.meshes.resize(2);
  for (std::size_t at = kHead; at + 12 <= size; at += 12) {
    float n[3];
    std::memcpy(n, data + at, sizeof n);
    const en::dk::Point p{n[0], n[1], n[2]};
    if (en::dk::finite(p)) model.meshes[at / 12 % 2].corners.push_back(p);  // the reader lets no other through
  }
  for (std::size_t m = 0; m < 2; ++m) {
    auto& mesh = model.meshes[m];
    const auto corners = static_cast<std::uint32_t>(mesh.corners.size());
    for (std::uint32_t i = 0; i + 3 <= corners; i += 3) {
      mesh.triangles.insert(mesh.triangles.end(), {i, i + 1, i + 2, i, (i * 7 + 1) % corners, (i * 5 + 2) % corners});
    }
  }
  const auto piece = data[0] % 4 == 3 ? std::nullopt : std::optional<std::size_t>(data[0] % 4);
  const en::dk::ModelEye eye{data[1], static_cast<std::int8_t>(data[2])};
  const std::uint32_t across = std::uint32_t{1} << data[3] % 22, side = data[6];
  const std::uint32_t column = data[4] * (across / 128 + 1) % (across + 1), row = data[5] * (across / 128 + 1) % (across + 1);
  const auto box = en::dk::shape_box(model, piece);
  const en::dk::ModelPicture picture(model, piece, eye);
  const auto tile = picture.tile(across, column, row, side);
  if (!tile) return 0;
  if (tile->pixels.size() != std::size_t{side} * side * 4) std::abort();
  std::uint32_t seen = 0;
  for (std::size_t i = 0; i < tile->pixels.size(); i += 4) {
    const std::uint8_t* const p = tile->pixels.data() + i;
    seen += p[3] != 0;
    if (p[0] != p[1] || p[0] != p[2] || (p[3] != 0 && (p[0] < 45 || p[0] > 230))) std::abort();
  }
  if (seen != tile->seen || (seen != 0 && !box)) std::abort();
  return 0;
}
