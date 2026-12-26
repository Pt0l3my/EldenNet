#include <doctest.h>

#include <cmath>
#include <numbers>
#include <string>

#include "en/voice/files.hpp"
#include "stand_in.hpp"

using namespace en::voice;

namespace {

// A voice of a kind: a hum of `hz` for so long, and quiet between; `noise` lies under all of it.
struct Speaker {
  Sound s;
  explicit Speaker(int rate) { s.rate = rate; }
  Speaker& says(double seconds, double loud = 0.25, double hz = 220) {
    const auto n = static_cast<std::size_t>(seconds * s.rate);
    for (std::size_t i = 0; i < n; ++i) {
      const double t = static_cast<double>(i) / s.rate;
      s.samples.push_back(static_cast<std::int16_t>(std::sin(2 * std::numbers::pi * hz * t) * loud * 32767.0));
    }
    return *this;
  }
  Speaker& rests(double seconds, double noise = 0.0) { return says(seconds, noise, 3000); }
};

}  // namespace

TEST_CASE("files: the best stretch begins and ends at a pause, near eight seconds, with little silence in it") {
  // Two seconds, a long pause, 4 + 3.6 s with a short one between, a pause, half a second.
  const Sound s = Speaker(24000).says(2).rests(1.5).says(4).rests(0.4).says(3.6).rests(1).says(0.5).s;
  const auto p = best_stretches(s);
  REQUIRE_FALSE(p.empty());
  CHECK(p.front().from_ms == doctest::Approx(3500).epsilon(0.01));
  CHECK(p.front().to_ms == doctest::Approx(11'500).epsilon(0.01));
}

TEST_CASE("files: noise under a voice doesn't hide its pauses, and a quiet voice is one all the same") {
  const Sound noisy = Speaker(24000).says(6, 0.4).rests(0.6, 0.02).says(9.5, 0.4).rests(0.6, 0.02).says(5, 0.4).s;
  const auto p = best_stretches(noisy);
  REQUIRE(p.size() == 3);  // 9.5 s, 6 s and 5 s, in the order of what they are worth
  CHECK(p[0].from_ms == doctest::Approx(6'600).epsilon(0.01));
  CHECK(p[1].from_ms == 0);
  CHECK(p[2].from_ms == doctest::Approx(16'700).epsilon(0.01));
  const auto low = best_stretches(Speaker(16000).says(7, 0.03).s);
  REQUIRE(low.size() == 1);
  CHECK(low.front().to_ms == doctest::Approx(7'000).epsilon(0.01));
}

TEST_CASE("files: a long talk offers six stretches at most, none over another") {
  Speaker talk(16000);
  for (int i = 0; i < 30; ++i) talk.says(2.0 + 0.1 * (i % 7)).rests(0.5);
  const auto p = best_stretches(talk.s);
  REQUIRE(p.size() == kStretches);
  for (std::size_t i = 0; i < p.size(); ++i) {
    CHECK(p[i].to_ms - p[i].from_ms >= kStretchLeastMs);
    CHECK(p[i].to_ms - p[i].from_ms <= kStretchMostMs);
    for (std::size_t j = 0; j < i; ++j) CHECK((p[i].to_ms <= p[j].from_ms || p[j].to_ms <= p[i].from_ms));
  }
}

TEST_CASE("files: who never pauses gives the first eight seconds; too little speech gives nothing") {
  CHECK(best_stretches(Speaker(24000).rests(1).says(40).s) == std::vector<Stretch>{{1'000, 9'000}});
  CHECK(best_stretches(Speaker(24000).says(2.5).rests(8).says(0.3).s).empty());
  CHECK(best_stretches(Speaker(24000).rests(20).s).empty());
  CHECK(best_stretches({24000, {}}).empty());
}

TEST_CASE("files: the sample of a stretch has one loudness, without the silence round it") {
  const Sound s = Speaker(24000).rests(2).says(6, 0.05).rests(2).s;
  const auto p = best_stretches(s);
  REQUIRE_FALSE(p.empty());
  const auto sample = sample_of_stretch(s, p.front(), "Six seconds of it.");
  REQUIRE(sample);
  CHECK(sample->words == "Six seconds of it.");
  CHECK_FALSE(sample->from_game);
  CHECK(sample->length_ms > 5'900);
  CHECK(sample->length_ms < 6'250);
  const auto back = read_wav(sample->wav);
  REQUIRE(back);
  CHECK(back->rate == 24000);
  CHECK(loudness(*back) == doctest::Approx(0.1).epsilon(0.05));
  CHECK_FALSE(sample_of_stretch(s, {0, 1'000}, ""));      // silent
  CHECK_FALSE(sample_of_stretch(s, {2'000, 4'000}, ""));  // too short
  CHECK_FALSE(sample_of_stretch(s, {9'000, 2'000}, ""));
  CHECK_FALSE(sample_of_stretch(s, {90'000, 99'000}, ""));
}

TEST_CASE("files: of a long file a minute round the best stretch are kept") {
  Speaker long_one(16000);
  for (int i = 0; i < 20; ++i) long_one.says(1.0).rests(2);  // words too short to be a voice
  long_one.rests(60).says(8).rests(1);
  for (int i = 0; i < 30; ++i) long_one.says(1.0).rests(2);
  const auto kept = kept_voice(long_one.s);
  REQUIRE(kept);
  CHECK(kept->sound.seconds() == doctest::Approx(kVoiceKeptS));
  REQUIRE_FALSE(kept->parts.empty());
  CHECK(kept->parts.front().to_ms - kept->parts.front().from_ms == doctest::Approx(8'000).epsilon(0.01));
  CHECK(read_wav(write_wav(kept->sound)));  // it can be read again
  const auto whole = kept_voice(Speaker(24000).says(7).s);
  REQUIRE(whole);
  CHECK(whole->sound.seconds() == doctest::Approx(7.0));
  CHECK_FALSE(kept_voice({24000, {}}));
}

TEST_CASE("files: what is kept can be read again, to the sample: a hair over the minute as well") {
  for (const std::size_t more : {0u, 1u, 12u, 23u, 24u, 240u}) {
    Speaker s(24000);
    s.says(8).rests(1).says(51);
    s.s.samples.resize(static_cast<std::size_t>(kVoiceKeptS) * 24000 + more, 0);
    const auto kept = kept_voice(s.s);
    REQUIRE(kept);
    CHECK(read_wav(write_wav(kept->sound)));
  }
}

TEST_CASE("files: every stretch that is kept gives a sample: none that is three seconds by its frames alone") {
  for (const std::size_t ms : {2'979u, 2'981u, 2'999u, 3'000u, 3'001u, 3'019u}) {
    Speaker s(24000);
    s.says(4);
    s.s.samples.resize(ms * 24);  // it ends in the middle of the voice
    const auto kept = kept_voice(s.s);
    CHECK(kept.has_value() == (ms >= 3'000));
    if (kept) CHECK(sample_of_stretch(kept->sound, kept->parts.front(), ""));
  }
}
