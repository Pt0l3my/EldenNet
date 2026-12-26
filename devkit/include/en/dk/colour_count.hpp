#pragma once
// Whether the colours of the characters' models are found, and what they are (0013 §19.8; DataPiler DP64): from a piece to its
// material, from that to a picture, and from there to the pack it lies in. Counts alone: no number of a character, no name, no
// path and nothing of a picture leaves here.
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <tuple>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/material.hpp"
#include "en/dk/model_count.hpp"
#include "en/dk/picture_packs.hpp"
#include "en/dk/texture.hpp"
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

struct Share {  // of all pieces that were read
  std::uint32_t pieces = 0;
  std::uint64_t triangles = 0;
};

struct ColourCount {
  // The materials' files.
  struct Binder {
    std::optional<Fault> fault;  // NotFound for one that isn't there
    std::uint32_t files = 0;
    std::uint64_t bytes = 0;  // unpacked
  };
  std::array<Binder, kMaterialPlaces> binders;
  std::uint32_t files = 0, files_unread = 0;  // of all binders together
  std::array<std::uint32_t, kFaultKinds> file_why{};
  std::uint32_t names_again = 0;  // files whose name another one has too
  std::uint32_t pictures = 0, with_path = 0, by_kind = 0, by_name = 0, by_both = 0;
  std::uint32_t files_plain = 0;    // without a picture of colours
  std::uint32_t files_layered = 0;  // with more than one by its kind

  // The characters.
  std::uint32_t there = 0, taken = 0, unread = 0, without = 0;
  std::array<std::uint32_t, kFaultKinds> why{};
  std::uint32_t pieces = 0, broken = 0;
  std::uint32_t materials = 0, materials_broken = 0, own_pictures = 0, own_paths = 0;  // in the models themselves
  std::uint64_t most_bytes = 0;  // that one model's packs take, unpacked

  std::map<std::tuple<std::uint32_t, bool, std::uint32_t>, Share> spots;  // by form, whether apart, how many each
  // Pieces by the largest number that a spot of theirs is made of, as it is stored: up to 1,024, 2,048, 4,096, 8,192,
  // 16,384, and more; and by how far their spots reach from the least to the greatest.
  std::array<std::uint32_t, 6> reach{}, span{};
  struct End : Share {
    std::uint32_t characters = 0;  // with a piece that ends so
  };
  std::array<End, kColourEnds> ends{};
  std::array<Share, 4> layers{};  // by how many pictures their material has that are colours by their kind: 0 to 3 and more
  std::uint32_t signs_differ = 0;  // pieces whose material has one by its kind and another by its name
  std::map<std::pair<PictureHome, PackPlace>, Share> homes;  // whose the picture is, and where it lies
  std::map<std::tuple<PixelFormat, std::uint32_t, std::uint32_t, std::uint32_t>, std::uint32_t> forms;  // pictures
  // Pictures by how much of them is more than half clear, in a small copy: nothing, up to a tenth, up to half, more; and
  // those that can't be unpacked.
  std::map<PixelFormat, std::array<std::uint32_t, 5>> clear;
  std::uint32_t took_materials = 0, took_models = 0;  // milliseconds
};

// Opens `most` characters at most. Faults: NotFound, when none has a model or `most` is 0; those of a look-up. The
// materials' binders are counted whether or not they are there.
// By its place: a map of the Windows library's may throw when it is moved, and an answer may not.
[[nodiscard]] proto::Expected<std::unique_ptr<const ColourCount>, Fault> count_colours(const GameFiles& files,
                                                                                       std::uint32_t most);

}  // namespace en::dk
