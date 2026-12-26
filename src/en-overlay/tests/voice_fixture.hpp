#pragma once
// Voice › Text-to-speech's invented facts for the fixture states (tests/pages/<state>/topics.json): off and empty at the
// title, two recordings and a server that keeps up in the world, and one that nothing answers at in the others.
#include <string_view>

#include "en/overlay/voice.hpp"

namespace en::overlay::test {

inline const VoiceFacts* voice_fixture(std::string_view state) {
  static const VoiceFacts off;
  static const VoiceFacts spoken = [] {
    VoiceFacts f;
    f.on = true;
    f.address = VoiceFacts::Address::Good;
    f.own = 1;
    f.everyone = true;
    f.made = 14;
    f.usual_ms = 640;
    f.tried = VoiceFacts::Try::Done;
    f.try_took_ms = 910;
    f.try_length_ms = 4200;
    VoiceFile own;
    own.name = "lantern_keeper";
    own.whose = "Lantern-Keeper";
    own.seconds = 8.4;
    own.words = true;
    VoiceFile all;
    all.name = "everyone";
    all.everyone = true;
    all.seconds = 9.1;
    VoiceFile no_one;
    no_one.name = "old take";
    no_one.is = VoiceFile::Is::TooShort;
    no_one.seconds = 1.2;
    f.files = {own, all, no_one};
    f.names = 3;
    return f;
  }();
  static const VoiceFacts silent = [] {
    VoiceFacts f;
    f.on = true;
    f.address = VoiceFacts::Address::Good;
    f.everyone = true;
    f.tried = VoiceFacts::Try::Done;
    f.try_trouble = VoiceTrouble::NoConnection;
    return f;
  }();
  return state == "world" ? &spoken : state == "multiplayer" ? &silent : &off;
}

}  // namespace en::overlay::test
