#include <doctest.h>

#include <cmath>
#include <numbers>

#include "en/voice/recordings.hpp"
#include "en/voice/samples.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using namespace en::voice::test;
using Ask = SampleBook::Ask;
using What = SampleBook::Ask::What;

namespace {

Sound hum(double hz, int rate, double seconds, double height = 6000) {
  Sound s;
  s.rate = rate;
  for (int i = 0; i < static_cast<int>(seconds * rate); ++i) {
    s.samples.push_back(
        static_cast<std::int16_t>(std::lround(height * std::sin(2 * std::numbers::pi * hz * i / rate))));
  }
  return s;
}

GameLine line(std::uint32_t voice, std::uint32_t millis, bool sure = true) {
  return {{voice, 0}, millis, sure, "Invented line " + std::to_string(voice) + "."};
}

const std::vector<SamplePerson> kPeople = {
    {"wren", "Wren", {4100, 4101}}, {"miller", "The Miller", {4200}}, {"mute", "The Mute", {4300}}};
std::vector<GameSpeaker> speakers() {
  return {{10, {4100}, 3, 2}, {11, {4101, 4109}, 1, 1}, {20, {4200}, 2, 1}, {30, {9000}, 5, 5}, {40, {}, 1, 0}};
}

// A book whose list of speakers has come.
SampleBook known() {
  SampleBook b;
  b.people(kPeople);
  REQUIRE(b.next(true, false, {}) == Ask{What::Who, 0, {}, false});
  b.told_who(speakers());
  return b;
}

}  // namespace

TEST_CASE("samples: half the rate keeps a voice, and what is above it doesn't fold back") {
  const Sound low = half_rate(hum(1000, 48000, 1));
  CHECK(low.rate == 24000);
  CHECK(low.samples.size() == 24000);
  CHECK(loudness(low) == doctest::Approx(loudness(hum(1000, 24000, 1))).epsilon(0.02));
  CHECK(loudness(half_rate(hum(8000, 48000, 1))) == doctest::Approx(loudness(hum(8000, 24000, 1))).epsilon(0.05));
  CHECK(loudness(half_rate(hum(16000, 48000, 1))) < 0.01 * loudness(hum(1000, 24000, 1)));
  CHECK(half_rate(Sound{48000, {}}).samples.empty());
  CHECK(half_rate(Sound{48000, {5}}).samples.size() == 1);
}

TEST_CASE("samples: one is at one loudness, without silence at its ends, and of 3 to 30 seconds") {
  Sound quiet = hum(300, 48000, 8, 1200);
  quiet.samples.insert(quiet.samples.begin(), 48000, 0);  // a second of nothing before it
  const auto sample = sample_of(quiet, "Invented words.");
  REQUIRE(sample);
  CHECK(sample->words == "Invented words.");
  const auto back = read_wav(sample->wav);
  REQUIRE(back);
  CHECK(back->rate == 24000);
  CHECK(back->seconds() == doctest::Approx(8.1).epsilon(0.02));
  CHECK(loudness(*back) == doctest::Approx(0.1).epsilon(0.05));
  CHECK(read_wav(sample_of(hum(300, 22050, 5), "")->wav)->rate == 22050);  // as it is
  CHECK_FALSE(sample_of(hum(300, 48000, 2), ""));
  CHECK_FALSE(sample_of(hum(300, 24000, 31), ""));
  CHECK_FALSE(sample_of(Sound{}, ""));
  CHECK_FALSE(sample_of(Sound{48000, std::vector<std::int16_t>(48000 * 8, 0)}, ""));  // silence alone
  CHECK_FALSE(sample_of(Sound{96000, std::vector<std::int16_t>(96000 * 8, 900)}, ""));
}

TEST_CASE("samples: EldenNet picks longer than 3 seconds and shorter than 10, nearest to 8, its words sure") {
  const auto picked = [](std::vector<GameLine> l, std::vector<GameRecording> without = {}) {
    const GameLine* p = pick_line(l, without);
    return p == nullptr ? 0u : p->recording.voice;
  };
  CHECK(picked({}) == 0);
  CHECK(picked({line(1, 3'000), line(2, 10'000), line(3, 900), line(4, 40'000)}) == 0);
  CHECK(picked({line(1, 3'001), line(2, 12'000)}) == 1);
  CHECK(picked({line(1, 9'999)}) == 1);
  CHECK(picked({line(1, 4'000), line(2, 7'500), line(3, 9'000)}) == 2);
  CHECK(picked({line(2, 8'400), line(1, 7'600)}) == 1);  // alike: the first, whatever their order
  CHECK(picked({line(1, 8'000, false), line(2, 4'000)}) == 2);
  CHECK(picked({line(1, 8'000, false), line(2, 2'000)}) == 1);
  CHECK(picked({line(1, 8'000), line(2, 4'000)}, {{1, 0}}) == 2);
}

TEST_CASE("samples: who speaks is asked for once, for the page or for a voice, and matched by the bodies' rows") {
  SampleBook b;
  b.people(kPeople);
  CHECK_FALSE(b.next(false, false, {}).has_value());  // nobody needs it
  CHECK(b.next(false, true, {}) == Ask{What::Who, 0, {}, true});
  CHECK(b.who() == SampleBook::Who::Asked);
  CHECK_FALSE(b.next(true, true, {}).has_value());
  b.told_who(speakers());
  CHECK(b.who() == SampleBook::Who::Here);
  REQUIRE(b.entries().size() == 5);
  const SampleBook::Entry& wren = b.entries()[0];
  CHECK(wren.id == "wren");
  CHECK(wren.keys == std::vector<std::uint32_t>{10, 11});  // two talks, one person
  CHECK(wren.recordings == 4);
  CHECK(wren.fitting == 3);
  CHECK(b.entry("mute")->recordings == 0);
  CHECK(b.entry("speaker-30")->recordings == 5);
  CHECK_FALSE(b.entry("speaker-30")->ours);
  CHECK(b.entry("speaker-40")->rows.empty());

  SUBCASE("a game that tells of nobody is asked again only when the player says so") {
    SampleBook n;
    n.people(kPeople);
    CHECK(n.next(true, true, {}).has_value());
    n.told_who(std::nullopt);
    CHECK(n.who() == SampleBook::Who::None);
    CHECK_FALSE(n.next(true, true, {}).has_value());
    n.look_again();
    CHECK(n.next(true, true, {}) == Ask{What::Who, 0, {}, true});
  }
  SUBCASE("a reader that could not tell is asked again, and let be after a few tries") {
    b.open("wren");
    const std::optional<Ask> first = b.next(false, true, {});
    REQUIRE(first == Ask{What::Lines, 10, {}, true});
    CHECK_FALSE(b.next(false, true, {}).has_value());
    b.failed();
    CHECK(b.next(false, true, {}) == first);
    b.failed();
    CHECK(b.next(false, true, {}) == first);
    b.failed();  // the third: as if there were none, and their other talk is read all the same
    CHECK(b.next(false, true, {}) == Ask{What::Lines, 11, {}, true});
    b.told_lines(11, std::vector<GameLine>{line(110, 9'000)});
    CHECK(b.entry("wren")->use->recording == GameRecording{110, 0});
  }
  SUBCASE("a failure is never kept as if somebody had no voice") {
    b.open("miller");
    for (int i = 0; i < SampleBook::kTries; ++i) {
      REQUIRE(b.next(true, true, {}) == Ask{What::Lines, 20, {}, true});
      b.failed();
    }
    CHECK(b.entry("miller")->none);
    SampleBook next;  // the next start of the game
    next.people(kPeople);
    next.read_kept(b.take_kept().value(), "");
    CHECK_FALSE(next.entry("miller")->none);
  }
  SUBCASE("the player's choice outlives a reader that fails") {
    b.open("miller");
    REQUIRE(b.next(true, true, {}));
    b.told_lines(20, std::vector<GameLine>{line(200, 7'000), line(201, 5'000)});
    REQUIRE(b.choose("miller", {201, 0}));
    for (int i = 0; i < SampleBook::kTries; ++i) {
      REQUIRE(b.next(false, true, {}) == Ask{What::Sound, 0, {201, 0}, true});
      b.failed();
    }
    CHECK_FALSE(b.next(false, true, {}).has_value());
    CHECK(b.entry("miller")->use == SampleBook::Use{{201, 0}, 5'000, true});
    SampleBook next;
    next.people(kPeople);
    next.read_kept(b.take_kept().value(), "");
    next.open("miller");
    for (int i = 0; i < SampleBook::kTries; ++i) {
      REQUIRE(next.next(true, true, {}) == Ask{What::Lines, 20, {}, true});
      next.failed();
    }
    CHECK(next.entry("miller")->use == SampleBook::Use{{201, 0}, 5'000, true});
    next.look_again();
    CHECK(next.next(true, true, {}) == Ask{What::Who, 0, {}, true});
  }
  SUBCASE("a list that could not be read is asked for again") {
    SampleBook n;
    n.people(kPeople);
    for (int i = 0; i < SampleBook::kTries; ++i) {
      CHECK(n.next(true, false, {}).has_value());
      n.failed();
    }
    CHECK(n.who() == SampleBook::Who::None);
    CHECK_FALSE(n.next(true, true, {}).has_value());
  }
  SUBCASE("one that can't be heard waits for the next press") {
    REQUIRE(b.hear({300, 0}));
    REQUIRE(b.next(false, true, {}) == Ask{What::Sound, 0, {300, 0}, true});
    b.failed();
    CHECK_FALSE(b.hearing());
    CHECK(b.hear({300, 0}));
  }
}

TEST_CASE("samples: two of ours under one number each have its lines, and EldenNet isn't sure of either") {
  SampleBook b;
  b.people({{"elder", "The Elder", {5100}}, {"younger", "The Younger", {5200}}, {"wren", "Wren", {4100}}});
  REQUIRE(b.next(true, false, {}));
  b.told_who(std::vector<GameSpeaker>{{50, {5100, 5200}, 4, 2}, {10, {4100}, 3, 2}});
  CHECK(b.entry("elder")->unsure);
  CHECK(b.entry("younger")->unsure);
  CHECK_FALSE(b.entry("wren")->unsure);
  REQUIRE(b.entries().size() == 3);  // nobody besides: the number is theirs
  REQUIRE(b.next(true, false, {}) == Ask{What::Lines, 50, {}, false});
  b.told_lines(50, std::vector<GameLine>{line(1, 4000), line(2, 8000)});  // one answer for both
  REQUIRE(b.entry("elder")->use);
  CHECK(b.entry("elder")->use->recording == GameRecording{2, 0});
  CHECK(b.entry("younger")->use == b.entry("elder")->use);
  REQUIRE(b.choose("younger", {1, 0}));  // by ear, and for that one alone
  CHECK(b.entry("elder")->use->recording == GameRecording{2, 0});
}

TEST_CASE("samples: of two under one number each keeps the lines that their own talk says") {
  SampleBook b;
  b.people({{"elder", "The Elder", {5100, 5101}}, {"younger", "The Younger", {5200}}});
  REQUIRE(b.next(true, false, {}));
  b.told_who(std::vector<GameSpeaker>{{50, {5100, 5200}, 5, 4}});
  REQUIRE(b.next(true, false, {}) == Ask{What::Lines, 50, {}, false});
  const auto said_by = [](GameLine l, std::vector<std::uint32_t> rows) {
    l.rows = std::move(rows);
    return l;
  };
  SUBCASE("all told apart") {
    b.told_lines(50,
                 std::vector<GameLine>{said_by(line(1, 8'000), {5200}), said_by(line(2, 5'000), {5101}),
                                       said_by(line(3, 6'000), {5100}), said_by(line(4, 7'000), {5200, 9000})});
    CHECK_FALSE(b.entry("elder")->unsure);
    CHECK_FALSE(b.entry("younger")->unsure);
    CHECK(b.entry("elder")->recordings == 2);
    CHECK(b.entry("younger")->recordings == 2);
    CHECK(b.entry("elder")->use->recording == GameRecording{3, 0});
    CHECK(b.entry("younger")->use->recording == GameRecording{1, 0});
    CHECK_FALSE(b.choose("elder", {1, 0}));  // the other's
  }
  SUBCASE("a talk that is both's: they keep it, and EldenNet isn't sure") {
    b.told_lines(50, std::vector<GameLine>{said_by(line(1, 8'000), {5101, 5200}), said_by(line(2, 5'000), {5200})});
    CHECK(b.entry("elder")->unsure);
    CHECK(b.entry("younger")->unsure);
    CHECK(b.entry("elder")->recordings == 1);
    CHECK(b.entry("elder")->use->recording == GameRecording{1, 0});
  }
  SUBCASE("one that no talk of theirs says is nobody's for sure, and picked last") {
    b.told_lines(
        50, std::vector<GameLine>{line(1, 8'000), said_by(line(2, 4'000), {5100}), said_by(line(3, 8'000), {9000})});
    CHECK(b.entry("elder")->unsure);
    CHECK(b.entry("elder")->recordings == 3);
    CHECK(b.entry("elder")->use->recording == GameRecording{2, 0});
    CHECK(b.entry("younger")->recordings == 2);
    CHECK(b.entry("younger")->use->recording == GameRecording{1, 0});
  }
}

TEST_CASE("samples: a speaker without a body on any map is found by the number their lines begin with") {
  SampleBook b;
  b.people({{"guide", "The Guide", {5100}, 70}, {"twin", "Her Twin", {5200}, 71}, {"mute", "The Mute", {}, 0}});
  REQUIRE(b.next(true, false, {}));
  b.told_who(std::vector<GameSpeaker>{{0, {}, 1, 1, {}}, {70, {}, 9, 4, {}}, {71, {5300}, 3, 1, {781}}});
  REQUIRE(b.entry("guide") != nullptr);
  CHECK(b.entry("guide")->keys == std::vector<std::uint32_t>{70});
  CHECK(b.entry("guide")->recordings == 9);
  CHECK_FALSE(b.entry("guide")->unsure);
  CHECK(b.entry("twin")->keys == std::vector<std::uint32_t>{71});  // the number is hers, the body beside it a stranger's
  CHECK(b.entry("twin")->unsure);
  CHECK(b.entry("mute")->keys.empty());  // nobody's number is 0
  SampleBook with;  // somebody with a voice by their body gets no stranger's too
  with.people({{"guide", "The Guide", {5100}, 71}});
  REQUIRE(with.next(true, false, {}));
  with.told_who(std::vector<GameSpeaker>{{70, {5100}, 9, 4, {}}, {71, {5300}, 3, 1, {}}});
  CHECK(with.entry("guide")->keys == std::vector<std::uint32_t>{70});
  CHECK_FALSE(with.entry("guide")->unsure);
  SampleBook next;  // kept and read back with the rest
  next.read_kept(b.take_kept().value(), "");
  next.people({{"guide", "The Guide", {5100}, 70}});
  CHECK(next.entry("guide")->keys == std::vector<std::uint32_t>{70});
}

// The guide of the real game: her lines begin with 100 and are said by talk 3000, and somebody else's begin with 300.
TEST_CASE("samples: the number of the talk that says the lines makes them nobody's (the owner, prealpha.14)") {
  SampleBook b;
  b.people({{"guide", "The Guide", {5100}, 100}, {"mistress", "The Mistress", {5200}, 300}});
  REQUIRE(b.next(true, false, {}));
  b.told_who(std::vector<GameSpeaker>{{100, {}, 41, 20, {3000}}, {300, {5200}, 161, 80, {300000}}});
  CHECK(b.entry("guide")->keys == std::vector<std::uint32_t>{100});
  CHECK(b.entry("guide")->recordings == 41);
  CHECK_FALSE(b.entry("guide")->unsure);
  CHECK(b.entry("mistress")->keys == std::vector<std::uint32_t>{300});
  CHECK(b.entry("mistress")->recordings == 161);
}

TEST_CASE("samples: a line said slowly gives way to one said as people speak (the owner, prealpha.18)") {
  const auto said = [](std::uint32_t voice, std::uint32_t millis, std::uint32_t pace) {
    return GameLine{{voice, 0}, millis, true, std::string(pace * millis / 1000, 'x')};
  };
  const auto picked = [](std::vector<GameLine> l) { return pick_line(l)->recording.voice; };
  CHECK(pace_of("", 8'000) == 0);
  CHECK(pace_of("abcd", 0) == 0);
  CHECK(pace_of("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", 1'000) == 4);  // letters, not bytes
  CHECK(picked({said(1, 8'000, 6), said(2, 5'000, 15)}) == 2);     // six letters a second: a voice with long rests
  CHECK(picked({said(1, 8'000, 13), said(2, 7'000, 15)}) == 2);
  CHECK(picked({said(1, 8'000, 13), said(2, 4'000, 15)}) == 1);  // a little slow is better than half as long
  CHECK(picked({said(1, 8'000, 6), said(2, 6'000, 7)}) == 1);    // where all are slow, as before
  CHECK(picked({said(1, 8'000, 20), said(2, 7'900, 15)}) == 1);
  GameLine unsure = said(3, 8'000, 15);
  unsure.sure = false;
  CHECK(picked({said(1, 8'000, 6), unsure}) == 1);  // a sample's words must be its own before all
}

TEST_CASE("samples: a sample that the model keeps running on with is given up for another, twice at the most") {
  SampleBook b = known();
  const std::vector<std::string> near = {"miller"};
  const auto speaks = [&] { return b.samples().find("miller")->second; };
  REQUIRE(b.next(true, false, near) == Ask{What::Lines, 20, {}, true});
  b.told_lines(20, std::vector<GameLine>{line(200, 8'000), line(201, 7'000), line(202, 6'000), line(203, 5'000)});
  const auto comes = [&](std::uint32_t voice, double hz) {
    REQUIRE(b.next(true, false, near) == Ask{What::Sound, 0, {voice, 0}, true});
    b.told_sound({voice, 0}, hum(hz, 48000, 6));
  };
  comes(200, 200);
  const std::string first = speaks()->id;

  SUBCASE("another recording, the old one speaking until it has come; and the list keeps it so") {
    CHECK_FALSE(b.said(first, true));
    CHECK_FALSE(b.said(first, true));  // nobody else has said anything: the server may be slow with everybody
    for (int i = 0; i < 3; ++i) CHECK_FALSE(b.said("another's", false));
    b.read_kept("", "g");
    (void)b.take_kept();
    CHECK(b.said(first, true));
    CHECK(speaks()->id == first);
    CHECK(b.entry("miller")->use->recording.voice == 201);
    const auto kept = b.take_kept();
    REQUIRE(kept);
    comes(201, 220);
    const std::string second = speaks()->id;
    CHECK(second != first);
    CHECK_FALSE(b.said(first, true));  // a late word of the old one says nothing about the new
    CHECK_FALSE(b.said(second, true));
    CHECK(b.said(second, true));
    comes(202, 240);
    const std::string third = speaks()->id;
    for (int i = 0; i < 5; ++i) CHECK_FALSE(b.said(third, true));  // no more than twice
    CHECK(speaks()->id == third);

    SampleBook again;
    again.people(kPeople);
    again.read_kept(*kept, "g");
    REQUIRE(again.next(true, false, near) == Ask{What::Lines, 20, {}, true});
    again.told_lines(20, std::vector<GameLine>{line(200, 8'000), line(201, 7'000)});
    CHECK(again.entry("miller")->use->recording.voice == 201);
    again.look_again();
    REQUIRE(again.next(true, false, near)->what == What::Who);
  }
  SUBCASE("as good as the others', now and then late: it stays") {
    for (int i = 0; i < 3; ++i) CHECK_FALSE(b.said("another's", false));
    CHECK_FALSE(b.said(first, true));
    for (int i = 0; i < 4; ++i) CHECK_FALSE(b.said(first, false));
    CHECK_FALSE(b.said(first, true));  // one in five
    CHECK(b.entry("miller")->use->recording.voice == 200);
  }
  SUBCASE("a server that is slow with everybody has no fault of the sample's") {
    for (int i = 0; i < 4; ++i) CHECK_FALSE(b.said("another's", i % 2 == 0));
    for (int i = 0; i < 4; ++i) CHECK_FALSE(b.said(first, true));
  }
  SUBCASE("the player's choice stays, whatever becomes of it") {
    b.open("miller");
    REQUIRE(b.choose("miller", {203, 0}));
    comes(203, 260);
    for (int i = 0; i < 4; ++i) CHECK_FALSE(b.said("another's", false));
    for (int i = 0; i < 4; ++i) CHECK_FALSE(b.said(speaks()->id, true));
    CHECK(b.entry("miller")->use == SampleBook::Use{{203, 0}, 5'000, true});
  }
}

TEST_CASE("samples: a sample is given up only where there is another") {
  SampleBook b = known();
  const std::vector<std::string> near = {"miller"};
  REQUIRE(b.next(true, false, near).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 8'000), line(201, 2'000)});
  REQUIRE(b.next(true, false, near) == Ask{What::Sound, 0, {200, 0}, true});
  b.told_sound({200, 0}, hum(300, 48000, 6));
  const std::string only = b.samples().find("miller")->second->id;
  for (int i = 0; i < 4; ++i) (void)b.said("another's", false);
  for (int i = 0; i < 4; ++i) (void)b.said(only, true);
  CHECK(b.entry("miller")->use == SampleBook::Use{{200, 0}, 8'000, false});
  CHECK(b.samples().find("miller")->second->id == only);
  CHECK(b.next(true, false, near) != Ask{What::Sound, 0, {200, 0}, true});  // and isn't read anew
}

TEST_CASE("samples: with a list by the former rule and game files that can't be read, the reader isn't asked for ever") {
  std::vector<SamplePerson> people;
  std::vector<GameSpeaker> all;
  for (std::uint32_t i = 0; i < 8; ++i) {  // more than are held at once
    people.push_back({"p" + std::to_string(i), "P", {5000 + i}});
    all.push_back({50 + i, {5000 + i}, 1, 1});
  }
  SampleBook first;
  first.people(people);
  REQUIRE(first.next(true, false, {}).has_value());
  first.told_who(all);
  for (std::uint32_t i = 0; i < 8; ++i) {
    REQUIRE(first.next(true, false, {}) == Ask{What::Lines, 50 + i, {}, false});
    first.told_lines(50 + i, std::vector<GameLine>{line(500 + i, 8'000)});
    REQUIRE(first.next(true, false, {}) == Ask{What::Sound, 0, {500 + i, 0}, false});
    first.told_sound({500 + i, 0}, hum(200 + 10 * i, 48000, 6));
  }
  first.read_kept("", "g");
  std::string former = *first.take_kept();
  const std::string now = "\"picks\": 2,";
  former.erase(former.find(now), now.size());

  bool failing = false;
  SUBCASE("the reader fails") { failing = true; }
  SUBCASE("the reader finds no line of theirs any more") { failing = false; }
  SampleBook b;
  b.people(people);
  b.read_kept(former, "g");
  for (const SampleBook::File& f : first.take_files()) b.read_sample(f.id, f.wav, f.words);
  int asked = 0;
  while (asked < 500) {
    const std::optional<Ask> a = b.next(true, false, {});
    if (!a) break;
    ++asked;
    if (failing) {
      b.failed();
    } else {
      b.told_lines(a->key, std::vector<GameLine>{});
    }
  }
  CHECK(asked <= 8 * SampleBook::kTries);
  CHECK(b.samples().size() == 8);  // and all of them keep the voice they had
  b.look_again();
  CHECK(b.next(true, false, {})->what == What::Who);
}

TEST_CASE("samples: what EldenNet chose by the former rule is chosen anew, its file speaking until then") {
  SampleBook b = known();
  const std::vector<std::string> near = {"miller"};
  REQUIRE(b.next(true, false, near).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 8'000)});
  REQUIRE(b.next(true, false, near).has_value());
  b.told_sound({200, 0}, hum(300, 48000, 8));
  b.read_kept("", "g");
  std::string kept = *b.take_kept();
  const auto file = b.take_files();
  const std::string now = "\"picks\": 2,";
  REQUIRE(kept.find(now) != std::string::npos);
  std::string former = kept;
  former.erase(former.find(now), now.size());  // as EldenNet wrote it up to prealpha.18
  for (const bool player : {false, true}) {
    SampleBook next;
    next.people(kPeople);
    std::string text = former;
    if (player) text.replace(text.find("\"player\": false"), 15, "\"player\": true");
    next.read_kept(text, "g");
    next.read_sample("miller", file[0].wav, file[0].words);
    CHECK(next.samples().contains("miller"));
    CHECK(next.entry("miller")->use.has_value() == player);
    // To the page they have a voice all the while, which somebody else may have too.
    REQUIRE(next.entry("miller")->in_use());
    CHECK(next.entry("miller")->in_use()->player == player);
    CHECK(next.entry("miller")->in_use()->millis == 8'000);
    CHECK(next.entry("miller")->ready());
    CHECK_FALSE(next.entry("wren")->in_use());
    CHECK_FALSE(next.entry("wren")->ready());
    if (player) continue;
    REQUIRE(next.next(true, false, near) == Ask{What::Lines, 20, {}, true});
    next.told_lines(20, std::vector<GameLine>{line(200, 8'000), {{201, 0}, 6'000, true, std::string(90, 'x')}});
    CHECK(next.entry("miller")->use->recording.voice == 201);
    CHECK(next.next(true, false, near) == Ask{What::Sound, 0, {201, 0}, true});
    CHECK(next.entry("miller")->in_use()->recording.voice == 201);
    CHECK_FALSE(next.entry("miller")->ready());  // the new one is on its way
  }
  // By today's rule: as it was, and nothing is asked for again.
  SampleBook same;
  same.people(kPeople);
  same.read_kept(kept, "g");
  same.read_sample("miller", file[0].wav, file[0].words);
  CHECK(same.next(true, false, near) == Ask{What::Lines, 10, {}, false});
}

TEST_CASE("samples: the one spoken with first, their lines, then the sound; the sample is a file of its own") {
  SampleBook b = known();
  const std::vector<std::string> near = {"stranger", "miller"};
  CHECK(b.next(true, false, near) == Ask{What::Lines, 20, {}, true});
  CHECK_FALSE(b.next(true, false, near).has_value());  // one at a time
  b.told_lines(99, {});                                // of a question nobody asked
  b.told_lines(20, std::vector<GameLine>{line(201, 5'000), line(200, 7'000)});
  CHECK(b.entry("miller")->use == SampleBook::Use{{200, 0}, 7'000, false});
  CHECK(b.next(true, false, near) == Ask{What::Sound, 0, {200, 0}, true});
  const std::uint64_t before = b.samples_change();
  b.told_sound({200, 0}, hum(300, 48000, 7));
  CHECK(b.samples_change() > before);
  REQUIRE(b.samples().contains("miller"));
  CHECK(b.samples().find("miller")->second->words == "Invented line 200.");
  const auto files = b.take_files();
  REQUIRE(files.size() == 1);
  CHECK(files[0].id == "miller");
  CHECK(files[0].wav == b.samples().find("miller")->second->wav);
  CHECK(files[0].words == "Invented line 200.");
  CHECK(b.take_files().empty());

  // Then the others in their own time: every talk of theirs before one is picked.
  CHECK(b.next(true, false, near) == Ask{What::Lines, 10, {}, false});
  b.told_lines(10, std::vector<GameLine>{line(100, 2'000), line(101, 4'000), line(102, 9'000)});
  CHECK_FALSE(b.entry("wren")->use.has_value());
  CHECK(b.next(true, false, near) == Ask{What::Lines, 11, {}, false});
  b.told_lines(11, std::vector<GameLine>{line(110, 8'000, false)});
  CHECK(b.entry("wren")->use->recording.voice == 102);
  CHECK(b.next(true, false, near) == Ask{What::Sound, 0, {102, 0}, false});

  SUBCASE("a recording that makes no sample gives way to the next, and to none in the end") {
    b.told_sound({102, 0}, hum(300, 48000, 2));  // 9 seconds told, 2 of sound
    CHECK(b.entry("wren")->use->recording.voice == 101);
    CHECK(b.next(true, false, near) == Ask{What::Sound, 0, {101, 0}, false});
    b.told_sound({101, 0}, std::nullopt);
    CHECK(b.next(true, false, near) == Ask{What::Sound, 0, {110, 0}, false});
    b.told_sound({110, 0}, hum(300, 48000, 8));
    CHECK(b.samples().find("wren")->second->words.empty());  // its words aren't surely its own
    CHECK_FALSE(b.next(true, false, near).has_value());
  }
  SUBCASE("nobody is asked for whom the game has nothing for") {
    b.told_sound({102, 0}, hum(300, 48000, 9));
    CHECK_FALSE(b.next(true, false, std::vector<std::string>{"mute", "speaker-30"}).has_value());
  }
}

TEST_CASE("samples: the player hears one, chooses another, and has EldenNet's choice back") {
  SampleBook b = known();
  b.open("wren");
  CHECK_FALSE(b.lines("wren"));
  CHECK(b.next(false, true, {}) == Ask{What::Lines, 10, {}, true});  // for the page, with no server
  b.told_lines(10, std::vector<GameLine>{line(100, 2'000), line(102, 8'000), line(101, 5'000)});
  CHECK(b.next(false, true, {}) == Ask{What::Lines, 11, {}, true});
  b.told_lines(11, std::vector<GameLine>{line(110, 6'000)});
  REQUIRE(b.lines("wren"));
  CHECK(b.lines("wren")->size() == 4);
  CHECK(b.lines("wren")->front().recording.voice == 100);  // by their numbers, which is the talk's order
  CHECK_FALSE(b.next(false, true, {}).has_value());        // nobody speaks yet: no sound is taken out

  CHECK(b.hear({110, 0}));
  CHECK_FALSE(b.hear({101, 0}));  // one at a time
  CHECK(b.next(false, true, {}) == Ask{What::Sound, 0, {110, 0}, true});
  b.told_sound({110, 0}, hum(300, 48000, 6));
  CHECK(b.take_heard()->rate == 48000);
  CHECK_FALSE(b.take_heard().has_value());
  CHECK(b.samples().empty());

  CHECK_FALSE(b.choose("wren", {100, 0}));  // too short to speak from
  CHECK_FALSE(b.choose("wren", {999, 0}));
  CHECK_FALSE(b.choose("miller", {200, 0}));  // not opened
  CHECK(b.choose("wren", {101, 0}));
  CHECK(b.entry("wren")->use == SampleBook::Use{{101, 0}, 5'000, true});
  CHECK(b.next(false, true, {}) == Ask{What::Sound, 0, {101, 0}, true});
  b.told_sound({101, 0}, hum(300, 48000, 5));
  CHECK(b.samples().find("wren")->second->words == "Invented line 101.");

  // The old one speaks until the new one has come.
  CHECK(b.choose_own("wren"));
  CHECK(b.entry("wren")->use == SampleBook::Use{{102, 0}, 8'000, false});
  CHECK(b.samples().find("wren")->second->words == "Invented line 101.");
  CHECK(b.next(true, true, std::vector<std::string>{"wren"}) == Ask{What::Sound, 0, {102, 0}, true});
  b.told_sound({102, 0}, hum(300, 48000, 8));
  CHECK(b.samples().find("wren")->second->words == "Invented line 102.");
}

TEST_CASE("samples: heard before chosen, one sound serves both") {
  SampleBook b = known();
  b.open("miller");
  REQUIRE(b.next(true, true, {}).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 7'000)});
  CHECK(b.hear({200, 0}));
  CHECK(b.next(true, true, {}) == Ask{What::Sound, 0, {200, 0}, true});
  b.told_sound({200, 0}, hum(300, 48000, 7));
  CHECK(b.take_heard().has_value());
  CHECK(b.samples().contains("miller"));
}

TEST_CASE("samples: what was chosen is kept, and read back with the files") {
  SampleBook b = known();
  b.open("miller");
  REQUIRE(b.next(true, true, {}).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 7'000), line(201, 5'000)});
  REQUIRE(b.choose("miller", {201, 0}));
  REQUIRE(b.next(true, true, {}).has_value());
  b.told_sound({201, 0}, hum(300, 48000, 5));
  CHECK(b.nameless(8) == std::vector<std::uint32_t>{9000});
  const std::string most(127, 'n');  // and a letter of two bytes, which the end of the room would cut in two
  b.told_name(9000, most + "\xC3\xA9 Invented");
  CHECK(b.nameless(8).empty());
  b.read_kept("", "1.0.0.0-ww");
  const auto kept = b.take_kept();
  REQUIRE(kept.has_value());
  CHECK_FALSE(b.take_kept().has_value());
  CHECK(kept->find("Invented line") == std::string::npos);  // no words in it
  const auto file = b.take_files();
  REQUIRE(file.size() == 1);

  SampleBook again;
  again.people(kPeople);
  again.read_kept(*kept, "1.0.0.0-ww");
  again.read_sample("miller", file[0].wav, file[0].words);
  CHECK(again.who() == SampleBook::Who::Here);
  CHECK(again.entry("miller")->use == SampleBook::Use{{201, 0}, 5'000, true});
  CHECK(again.entry("speaker-30")->name == most);
  CHECK(again.samples().contains("miller"));
  CHECK(again.next(true, false, std::vector<std::string>{"miller"}) ==
        Ask{What::Lines, 10, {}, false});  // not the miller

  // Another version of the game: who speaks is asked for anew, and the choice stays.
  SampleBook newer;
  newer.read_kept(*kept, "1.0.0.1-ww");
  newer.read_sample("miller", file[0].wav, file[0].words);
  newer.people(kPeople);
  CHECK(newer.who() == SampleBook::Who::NotAsked);
  CHECK(newer.samples().contains("miller"));
  CHECK(newer.next(true, false, {}) == Ask{What::Who, 0, {}, false});
  newer.told_who(speakers());
  CHECK(newer.entry("miller")->use->player);
  CHECK(newer.samples().contains("miller"));

  // A file nobody chose is not spoken from, and a kept file that is none does no harm.
  SampleBook odd;
  odd.people(kPeople);
  for (const char* text :
       {"", "{", "[]", R"({"schema":2})", R"({"schema":1,"game":"g","people":7,"speakers":[1,{"key":-3}]})",
        R"({"schema":1,"game":"g","people":{"wren":{"voice":"x","which":0,"millis":1}}})"}) {
    odd.read_kept(text, "g");
    odd.read_sample("wren", file[0].wav, "");
    CHECK(odd.samples().empty());
    CHECK(odd.who() == SampleBook::Who::NotAsked);
  }
}

TEST_CASE("samples: a list that isn't of this form is told apart, so that nobody writes over it") {
  SampleBook b = known();
  b.read_kept("", "g");
  REQUIRE(b.next(true, false, std::vector<std::string>{"miller"}) == Ask{What::Lines, 20, {}, true});
  b.told_lines(20, std::vector<GameLine>{line(200, 7'000)});
  const auto kept = b.take_kept();
  REQUIRE(kept);
  CHECK(SampleBook::is_kept(*kept));
  CHECK(SampleBook::is_kept(R"({"schema":1,"people":{}})"));
  for (const char* text :
       {"", "{", "[]", R"({"schema":2,"people":{}})", R"({"schema":1})", R"({"schema":1,"people":7})"}) {
    CHECK_FALSE(SampleBook::is_kept(text));
  }
  CHECK_FALSE(SampleBook::is_kept(kept->substr(0, kept->size() / 2)));
}

TEST_CASE("samples: a choice whose sound hadn't come when the game ended is asked for again, not taken for the old") {
  SampleBook b = known();
  const std::vector<GameLine> lines = {line(200, 7'000), line(201, 5'000)};
  REQUIRE(b.next(true, false, std::vector<std::string>{"miller"}) == Ask{What::Lines, 20, {}, true});
  b.told_lines(20, lines);
  REQUIRE(b.next(true, false, std::vector<std::string>{"miller"}) == Ask{What::Sound, 0, {200, 0}, true});
  b.told_sound({200, 0}, hum(300, 48000, 7));
  const auto file = b.take_files();
  REQUIRE(file.size() == 1);
  b.open("miller");
  REQUIRE(b.choose("miller", {201, 0}));
  b.read_kept("", "g");
  const auto kept = b.take_kept();
  REQUIRE(kept.has_value());
  REQUIRE(b.take_files().empty());  // the game ends here

  SampleBook again;
  again.people(kPeople);
  again.read_kept(*kept, "g");
  again.read_sample("miller", file[0].wav, file[0].words);
  const SampleBook::Entry* e = again.entry("miller");
  CHECK(e->use->recording == GameRecording{201, 0});
  CHECK(e->made == GameRecording{200, 0});  // they speak from the old one until the new one is here
  CHECK(again.samples().contains("miller"));
  REQUIRE(again.next(true, false, std::vector<std::string>{"miller"}) == Ask{What::Lines, 20, {}, true});
  again.told_lines(20, lines);
  REQUIRE(again.next(true, false, std::vector<std::string>{"miller"}) == Ask{What::Sound, 0, {201, 0}, true});
  again.told_sound({201, 0}, hum(300, 48000, 5));
  CHECK(again.entry("miller")->made == GameRecording{201, 0});
}

TEST_CASE("samples: whoever the game has no name for keeps no other from theirs") {
  SampleBook b;
  b.people(kPeople);
  REQUIRE(b.next(true, true, {}).has_value());
  std::vector<GameSpeaker> all;
  for (std::uint32_t i = 0; i < 40; ++i) all.push_back({100 + i, {9000 + 2 * i, 9001 + 2 * i}, 1, 1});
  b.told_who(all);
  // The game names every fourth of them, and a fifth by their second body alone.
  const auto told = [](std::uint32_t row) {
    return (row - 9000) % 8 == 0 || row == 9003 ? "Invented " + std::to_string(row) : std::string();
  };
  for (int i = 0; i < 20; ++i) {
    for (const std::uint32_t row : b.nameless(4)) b.told_name(row, told(row));
  }
  CHECK(b.nameless(4).empty());
  std::size_t named = 0;
  for (const SampleBook::Entry& e : b.entries()) named += !e.ours && !e.name.empty() ? 1 : 0;
  CHECK(named == 11);
  CHECK(b.entry("speaker-101")->name == "Invented 9003");
  CHECK(b.entry("speaker-136")->name == "Invented 9072");
}

TEST_CASE("samples: switched off, nobody speaks from the game, and the files go") {
  SampleBook b = known();
  const std::vector<std::string> near = {"miller"};
  REQUIRE(b.next(true, false, near).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 7'000)});
  REQUIRE(b.next(true, false, near).has_value());
  b.told_sound({200, 0}, hum(300, 48000, 7));
  (void)b.take_files();
  b.allow(false);
  CHECK(b.samples().empty());
  const auto files = b.take_files();
  REQUIRE(files.size() == 1);
  CHECK(files[0].id == "miller");
  CHECK(files[0].wav.empty());
  CHECK_FALSE(b.next(true, false, near).has_value());
  b.open("wren");
  CHECK(b.next(true, true, near) == Ask{What::Lines, 10, {}, true});  // the page still shows and plays them
  b.told_lines(10, std::vector<GameLine>{});
  b.allow(true);
  CHECK(b.entry("miller")->use.has_value());
}

TEST_CASE("samples: the player's own file goes before the game's, and everyone's after it") {
  SampleBook b = known();
  const std::vector<std::string> near = {"miller"};
  REQUIRE(b.next(true, false, near).has_value());
  b.told_lines(20, std::vector<GameLine>{line(200, 7'000)});
  REQUIRE(b.next(true, false, near).has_value());
  b.told_sound({200, 0}, hum(300, 48000, 7));
  const std::vector<Person> people = {{"miller", "The Miller"}, {"wren", "Wren"}};
  const auto none = give({}, people, b.samples());
  CHECK(none.from_game == 1);
  CHECK(none.samples.contains("miller"));
  const Recording own = judge_recording("miller", write_wav(hum(200, 24000, 5)), "Their own words.");
  const auto given = give(std::vector<Recording>{own}, people, b.samples());
  CHECK(given.from_game == 0);
  CHECK(given.samples.find("miller")->second->words == "Their own words.");
}
