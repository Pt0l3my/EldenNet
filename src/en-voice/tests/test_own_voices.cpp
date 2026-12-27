#include <doctest.h>

#include <cmath>
#include <numbers>
#include <string>

#include "en/voice/own_voices.hpp"
#include "stand_in.hpp"

using namespace en::voice;

namespace {

// `parts` sentences of six seconds each, every one a little higher than the one before.
VoiceFile talk(int parts, double hz = 200) {
  Sound s;
  s.rate = 8000;
  for (int p = 0; p < parts; ++p) {
    for (int i = 0; i < 6 * s.rate; ++i) {
      const double t = 2 * std::numbers::pi * (hz + 40 * p) * i / s.rate;
      s.samples.push_back(static_cast<std::int16_t>(std::sin(t) * 6000.0));
    }
    s.samples.insert(s.samples.end(), 8000, 0);
  }
  std::optional<VoiceFile> f = kept_voice(std::move(s));
  REQUIRE(f);
  REQUIRE(static_cast<int>(f->parts.size()) == parts);
  return *f;
}

const Sample* sample(const OwnVoices& v, std::uint32_t number) {
  const OwnVoices::File* f = v.file(number);
  return f != nullptr ? f->sample.get() : nullptr;
}

std::shared_ptr<const Sample> game_sample(double hz) { return make_sample(write_wav(talk(1, hz).sound), "", true); }

// What `id` speaks with, where the game has something for everyone of `game`.
std::string voice_of(const OwnVoices& v, OwnVoices::Samples game, std::string_view id) {
  v.put_into(game);
  const auto it = game.find(id);
  return it == game.end() || !it->second ? std::string() : it->second->id;
}

}  // namespace

TEST_CASE("own voices: a file that is added is a voice of the collection, and nobody's until it is chosen") {
  OwnVoices v;
  CHECK(v.add(talk(1), "Old miller.mp3") == 1);
  CHECK(v.add(talk(2), "ferry.wav") == 2);
  CHECK(v.files().size() == 2);
  CHECK(v.file(1)->name == "Old miller");
  CHECK(v.people().empty());
  CHECK_FALSE(v.want());
  const auto out = v.take_files();
  REQUIRE(out.size() == 2);
  CHECK(out[0].at == "Old miller (1).wav");
  CHECK(out[1].number == 2);
  CHECK(read_wav(out[1].wav));
  CHECK(v.take_files().empty());
  const OwnVoices::Samples game{{"fia", game_sample(500)}};
  CHECK(voice_of(v, game, "fia") == game.at("fia")->id);

  const auto before = v.samples_change();
  CHECK(v.choose("fia", 2));  // the one added last: its sound is held, and she speaks from it at once
  CHECK(v.samples_change() > before);
  REQUIRE(sample(v, 2));
  CHECK(sample(v, 2)->length_ms > 5'900);
  CHECK_FALSE(sample(v, 2)->from_game);
  CHECK_FALSE(v.want());
  CHECK(voice_of(v, game, "fia") == sample(v, 2)->id);
  CHECK(v.choose("rya", 1));  // the other is read from the disk
  CHECK(v.want() == 1u);
  v.told(1, read_wav(out[0].wav));
  REQUIRE(sample(v, 1));
  CHECK(sample(v, 2));  // hers stays
  CHECK(v.choose("boc", 2));  // one voice may be more than one's
  CHECK(voice_of(v, game, "boc") == voice_of(v, game, "fia"));
  CHECK_FALSE(v.choose("fia", 7));
  for (const char* id : {"..", "Fia", ""}) CHECK_FALSE(v.choose(id, 1));
}

TEST_CASE("own voices: on and off, and off them for good, with the file where it was") {
  OwnVoices v;
  const OwnVoices::Samples game{{"fia", game_sample(500)}, {"rya", game_sample(700)}};
  (void)v.add(talk(1), "a.wav");
  (void)v.take_files();
  CHECK_FALSE(v.turn("fia", true));  // she has none
  CHECK_FALSE(v.take_off("fia"));
  CHECK(v.choose("fia", 1));
  const std::string hers = voice_of(v, game, "fia");
  CHECK(v.turn("fia", false));
  CHECK(v.person("fia")->use == 1);  // still the one she was given
  CHECK(voice_of(v, game, "fia") == game.at("fia")->id);
  CHECK_FALSE(sample(v, 1));  // nothing is held of what nobody speaks from
  CHECK(v.turn("fia", true));
  CHECK(voice_of(v, game, "fia") == hers);
  // A recording of the game chosen, or EldenNet's choice again: the file is off, and a press has it back.
  CHECK(v.none("fia"));
  CHECK_FALSE(v.none("fia"));
  CHECK(voice_of(v, game, "fia") == game.at("fia")->id);
  CHECK(v.turn("fia", true));
  CHECK(v.take_off("fia"));
  CHECK(v.person("fia")->use == 0);
  CHECK(voice_of(v, game, "fia") == game.at("fia")->id);
  CHECK(v.file(1));
  CHECK(v.take_files().empty());  // nothing goes from the disk
  // Whoever had another's voice before has it again.
  CHECK(v.like(kPlayerVoice, "rya"));
  CHECK(v.choose(kPlayerVoice, 1));
  CHECK(voice_of(v, game, kPlayerVoice) == hers);
  CHECK(v.turn(kPlayerVoice, false));
  CHECK(voice_of(v, game, kPlayerVoice) == game.at("rya")->id);
}

TEST_CASE("own voices: what was kept comes back, and the files in use are read again") {
  OwnVoices v;
  (void)v.add(talk(2), "one.wav");
  (void)v.add(talk(1), "two.wav");
  CHECK(v.choose("fia", 1));
  CHECK(v.next_part(1));
  CHECK(v.say(1, "  Come\nhere,  to me. "));
  CHECK(v.choose("rya", 2));
  CHECK(v.turn("rya", false));
  CHECK(v.like(kPlayerVoice, "fia"));
  const auto files = v.take_files();
  const auto kept = v.take_kept();
  REQUIRE(kept);
  CHECK_FALSE(v.take_kept());

  OwnVoices w;
  w.read_kept(*kept);
  CHECK_FALSE(w.take_kept());  // nothing of it is new
  REQUIRE(w.files().size() == 2);
  for (std::uint32_t n : {1u, 2u}) {
    CHECK(w.file(n)->name == v.file(n)->name);
    CHECK(w.file(n)->at == v.file(n)->at);
    CHECK(w.file(n)->length_ms == v.file(n)->length_ms);
    CHECK(w.file(n)->part == v.file(n)->part);
    CHECK(w.file(n)->parts == v.file(n)->parts);
  }
  CHECK(w.people() == v.people());
  CHECK_FALSE(sample(w, 1));
  REQUIRE(w.want() == 1u);
  const std::uint64_t before = w.samples_change();
  w.told(1, read_wav(files[0].wav));
  CHECK(w.samples_change() > before);
  REQUIRE(sample(w, 1));
  CHECK(sample(w, 1)->words == "Come here, to me.");
  CHECK_FALSE(w.want());  // the one that is off waits for nothing
  CHECK(w.add(talk(1), "three.wav") == 3);  // the numbers go on
}

TEST_CASE("own voices: the files an earlier EldenNet kept for each character are voices of the collection") {
  constexpr const char* kFormer = R"({"schema": 1, "people": {
    "fia": {"next": 4, "use": 3, "files": [
      {"number": 1, "length_ms": 9000, "part": 0, "parts": [{"from_ms": 0, "to_ms": 6000}]},
      {"number": 3, "length_ms": 14000, "part": 1,
       "parts": [{"from_ms": 0, "to_ms": 6000}, {"from_ms": 7000, "to_ms": 13000, "words": "Come here."}]}]},
    "old_tam": {"next": 2, "like": "fia", "files": [
      {"number": 1, "length_ms": 9000, "part": 0, "parts": [{"from_ms": 0, "to_ms": 6000}]}]},
    "you": {"next": 2, "use": 1, "files": [
      {"number": 1, "length_ms": 9000, "part": 0, "parts": [{"from_ms": 0, "to_ms": 6000}]}]}}})";
  REQUIRE(OwnVoices::is_list(kFormer));
  OwnVoices v;
  v.read_kept(kFormer);
  REQUIRE(v.files().size() == 4);
  CHECK(v.files()[0].name == "Fia");
  CHECK(v.files()[0].at == "fia/1.wav");
  CHECK(v.files()[1].name == "Fia 2");
  CHECK(v.files()[1].at == "fia/3.wav");
  CHECK(v.files()[1].parts[1].words == "Come here.");
  CHECK(v.files()[2].name == "Old tam");
  CHECK(v.files()[3].name == "My voice");
  CHECK(v.person("fia")->use == v.files()[1].number);  // she speaks as she did
  CHECK(v.person("fia")->on);
  CHECK(v.person("old_tam")->like == "fia");
  CHECK(v.person("old_tam")->use == 0);
  CHECK(v.person(kPlayerVoice)->use == v.files()[3].number);
  CHECK(v.want() == v.files()[1].number);
  v.told(v.files()[1].number, talk(2).sound);
  CHECK(sample(v, v.files()[1].number)->words == "Come here.");
  // What is written from then on is the collection's, with the files where they lay.
  CHECK(v.turn("fia", false));
  OwnVoices w;
  w.read_kept(*v.take_kept());
  CHECK(w.people() == v.people());
  CHECK(w.files()[1].at == "fia/3.wav");
  CHECK(w.remove(w.files()[1].number));
  const auto out = w.take_files();
  REQUIRE(out.size() == 1);
  CHECK(out[0].at == "fia/3.wav");
  CHECK(out[0].wav.empty());
}

TEST_CASE("own voices: a voice is called by its file's name, and no two by the same") {
  const auto called = [](std::string_view file) {
    OwnVoices v;
    REQUIRE(v.add(talk(1), file));
    // Whatever it was called, the list comes back as it was written.
    OwnVoices w;
    w.read_kept(*v.take_kept());
    REQUIRE(w.files().size() == 1);
    CHECK(w.files()[0].name == v.files()[0].name);
    CHECK(w.files()[0].at == v.files()[0].at);
    CHECK(v.files()[0].at == v.files()[0].name + " (1).wav");
    return v.files()[0].name;
  };
  CHECK(called("Old miller.wav") == "Old miller");
  CHECK(called("take v1.2.mp3") == "take v1.2");
  CHECK(called("miller (3).wav") == "miller");
  CHECK(called("miller (final).wav") == "miller (final)");
  CHECK(called("folder/of\\mine/miller.xwm") == "miller");
  CHECK(called("..\\..\\up.wav") == "up");
  CHECK(called("a:b*c?.wav") == "a-b-c-");
  CHECK(called(" . the\tmiller . .wav") == "the miller");
  CHECK(called("m\xC3\xBCller.wav") == "m\xC3\xBCller");
  for (const char* none : {"", ".wav", "...", " .mp3", "\xFF\xFE.wav"}) CHECK(called(none) == "Voice");
  const std::string most = called(std::string(59, 'a') + "\xC3\xBC and on.wav");
  CHECK(most == std::string(59, 'a'));  // cut between two letters

  OwnVoices v;
  (void)v.add(talk(1), "miller.wav");
  (void)v.add(talk(1), "Miller.mp3");
  (void)v.add(talk(1), "miller (1).wav");
  CHECK(v.file(2)->name == "Miller 2");
  CHECK(v.file(3)->name == "miller 3");
  CHECK(v.remove(2));
  CHECK(v.add(talk(1), "miller.wav") == 4);
  CHECK(v.file(4)->name == "miller 2");
}

TEST_CASE("own voices: another part of a file is another sample, with words of its own, for all who speak from it") {
  OwnVoices v;
  (void)v.add(talk(3), "a.wav");
  CHECK(v.choose("fia", 1));
  CHECK(v.choose("rya", 1));
  const std::string first = sample(v, 1)->sound;
  CHECK(v.say(1, "The first."));
  CHECK(v.next_part(1));
  CHECK(sample(v, 1)->sound != first);
  CHECK(sample(v, 1)->words.empty());
  CHECK(voice_of(v, {}, "fia") == voice_of(v, {}, "rya"));
  CHECK(v.next_part(1));
  CHECK(v.next_part(1));
  CHECK(sample(v, 1)->sound == first);
  CHECK(sample(v, 1)->words == "The first.");
  (void)v.add(talk(1), "b.wav");
  CHECK_FALSE(v.next_part(2));  // it has but one
  CHECK_FALSE(v.next_part(7));
}

TEST_CASE("own voices: one that is removed is gone from the folder and off everybody, and nobody speaks from it") {
  OwnVoices v;
  (void)v.add(talk(1), "a.wav");
  (void)v.add(talk(1, 300), "b.wav");
  (void)v.take_files();
  CHECK(v.choose("fia", 2));
  CHECK(v.choose("rya", 2));
  CHECK(v.remove(1));
  CHECK(sample(v, 2));  // the other one is in use
  CHECK(v.remove(2));
  for (const char* id : {"fia", "rya"}) {
    CHECK(v.person(id)->use == 0);
    CHECK_FALSE(v.person(id)->on);
    CHECK(voice_of(v, {}, id).empty());
  }
  const auto files = v.take_files();
  REQUIRE(files.size() == 2);
  CHECK(files[0].wav.empty());
  CHECK(files[1].at == "b (2).wav");
  CHECK(files[1].wav.empty());
  CHECK_FALSE(v.want());
  CHECK_FALSE(v.remove(2));
  // One that came and went before it was written leaves a removal alone.
  (void)v.add(talk(1), "c.wav");
  CHECK(v.remove(3));
  const auto last = v.take_files();
  REQUIRE(last.size() == 1);
  CHECK(last[0].wav.empty());
}

TEST_CASE("own voices: to hear one, its sound is read first where it isn't held") {
  OwnVoices v;
  (void)v.add(talk(1), "a.wav");
  (void)v.add(talk(1, 300), "b.wav");
  CHECK(v.choose("fia", 2));
  const auto files = v.take_files();
  CHECK(v.hear(2));
  REQUIRE(v.take_heard());
  CHECK_FALSE(v.take_heard());
  CHECK(v.hear(1));
  CHECK_FALSE(v.take_heard());
  REQUIRE(v.want() == 1u);
  v.told(1, read_wav(files[0].wav));
  const auto heard = v.take_heard();
  REQUIRE(heard);
  CHECK(heard->seconds() == doctest::Approx(6.0).epsilon(0.05));
  CHECK_FALSE(v.want());
  CHECK(v.person("fia")->use == 2);  // heard, not chosen
  CHECK_FALSE(sample(v, 1));
  CHECK_FALSE(v.hear(9));
}

TEST_CASE("own voices: a file that is gone from the disk is off the list") {
  OwnVoices v;
  (void)v.add(talk(1), "a.wav");
  CHECK(v.choose("fia", 1));
  const auto kept = v.take_kept();
  OwnVoices w;
  w.read_kept(*kept);
  w.gone(1);
  CHECK(w.files().empty());
  CHECK(w.person("fia")->use == 0);
  CHECK_FALSE(w.want());
  CHECK(w.take_kept());
  CHECK(w.take_files().empty());  // there is nothing to remove
  w.gone(1);                      // told twice
  w.gone(2);
  CHECK_FALSE(w.take_kept());
}

TEST_CASE("own voices: a file that can't be read now stays, and only its removal takes it from the disk") {
  OwnVoices v;
  (void)v.add(talk(2), "a.wav");
  CHECK(v.choose("fia", 1));
  const std::string wav = v.take_files()[0].wav;
  const auto kept = v.take_kept();
  OwnVoices w;
  w.read_kept(*kept);
  const auto stays = [&](OwnVoices& o) {
    REQUIRE(o.file(1) != nullptr);
    CHECK(o.file(1)->unread);
    CHECK(o.person("fia")->use == 1);
    CHECK_FALSE(sample(o, 1));
    CHECK_FALSE(o.want());  // not asked for on and on
    CHECK(o.take_files().empty());
    CHECK_FALSE(o.take_kept());
  };
  const auto before = w.change();
  w.told(1, std::nullopt);      // another program has it open
  CHECK(w.change() != before);  // the page says so
  stays(w);
  CHECK(w.turn("fia", true));  // on, once more
  CHECK(w.want() == 1u);
  w.told(1, std::nullopt);
  (void)w.take_kept();
  stays(w);
  CHECK(w.hear(1));
  CHECK(w.want() == 1u);
  w.told(1, std::nullopt);
  CHECK_FALSE(w.take_heard());
  stays(w);
  CHECK(w.hear(1));  // and now it can be read: heard, and her voice again
  w.told(1, read_wav(wav));
  CHECK(w.take_heard());
  CHECK(sample(w, 1));
  CHECK_FALSE(w.file(1)->unread);
  // The next start tries it anew.
  OwnVoices x;
  x.read_kept(*kept);
  CHECK(x.want() == 1u);
  x.told(1, Sound{8000, std::vector<std::int16_t>(80'000, 0)});  // silence where a voice was
  stays(x);
  CHECK(x.next_part(1));  // its other part has none either, from what is held of it
  (void)x.take_kept();
  stays(x);
  CHECK(x.remove(1));
  const auto out = x.take_files();
  REQUIRE(out.size() == 1);
  CHECK(out[0].wav.empty());
}

TEST_CASE("own voices: a stretch that gives no voice costs nobody the file, and another part of it speaks") {
  OwnVoices v;
  v.read_kept(R"({"schema": 2, "next": 2, "files": [{"number": 1, "name": "a", "at": "a (1).wav", "length_ms": 14000,
    "part": 0, "parts": [{"from_ms": 0, "to_ms": 1000}, {"from_ms": 7000, "to_ms": 13000}]}],
    "people": {"fia": {"use": 1, "on": true}}})");
  v.told(1, talk(2).sound);
  CHECK(v.file(1)->unread);
  CHECK_FALSE(sample(v, 1));
  CHECK_FALSE(v.want());
  CHECK(v.next_part(1));
  CHECK(sample(v, 1));
  CHECK_FALSE(v.file(1)->unread);
  CHECK(v.take_files().empty());
}

TEST_CASE("own voices: a number that lies in the folder is given to no other file") {
  OwnVoices v;
  (void)v.add(talk(1), "a.wav");
  const auto kept = v.take_kept();
  CHECK(OwnVoices::is_list(*kept));
  for (const std::string& other : {std::string(), std::string("{"), kept->substr(0, kept->size() / 2),
                                   std::string("{\"schema\": 3, \"files\": [], \"people\": {}}"),
                                   std::string("{\"schema\": 2, \"people\": {}}"), std::string("{\"schema\": 1}")}) {
    CHECK_FALSE(OwnVoices::is_list(other));
  }
  OwnVoices w;  // the list is lost, and files lie there
  for (const char* name : {"a (1).wav", "b (7).WAV", "c (0).wav", "d.wav", "e (9).mp3", "f (12345678).wav", "(8).wav"}) {
    w.lies(name);
  }
  CHECK_FALSE(w.take_kept());
  for (const std::uint32_t n : {2u, 3u, 4u, 5u, 6u, 8u}) CHECK(w.add(talk(1), "a.wav") == n);  // 1 and 7 lie there
  // Nobody can use them up, by a name or by a list: past the last number the first free one is taken.
  OwnVoices x;
  x.lies("a (999999).wav");
  CHECK(x.add(talk(1), "a.wav") == 1);
  OwnVoices y;
  y.read_kept(R"({"schema": 2, "next": 1000000, "files": [], "people": {}})");
  y.lies("a (1).wav");
  CHECK(y.add(talk(1), "a.wav") == 2);
  CHECK(y.add(talk(1), "a.wav") == 3);
}

TEST_CASE("own voices: somebody else's voice, and the game's own where nothing is chosen") {
  OwnVoices v;
  const OwnVoices::Samples game{{"fia", game_sample(500)}, {"rya", game_sample(700)}};
  (void)v.add(talk(1), "a.wav");
  CHECK(v.choose("fia", 1));
  CHECK(v.like(kPlayerVoice, "fia"));
  CHECK(v.like("rya", "fia"));
  CHECK_FALSE(v.like("fia", "fia"));
  CHECK(voice_of(v, game, "fia") == sample(v, 1)->id);
  CHECK(voice_of(v, game, kPlayerVoice) == sample(v, 1)->id);
  CHECK(voice_of(v, game, "rya") == sample(v, 1)->id);
  // Each other's: both have the game's own of the other, and neither waits for the other.
  CHECK(v.like("fia", "rya"));
  CHECK_FALSE(v.person("fia")->on);
  CHECK(voice_of(v, game, "fia") == game.at("rya")->id);
  CHECK(voice_of(v, game, "rya") == game.at("fia")->id);
  CHECK(v.none("fia"));
  CHECK(v.none("rya"));
  CHECK_FALSE(v.none("rya"));
  CHECK(voice_of(v, game, "fia") == game.at("fia")->id);
  CHECK(voice_of(v, game, kPlayerVoice) == game.at("fia")->id);
  // Somebody whom nothing voices stays silent.
  CHECK(v.like(kPlayerVoice, "boc"));
  CHECK(voice_of(v, game, kPlayerVoice).empty());
}

TEST_CASE("own voices: a list written by hand can do no harm") {
  for (const char* bad : {"", "[]", "{", "{\"schema\": 3, \"files\": [], \"people\": {}}",
                          "{\"schema\": 1, \"people\": []}", "{\"schema\": 1, \"people\": {\"fia\": 3}}",
                          "{\"schema\": 2, \"files\": 4, \"people\": {\"fia\": {\"like\": \"rya\"}}}"}) {
    OwnVoices v;
    v.read_kept(bad);
    CHECK(v.people().empty());
    CHECK(v.files().empty());
  }
  OwnVoices v;
  v.read_kept(R"({"schema": 2, "next": 4294967295, "files": [
      {"number": 0, "name": "a", "at": "a.wav", "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 2, "name": "b", "at": "b.wav", "length_ms": 9000, "parts": []},
      {"number": 3, "name": "c", "at": "c.wav", "length_ms": 9000, "parts": [{"from_ms": 5000, "to_ms": 5000}]},
      {"number": 5, "name": "d", "at": "../d.wav", "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 6, "name": "e", "at": "fia/../1.wav", "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 7, "name": "f", "at": "f\\g.wav", "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 8, "name": "g", "at": "files.json", "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 4, "name": "../h", "at": "h.wav", "length_ms": 9000, "part": 8,
       "parts": [{"from_ms": 0, "to_ms": 5000, "words": 7}]},
      {"number": 4, "name": "i", "at": "i.wav", "length_ms": 1000, "parts": [{"from_ms": 0, "to_ms": 900}]},
      {"number": 9, "name": "j", "at": "H.wav", "length_ms": 1000, "parts": [{"from_ms": 0, "to_ms": 900}]},
      "x"],
    "people": {"../up": {"use": 4, "on": true}, "fia": {"use": 5, "on": true}, "rya": {"like": "rya"},
      "boc": {"like": "..\\up"}, "tam": {"use": 4, "on": 3}}})");
  REQUIRE(v.files().size() == 1);
  CHECK(v.files()[0].number == 4);
  CHECK(v.files()[0].name == "-h");
  CHECK(v.files()[0].part == 0);
  CHECK(v.files()[0].parts[0].words.empty());
  REQUIRE(v.people().size() == 1);
  CHECK(v.person("tam")->use == 4);
  CHECK_FALSE(v.person("tam")->on);
  OwnVoices former;
  former.read_kept(R"({"schema": 1, "people": {
    "../up": {"files": [{"number": 1, "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]}], "use": 1},
    "fia": {"use": 5, "files": [
      {"number": 4, "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 4, "length_ms": 1000, "parts": [{"from_ms": 0, "to_ms": 900}]}]}}})");
  REQUIRE(former.files().size() == 1);
  CHECK(former.files()[0].at == "fia/4.wav");
  CHECK(former.people().empty());  // a file in use that there isn't
}

TEST_CASE("own voices: two hundred files at most") {
  OwnVoices v;
  const VoiceFile f = talk(1);
  for (std::size_t i = 0; i < OwnVoices::kFilesMost; ++i) CHECK(v.add(f, "a.wav"));
  CHECK_FALSE(v.add(f, "a.wav"));
  CHECK(v.remove(3));
  CHECK(v.add(f, "a.wav") == 201);
}
