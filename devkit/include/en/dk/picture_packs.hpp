#pragma once
// Where the picture lies that a material names (0013 §19.8). The path is the makers' own and leads to no file of the game's;
// it tells whose the picture is and what it is called there. From that come a few packs to look in. All of it is a lead
// until DP64's count bears it out.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

enum class PictureHome : std::uint8_t { Character, Parts, Asset, Map, Other };  // whose it is
inline constexpr std::size_t kPictureHomes = 5;

struct PictureAim {
  PictureHome home = PictureHome::Other;
  std::uint16_t character = 0;  // for Character
  std::string name;             // in small letters
};
[[nodiscard]] PictureAim aim_of(std::string_view path);

enum class PackPlace : std::uint8_t {
  Nowhere,
  Model,      // beside the model, in its own binder
  OwnHigh,    // the character's own pack, in either quality
  OwnLow,
  OtherHigh,  // another character's, whom the path names
  OtherLow,
  Parts,      // what bodies and clothes share
  Asset,
  Garment,    // one piece of clothing's
};
inline constexpr std::size_t kPackPlaceKinds = 9;

// The packs of one model, each unpacked when it is first needed.
class PicturePacks {
 public:
  // Of all packs together, five times what any of the game's characters needs. A pack past it isn't opened: TooLarge.
  static constexpr std::uint64_t kMostBytes = std::uint64_t{384} << 20;

  struct Found {
    PackPlace place = PackPlace::Nowhere;
    std::span<const std::byte> image;  // as it is stored; good for as long as this holds its packs
  };

  // `binder` is the character's model's, and must outlive this; `files` must as well.
  PicturePacks(const GameFiles& files, std::uint16_t character, std::span<const std::byte> binder) noexcept
      : files_(&files), character_(character), binder_(binder) {}

  // Faults: NotFound when none of the packs that are there has it; else the first that a pack gave.
  [[nodiscard]] proto::Expected<Found, Fault> find(const PictureAim& aim);

  [[nodiscard]] std::uint64_t bytes() const noexcept { return bytes_; }  // that the packs take, unpacked

 private:
  struct Pack {
    std::deque<std::vector<std::byte>> bytes;  // the images point into these, or into the model's binder
    std::map<std::string, std::span<const std::byte>, std::less<>> images;  // by bare name
    std::optional<Fault> why;
  };
  const Pack& pack(const std::string& path);
  std::optional<Fault> opened(std::span<const std::byte> bytes, Pack& out);

  const GameFiles* files_;
  std::uint16_t character_;
  std::span<const std::byte> binder_;
  std::map<std::string, Pack, std::less<>> packs_;  // by path, and "" for the model's binder
  std::uint64_t bytes_ = 0;
};

}  // namespace en::dk
