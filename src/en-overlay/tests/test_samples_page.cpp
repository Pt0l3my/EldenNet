// Voice › Voice samples (samples.hpp): the list, one person's recordings, and the four commands.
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
  CHECK(rows == std::vector<std::string>{"Weir-Ghost | 18 recordings | Your own file",
                                         "Lantern-Keeper | 46 recordings · 5.4 s in use | Chosen by you",
                                         "Ferry-Warden | 212 recordings · 8.1 s in use | Chosen by EldenNet",
                                         "Toll-Boy | 3 recordings | Chosen by EldenNet",
                                         "Mute Miller | None | No recording in your game",
                                         "Bellwether | 31 recordings | Not among those who talk with you",
                                         "Somebody unnamed (71) | 1 recording | Not among those who talk with you"});
  CHECK(samples_people_body(SampleFacts{})["rows"].empty());
  // Before the list has been read, or where it can't be, nobody is said to have none; they stand there all the same, for
  // a file of the player's own needs no recording of the game's.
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
          "Your game's recordings haven't been read yet. A file of your own gives them a voice without them.");
    CHECK(file_refusal(unread, "mute_miller").empty());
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
                                    {"by", "You"}});
  const json& rows = b["samples"]["rows"];
  REQUIRE(rows.size() == 4);
  CHECK(rows[0]["id"] == "lantern_keeper.301.0");
  CHECK_FALSE(rows[0].contains("mark"));
  CHECK(rows[2]["mark"] == "In use");
  CHECK(rows[2]["tone"] == "gold");
  CHECK(rows[2]["at"] == 2);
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
  f.people[1].choice = SampleFacts::Choice::EldenNet;
  f.server = false;
  CHECK(says() == "It is taken out of your game once you give a speech server.");
  f.lines[2].in_use = false;
  CHECK(says().rfind("None of these is longer than 3 seconds and shorter than 10", 0) == 0);
  f.on = false;
  CHECK(says().rfind("Voices from your game are off", 0) == 0);
  f.people[1].own_file = true;
  CHECK(says().rfind("Your own file in the recordings' folder goes before these", 0) == 0);
  f = samples_world();
  f.open = "mute_miller";
  f.lines.clear();
  CHECK(says() ==
        "Your game holds no recording of theirs. A file of your own gives them a voice.");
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
  CHECK(press(s, facts(f), "voice.use", {{"id", "lantern_keeper.302.0"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.back", {{"id", "lantern_keeper"}})["ok"] == true);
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
  CHECK(refused("voice.use", {{"id", "lantern_keeper.301.0"}}) == "Too short to speak from: 3 seconds at least.");
  CHECK(refused("voice.use", {{"id", "lantern_keeper.304.0"}}) == "Too long to speak from: 30 seconds at most.");
  CHECK(refused("voice.hear", {{"id", "lantern_keeper.999.0"}}) == "This recording isn't there any more.");
  CHECK(refused("voice.hear", {{"id", "ferry_warden.301.0"}}) == "Their recordings are still being read.");
  (void)refused("voice.hear", {{"id", 7}});
  (void)refused("voice.use", json::object());
  f.hearing = true;
  CHECK(refused("voice.hear", {{"id", "lantern_keeper.302.0"}}) ==
        "The last one is still being read.");
  f.open = "speaker-70";
  CHECK(refused("voice.use", {{"id", "speaker-70.302.0"}}) == "EldenNet doesn't speak for them.");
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

TEST_CASE("samples page: a character's own folder is opened by its button, and what came of a file in it is told") {
  Space s;
  SampleFacts f = samples_world();
  f.open = "lantern_keeper";
  const auto row = [&] { return samples_person_body(f, f.open)["folder"]["rows"][0]; };
  CHECK(row()["id"] == "lantern_keeper");
  CHECK(row()["words"] == "Sound files you put into their folder are taken while this page is open.");
  f.from_folder = file_end_words({FileEnd::InUse, 3, 8'000}, false);
  CHECK(row()["words"] == "From the folder: File 3 is their voice from now on.");
  f.from_folder.clear();
  CHECK(press(s, facts(f), "voice.folder", {{"id", "speaker-70"}})["detail"] == "EldenNet doesn't speak for them.");
  CHECK(press(s, facts(f), "voice.folder", {{"id", "..\\\\logs"}})["detail"] == "EldenNet doesn't speak for them.");
  CHECK(press(s, facts(f), "voice.folder", {{"id", 7}})["error"] == "invalid_value");
  CHECK_FALSE(s.take_folder());
  json c{{"v", 1}, {"t", "cmd"}, {"space", kSpaceId}, {"id", 5}, {"name", "voice.folder"},
         {"args", {{"id", "lantern_keeper"}}}};
  CHECK(s.command(c.dump(), facts(f), 9).empty());
  const std::optional<FolderAsk> ask = s.take_folder();
  REQUIRE(ask);
  CHECK(ask->which == Folder::Voices);
  CHECK(ask->person == "lantern_keeper");
  s.folder_opened(true);
  auto told = s.take_answers();
  REQUIRE(told.size() == 1);
  CHECK(json::parse(told[0].second)["detail"] ==
        "Opened on this PC. A WAV, MP3, XWM or FUZ file put there is taken while this page is open.");
  c["args"]["id"] = "mute_miller";
  CHECK(s.command(c.dump(), facts(f), 10).empty());
  s.folder_opened(false);
  told = s.take_answers();
  REQUIRE(told.size() == 1);
  CHECK(json::parse(told[0].second)["detail"] ==
        "The folder didn't open. It is %APPDATA%\\EldenNet\\voices\\custom\\mute_miller.");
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
  CHECK(tried("lantern_keeper").empty());
  v.tried = VoiceFacts::Try::Running;
  v.tried_as = "lantern_keeper";
  CHECK(tried("lantern_keeper")["sentence"] == "Your server is making the sentence.");
  CHECK(voice_body(v)["tried"].empty());  // Text-to-speech's own try is another
  v.tried = VoiceFacts::Try::Done;
  v.try_took_ms = 1600;
  v.try_length_ms = 3100;
  CHECK(tried("lantern_keeper")["sentence"] == "Made in 1.6 s, 3.1 s long: you should hear it now.");
  v.tried_as = "ferry_warden";
  CHECK(tried("lantern_keeper").empty());
}

TEST_CASE("samples page: a file's id and another's voice name their person too") {
  using What = SampleRequest::What;
  CHECK(voice_file_id("fia", 12) == "fia.file.12");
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
       {"fia.file.", "fia.file.0", "fia.file.x", "fia.file.1.2", ".file.1", "you.like.", ".like.fia"}) {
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

TEST_CASE("samples page: the player stands first, and somebody's own files are told in the list") {
  const auto rows = rows_of(samples_people_body(files_world()), {"name", "count", "group"});
  REQUIRE(rows.size() == 8);
  CHECK(rows[0] == "You | No voice chosen | Yourself");
  CHECK(rows[1] == "Lantern-Keeper | 46 recordings · 2 files of yours · 7.9 s in use | Your own file");
}

TEST_CASE("samples page: somebody's own files, the part in use of the one in use, and what it says") {
  SampleFacts f = files_world();
  json b = samples_person_body(f, "lantern_keeper");
  CHECK(b["sentence"] == "Their answers are made with the voice of your file in use.");
  CHECK(rows_of(b["now"], {"id", "words", "length", "by"}) ==
        std::vector<std::string>{"lantern_keeper | File 2: Come in out of the rain. | 7.9 s | You"});
  CHECK(rows_of(b["files"], {"id", "file", "length", "words", "mark"}) ==
        std::vector<std::string>{"lantern_keeper.file.1 | File 1 | 0:21 |  | -",
                                 "lantern_keeper.file.2 | File 2 | 1:00 | Come in out of the rain. | In use"});
  CHECK(rows_of(b["part"], {"id", "part", "which", "words"}) ==
        std::vector<std::string>{"lantern_keeper.file.2 | 0:12 to 0:20 | 2 of 4 | Come in out of the rain."});
  CHECK(b["samples"]["rows"].size() == 4);  // their recordings stay to choose from
  CHECK_FALSE(b.contains("others"));
  f.people[2].ready = false;
  CHECK(samples_person_body(f, "lantern_keeper")["sentence"] == "Your file is being read.");
  // One that is there and can't be read says so, until Use has tried it again; at twenty, no more are taken.
  const auto keeper = std::ranges::find(f.people, "lantern_keeper", &SampleFacts::Person::id);
  f.files[1].unread = keeper->unread = true, keeper->ready = false;
  b = samples_person_body(f, f.open);
  CHECK(b["sentence"] == "The file you chose can't be read just now. Press Use on it to try again, or choose another.");
  CHECK(b["files"]["rows"][1]["mark"] == "Can't be read");
  CHECK_FALSE(b["files"]["rows"][0].contains("mark"));
  CHECK(sample_try_refusal(f, f.open) == "Your file can't be read just now. Press Use on it to try again.");
  keeper->files = 20;
  CHECK(samples_person_body(f, f.open)["folder"]["rows"][0]["words"] ==
        "20 files are the most one character can have. Remove one first.");
  // Nobody EldenNet doesn't speak for can be given one.
  f.open = "speaker-70", f.files.clear();
  CHECK_FALSE(samples_person_body(f, "speaker-70").contains("files"));
}

TEST_CASE("samples page: the player's own voice is a file, or that of anybody who has one") {
  SampleFacts f = files_world();
  f.open = "you", f.lines.clear(), f.files.clear();
  json b = samples_person_body(f, "you");
  CHECK(
      b["sentence"] ==
      "Your lines aren't spoken. Give yourself a voice with a file of your own, or take another's, and they will be.");
  CHECK_FALSE(b.contains("samples"));
  CHECK_FALSE(b.contains("part"));
  CHECK(b["files"]["rows"].empty());
  CHECK(rows_of(b["others"], {"id", "name", "mark"}) ==
        std::vector<std::string>{"you.like.ferry_warden | Ferry-Warden | -",
                                 "you.like.lantern_keeper | Lantern-Keeper | -",
                                 "you.like.weir_ghost | Weir-Ghost | -"});
  CHECK(sample_try_refusal(f, "you") == "You have no voice yet: add a file of your own, or take another's.");
  f.people[0].choice = SampleFacts::Choice::Other;
  f.people[0].other = "weir_ghost";
  b = samples_person_body(f, "you");
  CHECK(b["sentence"] == "Your lines are spoken with this voice.");
  CHECK(rows_of(b["now"], {"id", "words", "by"}) == std::vector<std::string>{"you | The voice of Weir-Ghost | You"});
  CHECK(rows_of(b["others"], {"name", "mark"})[2] == "Weir-Ghost | In use");
  CHECK(rows_of(samples_people_body(f), {"count"})[0] == "The voice of Weir-Ghost");
  CHECK(sample_try_refusal(f, "you").empty());
}

TEST_CASE("samples page: what the player does with a file reaches the DLL, and what can't be done is said") {
  Space s;
  SampleFacts f = files_world();
  using What = SampleRequest::What;
  CHECK(press(s, facts(f), "voice.hear", {{"id", "lantern_keeper.file.1"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.use", {{"id", "lantern_keeper.file.1"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.part", {{"id", "lantern_keeper.file.2"}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.words", {{"id", "lantern_keeper"}, {"words", "Come in."}})["ok"] == true);
  CHECK(press(s, facts(f), "voice.remove", {{"id", "lantern_keeper.file.2"}})["ok"] == true);
  const auto got = s.take_sample_requests();
  REQUIRE(got.size() == 5);
  const What what[] = {What::Hear, What::Use, What::Part, What::Words, What::Remove};
  for (std::size_t i = 0; i < got.size(); ++i) {
    CHECK(got[i].what == what[i]);
    CHECK(got[i].person == "lantern_keeper");
  }
  CHECK(got[1].file == 1);
  CHECK(got[3].text == "Come in.");

  const auto refused = [&](std::string_view name, const json& args) {
    const json r = press(s, facts(f), name, args);
    CHECK_FALSE(r.contains("ok"));
    return r.value("detail", std::string());
  };
  CHECK(refused("voice.use", {{"id", "lantern_keeper.file.9"}}) == "This file isn't there any more.");
  (void)refused("voice.remove", {{"id", "lantern_keeper.302.0"}});  // a recording of the game's is nobody's to remove
  (void)refused("voice.part", {{"id", "lantern_keeper.302.0"}});
  (void)refused("voice.words", {{"id", "lantern_keeper"}});
  (void)refused("voice.hear", {{"id", "you.like.weir_ghost"}});
  CHECK(refused("voice.use", {{"id", "lantern_keeper.like.weir_ghost"}}) ==
        "Only your own lines can have another's voice.");
  f.files[1].parts = 1;
  CHECK(refused("voice.part", {{"id", "lantern_keeper.file.2"}}) ==
        "It has only this part that a voice can be made from.");
  f.files[1].in_use = false;
  CHECK(refused("voice.words", {{"id", "lantern_keeper"}, {"words", "x"}}) ==
        "None of your files is in use: choose one first.");
  f.open = "you", f.files.clear();
  CHECK(refused("voice.use", {{"id", "you.like.mute_miller"}}) == "They have no voice to give yet.");
  CHECK(s.take_sample_requests().empty());
  CHECK(press(s, facts(f), "voice.use", {{"id", "you.like.weir_ghost"}})["ok"] == true);
  CHECK(s.take_sample_requests().front().what == What::Like);
}
