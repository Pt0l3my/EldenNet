#include "en/dk/model_view.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "raster.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kFine = 2;                        // points a pixel each way, for smooth edges
constexpr std::uint32_t kMostWide = 1u << 20;             // pixels of the whole picture
constexpr std::uint64_t kMostWork = std::uint64_t{1} << 26;  // points covered in one tile: 256 times all that it has at 256 pixels
constexpr double kDark = 45, kLight = 185;                // of 255: a triangle seen from its edge, and what one that faces the eye has more
constexpr double kBeside = 1e-6;                          // so that no point falls between two triangles

bool drawn(const Model& model, std::optional<std::size_t> piece, std::size_t i) {
  return !model.meshes[i].triangles.empty() && (!piece || *piece == i);
}

}  // namespace

std::optional<Box> shape_box(const Model& model, std::optional<std::size_t> piece) {
  std::optional<Box> out;
  for (std::size_t i = 0; i < model.meshes.size(); ++i) {
    if (!drawn(model, piece, i)) continue;
    const Model::Mesh& mesh = model.meshes[i];
    for (const std::uint32_t n : mesh.triangles) {
      const Point& p = mesh.corners[n];
      if (!out) out = Box{p, p};
      out->low = {std::min(out->low.x, p.x), std::min(out->low.y, p.y), std::min(out->low.z, p.z)};
      out->high = {std::max(out->high.x, p.x), std::max(out->high.y, p.y), std::max(out->high.z, p.z)};
    }
  }
  return out;
}

ModelPicture::ModelPicture(const Model& model, std::optional<std::size_t> piece, ModelEye eye) {
  const auto box = shape_box(model, piece);
  if (!box || eye.turn >= kEyeTurns || eye.tilt < -kEyeTilts || eye.tilt > kEyeTilts) return;
  // In doubles, where no two numbers of the file are too far apart.
  const auto middle = [](float low, float high) { return (double{low} + double{high}) / 2; };
  const double cx = middle(box->low.x, box->high.x), cy = middle(box->low.y, box->high.y),
               cz = middle(box->low.z, box->high.z);
  const double half = std::hypot(box->high.x - cx, box->high.y - cy, box->high.z - cz);
  if (!(half > 0)) return;
  constexpr double kStep = std::numbers::pi / 12;
  const double sin_turn = std::sin(eye.turn * kStep), cos_turn = std::cos(eye.turn * kStep),
               sin_tilt = std::sin(eye.tilt * kStep), cos_tilt = std::cos(eye.tilt * kStep);
  for (std::size_t i = 0; i < model.meshes.size(); ++i) {
    if (!drawn(model, piece, i)) continue;
    Piece& out = pieces_.emplace_back();
    out.triangles = model.meshes[i].triangles;
    out.corners.reserve(model.meshes[i].corners.size());
    for (const Point& p : model.meshes[i].corners) {
      const double x = (p.x - cx) / half, y = (p.y - cy) / half, z = (p.z - cz) / half;
      // The game's axes: with y up and z ahead, x is to the right. So for an eye at +z that looks back, x is to the left.
      const double ahead = x * sin_turn + z * cos_turn;
      out.corners.push_back({static_cast<float>(z * sin_turn - x * cos_turn),
                             static_cast<float>(y * cos_tilt - ahead * sin_tilt),
                             static_cast<float>(y * sin_tilt + ahead * cos_tilt)});
    }
  }
}

proto::Expected<PictureTile, Fault> ModelPicture::tile(std::uint32_t across, std::uint32_t column, std::uint32_t row,
                                                       std::uint32_t side) const {
  if (side == 0 || across == 0 || side > kMostWide / across || column >= across || row >= across) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, across, side}};
  }
  const std::uint32_t wide = side * kFine;
  const std::size_t points = std::size_t{wide} * wide;
  std::vector<float> near(points, -std::numeric_limits<float>::infinity());
  std::vector<std::uint8_t> fine(points * 4);
  std::uint64_t work = kMostWork;
  const double scale = 0.5 * across * wide;  // points for a length of 1
  const double left = 1.0 * column * wide - scale + 0.5, top = 1.0 * row * wide - scale + 0.5;
  const double last = wide - 1;
  for (const Piece& piece : pieces_) {
    for (std::size_t t = 0; t + 2 < piece.triangles.size(); t += 3) {
      raster::Corner at[3];
      for (std::size_t c = 0; c < 3; ++c) {
        const Seen& s = piece.corners[piece.triangles[t + c]];
        at[c] = {s.x * scale - left, -s.y * scale - top, s.near * scale};
      }
      const auto [low_x, high_x] = std::minmax({at[0].x, at[1].x, at[2].x});
      const auto [low_y, high_y] = std::minmax({at[0].y, at[1].y, at[2].y});
      if (high_x < 0 || low_x > last || high_y < 0 || low_y > last) continue;
      std::uint8_t grey = 0;
      const auto shade = [&](const raster::Climb& climb) {  // how steeply it falls away from the eye
        grey = static_cast<std::uint8_t>(std::lround(kDark + kLight / std::hypot(1.0, climb.x, climb.y)));
        return true;
      };
      const auto draw = [&](std::uint32_t x, std::uint32_t y, double height) {
        const std::size_t p = std::size_t{y} * wide + x;
        if (!(static_cast<float>(height) > near[p])) return;
        near[p] = static_cast<float>(height);
        fine[4 * p] = fine[4 * p + 1] = fine[4 * p + 2] = grey;
        fine[4 * p + 3] = 255;
      };
      if (!raster::cover(at[0], at[1], at[2], wide - 1, kBeside, work, shade, draw)) {
        return proto::Unexpected{Fault{FaultKind::TooLarge, 0, 0, kMostWork}};
      }
    }
  }
  auto pixels = shrink_rgba(fine, wide, wide, kFine);
  if (!pixels) return proto::Unexpected{pixels.error()};
  PictureTile out;
  out.pixels = std::move(*pixels);
  for (std::size_t p = 3; p < out.pixels.size(); p += 4) out.seen += out.pixels[p] != 0;
  return out;
}

}  // namespace en::dk
