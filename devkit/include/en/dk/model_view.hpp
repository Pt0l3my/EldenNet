#pragma once
// A picture of a model (0013 §19): in the colours of what it wears, or grey as clay, lit from where the eye is, by how
// each place faces, and clear where there is nothing. From afar, so that a length is the same near and far.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/geometry.hpp"
#include "en/dk/model.hpp"
#include "en/dk/model_colours.hpp"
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

// Which way the shape faces at every corner of every triangle, for each piece as many as its `triangles`: the mean of
// the triangles that meet there, by their size, but for those that lean away from its own by more than 60 degrees. So what
// was round looks round, and an edge stays one.
using ModelNormals = std::vector<std::vector<Point>>;
[[nodiscard]] ModelNormals model_normals(const Model& model);

struct ModelLook {
  const ModelNormals* normals = nullptr;  // the model's; with none each triangle is flat
  const ModelColours* colours = nullptr;  // likewise; with none all is clay, as is a piece that has none
};

// The model as one eye sees it. The picture is a square that the whole shape fits in, however the eye turns, with the
// middle of its box in its own middle.
class ModelPicture {
 public:
  // The model and its look have to stay as long as the picture does. A turn, a tilt or a piece that there isn't gives an
  // empty one.
  ModelPicture(const Model& model, std::optional<std::size_t> piece, ModelEye eye, ModelLook look = {});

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
    std::vector<float> facing;                 // the eye, for each of their corners: 1 or -1 for straight; empty when flat
    std::span<const Spot> spots;               // the model's own, with a skin
    Skin* skin = nullptr;
    bool cut_out = false;  // nothing stands where the picture is clear
  };
  const ModelColours* colours_ = nullptr;
  std::vector<Piece> pieces_;
};

}  // namespace en::dk
