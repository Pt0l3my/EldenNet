#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "en/dk/paths.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/dk/voice_name_count.hpp"
#include "en/dk/voice_names.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"

// Names and numbers made up here: no beginning and no ending is one that the game is known to have.
using namespace en::dk;

namespace {

std::vector<std::uint32_t> noise(std::size_t n) {  // hashes of names that none of the tests asks for
  std::vector<std::uint32_t> out;
  for (std::size_t i = 0; i < n; ++i) out.push_back(sound_name_hash("Rustle_" + std::to_string(i * 7919)));
  return out;
}
std::vector<std::uint32_t> rising(std::vector<std::uint32_t> all) {
  std::sort(all.begin(), all.end());
  return all;
}

}  // namespace

TEST_CASE("voice names: a hash goes on with letters and back") {
  const std::uint32_t whole = sound_name_hash("Play_Odd01_v710000120");
  CHECK(sound_name_more(sound_name_hash("Play_Odd01_"), "V710000120") == whole);
  CHECK(sound_name_less(whole, "v710000120") == sound_name_hash("play_odd01_"));
  CHECK(sound_name_less(whole, "PLAY_ODD01_V710000120") == sound_name_hash(""));
  CHECK((sound_name_more(whole, "") == whole && sound_name_less(whole, "") == whole));
}

TEST_CASE("voice names: a beginning that nobody told shows itself") {
  std::vector<std::uint32_t> events = noise(300);
  std::vector<std::string> rests;
  for (std::uint32_t i = 0; i < 90; ++i) {
    rests.push_back(std::to_string(710'000'000 + i * 10));
    if (i % 3 != 0) events.push_back(sound_name_hash("Play_Odd01_v" + rests.back()));
  }
  const NameAgreed found = name_beginning(events, rests);
  CHECK((found.sure() && found.most == 60 && found.second < 60));
  CHECK(found.hash == sound_name_hash("Play_Odd01_v"));

  const NameAgreed none = name_beginning(noise(300), rests);
  CHECK((!none.sure() && none.most <= 3));
  CHECK((name_beginning({}, rests).most == 0 && name_beginning(events, {}).most == 0));

  // More pairs than are tried: the rests are thinned, and enough of them are left.
  std::vector<std::string> many;
  std::vector<std::uint32_t> crowd = noise(5'000);
  for (std::uint32_t i = 0; i < 4'000; ++i) many.push_back(std::to_string(720'000'000 + i * i * 7 % 999'983));
  for (const std::string& r : many) crowd.push_back(sound_name_hash("Play_x" + r));
  const NameAgreed thin = name_beginning(crowd, many);
  CHECK((thin.sure() && thin.most == kMostNamePairs / 9'000 && thin.hash == sound_name_hash("Play_x")));
}

TEST_CASE("voice names: an ending that nobody told") {
  std::vector<std::uint32_t> events = noise(300), names;
  for (std::uint32_t i = 0; i < 20; ++i) {
    names.push_back(sound_name_hash(voice_event_name(710'000'000 + i)));
    if (i % 2 == 0) events.push_back(sound_name_more(names.back(), "_q7"));
  }
  events = rising(std::move(events));
  const NameEnding found = name_ending(events, names, 3);
  CHECK((found.letters == "_q7" && found.most == 10 && found.second <= 2));
  CHECK((name_ending(events, names, 2).most <= 2 && name_ending(events, names, 0).most == 0));
  CHECK(name_ending(events, {}, 3).most == 0);
}

TEST_CASE("voice names: every number behind a beginning") {
  std::vector<std::uint32_t> events = noise(50);
  for (const std::uint32_t n : {710'000'003u, 710'012'345u, 711'000'000u}) events.push_back(sound_name_hash(voice_event_name(n)));
  events = rising(std::move(events));
  CHECK(named_numbers(events, "Play_v", 710, 6) == std::vector<std::uint64_t>{710'000'003, 710'012'345});
  CHECK(named_numbers(events, "Play_v", 71'100'000, 1) == std::vector<std::uint64_t>{711'000'000});
  CHECK(named_numbers(events, "Play_v", 712, 3).empty());
}

namespace {

struct Named {  // forty voices of 710 under their own names in one bank, forty of four other speakers under others' in another
  invented::Game game;
  invented::BankSpec own, other;
  std::vector<std::int32_t> texts;
  std::vector<VoicedRow> rows;

  explicit Named(const std::string& beginning, const std::string& ending, std::int32_t beside = 0) {
    for (std::int32_t i = 0; i < 40; ++i) {
      const std::int32_t mine = 710'000'000 + i * 10, odd = 720'000'000 + i % 4 * 1'000'000 + i * 10;
      own.line(static_cast<std::uint32_t>(mine), 100);
      other.line(static_cast<std::uint32_t>(odd), 200);
      other.events.back().number = sound_name_hash(beginning + std::to_string(odd + beside) + ending);
      texts.push_back(mine), texts.push_back(odd);
      rows.push_back({mine / 10, {mine, 0}}), rows.push_back({odd / 10 + 50'000, {odd, odd}});
    }
    std::sort(texts.begin(), texts.end());
    game.put(voice_bank_path(710, 0), invented::sound_bank(own), false);
    game.put(voice_bank_path(720, 0), invented::sound_bank(other), false);
  }
  VoiceNameCount count() {
    (void)game.open();
    const auto banks = VoiceBanks::open(*game.install);
    REQUIRE(banks);
    CHECK(banks->events().size() == 80);
    const std::vector<VoiceNameAsk::Texts> all = {{360, texts}};
    return count_voice_names(*banks, {.texts = all, .rows = rows});
  }
};

}  // namespace

TEST_CASE("voice names: the count finds the beginning, and what is asked beside it") {
  Named n("Play_dlc02_v", "");
  const VoiceNameCount c = n.count();
  REQUIRE(c.numbers.size() == 2);
  CHECK((c.numbers[0].set == 0 && c.numbers[0].digits == 9 && c.numbers[0].first == 7));
  CHECK((c.numbers[1].set == 360 && c.numbers[1].with == 40 && c.numbers[1].without == 40));
  REQUIRE(c.archives.size() == 1);
  CHECK((c.archives[0].banks == 2 && c.archives[0].events == 80 && c.archives[0].reached == 40));
  CHECK((c.archives[0].of_reached == 1 && c.archives[0].of_missing == 1));
  REQUIRE(c.rows.size() == 2);
  CHECK((c.rows[0].row == VoiceNameCount::Row::TenTimes && c.rows[0].with == 40 && c.rows[0].without == 0));
  CHECK((c.rows[1].row == VoiceNameCount::Row::SameBeginning && c.rows[1].without == 40));
  std::size_t sure = 0;
  for (const auto& b : c.beginnings) {
    if (b.rest == 20) {  // the last eight digits alone: the first is a part of the beginning then
      CHECK((b.most == 40 && b.guessed == 0));
    } else if (b.most == 40) {
      ++sure;
      CHECK((b.rest == 0 && b.tried == 40 && b.second < 40 && b.guessed == 27 + 5));
    }
  }
  CHECK(sure == 2);  // by the texts and by the sheet
  for (const auto& b : c.beginnings) CHECK((b.rest != 23 || b.tried == 16));  // voices that share all but two digits: once
  for (const auto& e : c.endings) CHECK(e.most <= 2);
  REQUIRE(c.every.size() == 3);
  for (const auto& e : c.every) CHECK((e.beginnings == 4 && e.dense == 0 && e.hits <= 3 && e.chance == 0));
}

TEST_CASE("voice names: the count finds an ending, and numbers that nobody told") {
  Named n("Play_v", "_x");
  const VoiceNameCount ended = n.count();
  std::size_t sure = 0;
  for (const auto& e : ended.endings) sure += e.letter == 22 && e.most == 32 && e.length == 2;
  CHECK(sure == 2);

  Named close("Play_v", "", 3);  // each voice's event has another last digit than its text
  const VoiceNameCount c = close.count();
  REQUIRE(c.every.size() == 3);
  CHECK((c.every[1].digits == 9 && c.every[1].dense == 4 && c.every[1].inside == 40));
  CHECK((c.every[1].near[0] == 40 && c.every[1].near[1] == 40 && c.every[1].near[2] == 40 && c.every[1].near[3] == 0));
  CHECK((c.every[0].dense == 0 && c.every[2].dense == 0));
}
