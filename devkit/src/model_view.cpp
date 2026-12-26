#include "en/dk/model_view.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <numbers>

#include "raster.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kFine = 2;                        // points a pixel each way, for smooth edges
constexpr std::uint32_t kMostWide = 1u << 20;             // pixels of the whole picture
constexpr std::uint64_t kMostWork = std::uint64_t{1} << 26;  // points covered in one tile: 256 times all that it has at 256 pixels
constexpr double kDark = 45, kLight = 185;                // of 255: clay seen from its edge, and what it has more facing the eye
constexpr double kDim = 0.4;                              // of a colour, seen from its edge; facing the eye it has all
constexpr std::uint64_t kMostUnpacked = std::uint64_t{1} << 25;  // pixels of pictures for one tile
constexpr double kCrease = 0.5;                           // the cosine of 60 degrees
constexpr std::uint32_t kMostMeeting = 64;                // triangles around one corner; with more, each stays flat
constexpr double kBeside = 1e-6;                          // so that no point falls between two triangles

bool drawn(const Model& model, std::optional<std::size_t> piece, std::size_t i) {
  return !model.meshes[i].triangles.empty() && (!piece || *piece == i);
}

// The corners' places, each numbered once.
std::vector<std::uint32_t> welded(std::span<const Point> corners, std::uint32_t& places) {
  const auto bits = [](float f) { return std::bit_cast<std::uint32_t>(f + 0.0f); };  // no two zeros
  constexpr std::uint32_t kNone = 0xFFFFFFFF;
  std::vector<std::uint32_t> table(std::bit_ceil(corners.size() * 2 + 2), kNone), out(corners.size());
  std::vector<std::uint32_t> first;  // the corner that stands for each place
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const Point& p = corners[i];
    std::uint64_t h = bits(p.x) * 0x9E3779B97F4A7C15ull;
    h = (h ^ h >> 29 ^ bits(p.y)) * 0xBF58476D1CE4E5B9ull;
    h = (h ^ h >> 32 ^ bits(p.z)) * 0x94D049BB133111EBull;
    std::size_t at = static_cast<std::size_t>(h ^ h >> 31) & (table.size() - 1);
    while (table[at] != kNone && !(corners[first[table[at]]] == p)) at = (at + 1) & (table.size() - 1);
    if (table[at] == kNone) {
      table[at] = static_cast<std::uint32_t>(first.size());
      first.push_back(static_cast<std::uint32_t>(i));
    }
    out[i] = table[at];
  }
  places = static_cast<std::uint32_t>(first.size());
  return out;
}

std::vector<Point> normals_of(const Model::Mesh& mesh) {
  using Way = std::array<double, 3>;
  struct Face {
    Way way{};        // of length 1, or nought for no triangle at all
    double size = 0;
  };
  const std::size_t count = mesh.triangles.size() / 3;
  std::uint32_t places = 0;
  const auto place = welded(mesh.corners, places);
  std::vector<Face> faces(count);
  std::vector<std::uint32_t> from(std::size_t{places} + 1);  // where the faces around each place begin in `around`
  for (std::size_t t = 0; t < count; ++t) {
    const std::uint32_t* const n = mesh.triangles.data() + 3 * t;
    const Point &a = mesh.corners[n[0]], &b = mesh.corners[n[1]], &c = mesh.corners[n[2]];
    const Way u{double{b.x} - a.x, double{b.y} - a.y, double{b.z} - a.z};
    const Way v{double{c.x} - a.x, double{c.y} - a.y, double{c.z} - a.z};
    const Way way{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const double size = std::hypot(way[0], way[1], way[2]);
    if (size > 0) faces[t] = {{way[0] / size, way[1] / size, way[2] / size}, size};
    for (std::size_t i = 0; i < 3; ++i) ++from[place[n[i]] + 1];
  }
  for (std::size_t i = 1; i < from.size(); ++i) from[i] += from[i - 1];
  std::vector<std::uint32_t> around(count * 3), next(from.begin(), from.end() - 1);
  for (std::size_t i = 0; i < around.size(); ++i) {
    around[next[place[mesh.triangles[i]]]++] = static_cast<std::uint32_t>(i / 3);
  }
  std::vector<Point> out(mesh.triangles.size());
  for (std::size_t i = 0; i < around.size(); ++i) {
    const Face& own = faces[i / 3];
    const std::uint32_t p = place[mesh.triangles[i]];
    Way sum = own.way;
    if (from[p + 1] - from[p] <= kMostMeeting && own.size > 0) {
      sum = {};
      for (std::uint32_t k = from[p]; k < from[p + 1]; ++k) {
        const Face& other = faces[around[k]];
        if (own.way[0] * other.way[0] + own.way[1] * other.way[1] + own.way[2] * other.way[2] < kCrease) continue;
        for (std::size_t c = 0; c < 3; ++c) sum[c] += other.way[c] * (other.size / own.size);
      }
      const double length = std::hypot(sum[0], sum[1], sum[2]);
      for (double& c : sum) c /= length;
    }
    out[i] = {static_cast<float>(sum[0]), static_cast<float>(sum[1]), static_cast<float>(sum[2])};
    if (!finite(out[i])) {
      out[i] = {static_cast<float>(own.way[0]), static_cast<float>(own.way[1]), static_cast<float>(own.way[2])};
    }
  }
  return out;
}

// What a triangle's three corners have, at any point of it in the picture; never more or less than the corners'.
class Between {
 public:
  Between() = default;
  Between(const raster::Corner (&at)[3], double a, double b, double c) noexcept {
    const double bx = at[1].x - at[0].x, by = at[1].y - at[0].y, cx = at[2].x - at[0].x, cy = at[2].y - at[0].y;
    const double area = bx * cy - by * cx;
    x_ = ((b - a) * cy - (c - a) * by) / area, y_ = ((c - a) * bx - (b - a) * cx) / area;
    at_ = a - x_ * at[0].x - y_ * at[0].y;
    low_ = std::min({a, b, c}), high_ = std::max({a, b, c});
  }
  [[nodiscard]] double operator()(std::uint32_t x, std::uint32_t y) const noexcept {
    return std::clamp(at_ + x_ * x + y_ * y, low_, high_);
  }
  [[nodiscard]] double x() const noexcept { return x_; }  // what it grows by from one point to the next
  [[nodiscard]] double y() const noexcept { return y_; }

 private:
  double at_ = 0, x_ = 0, y_ = 0, low_ = 0, high_ = 0;
};

// The copy of a picture that has about one pixel for each point, or up to two, when a triangle wears it so.
std::uint32_t level_for(const Skin& skin, const Between& across, const Between& down) noexcept {
  const double pixels = std::abs(across.x() * down.y() - across.y() * down.x()) * skin.width() * skin.height();
  if (!(pixels >= 4)) return 0;
  return static_cast<std::uint32_t>(std::min(std::log2(pixels) / 2, 31.0));
}

// What a colour's alpha has to be for the place to be there, for a piece that its picture cuts out. A small copy has the
// mean of hair and of what is beside it, so there less is asked.
float least_alpha(std::uint32_t level) noexcept { return level == 0 ? 128 : level == 1 ? 96 : 64; }

// Whether the picture cuts the piece out. With one that is clear nearly everywhere the piece would be gone: there the
// alpha says something else.
bool is_cut_out(const Model::Mesh& mesh, Skin& skin) {
  constexpr std::size_t kMost = 512;  // triangles looked at, spread evenly, each at its middle
  std::uint32_t level = 0;
  while (std::max(skin.width(), skin.height()) >> level > 256) ++level;
  level = std::min(level, skin.levels() - 1);
  const std::size_t count = mesh.triangles.size() / 3, looks = std::min(count, kMost);
  std::uint64_t work = kMostUnpacked;
  std::size_t there = 0;
  for (std::size_t i = 0; i < looks; ++i) {
    const std::uint32_t* const n = mesh.triangles.data() + i * count / looks * 3;
    const Spot &a = mesh.spots[n[0]], &b = mesh.spots[n[1]], &c = mesh.spots[n[2]];
    Skin::Colour colour;
    const Spot middle{(a.across + b.across + c.across) / 3, (a.down + b.down + c.down) / 3};
    if (!skin.at(level, middle, work, colour)) return true;
    there += colour.alpha >= 64;
  }
  return there * 20 >= looks;
}

}  // namespace

ModelNormals model_normals(const Model& model) {
  ModelNormals out;
  for (const Model::Mesh& mesh : model.meshes) out.push_back(normals_of(mesh));
  return out;
}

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

ModelPicture::ModelPicture(const Model& model, std::optional<std::size_t> piece, ModelEye eye, ModelLook look)
    : colours_(look.colours) {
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
    if (look.normals != nullptr) {
      const std::vector<Point>& normals = (*look.normals)[i];
      out.facing.reserve(normals.size());
      for (const Point& n : normals) {
        out.facing.push_back(static_cast<float>(n.y * sin_tilt + (n.x * sin_turn + n.z * cos_turn) * cos_tilt));
      }
    }
    out.skin = look.colours != nullptr ? look.colours->of(i) : nullptr;
    if (model.meshes[i].spots.size() < model.meshes[i].corners.size()) out.skin = nullptr;
    if (out.skin != nullptr) {
      out.spots = model.meshes[i].spots;
      out.cut_out = is_cut_out(model.meshes[i], *out.skin);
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
  std::uint64_t work = kMostWork, unpacked = kMostUnpacked;
  if (colours_ != nullptr) colours_->tidy();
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
      double flat = 0;
      Between facing, spot_across, spot_down;
      std::uint32_t level = 0;
      const auto shade = [&](const raster::Climb& climb) {
        flat = 1 / std::hypot(1.0, climb.x, climb.y);  // how steeply it falls away from the eye
        const std::uint32_t* const n = piece.triangles.data() + t;
        if (!piece.facing.empty()) facing = {at, piece.facing[t], piece.facing[t + 1], piece.facing[t + 2]};
        if (piece.skin != nullptr) {
          const Spot &a = piece.spots[n[0]], &b = piece.spots[n[1]], &c = piece.spots[n[2]];
          spot_across = {at, a.across, b.across, c.across}, spot_down = {at, a.down, b.down, c.down};
          level = level_for(*piece.skin, spot_across, spot_down);
        }
        return true;
      };
      bool enough = true;  // of what may be unpacked
      const auto draw = [&](std::uint32_t x, std::uint32_t y, double height) {
        const std::size_t p = std::size_t{y} * wide + x;
        if (!enough || !(static_cast<float>(height) > near[p])) return;
        const double light = piece.facing.empty() ? flat : std::min(std::abs(facing(x, y)), 1.0);
        std::uint8_t* const out = fine.data() + 4 * p;
        if (piece.skin != nullptr) {
          Skin::Colour c;
          const Spot spot{static_cast<float>(spot_across(x, y)), static_cast<float>(spot_down(x, y))};
          enough = piece.skin->at(level, spot, unpacked, c);
          if (!enough || (piece.cut_out && c.alpha < least_alpha(level))) return;
          for (std::size_t i = 0; i < 3; ++i) {
            out[i] = static_cast<std::uint8_t>(std::lround(std::min(c.colour[i] * (kDim + (1 - kDim) * light), 255.0)));
          }
        } else {
          out[0] = out[1] = out[2] = static_cast<std::uint8_t>(std::lround(kDark + kLight * light));
        }
        near[p] = static_cast<float>(height);
        out[3] = 255;
      };
      if (!raster::cover(at[0], at[1], at[2], wide - 1, kBeside, work, shade, draw)) {
        return proto::Unexpected{Fault{FaultKind::TooLarge, 0, 0, kMostWork}};
      }
      if (!enough) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, 1, kMostUnpacked}};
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
