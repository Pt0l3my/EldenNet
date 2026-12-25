#include <doctest.h>

#include <string>

#include "en/voice/sound.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using en::voice::test::tone;

namespace {

void put(std::string& s, unsigned v, int bytes) {
  for (int i = 0; i < bytes; ++i) s += static_cast<char>((v >> (8 * i)) & 255u);
}

// A WAV file with a chunk before its data, as many programs write them.
std::string wav_of(unsigned kind, unsigned channels, unsigned rate, unsigned bits, const std::string& data, unsigned said) {
  std::string s = "RIFF";
  put(s, 0, 4);
  s += "WAVELIST";
  put(s, 3, 4);
  s += "abc";
  s += '\0';  // an odd chunk is followed by a byte of nothing
  s += "fmt ";
  put(s, 16, 4), put(s, kind, 2), put(s, channels, 2), put(s, rate, 4), put(s, rate * channels * bits / 8, 4);
  put(s, channels * bits / 8, 2), put(s, bits, 2);
  s += "data";
  put(s, said, 4);
  return s + data;
}

}  // namespace

TEST_CASE("sound: a WAV file written is read back the same") {
  const Sound s = tone(0.2, 22050);
  const auto back = read_wav(write_wav(s));
  REQUIRE(back);
  CHECK(back->rate == 22050);
  CHECK(back->samples == s.samples);
}

TEST_CASE("sound: the forms of WAV that servers and players have") {
  // Two channels are averaged; a size not known yet means the rest.
  std::string two;
  put(two, 1000, 2), put(two, 3000, 2), put(two, 0xFFFF, 2), put(two, 0xFFFD, 2);
  for (const unsigned said : {8u, 0u, 0xFFFFFFFFu}) {
    const auto s = read_wav(wav_of(1, 2, 24000, 16, two, said));
    REQUIRE(s);
    CHECK(s->samples == std::vector<std::int16_t>{2000, -2});
  }
  std::string b24;
  put(b24, 0x400000, 3), put(b24, 0xC00000, 3);
  CHECK(read_wav(wav_of(1, 1, 44100, 24, b24, 6))->samples == std::vector<std::int16_t>{16384, -16384});
  std::string f32;
  put(f32, 0x3F000000, 4), put(f32, 0x7F800000, 4), put(f32, 0xC0000000, 4);  // a half, infinity, minus two
  CHECK(read_wav(wav_of(3, 1, 48000, 32, f32, 12))->samples == std::vector<std::int16_t>{16384, 0, -32768});
}

TEST_CASE("sound: what is no sound is refused") {
  std::string some;
  put(some, 1000, 2);
  CHECK_FALSE(read_wav(""));
  CHECK_FALSE(read_wav("RIFF1234WAVE"));
  CHECK_FALSE(read_wav("{\"error\": \"no such model\"}"));
  CHECK_FALSE(read_wav(wav_of(1, 1, 24000, 16, "", 0)));
  CHECK_FALSE(read_wav(wav_of(7, 1, 24000, 8, some, 2)));      // another coding
  CHECK_FALSE(read_wav(wav_of(1, 3, 24000, 16, some, 2)));     // three channels
  CHECK_FALSE(read_wav(wav_of(1, 1, 96000, 16, some, 2)));     // too fast
  CHECK_FALSE(read_wav(wav_of(1, 1, 24000, 16, std::string(24000 * 2 * 61, 'a'), 0)));  // over a minute
  CHECK_FALSE(read_wav("RIFF1234WAVEfmt \xFF\xFF\xFF\xFFxx"));  // a chunk past the end
  CHECK_FALSE(read_pcm("a", 24000));
  CHECK_FALSE(read_pcm("abcd", 1000));
  CHECK(read_pcm(std::string("\x01\x00\xFF\xFFz", 5), 24000)->samples == std::vector<std::int16_t>{1, -1});
}

TEST_CASE("sound: its silent ends go, its loudness is evened within bounds") {
  Sound s = tone(0.5, 24000, 0.3, 0.4);
  trim_silence(s, 60);
  CHECK(s.seconds() == doctest::Approx(0.62).epsilon(0.03));
  Sound none;
  none.rate = 24000;
  none.samples.assign(24000, 3);
  CHECK(gain_to(none) == 1.0);
  trim_silence(none);
  CHECK(none.samples.empty());
  trim_silence(none);  // nothing in it

  CHECK(loudness(tone(0.5, 24000, 0.3)) == doctest::Approx(0.212).epsilon(0.02));
  CHECK(gain_to(tone(0.5, 24000, 0.3)) == doctest::Approx(0.47).epsilon(0.02));
  CHECK(gain_to(tone(0.5, 24000, 0.02)) == 4.0);        // a whisper stays one
  CHECK(gain_to(tone(0.5, 24000, 0.3), 0.9) < 3.3);     // never past the range
}
