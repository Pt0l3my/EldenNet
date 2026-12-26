// Voice › Text-to-speech (voice.hpp): its words from the facts, and its one command.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/overlay/space.hpp"
#include "en/overlay/voice.hpp"

using namespace en::overlay;
using nlohmann::json;

namespace {

VoiceFacts good() {
  VoiceFacts f;
  f.on = true;
  f.address = VoiceFacts::Address::Good;
  f.own = 2;
  return f;
}
std::string says(const VoiceFacts& f) { return voice_body(f)["sentence"].get<std::string>(); }

SpaceFacts title() {
  SpaceFacts f;
  f.level = Level::Observing;
  f.gate_open = true;
  return f;
}
json answer(Space& s, const SpaceFacts& f) {
  const json cmd{{"v", 1},  {"t", "cmd"},          {"space", "eldennet"},
                 {"id", 4}, {"name", "voice.try"}, {"args", json::object()}};
  return json::parse(s.command(cmd.dump(), f));
}

}  // namespace

TEST_CASE("voice page: how the voices stand, in one sentence") {
  CHECK(says(VoiceFacts{}) == "Voices are off: characters are read, not heard.");
  VoiceFacts f = good();
  CHECK(says(f) == "2 characters have voices. The others are read.");
  f.own = 1;
  f.everyone = true;
  CHECK(says(f) == "1 character has a voice of their own, the others the voice for everyone.");
  f.own = 0;
  CHECK(says(f) == "Every character has the voice for everyone.");
  f.usual_ms = 640;
  CHECK(says(f) == "Every character has the voice for everyone. A sentence takes about 0.6 s to make.");
  f.usual_ms = 2400;
  CHECK(says(f).find("it may come after them") != std::string::npos);
  f = good();
  f.trouble = VoiceTrouble::NoConnection;
  CHECK(says(f).find("Nothing answers at that address") != std::string::npos);
  f.resting = true;
  CHECK(says(f).rfind("Your speech server failed three times", 0) == 0);
  f = good();
  f.own = 0;
  CHECK(says(f).rfind("Nobody has a voice yet", 0) == 0);
  f.address = VoiceFacts::Address::None;
  CHECK(says(f) == "Voices wait for the address of your speech server.");
  f.address = VoiceFacts::Address::Elsewhere;
  CHECK(says(f).find("in your home network") != std::string::npos);
}

TEST_CASE("voice page: every trouble has words of its own") {
  std::vector<std::string> all;
  for (int i = 1; i <= static_cast<int>(VoiceTrouble::TakesNoSample); ++i) {
    const std::string w = voice_trouble_words(static_cast<VoiceTrouble>(i));
    CAPTURE(i);
    CHECK_FALSE(w.empty());
    CHECK(std::find(all.begin(), all.end(), w) == all.end());
    all.push_back(w);
  }
  CHECK(voice_trouble_words(VoiceTrouble::None).empty());
}

TEST_CASE("voice page: the try and the recordings") {
  VoiceFacts f = good();
  CHECK(voice_body(f)["tried"].empty());
  CHECK(voice_body(f)["names"].empty());
  f.names = 1;
  CHECK(voice_body(f)["names"]["sentence"] == "1 name is said as names.txt has it.");
  f.names = 12;
  CHECK(voice_body(f)["names"]["sentence"] == "12 names are said as names.txt has them.");
  f.tried = VoiceFacts::Try::Running;
  CHECK(voice_body(f)["tried"]["sentence"] == "Your server is making the sentence.");
  f.tried = VoiceFacts::Try::Done;
  f.try_took_ms = 812;
  f.try_length_ms = 4630;
  CHECK(voice_body(f)["tried"]["sentence"] ==
        "Made in 0.8 s, 4.6 s long: you should hear it now. The voice is just one of those there are: Voice samples has a "
        "Try it for each character.");
  f.on = false;  // the try is heard all the same: the page says that play is another matter
  CHECK(voice_body(f)["tried"]["sentence"] ==
        "Made in 0.8 s, 4.6 s long: you should hear it now. The voice is just one of those there are: Voice samples has a "
        "Try it for each character. In play nobody speaks, though: Spoken voices is off.");
  f.on = true;
  f.no_device = true;
  CHECK(voice_body(f)["tried"]["sentence"].get<std::string>().find("no sound device") != std::string::npos);
  f.try_trouble = VoiceTrouble::NeedsSample;
  CHECK(voice_body(f)["tried"]["sentence"] ==
        "This server speaks only from a recording: put one into the folder first.");
  using Is = VoiceFile::Is;
  f.files = {VoiceFile{"wren", "Wren", false, false, Is::Good, 8.4, true},
             VoiceFile{"everyone", "", true, false, Is::TooShort, 1, false},
             VoiceFile{"ferryman", "", false, false, Is::Good, 9, false},
             VoiceFile{"Wren 2", "Wren", false, true, Is::Good, 9, false}};
  const json rows = voice_body(f)["files"]["rows"];
  REQUIRE(rows.size() == 4);
  CHECK(rows[0] == json{{"file", "wren.wav"}, {"whose", "Wren"}, {"state", "8 s, with its words"}});
  CHECK(rows[1] ==
        json{{"file", "everyone.wav"}, {"whose", "Everyone else"}, {"state", "Too short: 3 seconds at least"}});
  CHECK(rows[2]["state"] == "Nobody of this name");
  CHECK(rows[3]["state"] == "Not used: another recording is theirs");
}

namespace {
std::optional<Folder> asked(Space& s) {
  const std::optional<FolderAsk> ask = s.take_folder();
  if (!ask) return std::nullopt;
  CHECK(ask->person.empty());
  return ask->which;
}
}  // namespace

TEST_CASE("voice.folder: the recordings' folder through the DLL, one folder at a time with the logs'") {
  Space s;
  const SpaceFacts f = title();
  const auto press = [&](const char* name, std::uint64_t reply) {
    json c{{"v", 1}, {"t", "cmd"}, {"space", kSpaceId}, {"id", 5}, {"name", name}, {"args", json::object()}};
    return s.command(c.dump(), f, reply);
  };
  CHECK(press("voice.folder", 7).empty());  // answered once the DLL has done it
  CHECK(json::parse(press("logs.open", 8))["error"] == "busy");
  CHECK(asked(s) == Folder::Voices);
  CHECK_FALSE(s.take_folder());
  s.folder_opened(true);
  auto answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(json::parse(answers[0].second)["detail"].get<std::string>().find("recording") != std::string::npos);
  CHECK(press("voice.folder", 9).empty());
  CHECK(asked(s) == Folder::Voices);
  s.folder_opened(false);
  answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(json::parse(answers[0].second)["detail"] == "The folder didn't open. It is %APPDATA%\\EldenNet\\voices.");
}

TEST_CASE("voice.try: only to a server that may be used, while calls may go out, and one at a time") {
  Space s;
  SpaceFacts f = title();
  CHECK(answer(s, f)["error"] == "not_now");
  VoiceFacts v = good();
  v.on = false;  // the switch may be off
  f.voice = &v;
  CHECK(answer(s, f)["ok"] == true);
  const auto taken = s.take_voice_try();
  REQUIRE(taken.has_value());
  CHECK(taken->as.empty());  // as nobody
  CHECK(taken->say.empty());
  CHECK_FALSE(s.take_voice_try().has_value());
  v.tried = VoiceFacts::Try::Running;
  CHECK(answer(s, f)["error"] == "busy");
  v.tried = VoiceFacts::Try::None;
  v.address = VoiceFacts::Address::Elsewhere;
  CHECK(answer(s, f)["detail"].get<std::string>().find("home network") != std::string::npos);
  v.address = VoiceFacts::Address::Good;
  f.ai_paused = true;
  CHECK(answer(s, f)["error"] == "not_now");
  f.ai_paused = false;
  f.gate_open = false;
  CHECK(answer(s, f)["error"] == "not_now");
  f.gate_open = true;
  f.level = Level::Inactive;
  CHECK(answer(s, f)["error"] == "not_now");
  CHECK_FALSE(s.take_voice_try().has_value());
}
