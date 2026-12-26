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

const Sample* sample(const OwnVoices& v, std::string_view id) {
  const OwnVoices::Person* p = v.person(id);
  return p != nullptr ? p->sample.get() : nullptr;
}

}  // namespace

TEST_CASE("own voices: a file that is added is in use, written under its number, and speaks at once") {
  OwnVoices v;
  CHECK(v.add("fia", talk(1)) == 1);
  CHECK(v.add("fia", talk(2)) == 2);
  REQUIRE(v.person("fia"));
  CHECK(v.person("fia")->use == 2);
  REQUIRE(sample(v, "fia"));
  CHECK(sample(v, "fia")->length_ms > 5'900);
  CHECK_FALSE(sample(v, "fia")->from_game);
  const auto files = v.take_files();
  REQUIRE(files.size() == 2);
  CHECK(files[0].id == "fia");
  CHECK(files[0].number == 1);
  CHECK(read_wav(files[1].wav));
  CHECK(v.take_files().empty());
  CHECK_FALSE(v.want());  // its sound is held
  CHECK_FALSE(v.add("..", talk(1)));
  CHECK_FALSE(v.add("Fia", talk(1)));
  CHECK_FALSE(v.add("", talk(1)));
}

TEST_CASE("own voices: what was kept comes back, and the file in use is read again") {
  OwnVoices v;
  (void)v.add("fia", talk(2));
  (void)v.add("fia", talk(1));
  CHECK(v.use("fia", 1));
  CHECK(v.next_part("fia", 1));
  CHECK(v.say("fia", 1, "  Come\nhere,  to me. "));
  CHECK(v.like(kPlayerVoice, "fia"));
  const auto files = v.take_files();
  const auto kept = v.take_kept();
  REQUIRE(kept);
  CHECK_FALSE(v.take_kept());

  OwnVoices w;
  w.read_kept(*kept);
  CHECK_FALSE(w.take_kept());  // nothing of it is new
  REQUIRE(w.person("fia"));
  CHECK(w.person("fia")->files == v.person("fia")->files);
  CHECK(w.person("fia")->use == 1);
  CHECK(w.person(kPlayerVoice)->like == "fia");
  CHECK_FALSE(sample(w, "fia"));
  REQUIRE(w.want() == OwnVoices::Want{"fia", 1});
  const std::uint64_t before = w.samples_change();
  w.told({"fia", 1}, read_wav(files[0].wav));
  CHECK(w.samples_change() > before);
  REQUIRE(sample(w, "fia"));
  CHECK(sample(w, "fia")->words == "Come here, to me.");
  CHECK_FALSE(sample(v, "fia"));  // there too: the one that was added last is held, not the one chosen again
  v.told({"fia", 1}, read_wav(files[0].wav));
  REQUIRE(sample(v, "fia"));
  CHECK(sample(w, "fia")->id == sample(v, "fia")->id);
  CHECK_FALSE(w.want());
  CHECK(w.add("fia", talk(1)) == 3);  // the numbers go on
}

TEST_CASE("own voices: another part of a file is another sample, with words of its own") {
  OwnVoices v;
  (void)v.add("fia", talk(3));
  const std::string first = sample(v, "fia")->sound;
  CHECK(v.say("fia", 1, "The first."));
  CHECK(v.next_part("fia", 1));
  CHECK(sample(v, "fia")->sound != first);
  CHECK(sample(v, "fia")->words.empty());
  CHECK(v.next_part("fia", 1));
  CHECK(v.next_part("fia", 1));
  CHECK(sample(v, "fia")->sound == first);
  CHECK(sample(v, "fia")->words == "The first.");
  (void)v.add("rya", talk(1));
  CHECK_FALSE(v.next_part("rya", 1));  // it has but one
  CHECK_FALSE(v.next_part("rya", 7));
  CHECK_FALSE(v.next_part("nobody", 1));
}

TEST_CASE("own voices: one that is removed is gone from the folder, and nobody speaks from it") {
  OwnVoices v;
  (void)v.add("fia", talk(1));
  (void)v.add("fia", talk(1, 300));
  (void)v.take_files();
  CHECK(v.remove("fia", 1));
  CHECK(sample(v, "fia"));  // the other one is in use
  CHECK(v.remove("fia", 2));
  CHECK_FALSE(sample(v, "fia"));
  CHECK(v.person("fia")->use == 0);
  const auto files = v.take_files();
  REQUIRE(files.size() == 2);
  CHECK(files[0].wav.empty());
  CHECK(files[1].wav.empty());
  CHECK_FALSE(v.want());
  CHECK_FALSE(v.remove("fia", 2));
  // One that came and went before it was written leaves a removal alone.
  (void)v.add("fia", talk(1));
  CHECK(v.remove("fia", 3));
  const auto last = v.take_files();
  REQUIRE(last.size() == 1);
  CHECK(last[0].wav.empty());
}

TEST_CASE("own voices: to hear one, its sound is read first where it isn't held") {
  OwnVoices v;
  (void)v.add("fia", talk(1));
  (void)v.add("fia", talk(1, 300));
  const auto files = v.take_files();
  CHECK(v.hear("fia", 2));
  REQUIRE(v.take_heard());
  CHECK_FALSE(v.take_heard());
  CHECK(v.hear("fia", 1));
  CHECK_FALSE(v.take_heard());
  REQUIRE(v.want() == OwnVoices::Want{"fia", 1});
  v.told({"fia", 1}, read_wav(files[0].wav));
  const auto heard = v.take_heard();
  REQUIRE(heard);
  CHECK(heard->seconds() == doctest::Approx(6.0).epsilon(0.05));
  CHECK_FALSE(v.want());
  CHECK(v.person("fia")->use == 2);  // heard, not chosen
  CHECK_FALSE(v.hear("fia", 9));
}

TEST_CASE("own voices: a file that is gone from the disk is off the list") {
  OwnVoices v;
  (void)v.add("fia", talk(1));
  const auto kept = v.take_kept();
  OwnVoices w;
  w.read_kept(*kept);
  w.gone({"fia", 1});
  CHECK(w.person("fia")->files.empty());
  CHECK(w.person("fia")->use == 0);
  CHECK_FALSE(w.want());
  CHECK(w.take_kept());
  CHECK(w.take_files().empty());  // there is nothing to remove
  w.gone({"fia", 1});             // told twice
  w.gone({"rya", 1});
  CHECK_FALSE(w.take_kept());
}

TEST_CASE("own voices: a file that can't be read now stays theirs, and only its removal takes it from the disk") {
  OwnVoices v;
  (void)v.add("fia", talk(2));
  const std::string wav = v.take_files()[0].wav;
  const auto kept = v.take_kept();
  OwnVoices w;
  w.read_kept(*kept);
  const auto stays = [&](OwnVoices& o) {
    REQUIRE(o.file("fia", 1) != nullptr);
    CHECK(o.file("fia", 1)->unread);
    CHECK(o.person("fia")->use == 1);
    CHECK_FALSE(sample(o, "fia"));
    CHECK_FALSE(o.want());  // not asked for on and on
    CHECK(o.take_files().empty());
    CHECK_FALSE(o.take_kept());
  };
  const auto before = w.change();
  w.told({"fia", 1}, std::nullopt);  // another program has it open
  CHECK(w.change() != before);       // the page says so
  stays(w);
  CHECK(w.use("fia", 1));  // "Use" once more
  CHECK(w.want() == OwnVoices::Want{"fia", 1});
  w.told({"fia", 1}, std::nullopt);
  (void)w.take_kept();
  stays(w);
  CHECK(w.hear("fia", 1));
  CHECK(w.want() == OwnVoices::Want{"fia", 1});
  w.told({"fia", 1}, std::nullopt);
  CHECK_FALSE(w.take_heard());
  stays(w);
  CHECK(w.hear("fia", 1));  // and now it can be read: heard, and their voice again
  w.told({"fia", 1}, read_wav(wav));
  CHECK(w.take_heard());
  CHECK(sample(w, "fia"));
  CHECK_FALSE(w.file("fia", 1)->unread);
  // The next start tries it anew.
  OwnVoices x;
  x.read_kept(*kept);
  CHECK(x.want() == OwnVoices::Want{"fia", 1});
  x.told({"fia", 1}, Sound{8000, std::vector<std::int16_t>(80'000, 0)});  // silence where a voice was
  stays(x);
  CHECK(x.next_part("fia", 1));  // its other part has none either, from what is held of it
  (void)x.take_kept();
  stays(x);
  CHECK(x.remove("fia", 1));
  const auto out = x.take_files();
  REQUIRE(out.size() == 1);
  CHECK(out[0].wav.empty());
}

TEST_CASE("own voices: a stretch that gives no voice costs nobody the file, and another part of it speaks") {
  OwnVoices v;
  v.read_kept(R"({"schema": 1, "people": {"fia": {"use": 1, "files": [{"number": 1, "length_ms": 14000, "part": 0,
    "parts": [{"from_ms": 0, "to_ms": 1000}, {"from_ms": 7000, "to_ms": 13000}]}]}}})");
  v.told({"fia", 1}, talk(2).sound);
  CHECK(v.file("fia", 1)->unread);
  CHECK_FALSE(sample(v, "fia"));
  CHECK_FALSE(v.want());
  CHECK(v.next_part("fia", 1));
  CHECK(sample(v, "fia"));
  CHECK_FALSE(v.file("fia", 1)->unread);
  CHECK(v.take_files().empty());
}

TEST_CASE("own voices: a number that lies in the folder is given to no other file") {
  OwnVoices v;
  (void)v.add("fia", talk(1));
  const auto kept = v.take_kept();
  CHECK(OwnVoices::is_list(*kept));
  for (const std::string& other : {std::string(), std::string("{"), kept->substr(0, kept->size() / 2),
                                   std::string("{\"schema\": 2, \"people\": {}}"), std::string("{\"schema\": 1}")}) {
    CHECK_FALSE(OwnVoices::is_list(other));
  }
  OwnVoices w;  // the list is lost, and seven files lie there
  w.lies("fia", 7);
  w.lies("..", 3);
  CHECK(w.people().size() == 1);
  CHECK(w.person("fia")->files.empty());
  CHECK_FALSE(w.take_kept());
  CHECK(w.add("fia", talk(1)) == 8);
  OwnVoices x;
  x.read_kept(*kept);
  x.lies("fia", 1);
  CHECK(x.add("fia", talk(1, 300)) == 2);
  x.lies("rya", UINT32_MAX);
  CHECK_FALSE(x.add("rya", talk(1)));  // written by hand: no number is left
}

TEST_CASE("own voices: somebody else's voice, and the game's own where nothing is chosen") {
  OwnVoices v;
  const auto game_sample = [](double hz) { return make_sample(write_wav(talk(1, hz).sound), "", true); };
  const OwnVoices::Samples game{{"fia", game_sample(500)}, {"rya", game_sample(700)}};
  (void)v.add("fia", talk(1));
  CHECK(v.like(kPlayerVoice, "fia"));
  CHECK(v.like("rya", "fia"));
  CHECK_FALSE(v.like("fia", "fia"));
  OwnVoices::Samples all = game;
  v.put_into(all);
  CHECK(all["fia"]->id == sample(v, "fia")->id);
  CHECK(all[std::string(kPlayerVoice)]->id == all["fia"]->id);
  CHECK(all["rya"]->id == all["fia"]->id);
  // Each other's: both have the game's own of the other, and neither waits for the other.
  CHECK(v.like("fia", "rya"));
  all = game;
  v.put_into(all);
  CHECK(all["fia"]->id == game.at("rya")->id);
  CHECK(all["rya"]->id == game.at("fia")->id);
  CHECK(v.none("fia"));
  CHECK(v.none("rya"));
  CHECK_FALSE(v.none("rya"));
  all = game;
  v.put_into(all);
  CHECK(all["fia"]->id == game.at("fia")->id);
  CHECK(all[std::string(kPlayerVoice)]->id == game.at("fia")->id);
  // Somebody whom nothing voices stays silent.
  CHECK(v.like(kPlayerVoice, "boc"));
  all = game;
  v.put_into(all);
  CHECK(all.count(kPlayerVoice) == 0);
}

TEST_CASE("own voices: a list written by hand can do no harm") {
  for (const char* bad : {"", "[]", "{", "{\"schema\": 2, \"people\": {}}", "{\"schema\": 1, \"people\": []}",
                          "{\"schema\": 1, \"people\": {\"fia\": 3}}"}) {
    OwnVoices v;
    v.read_kept(bad);
    CHECK(v.people().empty());
  }
  OwnVoices v;
  v.read_kept(R"({"schema": 1, "people": {
    "../up": {"files": [{"number": 1, "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]}], "use": 1},
    "fia": {"use": 5, "part": 9, "files": [
      {"number": 0, "length_ms": 9000, "parts": [{"from_ms": 0, "to_ms": 5000}]},
      {"number": 2, "length_ms": 9000, "parts": []},
      {"number": 3, "length_ms": 9000, "parts": [{"from_ms": 5000, "to_ms": 5000}, {"from_ms": 0, "to_ms": 50000}]},
      {"number": 4, "length_ms": 9000, "part": 8, "parts": [{"from_ms": 0, "to_ms": 5000, "words": 7}]},
      {"number": 4, "length_ms": 1000, "parts": [{"from_ms": 0, "to_ms": 900}]},
      "x"]},
    "rya": {"like": "rya"},
    "boc": {"like": "..\\up"}}})");
  REQUIRE(v.people().size() == 1);
  const OwnVoices::Person& fia = *v.person("fia");
  REQUIRE(fia.files.size() == 1);
  CHECK(fia.files[0].number == 4);
  CHECK(fia.files[0].part == 0);
  CHECK(fia.files[0].parts[0].words.empty());
  CHECK(fia.use == 0);  // of a file that there isn't
  CHECK(fia.next == 5);
}

TEST_CASE("own voices: twenty files each at most") {
  OwnVoices v;
  const VoiceFile f = talk(1);
  for (std::size_t i = 0; i < OwnVoices::kFilesEach; ++i) CHECK(v.add("fia", f));
  CHECK_FALSE(v.add("fia", f));
  CHECK(v.remove("fia", 3));
  CHECK(v.add("fia", f) == 21);
}
