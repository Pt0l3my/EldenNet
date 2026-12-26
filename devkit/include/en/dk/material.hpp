#pragma once
// A material: which pictures a piece of a model wears (0013 §19.8). A model names only the file that says so. Those
// files lie together in a few binders, one for the game and one for each expansion.
//
//   header    "MAB", 0, the version, where two paths lie, a number, how many numbers and how many pictures follow
//   records   40 bytes a number, which is passed over; 48 a picture: where its kind and its path lie
//
// All of it is a lead until DP64's count bears it out.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct MaterialPicture {
  std::string kind;  // what the makers call its use
  std::string path;  // where they had it; empty when the material leaves it open
};

struct MaterialLimits {
  std::uint32_t max_numbers = 4'096;
  std::uint32_t max_pictures = 256;
  std::uint32_t max_name = 512;  // letters
};

[[nodiscard]] bool looks_like_material(std::span<const std::byte> file) noexcept;
// Its pictures, in the file's order. Faults: Malformed; Unsupported, for a version this reader doesn't know; TooLarge.
[[nodiscard]] proto::Expected<std::vector<MaterialPicture>, Fault> read_material(std::span<const std::byte> file,
                                                                                 const MaterialLimits& limits = {});

// A path's last part without its ending, in small letters: what a file is called wherever it lies.
[[nodiscard]] std::string bare_name(std::string_view path);

// Whether a picture holds its material's colours: by its kind, and by the ending that its name has.
struct ColourSigns {
  bool by_kind = false, by_name = false;
};
[[nodiscard]] ColourSigns colour_signs(const MaterialPicture& picture);
// The one that holds a material's first colours, by its kind before its name, and one with a path before one without.
[[nodiscard]] std::optional<std::size_t> colour_picture(std::span<const MaterialPicture> pictures);

inline constexpr std::uint8_t kMaterialPlaces = 3;  // the game's own binder, and the expansions'
[[nodiscard]] std::string materials_path(std::uint8_t place);

// Every material there is, by its bare name. The binders stay unpacked in memory.
class Materials {
 public:
  struct Place {
    std::string name;
    std::uint8_t binder = 0;
    std::uint32_t file = 0;  // its place in the binder's list
  };

  // Faults: NotFound when no binder is there; those of the files and of the binders.
  [[nodiscard]] static proto::Expected<Materials, Fault> open(const GameFiles& files);

  // Every one with this name, those of the last expansion first.
  [[nodiscard]] std::span<const Place> find(std::string_view bare) const noexcept;
  [[nodiscard]] std::span<const Place> all() const noexcept { return places_; }  // by name
  // Also NotFound, for a file that is no material.
  [[nodiscard]] proto::Expected<std::vector<MaterialPicture>, Fault> read(const GameFiles& files,
                                                                          const Place& place) const;
  [[nodiscard]] std::uint64_t bytes(std::uint8_t binder) const noexcept;  // unpacked; 0 for one that isn't there

  Materials(Materials&&) noexcept = default;  // the lists point into their own bytes, which stay where they are
  Materials& operator=(Materials&&) noexcept = default;
  Materials(const Materials&) = delete;
  Materials& operator=(const Materials&) = delete;

 private:
  struct Held {
    std::vector<std::byte> bytes;
    Binder list;
  };
  Materials() = default;

  std::array<std::optional<Held>, kMaterialPlaces> binders_;
  std::vector<Place> places_;
};

}  // namespace en::dk
