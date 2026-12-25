#include "en/dk/texture.hpp"

#include <algorithm>
#include <bit>
#include <optional>
#include <string_view>

#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::fits;
using little::u16;
using little::u32;
using little::u8;

constexpr std::uint32_t letters(std::string_view four) noexcept {
  std::uint32_t v = 0;
  for (std::size_t i = four.size(); i > 0; --i) v = (v << 8) | static_cast<unsigned char>(four[i - 1]);
  return v;
}

struct Unit {
  std::uint32_t side = 0;   // pixels of a block's side; 1 for a format that stores each pixel by itself
  std::uint32_t bytes = 0;  // of a block or a pixel; 0 for a format this reader doesn't know
};
constexpr Unit unit(PixelFormat f) noexcept {
  switch (f) {
    case PixelFormat::Bc1:
    case PixelFormat::Bc4: return {4, 8};
    case PixelFormat::Bc2:
    case PixelFormat::Bc3:
    case PixelFormat::Bc5:
    case PixelFormat::Bc6:
    case PixelFormat::Bc7: return {4, 16};
    case PixelFormat::Rgba8:
    case PixelFormat::Bgra8: return {1, 4};
    case PixelFormat::Bgr8: return {1, 3};
    case PixelFormat::Other: break;
  }
  return {};
}

// DXGI's numbers, by their public list: each kind's untyped, plain and sRGB or signed forms stand side by side.
constexpr PixelFormat of_dxgi(std::uint32_t n) noexcept {
  if (n >= 27 && n <= 29) return PixelFormat::Rgba8;
  if (n >= 70 && n <= 72) return PixelFormat::Bc1;
  if (n >= 73 && n <= 75) return PixelFormat::Bc2;
  if (n >= 76 && n <= 78) return PixelFormat::Bc3;
  if (n >= 79 && n <= 81) return PixelFormat::Bc4;
  if (n >= 82 && n <= 84) return PixelFormat::Bc5;
  if (n == 87 || n == 90 || n == 91) return PixelFormat::Bgra8;
  if (n >= 94 && n <= 96) return PixelFormat::Bc6;
  if (n >= 97 && n <= 99) return PixelFormat::Bc7;
  return PixelFormat::Other;
}

constexpr PixelFormat of_letters(std::uint32_t code) noexcept {
  switch (code) {
    case letters("DXT1"): return PixelFormat::Bc1;
    case letters("DXT2"):
    case letters("DXT3"): return PixelFormat::Bc2;
    case letters("DXT4"):
    case letters("DXT5"): return PixelFormat::Bc3;
    case letters("ATI1"):
    case letters("BC4U"): return PixelFormat::Bc4;
    case letters("ATI2"):
    case letters("BC5U"): return PixelFormat::Bc5;
    default: return PixelFormat::Other;
  }
}

std::optional<Fault> check_sides(std::uint64_t at, std::uint32_t width, std::uint32_t height, std::uint32_t most) {
  for (const std::uint32_t side : {width, height}) {
    if (side == 0) return Fault{FaultKind::Malformed, at, 0, 0};
    if (side > most) return Fault{FaultKind::TooLarge, at, side, most};
  }
  return std::nullopt;
}

// The bytes of all the levels, each at least one block.
std::uint64_t bytes_of(Unit u, std::uint32_t width, std::uint32_t height, std::uint32_t levels) noexcept {
  std::uint64_t sum = 0;
  for (std::uint32_t i = 0; i < levels; ++i) {
    const std::uint64_t across = (std::max(width >> i, 1u) + u.side - 1) / u.side;
    const std::uint64_t down = (std::max(height >> i, 1u) + u.side - 1) / u.side;
    sum += across * down * u.bytes;
  }
  return sum;
}

}  // namespace

const char* to_string(PixelFormat format) noexcept {
  switch (format) {
    case PixelFormat::Bc1: return "bc1";
    case PixelFormat::Bc2: return "bc2";
    case PixelFormat::Bc3: return "bc3";
    case PixelFormat::Bc4: return "bc4";
    case PixelFormat::Bc5: return "bc5";
    case PixelFormat::Bc6: return "bc6";
    case PixelFormat::Bc7: return "bc7";
    case PixelFormat::Rgba8: return "rgba8";
    case PixelFormat::Bgra8: return "bgra8";
    case PixelFormat::Bgr8: return "bgr8";
    case PixelFormat::Other: break;
  }
  return "other";
}

Image::Colour Image::at(std::uint32_t x, std::uint32_t y) const noexcept {
  const Unit u = unit(format);
  if (u.side != 1 || x >= width || y >= height) return {};
  const std::uint64_t place = std::uint64_t{from_below ? height - 1 - y : y} * row_bytes + std::uint64_t{x} * u.bytes;
  if (!fits(pixels, place, u.bytes)) return {};
  const std::uint8_t a = u8(pixels, place), b = u8(pixels, place + 1), c = u8(pixels, place + 2);
  return format == PixelFormat::Rgba8 ? Colour{a, b, c} : Colour{c, b, a};
}

Image level_of(const Image& image, std::uint32_t level) noexcept {
  if (level == 0) return image;
  const Unit u = unit(image.format);
  if (u.bytes == 0 || level >= image.levels || image.levels > 32) return {};
  const std::uint64_t before = bytes_of(u, image.width, image.height, level);
  if (before > image.pixels.size()) return {};
  Image out = image;
  out.width = std::max(image.width >> level, 1u);
  out.height = std::max(image.height >> level, 1u);
  out.levels = image.levels - level;
  out.row_bytes = (out.width + u.side - 1) / u.side * u.bytes;
  out.pixels = image.pixels.subspan(static_cast<std::size_t>(before));
  return out;
}

proto::Expected<Image, Fault> read_dds(Bytes b, const TextureLimits& limits) {
  constexpr std::uint64_t kHeader = 128, kLonger = 20;
  if (b.size() < kHeader || !little::begins(b, "DDS ")) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeader}};
  }
  if (u32(b, 4) != 124) return proto::Unexpected{Fault{FaultKind::Malformed, 4, u32(b, 4), 124}};
  if (u32(b, 76) != 32) return proto::Unexpected{Fault{FaultKind::Malformed, 76, u32(b, 76), 32}};
  Image out;
  out.height = u32(b, 12);
  out.width = u32(b, 16);
  if (auto fault = check_sides(12, out.width, out.height, limits.max_side)) return proto::Unexpected{*fault};
  // The number of levels counts only where the flags say that it is there.
  out.levels = (u32(b, 8) & 0x2'0000) != 0 ? std::max(u32(b, 28), 1u) : 1;
  const auto most = static_cast<std::uint32_t>(std::bit_width(std::max(out.width, out.height)));
  if (out.levels > most) return proto::Unexpected{Fault{FaultKind::Malformed, 28, out.levels, most}};
  if (const std::uint32_t more = u32(b, 112); more != 0) {  // a cube's faces, or a volume's slices
    return proto::Unexpected{Fault{FaultKind::Unsupported, 112, more, 0}};
  }
  std::uint64_t at = kHeader;
  constexpr std::uint32_t kLetters = 0x4, kPlain = 0x40;
  if (const std::uint32_t flags = u32(b, 80); (flags & kLetters) != 0) {
    out.code = u32(b, 84);
    if (out.code == letters("DX10")) {
      if (!fits(b, at, kLonger)) return proto::Unexpected{Fault{FaultKind::Malformed, at, b.size(), at + kLonger}};
      if (const std::uint32_t kind = u32(b, at + 4); kind != 3) {  // flat, and not a line or a volume
        return proto::Unexpected{Fault{FaultKind::Unsupported, at + 4, kind, 3}};
      }
      if (const std::uint32_t pictures = u32(b, at + 12); pictures > 1) {
        return proto::Unexpected{Fault{FaultKind::Unsupported, at + 12, pictures, 1}};
      }
      out.code = u32(b, at);
      out.format = of_dxgi(out.code);
      at += kLonger;
    } else {
      out.format = of_letters(out.code);
    }
  } else if ((flags & kPlain) != 0 && u32(b, 96) == 0xff00) {
    const std::uint32_t bits = u32(b, 88), red = u32(b, 92), blue = u32(b, 100);
    if (bits == 32 && red == 0xff && blue == 0xff'0000) out.format = PixelFormat::Rgba8;
    if (bits == 32 && red == 0xff'0000 && blue == 0xff) out.format = PixelFormat::Bgra8;
    if (bits == 24 && red == 0xff'0000 && blue == 0xff) out.format = PixelFormat::Bgr8;
  }
  out.pixels = b.subspan(static_cast<std::size_t>(at));
  if (const Unit u = unit(out.format); u.bytes != 0) {
    const std::uint64_t wanted = bytes_of(u, out.width, out.height, out.levels);
    if (wanted > out.pixels.size()) {
      return proto::Unexpected{Fault{FaultKind::Malformed, at, out.pixels.size(), wanted}};
    }
    out.pixels = out.pixels.first(static_cast<std::size_t>(wanted));
    out.row_bytes = (out.width + u.side - 1) / u.side * u.bytes;
  }
  return out;
}

proto::Expected<Image, Fault> read_bmp(Bytes b, const TextureLimits& limits) {
  constexpr std::uint64_t kHeader = 54;
  if (b.size() < kHeader || !little::begins(b, "BM")) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeader}};
  }
  if (u32(b, 14) < 40) return proto::Unexpected{Fault{FaultKind::Unsupported, 14, u32(b, 14), 40}};
  Image out;
  out.width = u32(b, 18);
  out.height = u32(b, 22);
  out.from_below = (out.height & 0x8000'0000) == 0;  // a negative height says that the top row stands first
  if (!out.from_below) out.height = 0u - out.height;
  if (auto fault = check_sides(18, out.width, out.height, limits.max_side)) return proto::Unexpected{*fault};
  if (u16(b, 26) != 1) return proto::Unexpected{Fault{FaultKind::Malformed, 26, u16(b, 26), 1}};
  out.code = u16(b, 28);
  if (const std::uint32_t packing = u32(b, 30); packing != 0) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 30, packing, 0}};
  }
  if (out.code != 24 && out.code != 32) return proto::Unexpected{Fault{FaultKind::Unsupported, 28, out.code, 24}};
  out.format = out.code == 24 ? PixelFormat::Bgr8 : PixelFormat::Bgra8;
  out.row_bytes = (out.width * (out.code / 8) + 3) / 4 * 4;
  const std::uint32_t at = u32(b, 10);
  if (at < kHeader || !fits(b, at, out.height, out.row_bytes)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 10, at, b.size()}};
  }
  out.pixels = b.subspan(at, std::size_t{out.height} * out.row_bytes);
  return out;
}

bool looks_like_textures(Bytes file) noexcept { return little::begins(file, std::string_view("TPF\0", 4)); }

proto::Expected<std::vector<Texture>, Fault> open_textures(Bytes b, const TextureLimits& limits) {
  constexpr std::uint64_t kHeader = 16, kRecord = 20;
  if (b.size() < kHeader || !looks_like_textures(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeader}};
  }
  if (u8(b, 12) != 0) return proto::Unexpected{Fault{FaultKind::Unsupported, 12, u8(b, 12), 0}};
  const std::uint32_t count = u32(b, 8);
  if (count > limits.max_textures) return proto::Unexpected{Fault{FaultKind::TooLarge, 8, count, limits.max_textures}};
  if (!fits(b, kHeader, count, kRecord)) return proto::Unexpected{Fault{FaultKind::Malformed, 8, count, b.size()}};
  const bool wide = u8(b, 14) == 1;
  std::vector<Texture> out;
  out.reserve(count);
  std::uint64_t at = kHeader;
  for (std::uint32_t i = 0; i < count; ++i) {
    if (!fits(b, at, kRecord)) return proto::Unexpected{Fault{FaultKind::Malformed, at, i, count}};
    const std::uint32_t place = u32(b, at), bytes = u32(b, at + 4), name = u32(b, at + 12), more = u32(b, at + 16);
    if (const std::uint8_t packed = u8(b, at + 11); packed == 2 || packed == 3) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, at + 11, packed, 0}};
    }
    if (!fits(b, place, bytes)) return proto::Unexpected{Fault{FaultKind::Malformed, at, place, b.size()}};
    if (name >= b.size()) return proto::Unexpected{Fault{FaultKind::Malformed, at + 12, name, b.size()}};
    Texture t;
    t.file = b.subspan(place, bytes);
    if (wide) {
      t.name = little::wide_text(b, name, limits.max_name);
    } else {
      for (std::uint64_t n = name; n < b.size() && n - name < limits.max_name && u8(b, n) != 0; ++n) {
        append_utf8(t.name, u8(b, n) < 0x80 ? std::uint32_t{u8(b, n)} : kNoText);
      }
    }
    out.push_back(std::move(t));
    at += kRecord;
    if (more == 0) continue;
    // Some records are followed by numbers of their own: one we don't know, how many bytes follow, those.
    if (more != 1 || !fits(b, at, 8)) return proto::Unexpected{Fault{FaultKind::Unsupported, at - 4, more, 1}};
    const std::uint32_t follow = u32(b, at + 4);
    if (!fits(b, at + 8, follow)) return proto::Unexpected{Fault{FaultKind::Malformed, at + 4, follow, b.size()}};
    at += 8 + std::uint64_t{follow};
  }
  return out;
}

}  // namespace en::dk
