#pragma once
// Which forms the game's images have, for the kinds that a tool is to show (0013 §18.5): of a kind's packs a few,
// spread evenly, and of these how many images there are of each format, size and number of levels. Counts alone:
// nothing here tells a pack's number, a name or a pixel.
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/texture.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

enum class PackKind : std::uint8_t { Icons, Characters };

struct ImageForm {
  PixelFormat format = PixelFormat::Other;
  std::uint32_t code = 0;  // Image::code of another format than ours; 0 for ours
  std::uint32_t width = 0, height = 0, levels = 0;
  std::uint32_t images = 0;  // how many have it
};

struct ImageForms {
  std::array<std::uint32_t, kPackPlaces> places{};  // packs that lie in each of the places a kind's may
  std::uint32_t packs = 0;                          // together
  std::uint32_t numbers = 0;                        // different numbers among them
  std::uint32_t others = 0;                         // packs in the icons' binder that are no icon by their name
  std::uint32_t taken = 0;                          // packs that were opened, and
  std::uint32_t unread = 0;                         // of them, those that could not be
  std::optional<Fault> why;                         // the first of these
  std::uint32_t images = 0;                         // in the others
  std::uint32_t odd = 0;  // of them, those of no form here: several faces or slices, or broken
  std::optional<Fault> odd_why;
  std::uint64_t largest = 0;     // bytes of the largest pack that was opened, unpacked
  std::vector<ImageForm> forms;  // the most frequent first
};

// Opens `most` packs of the kind at most; others are opened only when there is no icon at all. Faults: NotFound when
// none of the places holds any, or `most` is 0; those of the icons' binder. A pack that can't be read is counted.
[[nodiscard]] proto::Expected<ImageForms, Fault> image_forms(const GameFiles& files, PackKind kind, std::uint32_t most);

}  // namespace en::dk
