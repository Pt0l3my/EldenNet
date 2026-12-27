#pragma once
// Voice › Voice samples' invented facts for the fixture states (tests/pages/<state>/topics.json): not read yet at the
// title; everyone's in the world, with one person's open and two custom voices among them; and none to be had in the
// others. Every word is ours.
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
  f.people[1].picked = true;
  f.people[1].also = {"Oswin", "keeper of the lantern"};
  f.people[2].also = {"Ansel"};
  f.open = "lantern_keeper";
  f.lines_there = true;
  f.lines = {{301, 0, 1'900, false, "Mind the step."},
             {302, 0, 8'300, false, "I have kept this light for thirty winters, and not one of them was as long as this."},
             {303, 0, 5'400, true, "You came by the river road. Nobody comes by the river road."},
             {304, 0, 31'500, false, ""}};
  f.change = 5;
  return f;
}

// Two custom voices, the Lantern-Keeper speaking with the second, the first chosen for the Toll-Boy and off; and the
// player with no voice yet.
inline SampleFacts files_world() {
  SampleFacts f = samples_world();
  SampleFacts::Person you;
  you.id = "you", you.name = "You", you.ours = true;
  f.people.insert(f.people.begin(), you);
  SampleFacts::Person& keeper = f.people[2];
  keeper.choice = SampleFacts::Choice::File;
  keeper.file = 2;
  keeper.use_ms = 7'900;
  f.people[5].file = 1;
  f.files = {{1, "Harbour master", 21'000, 0, 6'000, 0, 2, "", false},
             {2, "Old Marrec", 60'000, 12'300, 20'200, 1, 4, "Come in out of the rain.", false}};
  return f;
}

inline const SampleFacts* samples_fixture(std::string_view state) {
  static const SampleFacts title = [] {
    SampleFacts f;
    f.server = false;
    return f;
  }();
  static const SampleFacts world = files_world();
  static const SampleFacts none = [] {
    SampleFacts f;
    f.reader = SampleFacts::Reader::None;
    f.server = true;
    return f;
  }();
  return state == "world" ? &world : state == "multiplayer" ? &none : &title;
}

}  // namespace en::overlay::test
