#pragma once
// A recording with a sound in it, made by the tests: libvorbis's own encoder, and then the way back from a plain stream
// to what the game's sound engine packs, written apart from the reader's way out of it (en/dk/voice_sound.hpp).
#include <cstdint>
#include <vector>

#include "invented.hpp"

namespace invented {

struct Spoken {
  Bytes recording;
  std::vector<std::int16_t> plain;           // what libvorbis makes of its own stream, for a comparison
  std::uint32_t small = 0, large = 0;        // packets of each kind of block
};

// `sound` from -1 to 1. `quality` from -0.1 to 1, as libvorbis has it.
Spoken spoken(std::uint32_t rate, const std::vector<float>& sound, float quality = 0.3f);

// A voice's likeness: some tones that swell and fade, with a click here and there, so that both kinds of block are used.
std::vector<float> murmur(std::uint32_t rate, double seconds, double pitch = 140);

}  // namespace invented
