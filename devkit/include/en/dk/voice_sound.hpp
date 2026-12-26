#pragma once
// A recording's sound (0013 §21), for a character's voice and nothing else. In memory alone: whoever has it writes it to
// no file and no log, and hands it to nobody but the player's own voice server (Engine's K864).
//
// The recording's head and packets are turned into a plain Vorbis stream's, with the code books that libvorbis has of its
// own (devkit/vorbis), and libvorbis decodes them. What the engine leaves out of each packet is known from ww2ogg (Adam
// Gashlin, BSD-3) and vgmstream (ISC); the code is ours.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/recording.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct VoiceSound {  // of one channel
  std::uint32_t rate = 0;
  std::vector<std::int16_t> samples;
};

// Faults: those of check_recording; Unsupported, for more than one channel or 192,000 samples a second; TooLarge, for more
// than 60 s; Malformed, when libvorbis refuses the head or a packet, or there is no sound in it.
[[nodiscard]] proto::Expected<VoiceSound, Fault> decode_recording(std::span<const std::byte> whole, const Recording& r);

// A recording by its place in VoiceBanks::recordings(). Faults: NotFound, for one that is nowhere; those of
// reading and decoding it.
[[nodiscard]] proto::Expected<VoiceSound, Fault> one_sound(const Install& game, const VoiceBanks& banks,
                                                           std::uint32_t recording);

}  // namespace en::dk
