#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "en/voice/mixer.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using en::voice::test::tone;

namespace {

struct Heard {
  double left = 0, right = 0;
  float top = 0;
};

// Renders `seconds` in pieces of 10 ms and gives each channel's loudness.
Heard hear(Mixer& m, double seconds) {
  std::vector<float> all;
  for (int i = 0; i < static_cast<int>(seconds * 100 + 0.5); ++i) {
    std::vector<float> part(960);
    m.render(part.data(), 480);
    all.insert(all.end(), part.begin(), part.end());
  }
  Heard h;
  for (std::size_t i = 0; i + 1 < all.size(); i += 2) {
    h.left += static_cast<double>(all[i]) * static_cast<double>(all[i]);
    h.right += static_cast<double>(all[i + 1]) * static_cast<double>(all[i + 1]);
    h.top = std::max({h.top, std::abs(all[i]), std::abs(all[i + 1])});
  }
  h.left = std::sqrt(h.left / static_cast<double>(all.size() / 2));
  h.right = std::sqrt(h.right / static_cast<double>(all.size() / 2));
  return h;
}

}  // namespace

TEST_CASE("mixer: a voice sounds at one loudness whatever its file's, and ends once closed") {
  for (const auto& [rate, loud] : {std::pair{24000, 0.3}, {22050, 0.1}, {48000, 0.9}}) {
    CAPTURE(rate);
    Mixer m;
    CHECK(m.silent());
    m.add(7, tone(1.0, rate, loud));
    const Heard h = hear(m, 0.5);
    CHECK(h.left == doctest::Approx(0.1).epsilon(0.03));
    CHECK(h.right == doctest::Approx(h.left));
    auto s = m.states();
    REQUIRE(s.size() == 1);
    CHECK(s[0].voice == 7);
    CHECK(s[0].heard_s == doctest::Approx(0.5).epsilon(0.01));
    CHECK_FALSE(s[0].waits);
    (void)hear(m, 0.6);
    s = m.states();
    REQUIRE(s.size() == 1);
    CHECK(s[0].waits);  // it is still open
    CHECK(s[0].sounds == 1);
    m.close(7);
    (void)hear(m, 0.01);
    s = m.states();
    REQUIRE(s.size() == 1);
    CHECK(s[0].ended);
    CHECK_FALSE(s[0].cut);
    CHECK(s[0].heard_s == doctest::Approx(1.0).epsilon(0.01));
    CHECK(m.states().empty());
    CHECK(m.silent());
  }
}

TEST_CASE("mixer: the sentences of one voice follow each other, with a pause where one is asked for") {
  Mixer m;
  m.add(1, tone(0.3));
  m.add(1, tone(0.3), 200);
  m.close(1);
  CHECK(hear(m, 0.3).left > 0.05);
  CHECK(hear(m, 0.2).left < 0.001);
  CHECK(hear(m, 0.29).left > 0.05);
  (void)hear(m, 0.05);
  const auto s = m.states();
  REQUIRE(s.size() == 1);
  CHECK(s[0].ended);
  CHECK(s[0].sounds == 2);
  CHECK(s[0].heard_s == doctest::Approx(0.6).epsilon(0.01));
}

TEST_CASE("mixer: a stop is quick, clean and final; the others go on") {
  Mixer m;
  m.add(1, tone(2.0));
  m.add(2, tone(2.0));
  (void)hear(m, 0.2);
  m.stop(1);
  m.add(1, tone(1.0));  // too late: it is being stopped
  (void)hear(m, 0.06);
  auto s = m.states();
  REQUIRE(s.size() == 2);
  CHECK(s[0].voice == 1);
  CHECK(s[0].ended);
  CHECK(s[0].cut);
  CHECK(s[0].sounds == 0);
  CHECK(s[0].heard_s == doctest::Approx(0.24).epsilon(0.02));
  CHECK(s[1].voice == 2);
  CHECK_FALSE(s[1].ended);
  m.stop_all();
  (void)hear(m, 0.06);
  CHECK(m.silent());
  m.add(1, tone(0.1));  // the same number may speak again
  CHECK_FALSE(m.silent());
}

TEST_CASE("mixer: a voice comes from where its speaker stands") {
  Ear ear;
  ear.at = {100, 10, 100};
  ear.right = {1, 0, 0};
  CHECK(sides(ear, {100, 10, 110}) == std::array<double, 2>{sides(ear, {100, 10, 90})});
  CHECK(sides(ear, {100, 10, 110})[0] == doctest::Approx(1.0));
  CHECK(sides(ear, {110, 10, 100})[1] > 1.2);
  CHECK(sides(ear, {110, 10, 100})[0] > 0.2);  // never quite gone from the other ear
  CHECK(sides(ear, {110, 10, 100})[0] < 0.5);
  CHECK(sides(ear, {100, 12, 100}) == std::array<double, 2>{1, 1});
  CHECK(loud_at(1) == 1.0);
  CHECK(loud_at(8) == doctest::Approx(0.676).epsilon(0.01));
  CHECK(loud_at(16) == doctest::Approx(0.472).epsilon(0.01));
  CHECK(loud_at(25) == doctest::Approx(0.352).epsilon(0.01));
  CHECK(loud_at(49.9) < 0.01);
  CHECK(loud_at(50) == 0.0);
  CHECK(loud_at(std::nan("")) == 0.0);

  Mixer m;
  m.listen(ear);
  m.add(1, tone(5.0));
  m.place(1, std::array<float, 3>{104, 10, 100});
  const Heard right = hear(m, 0.5);
  CHECK(right.right > 2 * right.left);
  m.place(1, std::array<float, 3>{96, 10, 100});
  (void)hear(m, 0.5);  // it moves over, without a jump
  const Heard left = hear(m, 0.5);
  CHECK(left.left > 2 * left.right);
  m.place(1, std::array<float, 3>{170, 10, 100});
  (void)hear(m, 1.0);
  CHECK(hear(m, 0.2).top < 0.001f);
  m.place(1, std::nullopt);
  (void)hear(m, 1.0);
  CHECK(hear(m, 0.2).left == doctest::Approx(0.1).epsilon(0.03));
  m.volume(0.5);
  (void)hear(m, 1.0);
  CHECK(hear(m, 0.2).left == doctest::Approx(0.05).epsilon(0.03));
}

TEST_CASE("mixer: many at once stay within the range") {
  Mixer m;
  for (std::uint64_t i = 0; i < 30; ++i) m.add(i, tone(0.5));
  CHECK(hear(m, 0.3).top <= 1.0f);
  Sound none;
  none.rate = 24000;
  m.add(99, none);  // nothing in it: it ends as one that has sounded
  m.close(99);
  (void)hear(m, 0.05);
  const auto s = m.states();
  CHECK(std::count_if(s.begin(), s.end(), [](const VoiceState& v) { return v.voice == 99 && v.ended; }) == 1);
}
