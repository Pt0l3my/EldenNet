// Tools › Game pictures' square (picture.hpp): a picture of any size drawn whole through its tiles and compared, pixel
// by pixel, with what each level of the square should hold.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "en/overlay/devkit.hpp"
#include "en/shell/picture.hpp"

using en::shell::cut_picture;
using en::shell::picture_cut;
using en::shell::PictureCut;
using en::shell::PictureSize;

namespace {

constexpr std::uint32_t kTile = 256;
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel kClear{};

std::uint32_t side(std::uint32_t of, std::uint32_t level) { return std::max(of >> level, 1u); }

PictureSize sized(std::uint32_t width, std::uint32_t height) {  // with the sizes that the reader answers for
  PictureSize s{width, height, 1};
  while (std::max(side(width, s.levels - 1), side(height, s.levels - 1)) > kTile) ++s.levels;
  return s;
}

// A pixel of one of the picture's sizes: no two near each other are alike, and it says which size it is of.
Pixel pixel(std::uint32_t level, std::uint32_t x, std::uint32_t y) {
  return {static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y),
          static_cast<std::uint8_t>((x >> 8) * 16 + (y >> 8)), static_cast<std::uint8_t>(level + 1)};
}

// The reader's answer for one of its tiles: clear past the picture's edge.
std::vector<std::uint8_t> answered(const PictureSize& s, const PictureCut& c) {
  std::vector<std::uint8_t> out(kTile * kTile * 4, 0);
  const std::uint32_t w = side(s.width, c.level), h = side(s.height, c.level);
  for (std::uint32_t y = 0; y < kTile && c.row * kTile + y < h; ++y) {
    for (std::uint32_t x = 0; x < kTile && c.column * kTile + x < w; ++x) {
      const Pixel p = pixel(c.level, c.column * kTile + x, c.row * kTile + y);
      std::copy(p.begin(), p.end(), out.begin() + (y * kTile + x) * 4);
    }
  }
  return out;
}

// What the square's pixel holds, reckoned from the whole square: `finest` is the picture's size that its level 0 is.
Pixel wanted(const PictureSize& s, int finest, std::uint32_t level, std::uint32_t x, std::uint32_t y) {
  const int of = finest + static_cast<int>(level), last = static_cast<int>(s.levels) - 1;
  if (of < 0) x >>= -of, y >>= -of;
  if (of > last) x <<= of - last, y <<= of - last;
  const auto own = static_cast<std::uint32_t>(std::clamp(of, 0, last));
  return x < side(s.width, own) && y < side(s.height, own) ? pixel(own, x, y) : kClear;
}

// Every tile of every level; how many of them the reader has to be asked for.
int check_whole(const PictureSize& s, int finest) {
  int asked = 0, wrong = 0;
  for (std::uint32_t level = 0; level < en::overlay::kDevkitPicturePlaces.size(); ++level) {
    const std::uint32_t places = en::overlay::kDevkitPicturePlaces[level];
    for (std::uint32_t row = 0; row < places; ++row) {
      for (std::uint32_t column = 0; column < places; ++column) {
        const auto cut = picture_cut(s, level, column, row);
        std::vector<std::uint8_t> drawn(kTile * kTile * 4, 0);
        if (cut) {
          ++asked;
          CHECK(cut->level < s.levels);
          CHECK(cut->column * kTile < side(s.width, cut->level));
          CHECK(cut->row * kTile < side(s.height, cut->level));
          drawn = cut_picture(answered(s, *cut), *cut);
          REQUIRE(drawn.size() == kTile * kTile * 4);
        }
        for (std::uint32_t y = 0; y < kTile; y += 15) {  // 255 among them
          for (std::uint32_t x = 0; x < kTile; x += 15) {
            const Pixel want = wanted(s, finest, level, column * kTile + x, row * kTile + y);
            if (!std::equal(want.begin(), want.end(), drawn.begin() + (y * kTile + x) * 4)) ++wrong;
          }
        }
      }
    }
  }
  CHECK(wrong == 0);
  return asked;
}

}  // namespace

TEST_CASE("picture: an icon fills the square, and its own sizes are the square's from its level on") {
  const PictureSize icon = sized(1024, 1024);
  CHECK(icon.levels == 3);
  CHECK(picture_cut(icon, 2, 3, 1) == PictureCut{0, 3, 1, 0, 0, 0});
  CHECK(picture_cut(icon, 3, 1, 1) == PictureCut{1, 1, 1, 0, 0, 0});
  CHECK(picture_cut(icon, 4, 0, 0) == PictureCut{2, 0, 0, 0, 0, 0});
  CHECK(picture_cut(icon, 0, 15, 5) == PictureCut{0, 3, 1, 2, 192, 64});  // each pixel four times
  CHECK(check_whole(icon, -2) == 256 + 64 + 16 + 4 + 1);
  CHECK(check_whole(sized(512, 512), -3) == 341);
}

TEST_CASE("picture: every shape and size lies in the top left corner, whole, and nothing is drawn beside it") {
  CHECK(check_whole(sized(4096, 4096), 0) == 341);
  CHECK(check_whole(sized(4096, 1024), 0) == 64 + 16 + 4 + 2 + 1);
  CHECK(check_whole(sized(300, 1000), -2) > 0);
  CHECK(check_whole(sized(2049, 7), 0) > 0);  // its last size comes a level before the square's last
  CHECK(check_whole(sized(2048, 7), -1) > 0);
  CHECK(check_whole(sized(40, 20), -6) > 0);
  CHECK(check_whole(sized(1, 1), -12) == 341);
  CHECK(check_whole(sized(16384, 8192), 2) > 0);  // larger than the square: from its third size on
  CHECK(check_whole(sized(4097, 4097), 1) > 0);
}

TEST_CASE("picture: what is no picture, or no place, has no tile") {
  const PictureSize icon = sized(1024, 1024);
  CHECK_FALSE(picture_cut({0, 5, 1}, 4, 0, 0).has_value());
  CHECK_FALSE(picture_cut({5, 0, 1}, 4, 0, 0).has_value());
  CHECK_FALSE(picture_cut({5, 5, 0}, 4, 0, 0).has_value());
  CHECK_FALSE(picture_cut({16384, 16384, 2}, 4, 0, 0).has_value());  // none of its sizes fits the square
  CHECK_FALSE(picture_cut({4294967295u, 1, 40}, 4, 0, 0).has_value());
  CHECK_FALSE(picture_cut(icon, 5, 0, 0).has_value());
  CHECK_FALSE(picture_cut(icon, 4, 1, 0).has_value());
  CHECK_FALSE(picture_cut(icon, 0, 0, 16).has_value());
  CHECK(cut_picture(std::vector<std::uint8_t>(17), {}).empty());
  CHECK(cut_picture({}, {}).empty());
}
