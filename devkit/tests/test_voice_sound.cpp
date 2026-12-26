#include <doctest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "en/dk/voice_sound.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"
#include "spoken_sound.hpp"

// The sounds are made here, of tones, by libvorbis's own encoder.
using namespace en::dk;
using invented::Bytes;

namespace {

en::proto::Expected<VoiceSound, Fault> decode(const Bytes& recording) {
  const auto head = read_recording(recording, recording.size());
  REQUIRE(head);
  return decode_recording(recording, *head);
}

// How much louder than the difference the sound is, in decibels.
double clear_by(const std::vector<float>& sound, const std::vector<std::int16_t>& got) {
  double own = 0, off = 0;
  for (std::size_t i = 0; i < sound.size(); ++i) {
    const double s = static_cast<double>(sound[i]), d = s - got.at(i) / 32'767.0;
    own += s * s, off += d * d;
  }
  return 10 * std::log10(own / off);
}

}  // namespace

TEST_CASE("voice sound: a recording has the sound that libvorbis makes of the plain stream, to the last sample") {
  for (const std::uint32_t rate : {48'000u, 44'100u, 24'000u}) {
    for (const float quality : {-0.1f, 0.4f, 0.9f}) {
      CAPTURE(rate);
      CAPTURE(quality);
      const std::vector<float> sound = invented::murmur(rate, 1.7);
      const invented::Spoken s = invented::spoken(rate, sound, quality);
      CHECK(s.small > 5);
      if (rate > 24'000) CHECK(s.large > 5);  // at a low rate the clicks lie too close for large ones
      const auto got = decode(s.recording);
      REQUIRE(got);
      CHECK(got->rate == rate);
      REQUIRE(got->samples.size() == sound.size());
      CHECK(got->samples == s.plain);
      CHECK(clear_by(sound, got->samples) > 8);
    }
  }
}

TEST_CASE("voice sound: what is broken is refused, wherever it is cut or changed") {
  const Bytes whole = invented::spoken(24'000, invented::murmur(24'000, 0.4)).recording;
  REQUIRE(decode(whole));
  // The invented recordings of the other tests have heads that lead nowhere.
  CHECK_FALSE(decode(invented::recording()));
  CHECK(decode(invented::recording({.packing = 1, .head = 0x18})).error().kind == FaultKind::Unsupported);
  CHECK(decode(invented::recording({.channels = 2})).error().kind == FaultKind::Unsupported);
  CHECK(decode(invented::recording({.seconds = 61})).error().kind == FaultKind::TooLarge);
  CHECK_FALSE(decode(invented::recording({.packets = {}})));
  for (std::size_t i = 60; i < whole.size(); i += 7) {
    Bytes changed = whole;
    changed[i] ^= std::byte{0x55};
    const auto head = read_recording(changed, changed.size());
    if (!head) continue;
    const auto got = decode_recording(changed, *head);
    if (got) CHECK(got->samples.size() <= head->samples);
  }
}

TEST_CASE("voice sound: a pick's recordings one after the other, with a pause between") {
  invented::Game game;
  invented::BankSpec bank;
  const auto first = invented::spoken(48'000, invented::murmur(48'000, 3.5, 120));
  const auto second = invented::spoken(48'000, invented::murmur(48'000, 3, 180));
  bank.recordings = {{70, first.recording}};
  bank.line(1, 70, 0), bank.line(2, 71);
  game.put(recording_path(71, 0), second.recording, false);
  game.put(voice_bank_path(100, 0), invented::sound_bank(bank), false);
  static_cast<void>(game.open());
  const auto banks = VoiceBanks::open(*game.install);
  REQUIRE(banks);
  const std::vector<VoicedRow> rows{{10, {1, 0}}, {20, {2, 0}}};
  auto pick = pick_voice(*game.install, *banks, {.rows = rows});
  REQUIRE(pick);
  REQUIRE(pick->parts.size() == 2);
  const auto sound = voice_sound(*game.install, *pick);
  REQUIRE(sound);
  CHECK(sound->rate == 48'000);
  const std::size_t pause = static_cast<std::size_t>(kVoicePause * 48'000);
  REQUIRE(sound->samples.size() == first.plain.size() + pause + second.plain.size());
  const auto at = sound->samples.begin();
  const auto from = [](std::size_t n) { return static_cast<std::ptrdiff_t>(n); };
  CHECK(std::vector(at, at + from(first.plain.size())) == first.plain);
  CHECK(std::vector(at + from(first.plain.size()), at + from(first.plain.size() + pause)) ==
        std::vector<std::int16_t>(pause));
  CHECK(std::vector(at + from(first.plain.size() + pause), sound->samples.end()) == second.plain);

  pick->parts[1].head.rate = 44'100;
  CHECK(voice_sound(*game.install, *pick).error().kind == FaultKind::Malformed);
  CHECK(voice_sound(*game.install, {}).error().kind == FaultKind::Malformed);
}
