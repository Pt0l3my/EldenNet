#pragma once
// A model's shape, FLVER (as the owner's files have it, 0013 §12.3): the corners of each of its meshes and the triangles between them, and the joints. For whoever
// asks also what its colours need (0013 §19.8): where each corner lies in the meshes' pictures, and which material a mesh has. No movement is read.
//
//   header     "FLVER", 0, "L" 0 for little-endian, the version, where the data begins and its length, how many of each
//              table follow, the box around the whole, how many bits a triangle's number has
//   tables     one after the other: 64 bytes a dummy, 32 a material, 128 a bone, 48 a mesh, 32 a set of triangles,
//              32 a corner buffer, 16 a corner's layout, 32 a material's picture
//   data       the triangles' numbers and the corners, which the sets and the buffers point into
//
// What is said here of materials, their pictures and a corner's place in them is a lead until DP64's count bears it out.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/geometry.hpp"
#include "en/dk/material.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct ModelLimits {
  std::uint32_t max_records = 65'536;       // of any one table
  std::uint32_t max_meshes = 4'096;
  std::uint32_t max_corners = 4'000'000;    // of all meshes together
  std::uint32_t max_numbers = 16'000'000;   // triangles' numbers of all meshes together, as they are stored
  std::uint32_t max_materials = 4'096;      // read with Colours; those past it, and past the pictures, stay empty
  std::uint32_t max_pictures = 16'384;      // of all materials together
  std::uint32_t max_name = 512;             // letters of a material's or a picture's name
};

enum class ModelParts : std::uint8_t { Shape, Colours };  // the shape alone, or with what its colours need

// Where a corner lies in a picture: 0 to 1 is once across it or down it, and beyond that it begins again.
struct Spot {
  float across = 0, down = 0;
  friend constexpr bool operator==(const Spot&, const Spot&) = default;
};

struct Model {
  struct Mesh {
    std::vector<Point> corners;            // in the model's own frame
    std::vector<std::uint32_t> triangles;  // three numbers of corners each, all of them there; the finest detail alone
    std::uint32_t coarser_sets = 0;        // sets of triangles left out: drawn from afar, or for a blur
    std::optional<Fault> fault;            // why this mesh was not read; it is then empty, and the others stand
    // A lead (0013 §19.4): with `weighted` at 1 each corner goes with joints of its own, and lies in the model's frame;
    // with 0 the whole mesh hangs on one joint, and its corners may count from there.
    std::uint8_t weighted = 0;
    std::int32_t joint = -1;
    // With Colours alone. A mesh whose corners have no spot, or one stored in a way this reader doesn't know, is still whole: `spots` is then empty.
    std::vector<Spot> spots = {};  // as many as corners: the first that the file gives each
    std::uint32_t spot_form = 0;  // the number of the form they are stored in, also of one that isn't known; 0 for none
    std::uint32_t spots_each = 0; // how many a corner has
    bool spots_apart = false;     // they lie in another buffer than the corners' places
    std::uint32_t material = 0;   // its place among the model's, not checked
  };
  struct Material {
    std::string file;                       // where the file with the rest of it was made, a path of the game's makers
    std::vector<MaterialPicture> pictures;  // that the model itself names
  };
  struct Joint {  // in the one it hangs on
    Point place, turn, scale;
    std::int16_t parent = -1;
  };
  std::uint32_t version = 0;
  Box box;  // as the file gives it, not checked against the corners
  std::vector<Mesh> meshes;
  std::vector<Joint> joints = {};  // as the file gives them, not checked
  std::vector<Material> materials = {};  // with Colours alone
  std::uint32_t materials_broken = 0;    // of them, those left empty: a name or a picture isn't there, or a limit is passed
};

[[nodiscard]] bool looks_like_model(std::span<const std::byte> file) noexcept;

// Faults: Malformed; Unsupported, for a byte order or a version this reader doesn't know; TooLarge.
[[nodiscard]] proto::Expected<Model, Fault> read_model(std::span<const std::byte> file, const ModelLimits& limits = {},
                                                       ModelParts parts = ModelParts::Shape);
// The first model in a binder, which is how a piece of a map lies in the archives. Also NotFound, and open_binder's.
[[nodiscard]] proto::Expected<Model, Fault> model_in(std::span<const std::byte> binder,
                                                     ModelParts parts = ModelParts::Shape);

}  // namespace en::dk
