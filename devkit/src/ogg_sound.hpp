#pragma once
// The sound of an Ogg file, where it is Vorbis: of the streams in it the first such. What it says of itself in words
// (its title, its pictures) is passed over unread.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include "en/dk/fault.hpp"

namespace en::dk {

// `begins` hears the rate and the channels, and says whether such a sound is wanted; `take` then gets the samples of all
// channels side by side, each from about -1 to 1, until there are no more or it is false.
// Unsupported: no Vorbis in it, or not wanted; Malformed; TooLarge: books that no encoder makes.
[[nodiscard]] std::optional<Fault> read_ogg(std::span<const std::byte> file,
                                            const std::function<bool(std::uint32_t rate, std::uint32_t channels)>& begins,
                                            const std::function<bool(std::span<const float>)>& take);

}  // namespace en::dk
