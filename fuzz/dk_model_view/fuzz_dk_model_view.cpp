// The devkit's drawing of a model (en/dk/model_view.hpp) over any triangles, colours, eye and tile: it ends, keeps to its
// tile, and its count is that of the pixels. The bytes: the piece, the eye, the tile, whether the second of two pieces has
// colours and both have normals, then twelve for each corner; every three corners in turn are a triangle, and so are
// corners taken from here and there. A corner's own numbers say where it lies in the picture, whose blocks are the bytes.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/model_view.hpp"

namespace {

// A picture as a pack stores it, 4 to 32 pixels a side.
std::vector<std::byte> picture(std::span<const std::uint8_t> data, bool other) {
  std::vector<std::byte> out(148);
  const auto set = [&out](std::size_t at, std::uint32_t v) { std::memcpy(out.data() + at, &v, sizeof v); };
  const std::uint32_t side = 4u << data[0] % 4, levels = 1 + data[1] % 3;
  set(0, 0x20534444), set(4, 124), set(8, 0x2'1007), set(12, side), set(16, side), set(28, levels);
  set(76, 32), set(80, 4), set(84, 0x30315844), set(128, other ? 98 : 71), set(132, 3), set(140, 1);
  for (std::uint32_t i = 0; i < levels; ++i) {
    const std::uint32_t blocks = std::max(side >> i, 4u) / 4;
    for (std::uint32_t b = 0; b < blocks * blocks * (other ? 16 : 8); ++b) {
      out.push_back(std::byte{data[(out.size() * 7) % data.size()]});
    }
  }
  return out;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr std::size_t kHead = 8;
  if (size < kHead) return 0;
  en::dk::Model model;
  model.meshes.resize(2);
  for (std::size_t at = kHead; at + 12 <= size; at += 12) {
    float n[3];
    std::memcpy(n, data + at, sizeof n);
    const en::dk::Point p{n[0], n[1], n[2]};
    if (!en::dk::finite(p)) continue;  // the reader lets no other through
    model.meshes[at / 12 % 2].corners.push_back(p);
    model.meshes[at / 12 % 2].spots.push_back({n[0] * 3, n[1] + n[2]});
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
  const bool coloured = (data[7] & 1) != 0 && size > kHead + 1;
  en::dk::ModelColours colours;
  if (coloured) {
    const std::optional<std::uint32_t> which[2] = {std::nullopt, 0};
    std::vector<std::vector<std::byte>> pictures;
    pictures.push_back(picture({data + kHead, size - kHead}, (data[7] & 4) != 0));
    colours = en::dk::ModelColours(std::move(pictures), which);
    if (colours.of(0) != nullptr || colours.of(1) == nullptr) std::abort();
  }
  const auto normals = en::dk::model_normals(model);
  for (std::size_t m = 0; m < 2; ++m) {
    if (normals[m].size() != model.meshes[m].triangles.size()) std::abort();
    for (const en::dk::Point& n : normals[m]) {
      if (!en::dk::finite(n)) std::abort();
    }
  }
  const en::dk::ModelPicture picture(model, piece, eye, {(data[7] & 2) != 0 ? &normals : nullptr, coloured ? &colours : nullptr});
  const auto tile = picture.tile(across, column, row, side);
  if (!tile) return 0;
  if (tile->pixels.size() != std::size_t{side} * side * 4) std::abort();
  std::uint32_t seen = 0;
  for (std::size_t i = 0; i < tile->pixels.size(); i += 4) {
    const std::uint8_t* const p = tile->pixels.data() + i;
    seen += p[3] != 0;
    if (!coloured && (p[0] != p[1] || p[0] != p[2] || (p[3] != 0 && (p[0] < 45 || p[0] > 230)))) std::abort();
  }
  if (seen != tile->seen || (seen != 0 && !box)) std::abort();
  return 0;
}
