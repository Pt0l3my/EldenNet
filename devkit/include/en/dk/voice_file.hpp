#pragma once
// A sound file of the player's own, for a character's voice or theirs (proposal 0022 §4): WAV, MP3, XWM, FUZ and OGG,
// told by what a file holds and never by its name, made into the one form that a speech server takes: one channel, 24,000
// samples a second, 16 bits. In memory alone, and in the reader's own process: a stranger's file is read here.
//
// An XWM is Windows Media's sound in packets, which Windows itself decodes: whoever calls hands its decoder in. A FUZ
// is such a file behind a character's lip movements, which are left. An OGG is read where it holds Vorbis.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"

namespace en::dk {

inline constexpr std::size_t kMostVoiceFile = std::size_t{32} << 20;  // bytes
inline constexpr std::uint32_t kVoiceFileRate = 24'000;
inline constexpr std::uint32_t kMostVoiceFileSeconds = 600;           // of a longer one, the first of them are read
inline constexpr std::uint32_t kLeastRateRead = 8'000, kMostRateRead = 192'000;
inline constexpr std::uint32_t kMostChannelsRead = 8;

enum class VoiceFileKind : std::uint8_t { Other, Wav, Mp3, Xwm, Fuz, Ogg };

struct VoiceFile {
  VoiceFileKind kind = VoiceFileKind::Other;
  std::uint32_t rate = 0, channels = 0;  // the file's own, as soon as they are known
  bool longer = false;                   // than kMostVoiceFileSeconds
  std::vector<std::int16_t> samples;     // one channel at kVoiceFileRate; none with a fault
  // Unsupported: a kind of file or of sound that is not read, or, for Xwm and Fuz, no decoder on this PC; Malformed:
  // there is no sound in it, or it isn't what it says; TooLarge.
  std::optional<Fault> fault;
};

// Sound in packets of Windows Media Audio, as an XWM holds it.
struct WmaPackets {
  std::uint16_t format = 0;  // Windows' number of it: 0x161 for the usual, 0x162 for the professional one
  std::uint16_t channels = 0;
  std::uint32_t rate = 0;
  std::uint32_t a_second = 0;           // bytes
  std::uint16_t each = 0;               // bytes of a packet
  std::span<const std::byte> more;      // what the decoder is told beside these
  std::span<const std::byte> packets;   // whole ones
};
// Gives the sound on as it comes, 16 bits, `channels` side by side, until there is no more of it or `take` is false. Its
// fault: Unsupported, where there is no such decoder or it doesn't take this sound; Malformed.
using TakeSamples = std::function<bool(std::span<const std::int16_t>)>;
using WmaDecoder = std::function<std::optional<Fault>(const WmaPackets&, const TakeSamples& take)>;

// Throws nothing but bad_alloc.
[[nodiscard]] VoiceFile read_voice_file(std::span<const std::byte> file, const WmaDecoder& wma);

}  // namespace en::dk
