#pragma once
// A picture of a model's shape (0013 §19): grey as clay, lit from where the eye is, each triangle by how it faces, and
// clear where there is nothing. From afar, so that a length is the same near and far.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/geometry.hpp"
#include "en/dk/model.hpp"
#include "en/dk/pixels.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::uint32_t kEyeTurns = 24;  // steps of 15 degrees
inline constexpr std::int32_t kEyeTilts = 6;    // of them, from level to straight above or below

struct ModelEye {
  std::uint32_t turn = 0;  // round the upright axis: at 0 it looks from +z, at 6 from +x
  std::int32_t tilt = 0;   // -kEyeTilts from straight below, to kEyeTilts from straight above
};

// The box around the triangles of one piece, by its place in Model::meshes, or of all; none when there is no triangle.
[[nodiscard]] std::optional<Box> shape_box(const Model& model, std::optional<std::size_t> piece);

// The model as one eye sees it. The picture is a square that the whole shape fits in, however the eye turns, with the
// middle of its box in its own middle.
class ModelPicture {
 public:
  // The model has to stay as long as the picture does. A turn, a tilt or a piece that there isn't gives an empty one.
  ModelPicture(const Model& model, std::optional<std::size_t> piece, ModelEye eye);

  // One tile of `side` pixels each way, where the picture has `across` tiles each way. Faults: Malformed, for a tile
  // that isn't in it or no size; TooLarge, for a shape that takes more work than any of the game's.
  [[nodiscard]] proto::Expected<PictureTile, Fault> tile(std::uint32_t across, std::uint32_t column, std::uint32_t row,
                                                         std::uint32_t side) const;

 private:
  struct Seen {  // a corner in the picture: -1 to 1 to the right, up, and towards the eye
    float x = 0, y = 0, near = 0;
  };
  struct Piece {
    std::vector<Seen> corners;
    std::span<const std::uint32_t> triangles;  // the model's own
  };
  std::vector<Piece> pieces_;
};

}  // namespace en::dk
