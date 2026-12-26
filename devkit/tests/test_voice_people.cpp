#include <doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/dk/sound_bank.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/dk/voice_names.hpp"
#include "en/dk/voice_people.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"

// Banks and recordings made up here: none holds a sound, and no number is one of the game's.
using namespace en::dk;
using invented::BankSpec;
using invented::RecordingSpec;
using Sayings = std::vector<std::pair<std::int32_t, std::uint32_t>>;  // a voice and its milliseconds

namespace {

// An event that plays one sound, by a name of its own.
void line_named(BankSpec& bank, std::string_view name, std::uint32_t recording) {
  bank.line(1, recording);
  bank.events.back().number = sound_name_hash(name);
}

struct Voices {
  invented::Game game;
  BankSpec bank;
  std::optional<VoiceBanks> banks;

  void recording(std::uint32_t number, const RecordingSpec& spec) {
    game.put(recording_path(number, 0), invented::recording(spec), false);
  }
  void open_banks() {
    game.put(voice_bank_path(100, 0), invented::sound_bank(bank), false);
    static_cast<void>(game.open());
    auto read = VoiceBanks::open(*game.install);
    REQUIRE(read);
    banks.emplace(std::move(*read));
  }
  VoicePeople open(std::vector<std::int32_t> numbers) {
    open_banks();
    auto people = VoicePeople::open(*game.install, *banks, std::move(numbers));
    REQUIRE(people);
    return std::move(*people);
  }
};

Sayings said(const VoicePeople& all, const VoicePeople::Person& p) {
  Sayings out;
  for (const auto& s : all.sayings(p)) out.emplace_back(s.voice, s.millis);
  return out;
}

}  // namespace

TEST_CASE("voice banks: the way from a voice, over several banks") {
  invented::Game game;
  BankSpec first, second;
  first.line(1, 900, 1), first.line(2, 901, 2);
  first.recordings = {{900, invented::Bytes(10)}};
  second.line(1, 900, 0), second.line(3, 902, 0);
  second.recordings = {{900, invented::Bytes(20)}};
  second.sounds.push_back({.number = 9, .recording = 3, .packer = 0x0065'0002});
  second.actions.push_back({10, 9});
  second.events.push_back({sound_name_hash(voice_event_name(4)), {10}});
  game.put(voice_bank_path(5, 1), invented::sound_bank(first), false);
  game.put(voice_bank_path(6, 0), invented::sound_bank(second), false);
  game.put(voice_bank_path(7, 0), invented::Bytes(9), false);
  game.put(recording_path(901, 6), invented::Bytes(32), false);
  static_cast<void>(game.open());
  const auto banks = VoiceBanks::open(*game.install);
  REQUIRE(banks);
  REQUIRE(banks->banks().size() == 3);
  CHECK(banks->banks()[0].folder == 1);
  CHECK(banks->banks()[1].made == 1);
  CHECK(banks->banks()[2].why->kind == FaultKind::Malformed);
  REQUIRE(banks->recordings().size() == 3);
  CHECK(std::vector(banks->played(1)->begin(), banks->played(1)->end()) == std::vector<std::uint32_t>{0});
  CHECK(banks->played(4)->empty());
  CHECK_FALSE(banks->played(5));
  CHECK_FALSE(banks->played(0));
  CHECK_FALSE(banks->played(-1));
  const auto& whole = banks->recordings()[0];
  CHECK(whole.lies == SoundBank::Lies::InBank);
  CHECK(whole.bank == 1);
  CHECK(banks->place(*game.install, whole)->bytes == 20);
  CHECK(banks->place(*game.install, banks->recordings()[1])->own == 6);
  CHECK(banks->place(*game.install, banks->recordings()[2]).error().kind == FaultKind::NotFound);
}

TEST_CASE("voice people: one speaker for all voices that begin alike, each recording with its length") {
  Voices v;
  v.recording(1, {.seconds = 3});
  v.recording(2, {.seconds = 3.5});
  v.recording(3, {.seconds = 9.99});
  v.recording(4, {.seconds = 10});
  v.recording(5, {.seconds = 0.4});
  v.bank.line(712'000'010, 1), v.bank.line(712'999'999, 2), v.bank.line(713'000'000, 3), v.bank.line(712'500'000, 4);
  v.bank.line(5'000, 5);
  const VoicePeople all = v.open({713'000'000, 712'999'999, 712'000'010, 712'000'010, 712'500'000, 5'000, 0, -1, 712'000'011});
  REQUIRE(all.people().size() == 3);
  CHECK(all.people()[0].key == 0);
  CHECK(all.people()[0].fitting == 0);
  CHECK(said(all, all.people()[0]) == Sayings{{5'000, 400}});
  CHECK(all.people()[1].key == 712);
  CHECK(all.people()[1].fitting == 1);  // neither 3 s nor 10
  CHECK(said(all, all.people()[1]) == Sayings{{712'000'010, 3'000}, {712'500'000, 10'000}, {712'999'999, 3'500}});
  CHECK(all.people()[2].key == 713);
  CHECK(all.people()[2].fitting == 1);
  CHECK(all.find(712) == &all.people()[1]);
  CHECK(all.find(711) == nullptr);
  CHECK(all.find(999) == nullptr);
  CHECK(all.passed_over() == 0);
}

TEST_CASE("voice people: a voice with several recordings has a saying for each, and none is sure") {
  Voices v;
  v.recording(7, {.seconds = 4}), v.recording(8, {.seconds = 5}), v.recording(9, {.channels = 2, .seconds = 6});
  v.recording(10, {.packing = 1, .seconds = 8, .head = 0x18}), v.recording(11, {.seconds = 61});
  v.bank.line(712'000'001, 7), v.bank.line(712'000'001, 9), v.bank.line(712'000'001, 8), v.bank.line(712'000'002, 8);
  v.bank.line(713'000'001, 10), v.bank.line(714'000'001, 11), v.bank.line(715'000'001, 12);  // the last isn't there
  const VoicePeople all = v.open({712'000'001, 712'000'002, 713'000'001, 714'000'001, 715'000'001});
  REQUIRE(all.people().size() == 1);
  const auto s = all.sayings(all.people()[0]);
  REQUIRE(s.size() == 3);
  CHECK((s[0].which == 0 && s[0].millis == 4'000 && !s[0].sure));
  CHECK((s[1].which == 1 && s[1].millis == 5'000 && !s[1].sure));
  CHECK((s[2].voice == 712'000'002 && s[2].which == 0 && s[2].sure));
  CHECK(s[1].recording == s[2].recording);
  CHECK(all.passed_over() == 4);  // two channels, another packing, too long, and gone
  // The same way leads to the recording's place.
  const auto plays = v.banks->played(712'000'001);
  REQUIRE(plays);
  CHECK((*plays)[s[1].which] == s[1].recording);
}

TEST_CASE("voice people: whose bodies they are, by what their talks begin with") {
  Voices v;
  v.recording(1, {.seconds = 4});
  v.bank.line(712'000'001, 1), v.bank.line(713'000'001, 1);
  VoicePeople all = v.open({712'000'001, 713'000'001});
  const std::vector<TalkingBody> bodies = {{711'000'000, 1}, {712'000'000, 30}, {712'000'000, 20}, {712'005'000, 20},
                                           {712'999'999, 0}, {712'999'999, -1}, {714'000'000, 5}};
  all.stand(bodies);
  all.stand(bodies);  // told twice, it stays the same
  CHECK(all.find(712)->rows == std::vector<std::int32_t>{20, 30});
  CHECK(all.find(712)->talks == std::vector<std::uint32_t>{712'000'000, 712'005'000, 712'999'999});
  CHECK(all.find(713)->rows.empty());
  CHECK(all.find(713)->talks.empty());
  CHECK(all.rows_saying(712'000'001).empty());
}

TEST_CASE("voice people: longer numbers whose events have a beginning that nobody told") {
  Voices v;
  v.recording(1, {.seconds = 4});
  v.recording(2, {.seconds = 5});
  std::vector<std::int32_t> numbers = {712'000'000, 713'000'000, 0, -5};
  v.bank.line(712'000'000, 1), v.bank.line(713'000'000, 1);
  for (int i = 0; i < 30; ++i) line_named(v.bank, "Rustle_" + std::to_string(i * 7919), 1);
  // Three quarters of the longer numbers have an event, and one has it under the usual name.
  for (std::int32_t i = 0; i < 80; ++i) {
    numbers.push_back(1'712'000'000 + (i % 2) * 11'000'000 + i * 10);
    if (i % 4 != 3) line_named(v.bank, "Play_Odd01_" + std::to_string(numbers.back()), i == 0 ? 2 : 1);
  }
  v.bank.line(1'500'000'000, 1), numbers.push_back(1'500'000'000);
  v.open_banks();
  CHECK_FALSE(v.banks->played(1'712'000'000));
  CHECK(v.banks->played(1'500'000'000));
  CHECK(v.banks->learn(numbers) == 60);
  REQUIRE(v.banks->played(1'712'000'000));
  CHECK(v.banks->recordings()[v.banks->played(1'712'000'000)->front()].number == 2);
  CHECK((v.banks->played(712'000'000) && v.banks->played(1'500'000'000)));
  CHECK_FALSE(v.banks->played(1'723'000'030));  // the fourth has none
  CHECK_FALSE(v.banks->played(1'712'000'001));
  const auto all = VoicePeople::open(*v.game.install, *v.banks, numbers);
  REQUIRE(all);
  REQUIRE(all->people().size() == 5);
  CHECK((all->people()[3].key == 1'712 && all->people()[3].count == 40));
  CHECK((all->people()[4].key == 1'723 && all->people()[4].count == 20));
  // What was learnt goes with the numbers that taught it.
  CHECK(v.banks->learn(std::vector<std::int32_t>{712'000'000}) == 0);
  CHECK_FALSE(v.banks->played(1'712'000'000));
}

TEST_CASE("voice people: nothing is learnt from too few numbers, from fewer than half, or where two beginnings do") {
  Voices few, part;
  std::vector<std::int32_t> numbers;
  for (std::int32_t i = 0; i < 9; ++i) {
    numbers.push_back(1'712'000'000 + i * 10);
    line_named(few.bank, "Play_Odd01_" + std::to_string(numbers.back()), 1);
  }
  few.open_banks();
  CHECK(few.banks->learn(numbers) == 0);
  CHECK(few.banks->learn({}) == 0);
  numbers.clear();
  std::vector<std::uint32_t> events;
  std::vector<std::string> rests;
  for (std::int32_t i = 0; i < 100; ++i) {
    numbers.push_back(1'712'000'000 + i * 370);
    rests.push_back(std::to_string(numbers.back()));
    if (i % 5 > 1) continue;
    const std::string name = "Play_Odd01_" + rests.back();
    line_named(part.bank, name, 1), events.push_back(sound_name_hash(name));
  }
  Voices close;  // each has a neighbour with a sound: two beginnings for all of them, and one is wrong
  std::vector<std::int32_t> tens;
  for (std::int32_t i = 0; i < 60; ++i) {
    tens.push_back(1'712'000'000 + i * 10);
    line_named(close.bank, "Play_Odd01_" + std::to_string(tens.back()), 1);
  }
  close.open_banks();
  CHECK(close.banks->learn(tens) == 0);
  part.open_banks();
  CHECK((name_beginning(events, rests).sure() && name_beginning(events, rests).most == 40));  // it would do for a count
  CHECK(part.banks->learn(numbers) == 0);
  CHECK_FALSE(part.banks->played(1'712'000'000));
}

TEST_CASE("voice people: whose line it is, by the scripts that say it") {
  Voices v;
  v.recording(1, {.seconds = 4});
  const std::vector<std::int32_t> voices = {712'000'000, 712'000'010, 712'000'020, 712'000'030, 713'000'000, 713'000'010};
  for (const std::int32_t voice : voices) v.bank.line(voice, 1);
  VoicePeople all = v.open(voices);
  CHECK(all.voices() == voices);
  // Two who share a beginning; somebody whose talk begins like nobody's voices; a talk without a body, which says more of
  // the second speaker's lines; and one that says nothing.
  const std::vector<TalkingBody> bodies = {{712'000'100, 1}, {712'000'100, 2}, {712'100'100, 3}, {5, 4}, {6, 7}, {712'000'100, 0}};
  const TalksOfVoices talks = {{712'000'000, {712'000'100}}, {712'000'010, {712'000'100, 712'100'100}},
                               {712'000'020, {1'000}},       {713'000'000, {5, 1'000}},
                               {713'000'010, {1'000}},       {900'000'000, {8}}};
  for (int twice = 0; twice < 2; ++twice) {
    all.stand(bodies, talks);
    CHECK(all.rows_saying(712'000'000) == std::vector<std::int32_t>{1, 2});
    CHECK(all.rows_saying(712'000'010) == std::vector<std::int32_t>{1, 2, 3});
    CHECK(all.rows_saying(712'000'020).empty());  // no body has that talk
    CHECK(all.rows_saying(712'000'030).empty());  // no script says it
    CHECK(all.rows_saying(713'000'000) == std::vector<std::int32_t>{4});
    CHECK(all.find(712)->rows == std::vector<std::int32_t>{1, 2, 3});
    CHECK(all.find(712)->talks == std::vector<std::uint32_t>{712'000'100, 712'100'100});
    CHECK(all.find(713)->rows == std::vector<std::int32_t>{4});
    CHECK(all.find(713)->talks == std::vector<std::uint32_t>{5, 1'000});
  }
}
