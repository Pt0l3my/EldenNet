// Voice › Voice samples and Custom voice samples (samples.hpp): the list, one person's voice, the player's own voices,
// and what their buttons do.
#include <doctest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "en/overlay/samples.hpp"
#include "en/overlay/space.hpp"
#include "samples_fixture.hpp"

using namespace en::overlay;
using en::overlay::test::files_world;
using en::overlay::test::samples_world;
using nlohmann::json;

namespace {

SpaceFacts facts(const SampleFacts& s) {
  static const VoiceFacts voice = [] {
    VoiceFacts v;
    v.on = true;
    v.address = VoiceFacts::Address::Good;
    return v;
  }();
  SpaceFacts f;
  f.level = Level::Observing;
  f.gate_open = true;
  f.voice = &voice;
  f.samples = &s;
  return f;
}
json press(Space& s, const SpaceFacts& f, std::string_view name, const json& args = json::object()) {
  const json cmd{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 4}, {"name", name}, {"args", args}};
  return json::parse(s.command(cmd.dump(), f));
}
SampleRequest of(SampleRequest::What what, std::string person, std::uint32_t voice = 0, std::uint32_t which = 0) {
  SampleRequest r;
  r.what = what, r.person = std::move(person), r.voice = voice, r.which = which;
  return r;
}
std::string watch(std::string_view topic) {
  return json{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"topic", topic}}.dump();
}
std::vector<json> frames_of(Space& s, const SpaceFacts& f, std::uint64_t now, std::string_view topic) {
  std::vector<json> out;
  std::vector<std::string> frames;
  s.collect(f, now, frames);
  for (const std::string& frame : frames) {
    if (json j = json::parse(frame); j["topic"].get<std::string>() == topic) out.push_back(std::move(j));
  }
  return out;
}

}  // namespace

TEST_CASE("samples page: everyone with a recording, those the player chose for first") {
  const json b = samples_people_body(samples_world());
  std::vector<std::string> rows;
  for (const json& r : b["rows"]) {
    rows.push_back(r["name"].get<std::string>() + " | " + r["count"].get<std::string>() + " | " +
                   r["group"].get<std::string>());
  }
  CHECK(rows == std::vector<std::string>{"Weir-Ghost | 18 recordings | With a custom voice",
                                         "Lantern-Keeper | 46 recordings · 5.4 s in use | Chosen by you",
                                         "Ferry-Warden | 212 recordings · 8.1 s in use | Chosen by EldenNet",
                                         "Toll-Boy | 3 recordings | Chosen by EldenNet",
                                         "Mute Miller | None | No recording in your game",
                                         "Bellwether | 31 recordings | Not among those who talk with you",
                                         "Somebody unnamed (71) | 1 recording | Not among those who talk with you"});
  CHECK(samples_people_body(SampleFacts{})["rows"].empty());
  // Before the list has been read, or where it can't be, nobody is said to have none; they stand there all the same, for
  // a custom voice needs no recording of the game's.
  for (const auto reader : {SampleFacts::Reader::Waiting, SampleFacts::Reader::Reading, SampleFacts::Reader::None}) {
    SampleFacts unread = samples_world();
    unread.reader = reader;
    const json listed = samples_people_body(unread);
    const auto miller = std::find_if(listed["rows"].begin(), listed["rows"].end(),
                                     [](const json& r) { return r["name"] == "Mute Miller"; });
    REQUIRE(miller != listed["rows"].end());
    CHECK((*miller)["count"] == "Not read yet");
    CHECK((*miller)["group"] == "Recordings not read yet");
    unread.open = "mute_miller";
    CHECK(samples_person_body(unread, "mute_miller")["sentence"] ==
          "Your game's recordings haven't been read yet. A custom voice makes them heard without them.");
  }
}

TEST_CASE("samples page: one person's recordings with their words and length, the one in use marked") {
  SampleFacts f = samples_world();
  const json b = samples_person_body(f, "lantern_keeper");
  CHECK(b["sentence"] == "Their answers are made with the voice of the recording in use.");
  REQUIRE(b["now"]["rows"].size() == 1);
  CHECK(b["now"]["rows"][0] == json{{"id", "lantern_keeper"},
                                    {"words", "You came by the river road. Nobody comes by the river road."},
                                    {"length", "5.4 s"},
                                    {"by", "You"},
                                    {"back", "lantern_keeper"}});
  const json& rows = b["samples"]["rows"];
  REQUIRE(rows.size() == 4);
  CHECK(rows[0]["id"] == "lantern_keeper.301.0");
  CHECK_FALSE(rows[0].contains("mark"));
  CHECK(rows[2]["mark"] == "In use");
  CHECK(rows[2]["tone"] == "gold");
  CHECK(rows[2]["at"] == 2);
  // Use is there only where it does something: not on the one in use, nor on one too short or too long.
  CHECK_FALSE(rows[0].contains("use"));
  CHECK(rows[1]["use"] == rows[1]["id"]);
  CHECK_FALSE(rows[2].contains("use"));
  CHECK_FALSE(rows[3].contains("use"));
  CHECK(rows[3]["words"] == "(Its words aren't known)");
  // Nobody else's are told, and theirs not before they have been read.
  CHECK(samples_person_body(f, "ferry_warden").empty());
  CHECK(samples_person_body(f, "nobody").empty());
  f.lines_there = false;
  CHECK(samples_person_body(f, "lantern_keeper").empty());

  f = samples_world();
  const auto says = [&] { return samples_person_body(f, f.open)["sentence"].get<std::string>(); };
  f.people[1].unsure = true;
  CHECK(says() ==
        "Their answers are made with the voice of the recording in use. EldenNet isn't sure that all of these are "
        "theirs. Listen, and choose another if the voice is wrong.");
  f.people[1].unsure = false;
  f.people[1].ready = false;
  CHECK(says() == "It is being taken out of your game.");
  f.people[1].choice = SampleFacts::Choice::EldenNet, f.people[1].picked = false;
  f.server = false;
  CHECK(says() == "It is taken out of your game once you give a speech server.");
  // What EldenNet chose has nothing to go back to.
  CHECK_FALSE(samples_person_body(f, "lantern_keeper")["now"]["rows"][0].contains("back"));
  f.lines[2].in_use = false;
  CHECK(says().rfind("None of these is longer than 3 seconds and shorter than 10", 0) == 0);
  f.on = false;
  CHECK(says().rfind("Voices from your game are off", 0) == 0);
  f.people[1].own_file = true;
  CHECK(says().rfind("Your own file in the recordings' folder goes before the recordings", 0) == 0);
  f = samples_world();
  f.open = "mute_miller";
  f.lines.clear();
  CHECK(says() ==
        "Your game holds no recording of theirs. A custom voice makes them heard.");
  f = samples_world();
  f.open = "speaker-70";
  CHECK(says() == "You can listen to them. EldenNet doesn't speak for Bellwether.");
}

TEST_CASE("samples page: a recording's id names its person too, whatever is in their name") {
  CHECK(sample_id("a.b", 12, 3) == "a.b.12.3");
  CHECK(read_sample_id("a.b.12.3") == of(SampleRequest::What::Hear, "a.b", 12, 3));
  for (const char* bad : {"", "a", "a.1", ".1.2", "a..2", "a.1.", "a.x.2", "a.1.-2", "a.1.99999999999"}) {
    CAPTURE(bad);
    CHECK_FALSE(read_sample_id(bad).has_value());
  }
}

TEST_CASE("samples page: Hear, Use, Back and Look again reach the DLL, and what can't be done is said") {
  Space s;
  REQUIRE(s.valid());
  SampleFacts f = samples_world();
  using What = SampleRequest::What;
  CHECK(press(s, facts(f), "voice.hear", {{"id", "lantern_keeper.301.0"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.use", {{"use", "lantern_keeper.302.0"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.back", {{"back", "lantern_keeper"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.again")["ok"] == true);
  CHECK(s.take_sample_requests() == std::vector<SampleRequest>{of(What::Hear, "lantern_keeper", 301),
                                                               of(What::Use, "lantern_keeper", 302),
                                                               of(What::Back, "lantern_keeper"),
                                                               of(What::Again, "")});
  CHECK(s.take_sample_requests().empty());

  const auto refused = [&](std::string_view name, const json& args) {
    const json r = press(s, facts(f), name, args);
    CHECK_FALSE(r.contains("ok"));
    return r.value("detail", std::string());
  };
  CHECK(refused("voice.use", {{"use", "lantern_keeper.301.0"}}) == "Too short to speak from: 3 seconds at least.");
  CHECK(refused("voice.use", {{"use", "lantern_keeper.304.0"}}) == "Too long to speak from: 30 seconds at most.");
  CHECK(refused("voice.hear", {{"id", "lantern_keeper.999.0"}}) == "This recording isn't there any more.");
  CHECK(refused("voice.hear", {{"id", "ferry_warden.301.0"}}) == "Their recordings are still being read.");
  (void)refused("voice.hear", {{"id", 7}});
  (void)refused("voice.use", json::object());
  f.hearing = true;
  CHECK(refused("voice.hear", {{"id", "lantern_keeper.302.0"}}) ==
        "The last one is still being read.");
  f.open = "speaker-70";
  CHECK(refused("voice.use", {{"use", "speaker-70.302.0"}}) == "EldenNet doesn't speak for them.");
  f.reader = SampleFacts::Reader::Reading;
  CHECK(refused("voice.again", json::object()) == "They are being read already.");
  SpaceFacts early = facts(f);
  early.samples = nullptr;
  CHECK(press(s, early, "voice.again")["detail"] == "EldenNet is still starting.");
  CHECK(s.take_sample_requests().empty());
}

TEST_CASE("samples page: a person's recordings are published while they are looked at, and again when they change") {
  Space s;
  SampleFacts f = samples_world();
  constexpr std::string_view kTopic = "voice.person/lantern_keeper";
  CHECK(s.sample_person().empty());
  CHECK_FALSE(s.samples_shown());
  s.watched(watch(kTopic));
  CHECK(s.sample_person() == "lantern_keeper");
  CHECK(s.samples_shown());
  f.lines_there = false;
  CHECK(frames_of(s, facts(f), 1'000, kTopic).empty());  // nothing before they have been read
  f.lines_there = true;
  ++f.change;
  const auto first = frames_of(s, facts(f), 1'100, kTopic);
  REQUIRE(first.size() == 1);
  CHECK(first[0]["body"]["samples"]["rows"].size() == 4);
  CHECK(frames_of(s, facts(f), 2'000, kTopic).empty());
  f.lines[2].in_use = false;
  CHECK(frames_of(s, facts(f), 3'000, kTopic).empty());  // no change is told
  ++f.change;
  const auto again = frames_of(s, facts(f), 4'000, kTopic);
  REQUIRE(again.size() == 1);
  CHECK(again[0]["body"]["now"]["rows"].empty());
  s.unwatched(watch(kTopic));
  CHECK(s.sample_person().empty());
}

TEST_CASE("samples page: the custom voices' folder is opened by its button, and what came of a file in it is told") {
  Space s;
  SampleFacts f = files_world();
  const auto row = [&] { return voice_custom_body(f)["folder"]["rows"][0]; };
  CHECK(row()["id"] == "custom");
  CHECK(row()["words"] == "Sound files you put into this folder are taken while this page is open.");
  f.from_folder = file_end_words({FileEnd::Kept, "Old Marrec 2", 8'000});
  CHECK(row()["words"] == "From the folder: Added as “Old Marrec 2”.");
  f.from_folder.clear();
  CHECK(press(s, facts(f), "voice.folder", {{"id", "lantern_keeper"}})["error"] == "invalid_value");
  CHECK(press(s, facts(f), "voice.folder", {{"id", "..\\\\logs"}})["error"] == "invalid_value");
  CHECK(press(s, facts(f), "voice.folder", {{"id", 7}})["error"] == "invalid_value");
  CHECK_FALSE(s.take_folder());
  const json c{{"v", 1}, {"t", "cmd"}, {"space", kSpaceId}, {"id", 5}, {"name", "voice.folder"},
               {"args", {{"id", "custom"}}}};
  CHECK(s.command(c.dump(), facts(f), 9).empty());
  const std::optional<FolderAsk> ask = s.take_folder();
  REQUIRE(ask);
  CHECK(ask->which == Folder::Voices);
  CHECK(ask->custom);
  s.folder_opened(true);
  auto told = s.take_answers();
  REQUIRE(told.size() == 1);
  CHECK(json::parse(told[0].second)["detail"] ==
        "Opened on this PC. A WAV, MP3, OGG, XWM or FUZ file put there is taken while this page is open.");
  CHECK(s.command(c.dump(), facts(f), 10).empty());
  s.folder_opened(false);
  told = s.take_answers();
  REQUIRE(told.size() == 1);
  CHECK(json::parse(told[0].second)["detail"] ==
        "The folder didn't open. It is %APPDATA%\\EldenNet\\voices\\custom.");
}

TEST_CASE("samples page: Text-to-speech says how the game's recordings stand") {
  SampleFacts f = samples_world();
  CHECK(samples_words(f) ==
        "4 of those who talk with you have a voice in your game, 3 of them taken out so far. "
        "Voice samples shows them all.");
  f.people[4].ready = true;
  CHECK(samples_words(f) == "4 of those who talk with you have a voice in your game. Voice samples shows them all.");
  Space s;
  json b = s.body("voice", facts(f));
  CHECK(b["game"]["sentence"] == samples_words(f));
  f.reader = SampleFacts::Reader::Reading;
  b = s.body("voice", facts(f));
  CHECK(b["sentence"] == "Nobody has a voice yet.");
  CHECK(b["game"]["sentence"].get<std::string>().find("are being read") != std::string::npos);
  f.reader = SampleFacts::Reader::None;
  CHECK(s.body("voice", facts(f))["sentence"].get<std::string>().find("put a recording into the folder") !=
        std::string::npos);
  f.on = false;
  CHECK(samples_words(f).rfind("Off: ", 0) == 0);
  f = SampleFacts{};
  CHECK(samples_words(f) == "Your game's recordings wait for a speech server.");
}

TEST_CASE("samples page: Try it has a sentence said in one character's voice, and its page alone says how it went") {
  Space s;
  REQUIRE(s.valid());
  SampleFacts f = samples_world();
  VoiceFacts v;
  v.on = true;
  v.address = VoiceFacts::Address::Good;
  const auto now = [&] {
    SpaceFacts all = facts(f);
    all.voice = &v;
    return all;
  };
  const json mine{{"id", "lantern_keeper"}};
  CHECK(press(s, now(), "voice.try", mine)["ok"] == true);
  auto taken = s.take_voice_try();
  REQUIRE(taken.has_value());
  CHECK(taken->as == "lantern_keeper");
  CHECK(taken->say.empty());  // our sentence
  CHECK_FALSE(s.take_voice_try().has_value());
  CHECK(press(s, now(), "voice.try", {{"id", "lantern_keeper"}, {"words", "Harrow's ford"}})["ok"] == true);
  taken = s.take_voice_try();
  REQUIRE(taken.has_value());
  CHECK(taken->as == "lantern_keeper");
  CHECK(taken->say == "Harrow's ford");

  const auto refused = [&](const json& args) {
    const json r = press(s, now(), "voice.try", args);
    CHECK_FALSE(r.contains("ok"));
    return r.value("detail", std::string());
  };
  CHECK(refused({{"id", "speaker-70"}}) == "EldenNet doesn't speak for them.");
  CHECK(refused({{"id", "nobody"}}) == "EldenNet doesn't speak for them.");
  CHECK(refused({{"id", "mute_miller"}}) == "They have no recording to speak from yet.");
  CHECK(refused({{"id", "lantern_keeper"}, {"words", " \t"}}) == "Write what they should say first.");
  (void)refused({{"id", "lantern_keeper"}, {"words", 7}});
  (void)refused({{"id", "lantern_keeper"}, {"words", std::string(kVoiceTryMax + 1, 'a')}});
  CHECK_FALSE(s.take_voice_try().has_value());
  (void)refused({{"id", 7}});
  (void)refused({{"id", ""}});
  const auto keeper =
      std::find_if(f.people.begin(), f.people.end(), [](const auto& p) { return p.id == "lantern_keeper"; });
  REQUIRE(keeper != f.people.end());
  keeper->ready = false;
  CHECK(refused(mine) == "It is still being taken out of your game.");
  f.on = false;
  CHECK(refused(mine) == "Voices from your game are off, under Text-to-speech.");
  keeper->own_file = true;  // then neither matters
  CHECK(press(s, now(), "voice.try", mine)["ok"] == true);
  CHECK(s.take_voice_try().has_value());

  f = samples_world();
  const auto tried = [&](const char* person) { return s.body(std::string("voice.person/") + person, now())["tried"]; };
  constexpr const char* kBefore = "Try it has your speech server say a sentence in this voice.";
  CHECK(tried("lantern_keeper")["sentence"] == kBefore);
  v.tried = VoiceFacts::Try::Running;
  v.tried_as = "lantern_keeper";
  CHECK(tried("lantern_keeper")["sentence"] == "Your server is making the sentence.");
  CHECK(voice_body(v)["tried"].empty());  // Text-to-speech's own try is another
  v.tried = VoiceFacts::Try::Done;
  v.try_took_ms = 1600;
  v.try_length_ms = 3100;
  CHECK(tried("lantern_keeper")["sentence"] == "Made in 1.6 s, 3.1 s long: you should hear it now.");
  v.tried_as = "ferry_warden";
  CHECK(tried("lantern_keeper")["sentence"] == kBefore);
}

TEST_CASE("samples page: a file's id and another's voice name their person too") {
  using What = SampleRequest::What;
  CHECK(voice_file_id(12) == "file.12");
  CHECK(voice_file_id(12, "fia") == "fia.file.12");
  const auto whole = read_sample_id("file.12");
  REQUIRE(whole);
  CHECK(whole->person.empty());
  CHECK(whole->file == 12);
  CHECK(voice_like_id("you", "fia") == "you.like.fia");
  const auto file = read_sample_id("fia.file.12");
  REQUIRE(file);
  CHECK(file->person == "fia");
  CHECK(file->file == 12);
  CHECK(file->voice == 0);
  const auto like = read_sample_id("you.like.fia");
  REQUIRE(like);
  CHECK(like->what == What::Like);
  CHECK(like->person == "you");
  CHECK(like->text == "fia");
  for (const char* bad :
       {"fia.file.", "fia.file.0", "fia.file.x", "fia.file.1.2", ".file.1", "file.", "file.0", "file.x", "you.like.",
        ".like.fia"}) {
    CAPTURE(bad);
    CHECK_FALSE(read_sample_id(bad).has_value());
  }
}

namespace {

std::vector<std::string> rows_of(const json& table, std::initializer_list<const char*> keys) {
  std::vector<std::string> out;
  for (const json& r : table["rows"]) {
    std::string line;
    for (const char* k : keys) line += (line.empty() ? "" : " | ") + r.value(k, std::string("-"));
    out.push_back(std::move(line));
  }
  return out;
}

}  // namespace

TEST_CASE("samples page: the player stands first, and a custom voice is named beside whoever speaks with it") {
  SampleFacts f = files_world();
  auto rows = rows_of(samples_people_body(f), {"name", "count", "group"});
  REQUIRE(rows.size() == 8);
  CHECK(rows[0] == "You | No voice chosen | Yourself");
  CHECK(rows[1] == "Lantern-Keeper | 46 recordings · “Old Marrec” | With a custom voice");
  CHECK(rows[4] == "Toll-Boy | 3 recordings | Chosen by EldenNet");  // theirs is off
  std::ranges::find(f.people, "lantern_keeper", &SampleFacts::Person::id)->unread = true;
  rows = rows_of(samples_people_body(f), {"count"});
  CHECK(rows[1].starts_with("46 recordings · “Old Marrec” can't be read"));
}

TEST_CASE("samples page: a name not told yet is there for the search alone (O278)") {
  const SampleFacts f = files_world();
  const json list = samples_people_body(f), custom = voice_custom_body(f)["files"];
  CHECK(list["rows"][1]["name"] == "Lantern-Keeper");
  CHECK(list["rows"][1]["also"] == json::array({"Oswin", "keeper of the lantern"}));
  CHECK_FALSE(list["rows"][0].contains("also"));  // the player
  CHECK(custom["rows"][1]["used"] == "Lantern-Keeper");
  CHECK(custom["rows"][1]["also"] == json::array({"Oswin", "keeper of the lantern"}));
  CHECK_FALSE(custom["rows"][0].contains("also"));
  for (const json* t : {&list, &custom}) {
    for (const json& c : (*t)["columns"]) CHECK(c["id"] != "also");
    for (const json& r : (*t)["rows"]) {
      for (const auto& [key, value] : r.items()) {
        if (key != "also") CHECK(value.dump().find("Oswin") == std::string::npos);
      }
    }
  }
}

TEST_CASE("samples page: the custom voices in one place, with whoever speaks with each") {
  SampleFacts f = files_world();
  json b = voice_custom_body(f);
  CHECK(rows_of(b["files"], {"id", "name", "used", "stretch", "length", "part", "mark"}) ==
        std::vector<std::string>{
            "file.1 | Harbour master | Toll-Boy (off) | 0:00 to 0:06 | 0:21 | file.1 | -",
            "file.2 | Old Marrec | Lantern-Keeper | 0:12 to 0:20 | 1:00 | file.2 | -"});
  // Another part only where there is one, and what can't be read says so.
  f.files[0].parts = 1, f.files[0].unread = true;
  for (SampleFacts::Person& p : f.people) p.file = p.ours ? 2 : 0;
  b = voice_custom_body(f);
  CHECK(rows_of(b["files"], {"used", "part", "mark"}) ==
        std::vector<std::string>{"Nobody yet | - | Can't be read",
                                 "Lantern-Keeper, You (off), Ferry-Warden (off) and 3 more | file.2 | -"});
  // At the most there may be, the folder's line says why none is taken any more.
  while (f.files.size() < kFilesMost) f.files.push_back(f.files.back());
  CHECK(voice_custom_body(f)["folder"]["rows"][0]["words"] ==
        "200 voices are the most EldenNet keeps. Remove one first.");
  CHECK(voice_custom_body(SampleFacts{})["files"]["rows"].empty());
}

TEST_CASE("samples page: the window to choose from has every custom voice, with a word on each") {
  SampleFacts f = files_world();
  const json b = voice_library_body(f);
  REQUIRE(b["choices"].size() == 2);
  CHECK(b["choices"][0] ==
        json{{"value", "file.1"}, {"label", "Harbour master"}, {"note", "0:21 · Toll-Boy (off)"}});
  CHECK(b["choices"][1]["note"] == "1:00 · Lantern-Keeper");
  f.files[1].unread = true;
  for (SampleFacts::Person& p : f.people) p.name = std::string(60, 'N');
  CHECK(voice_library_body(f)["choices"][1]["note"].get<std::string>().size() <= 120);
  CHECK(voice_library_body(f)["choices"][1]["note"].get<std::string>().find("can't be read") != std::string::npos);
  const json none = voice_library_body(SampleFacts{});
  CHECK(none["choices"].empty());
  CHECK(none["empty"] == "No custom voice yet. Add one under Voice › Custom voice samples.");
}

TEST_CASE("samples page: a custom voice is the only one in use while it is on") {
  SampleFacts f = files_world();
  const auto keeper = std::ranges::find(f.people, "lantern_keeper", &SampleFacts::Person::id);
  json b = samples_person_body(f, "lantern_keeper");
  CHECK(b["sentence"] == "Their answers are made with this custom voice.");
  CHECK(rows_of(b["now"], {"id", "words", "length", "by", "back"}) ==
        std::vector<std::string>{
            "lantern_keeper | Old Marrec: Come in out of the rain. | 7.9 s | You | lantern_keeper"});
  // The game's recording that spoke before it is marked no more, and can be chosen again.
  REQUIRE(b["samples"]["rows"].size() == 4);
  CHECK_FALSE(b["samples"]["rows"][2].contains("mark"));
  CHECK(b["samples"]["rows"][2]["use"] == "lantern_keeper.303.0");
  CHECK(rows_of(b["custom"], {"id", "name", "length", "on", "mark"}) ==
        std::vector<std::string>{"lantern_keeper.file.2 | Old Marrec | 1:00 | On | -"});
  CHECK(b["file"] == "file.2");
  CHECK(rows_of(b["part"], {"part", "stretch", "which"}) == std::vector<std::string>{"file.2 | 0:12 to 0:20 | 2 of 4"});
  CHECK(b["says"]["sentence"] == "0:12 to 0:20: Come in out of the rain.");
  CHECK_FALSE(b.contains("others"));
  keeper->ready = false;
  CHECK(samples_person_body(f, "lantern_keeper")["sentence"] == "The custom voice is being read.");
  CHECK(sample_try_refusal(f, f.open) == "The custom voice is still being read.");

  // Turned off, it stays beside, and the recording speaks again.
  keeper->choice = SampleFacts::Choice::Player, keeper->ready = true;
  b = samples_person_body(f, "lantern_keeper");
  CHECK(rows_of(b["custom"], {"name", "on"}) == std::vector<std::string>{"Old Marrec | Off"});
  CHECK(b["file"] == "file.2");
  REQUIRE(b["now"]["rows"].size() == 1);
  CHECK(b["now"]["rows"][0]["length"] == "5.4 s");
  CHECK(b["samples"]["rows"][2]["mark"] == "In use");

  // One that is there and can't be read says so, and leaves them as they are without it.
  keeper->choice = SampleFacts::Choice::File, keeper->unread = f.files[1].unread = true;
  b = samples_person_body(f, f.open);
  CHECK(b["sentence"] ==
        "The custom voice can't be read just now, so they speak as without it. Turn it off and on again to try once more.");
  CHECK(b["custom"]["rows"][0]["mark"] == "Can't be read");
  REQUIRE(b["now"]["rows"].size() == 1);
  CHECK(b["now"]["rows"][0]["length"] == "5.4 s");
  CHECK(sample_try_refusal(f, f.open).empty());

  // With one part there is no other, and with none given neither part nor words.
  f = files_world();
  f.files[1].parts = 1, f.files[1].words.clear();
  b = samples_person_body(f, f.open);
  CHECK_FALSE(b.contains("part"));
  CHECK(b["says"]["sentence"] == "0:12 to 0:20: not written yet.");
  f = samples_world();
  b = samples_person_body(f, f.open);
  CHECK(b["custom"]["rows"].empty());
  CHECK(b["file"] == "");
  CHECK_FALSE(b.contains("part"));
  CHECK_FALSE(b.contains("says"));
  // Nobody EldenNet doesn't speak for can be given one.
  f.open = "speaker-70";
  b = samples_person_body(f, "speaker-70");
  CHECK_FALSE(b.contains("custom"));
  CHECK_FALSE(b["samples"]["rows"][1].contains("use"));
}

TEST_CASE("samples page: the player's own voice is a custom one, or that of anybody who has one") {
  SampleFacts f = files_world();
  f.open = "you", f.lines.clear();
  json b = samples_person_body(f, "you");
  CHECK(b["sentence"] ==
        "Your lines aren't spoken. Choose a custom voice, or take another's, and they will be.");
  CHECK_FALSE(b.contains("samples"));
  CHECK_FALSE(b.contains("part"));
  CHECK(b["custom"]["rows"].empty());
  CHECK(b["now"]["rows"].empty());
  CHECK(b["tried"].empty());  // no voice to try, so no section How it sounds
  CHECK(rows_of(b["others"], {"id", "name", "mark", "use"}) ==
        std::vector<std::string>{"you.like.ferry_warden | Ferry-Warden | - | you.like.ferry_warden",
                                 "you.like.lantern_keeper | Lantern-Keeper | - | you.like.lantern_keeper",
                                 "you.like.weir_ghost | Weir-Ghost | - | you.like.weir_ghost"});
  CHECK(sample_try_refusal(f, "you") == "You have no voice yet: choose a custom voice, or take another's.");
  f.people[0].choice = SampleFacts::Choice::Other;
  f.people[0].other = "weir_ghost";
  b = samples_person_body(f, "you");
  CHECK(b["sentence"] == "Your lines are spoken with this voice.");
  CHECK(b["tried"]["sentence"] == "Try it has your speech server say a sentence in this voice.");
  CHECK(rows_of(b["now"], {"id", "words", "by", "back"}) ==
        std::vector<std::string>{"you | The voice of Weir-Ghost | You | you"});
  CHECK(rows_of(b["others"], {"name", "mark", "use"})[2] == "Weir-Ghost | In use | -");
  CHECK(rows_of(samples_people_body(f), {"count"})[0] == "The voice of Weir-Ghost");
  CHECK(sample_try_refusal(f, "you").empty());
  f.people[0].choice = SampleFacts::Choice::File, f.people[0].file = 1, f.people[0].ready = true;
  b = samples_person_body(f, "you");
  CHECK(b["sentence"] == "Your lines are spoken with this custom voice.");
  CHECK(rows_of(b["now"], {"words"}) == std::vector<std::string>{"Harbour master"});
  f.people[0].unread = true;
  CHECK(samples_person_body(f, "you")["sentence"] ==
        "Your custom voice can't be read just now, so your lines aren't spoken. Turn it off and on again to try once more.");
  CHECK(sample_try_refusal(f, "you") == "Your custom voice can't be read just now. Turn it off and on again to try once more.");
}

TEST_CASE("samples page: what the player does with a custom voice reaches the DLL, and what can't be done is said") {
  Space s;
  SampleFacts f = files_world();
  using What = SampleRequest::What;
  const auto file = [](What what, std::string person, std::uint32_t number, std::string text = {}, bool on = false) {
    SampleRequest r;
    r.what = what, r.person = std::move(person), r.file = number, r.text = std::move(text), r.on = on;
    return r;
  };
  const json words{{"id", "lantern_keeper"}, {"words", "Come in."}};
  CHECK(press(s, facts(f), "voice.hear", {{"id", "file.1"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.hear", {{"id", "lantern_keeper.file.2"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.choose", {{"id", "lantern_keeper"}, {"value", "file.1"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.turn", {{"id", "lantern_keeper.file.2"}, {"on", false}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.turn", {{"id", "toll_boy.file.1"}, {"on", true}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.take_off", {{"id", "lantern_keeper.file.2"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.part", {{"part", "file.2"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.words", words)["ok"] == true);
  CHECK(press(s, facts(f), "voice.remove", {{"id", "file.2"}})["ok"] == true);
  CHECK(s.take_sample_requests() ==
        std::vector<SampleRequest>{file(What::Hear, "", 1), file(What::Hear, "lantern_keeper", 2),
                                   file(What::Choose, "lantern_keeper", 1), file(What::Turn, "lantern_keeper", 2),
                                   file(What::Turn, "toll_boy", 1, "", true),
                                   file(What::TakeOff, "lantern_keeper", 2), file(What::Part, "", 2),
                                   file(What::Words, "lantern_keeper", 0, "Come in."), file(What::Remove, "", 2)});

  const auto refused = [&](std::string_view name, const json& args) {
    const json r = press(s, facts(f), name, args);
    CHECK_FALSE(r.contains("ok"));
    return r.value("detail", std::string());
  };
  CHECK(refused("voice.choose", {{"id", "lantern_keeper"}, {"value", "file.9"}}) == "This voice isn't there any more.");
  CHECK(refused("voice.choose", {{"id", "speaker-70"}, {"value", "file.1"}}) == "EldenNet doesn't speak for them.");
  CHECK(refused("voice.turn", {{"id", "lantern_keeper.file.1"}, {"on", true}}) == "They have another voice by now.");
  CHECK(refused("voice.take_off", {{"id", "ferry_warden.file.1"}}) == "They have another voice by now.");
  for (const auto& [name, args] : std::vector<std::pair<const char*, json>>{
           {"voice.choose", {{"id", "lantern_keeper"}, {"value", "lantern_keeper.302.0"}}},
           {"voice.choose", {{"id", "lantern_keeper"}, {"value", "toll_boy.file.1"}}},
           {"voice.choose", {{"id", "lantern_keeper"}}},
           {"voice.turn", {{"id", "lantern_keeper.file.2"}}},
           {"voice.turn", {{"id", "file.2"}, {"on", true}}},
           {"voice.take_off", {{"id", "lantern_keeper.302.0"}}},
           {"voice.use", {{"use", "file.1"}}},
           {"voice.remove", {{"id", "lantern_keeper.302.0"}}},  // a recording of the game's is nobody's to remove
           {"voice.remove", {{"id", "lantern_keeper.file.2"}}},  // nor by a button that takes it off somebody
           {"voice.part", {{"part", "lantern_keeper.302.0"}}},
           {"voice.words", {{"id", "lantern_keeper"}}},
           {"voice.hear", {{"id", "you.like.weir_ghost"}}}}) {
    CAPTURE(name);
    CHECK(press(s, facts(f), name, args)["error"] == "invalid_value");
  }
  CHECK(refused("voice.use", {{"use", "lantern_keeper.like.weir_ghost"}}) ==
        "Only your own lines can have another's voice.");
  f.files[1].parts = 1;
  CHECK(refused("voice.part", {{"part", "file.2"}}) == "It has only this part that a voice can be made from.");
  CHECK(refused("voice.words", {{"id", "ferry_warden"}, {"words", "x"}}) ==
        "No custom voice is chosen here: choose one first.");
  CHECK(refused("voice.use", {{"use", "you.like.mute_miller"}}) == "They have no voice to give yet.");
  CHECK(s.take_sample_requests().empty());
  CHECK(press(s, facts(f), "voice.use", {{"use", "you.like.weir_ghost"}})["ok"] == true);
  CHECK(s.take_sample_requests().front().what == What::Like);
}

TEST_CASE("samples page: both pages of voices tell the DLL that they are open") {
  Space s;
  CHECK_FALSE(s.custom_shown());
  s.watched(watch("voice.custom"));
  CHECK(s.custom_shown());
  CHECK(s.samples_shown());
  s.unwatched(watch("voice.custom"));
  CHECK_FALSE(s.custom_shown());
  CHECK_FALSE(s.samples_shown());
}
