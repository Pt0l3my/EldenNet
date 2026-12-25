// The output's thread and its time, with whatever device there is: on a machine without one the time goes on alone. What
// a device plays is heard by nobody here; the packed try-out is where that is checked.
#include <doctest.h>

#include <chrono>
#include <memory>
#include <thread>

#include "en/voice/output.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using namespace std::chrono_literals;
using en::voice::test::tone;

TEST_CASE("output: a voice is played in its own time, with a device or without one") {
  const auto mixer = std::make_shared<Mixer>();
  Output out(mixer);
  CHECK(out.state() == OutputState::Idle);
  for (int again = 0; again < 2; ++again) {
    const auto start = std::chrono::steady_clock::now();
    mixer->add(1, tone(0.5));
    mixer->close(1);
    out.wake();
    bool ended = false;
    double heard = 0;
    while (!ended && std::chrono::steady_clock::now() - start < 10s) {
      std::this_thread::sleep_for(5ms);
      for (const VoiceState& v : mixer->states()) ended = ended || v.ended, heard = v.heard_s;
    }
    REQUIRE(ended);
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
    CHECK(heard == doctest::Approx(0.5).epsilon(0.01));
    CHECK(took.count() > 0.4);
    CHECK(took.count() < 5.0);
  }
  // Without a device it says so after the voice has passed too: a page that tells the player reads it at any time.
  if (out.opened() == 0) CHECK(out.state() == OutputState::NoDevice);
  MESSAGE("opened " << out.opened() << ", refusal " << out.refusal() << ", " << output_state_name(out.state()));
}

TEST_CASE("output: it ends at once, whoever is speaking") {
  const auto mixer = std::make_shared<Mixer>();
  const auto start = std::chrono::steady_clock::now();
  {
    Output out(mixer);
    mixer->add(1, tone(20));
    out.wake();
    std::this_thread::sleep_for(100ms);
  }
  CHECK(std::chrono::steady_clock::now() - start < 3s);
  CHECK_FALSE(mixer->silent());
}
