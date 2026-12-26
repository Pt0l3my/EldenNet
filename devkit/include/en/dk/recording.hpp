#pragma once
// A recording as the game's sound engine packs it (0013 §21): its head, and for its own kind of Vorbis whether all of it
// can be read. Nothing is decoded, and there is no sound here.
//
//   recording  "RIFF", its length, "WAVE", then parts, each with four letters and its length: "fmt " the head, "data" the
//              packets; others are passed over
//   head       the packing's number, channels, rate, bytes a second; for Vorbis then the count of samples, where the
//              books' packet and the first of the sound lie within "data", the largest packet, the two block sizes
//   data       for Vorbis: the books' packet, then packet after packet, each with its length in two bytes before it
//
// The books' packet differs from plain Vorbis: a book is a number of ten bits, for one of the 598 that the engine and
// libvorbis both have, and what is always the same is left out. (Facts from ww2ogg, Adam Gashlin, BSD-3, and vgmstream,
// ISC, credited in the README. The code is ours.)
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::uint16_t kVorbisPacking = 0xffff;
inline constexpr std::uint32_t kVorbisBooks = 598;

struct Recording {
  struct Vorbis {
    std::uint32_t books_at = 0, first_at = 0;  // within `data`: the books' packet, and the first packet of the sound
    std::uint32_t largest = 0;                 // bytes of the largest packet
    std::uint8_t small_block = 0, large_block = 0;  // powers of two
  };
  std::uint16_t packing = 0, channels = 0;
  std::uint32_t rate = 0;        // samples a second, of each channel
  std::uint64_t samples = 0;     // of each channel, near enough for a length; 0 when the head doesn't say
  std::uint64_t data_at = 0, data_bytes = 0;
  std::optional<Vorbis> vorbis;  // none for another packing, and for a head of Vorbis that isn't the one known here

  [[nodiscard]] double seconds() const noexcept {
    return rate == 0 ? 0 : static_cast<double>(samples) / static_cast<double>(rate);
  }
};

// The head, from the recording's first bytes: up to where "data" begins, a few hundred of them. `whole` is how many bytes
// the recording has. Faults: Malformed, also when the first bytes end before "data" does begin; Unsupported, for another
// machine's byte order.
[[nodiscard]] proto::Expected<Recording, Fault> read_recording(std::span<const std::byte> start, std::uint64_t whole);

// Goes through a Vorbis recording: the books' packet to its last bit, with no book past the 598, and the packets one
// after the other to the very end. Gives how many of these there are. Faults: Malformed, with the place in the recording;
// Unsupported, when `r` has no Vorbis head; TooLarge, for more than 8 MiB.
[[nodiscard]] proto::Expected<std::uint32_t, Fault> check_recording(std::span<const std::byte> whole, const Recording& r);

}  // namespace en::dk
