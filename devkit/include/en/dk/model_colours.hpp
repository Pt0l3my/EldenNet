#pragma once
// What the pieces of a character's model wear (0013 §19.8): from a piece to its material, from that to a picture, and
// from there to the pack it lies in. So it is in the game's files, as DP64's count has borne out.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/material.hpp"
#include "en/dk/model.hpp"
#include "en/dk/picture_packs.hpp"
#include "en/dk/skin.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// How far a piece gets on the way to its colours. Of several that hold, the first counts.
enum class ColourEnd : std::uint8_t {
  Found,         // a picture that can be drawn, and the corners' spots in it
  NoMaterial,    // the piece names none that its model has, or that one has no file's name
  NoFile,        // no binder has that file
  BrokenFile,    // it can't be read
  NoColour,      // it names no picture that is one of colours by its kind or its name
  NoPath,        // it does, and leaves open which
  NotThere,      // no pack has the picture
  BrokenPack,    // a pack that may have it can't be read
  BrokenImage,   // the picture itself can't be read, or its form can't be unpacked
  NoSpots,       // all is there, but the corners' spots are not
};
inline constexpr std::size_t kColourEnds = 10;

// The pictures that a piece's material names, in the file's order. What the model names itself stands in the place of
// the file's. `materials` may be none. The faults are NoMaterial, NoFile and BrokenFile.
[[nodiscard]] proto::Expected<std::vector<MaterialPicture>, ColourEnd> worn_pictures(const GameFiles& files,
                                                                                     const Materials* materials,
                                                                                     const Model& model,
                                                                                     const Model::Mesh& mesh);

class ModelColours {
 public:
  static constexpr std::uint64_t kMostBytes = std::uint64_t{256} << 20;     // of the pictures, as they are stored
  static constexpr std::uint64_t kMostUnpacked = std::uint64_t{96} << 20;  // of them, between two tiles

  ModelColours() = default;  // for a model without any
  // `model` was read with ModelParts::Colours, and `binder` is what it lies in. Nothing of either is needed afterwards.
  ModelColours(const GameFiles& files, const Materials* materials, std::uint16_t character,
               std::span<const std::byte> binder, const Model& model);
  // From pictures at hand, each as a pack stores it, and which of them each piece wears; none for a piece without.
  ModelColours(std::vector<std::vector<std::byte>> pictures, std::span<const std::optional<std::uint32_t>> which);

  [[nodiscard]] std::span<const ColourEnd> ends() const noexcept { return ends_; }  // of each piece
  // What a piece wears; none for one that doesn't get to its colours, or that isn't there.
  [[nodiscard]] Skin* of(std::size_t piece) const noexcept;
  // Lets go of what is unpacked when it has grown too large.
  void tidy() const noexcept;

 private:
  std::optional<std::uint32_t> wear(std::vector<std::byte> bytes);  // its place in `worn_`; none for one that can't be read

  struct Worn {  // the skin points into the bytes
    std::vector<std::byte> bytes;
    Skin skin;
  };
  std::vector<std::unique_ptr<Worn>> worn_;
  std::vector<ColourEnd> ends_;
  std::vector<std::uint32_t> which_;  // of `worn_`, for each piece
};

}  // namespace en::dk
