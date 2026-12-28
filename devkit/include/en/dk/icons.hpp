#pragma once
// The game's icons by their numbers (0013 §18): a binder in two for each quality, whose lists are read once, and one
// pack of textures at a time out of its bytes. Most icons are in both; the low quality counts only where the high one
// is missing. Packs whose name has no icon's number are left out.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

class Icons {
 public:
  struct Place {
    std::uint32_t number = 0;  // the icon's
    std::uint32_t half = 0;    // which binder
    std::uint32_t file = 0;    // its place in that one's list
    bool low = false;
  };

  // Faults: NotFound when neither quality is there; else those of the files and of the binders.
  [[nodiscard]] static proto::Expected<Icons, Fault> open(const GameFiles& files);

  [[nodiscard]] std::span<const Place> places() const noexcept { return places_; }  // by number, each once
  [[nodiscard]] const Place* find(std::uint32_t number) const noexcept;             // none when there is no such icon
  // The same icon in the low quality, for a small picture of it; the high one where the low is missing.
  [[nodiscard]] const Place* find_low(std::uint32_t number) const noexcept;
  // The nearest numbers there are, whether or not there is one of this number.
  [[nodiscard]] std::optional<std::uint32_t> before(std::uint32_t number) const noexcept;
  [[nodiscard]] std::optional<std::uint32_t> after(std::uint32_t number) const noexcept;

  // The pack of textures, unpacked. `files` as in open(), though its limits may be others.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read(const GameFiles& files, const Place& place) const;

  Icons(Icons&&) noexcept = default;  // the lists point into their own bytes, which stay where they are
  Icons& operator=(Icons&&) noexcept = default;
  Icons(const Icons&) = delete;
  Icons& operator=(const Icons&) = delete;

 private:
  struct Half {
    std::vector<std::byte> first;  // what the list lies in
    Binder list;
    Entry second;
  };
  Icons() = default;

  std::vector<Half> halves_;
  std::vector<Place> places_, low_;  // each by number, each number once
};

}  // namespace en::dk
