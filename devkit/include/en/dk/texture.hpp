#pragma once
// The map's pictures (as the owner's files have them, 0013 §12.3): a pack of textures, TPF, and
// the two kinds of image met in the map's files, DDS and BMP. Nothing is decoded: an image is its format, its size and
// its bytes as they are stored, which must outlive it.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct TextureLimits {
  std::uint32_t max_textures = 4'096;  // of one pack
  std::uint32_t max_side = 16'384;     // pixels
  std::uint32_t max_name = 256;        // letters
};

enum class PixelFormat : std::uint8_t {
  Other,  // `code` says which
  Bc1,    // blocks of 4 by 4 pixels in 8 bytes
  Bc2,    // and in 16
  Bc3,
  Bc4,    // 8
  Bc5,
  Bc6,
  Bc7,
  Rgba8,  // 4 bytes a pixel
  Bgra8,
  Bgr8,   // 3
};
[[nodiscard]] const char* to_string(PixelFormat format) noexcept;

struct Image {
  PixelFormat format = PixelFormat::Other;
  std::uint32_t code = 0;  // the DXGI format's number; without one, the header's four letters, the first lowest
  std::uint32_t width = 0, height = 0;
  std::uint32_t levels = 1;            // each half the size of the one before
  bool from_below = false;             // the lowest row stands first
  std::uint32_t row_bytes = 0;         // of the first level's rows, or rows of blocks; 0 for Other
  std::span<const std::byte> pixels;   // the first level, then the others; for a known format all of them are there

  struct Colour {
    std::uint8_t red = 0, green = 0, blue = 0;
  };
  // A pixel of the first level counted from the top left, of a format that stores each by itself; black for any other.
  [[nodiscard]] Colour at(std::uint32_t x, std::uint32_t y) const noexcept;
};

// The image's `level` as an image of its own, the first being itself. The sides are halved for each, rounded down but
// never 0. One that the image doesn't hold, or whose format isn't known, has no pixels and no sides.
[[nodiscard]] Image level_of(const Image& image, std::uint32_t level) noexcept;

// Faults: Malformed; Unsupported, for an image of more than one face, slice or picture; TooLarge.
[[nodiscard]] proto::Expected<Image, Fault> read_dds(std::span<const std::byte> file, const TextureLimits& limits = {});
[[nodiscard]] proto::Expected<Image, Fault> read_bmp(std::span<const std::byte> file, const TextureLimits& limits = {});

struct Texture {
  std::string name;  // UTF-8; what the game calls it
  std::span<const std::byte> file;  // a DDS, as a rule
};
// Faults: Malformed; Unsupported, for a pack made for another machine, or a texture that is packed once more; TooLarge.
[[nodiscard]] proto::Expected<std::vector<Texture>, Fault> open_textures(std::span<const std::byte> pack,
                                                                         const TextureLimits& limits = {});
[[nodiscard]] bool looks_like_textures(std::span<const std::byte> file) noexcept;

}  // namespace en::dk
