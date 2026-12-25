#pragma once
// Voice › Voice samples' invented facts for the fixture states (tests/pages/<state>/topics.json): not read yet at the
// title, everyone's in the world with one person's open, and none to be had in the others. Every word is ours.
#include <string_view>

#include "en/overlay/samples.hpp"

namespace en::overlay::test {

inline SampleFacts samples_world() {
  using Choice = SampleFacts::Choice;
  SampleFacts f;
  f.reader = SampleFacts::Reader::Here;
  f.server = true;
  f.people = {{"ferry_warden", "Ferry-Warden", true, 0, 212, 8'100, Choice::EldenNet, true, false},
              {"lantern_keeper", "Lantern-Keeper", true, 0, 46, 5'400, Choice::Player, true, false},
              {"weir_ghost", "Weir-Ghost", true, 0, 18, 7'700, Choice::EldenNet, true, true},
              {"mute_miller", "Mute Miller", true, 0, 0, 0, Choice::None, false, false},
              {"toll_boy", "Toll-Boy", true, 0, 3, 0, Choice::None, false, false},
              {"speaker-70", "Bellwether", false, 70, 31, 0, Choice::None, false, false},
              {"speaker-71", "", false, 71, 1, 0, Choice::None, false, false}};
  f.open = "lantern_keeper";
  f.lines_there = true;
  f.lines = {{301, 0, 1'900, false, "Mind the step."},
             {302, 0, 8'300, false, "I have kept this light for thirty winters, and not one of them was as long as this."},
             {303, 0, 5'400, true, "You came by the river road. Nobody comes by the river road."},
             {304, 0, 31'500, false, ""}};
  f.change = 5;
  return f;
}

inline const SampleFacts* samples_fixture(std::string_view state) {
  static const SampleFacts title = [] {
    SampleFacts f;
    f.server = false;
    return f;
  }();
  static const SampleFacts world = samples_world();
  static const SampleFacts none = [] {
    SampleFacts f;
    f.reader = SampleFacts::Reader::None;
    f.server = true;
    return f;
  }();
  return state == "world" ? &world : state == "multiplayer" ? &none : &title;
}

}  // namespace en::overlay::test
