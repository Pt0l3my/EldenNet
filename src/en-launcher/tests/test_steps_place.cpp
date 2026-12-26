// The list of steps stands in one place at a time: the game's picture, or the launcher's window (steps_place.hpp).
#include <doctest.h>

#include "en/launcher/steps_place.hpp"

using en::launcher::StepsPlace;
using Seen = StepsPlace::Seen;

TEST_CASE("steps place: the window stands in until the picture has the list") {
  StepsPlace p;
  CHECK(p.window({}, 1000));
  CHECK(p.window({.in_front = false}, 60000));
  CHECK(p.window({}, 120000));  // no GraceUI, or none that draws: the window stays, and nothing is given up
  CHECK_FALSE(p.given_up());
  CHECK_FALSE(p.window({.in_picture = true}, 121000));
}

TEST_CASE("steps place: another program's window in front doesn't bring the launcher's back") {
  StepsPlace p;
  CHECK_FALSE(p.window({.in_picture = true}, 1000));
  CHECK_FALSE(p.window({.in_picture = true, .in_front = false}, 1100));  // a program that takes a picture of the screen
  CHECK_FALSE(p.window({.in_picture = false, .in_front = false}, 1200));  // and the game's frames rest meanwhile
  CHECK_FALSE(p.window({.in_picture = false, .in_front = false}, 600000));
  CHECK_FALSE(p.window({.in_picture = false}, 600100));  // back in front: its frames come again
  CHECK_FALSE(p.window({.in_picture = true}, 600200));
  CHECK_FALSE(p.given_up());
}

TEST_CASE("steps place: neither does a stutter or a loading that holds the frames up") {
  StepsPlace p;
  CHECK_FALSE(p.window({.in_picture = true}, 1000));
  for (std::uint64_t at = 2000; at < 2000 + StepsPlace::kLostMs; at += 500) CHECK_FALSE(p.window({}, at));
  CHECK_FALSE(p.window({.in_picture = true}, 22100));
  CHECK_FALSE(p.window({}, 22200));  // counted from anew
  CHECK_FALSE(p.window({}, 22199 + StepsPlace::kLostMs));
}

TEST_CASE("steps place: a minimised game gives the list to the window, and takes it back") {
  StepsPlace p;
  CHECK_FALSE(p.window({.in_picture = true}, 1000));
  CHECK(p.window({.minimised = true, .in_front = false}, 1100));
  CHECK(p.window({.in_picture = true, .minimised = true, .in_front = false}, 1200));  // a frame of a second ago
  CHECK(p.window({.minimised = true, .in_front = false}, 600000));
  CHECK_FALSE(p.window({}, 600100));  // on the screen again, and its first frame still to come
  CHECK_FALSE(p.window({.in_picture = true}, 601000));
}

TEST_CASE("steps place: what the picture has given up stays the window's, and there is never a second list") {
  StepsPlace p;
  CHECK_FALSE(p.window({.in_picture = true}, 1000));
  CHECK_FALSE(p.window({}, 2000));
  CHECK_FALSE(p.given_up());
  CHECK(p.window({}, 2000 + StepsPlace::kLostMs));
  CHECK(p.given_up());
  CHECK(p.window({.in_picture = true}, 60000));
  CHECK(p.window({.in_picture = true, .in_front = false}, 61000));
}
