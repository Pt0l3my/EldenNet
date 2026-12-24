// The devkit's picture readers (en/dk/texture.hpp) over arbitrary bytes: a pack and every image in it, and the bytes as
// an image themselves. What an image says of itself holds, and every pixel asked for lies inside.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/texture.hpp"

namespace {

constexpr en::dk::TextureLimits kLimits{.max_textures = 64, .max_side = 4096, .max_name = 32};

void look(std::span<const std::byte> file) {
  for (const auto& image : {en::dk::read_dds(file, kLimits), en::dk::read_bmp(file, kLimits)}) {
    if (!image) continue;
    if (image->width == 0 || image->height == 0 || image->width > kLimits.max_side ||
        image->height > kLimits.max_side || image->levels == 0 || image->levels > 13) {
      std::abort();
    }
    if (image->pixels.size() > file.size()) std::abort();
    if ((image->format == en::dk::PixelFormat::Other) != (image->row_bytes == 0)) std::abort();
    for (const std::uint32_t x : {0u, image->width - 1, image->width}) {
      for (const std::uint32_t y : {0u, image->height - 1, image->height}) (void)image->at(x, y);
    }
    std::size_t left = image->pixels.size() + 1;
    for (std::uint32_t i = 0; i <= image->levels; ++i) {
      const en::dk::Image level = en::dk::level_of(*image, i);
      const bool there = i < image->levels && (i == 0 || image->format != en::dk::PixelFormat::Other);
      if (there != (level.width != 0) || there != (level.height != 0) || (there && level.levels != image->levels - i)) {
        std::abort();
      }
      if (!there) continue;
      if (level.pixels.size() >= left || (i != 0 && level.pixels.empty())) std::abort();
      left = level.pixels.size();
    }
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  look(bytes);
  const auto pack = en::dk::open_textures(bytes, kLimits);
  if (!pack) return 0;
  if (!en::dk::looks_like_textures(bytes) || pack->size() > kLimits.max_textures) std::abort();
  for (const en::dk::Texture& t : *pack) {
    if (t.name.size() > 3 * std::size_t{kLimits.max_name}) std::abort();
    look(t.file);
  }
  return 0;
}
