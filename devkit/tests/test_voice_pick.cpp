#include <doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "en/dk/voice_banks.hpp"
#include "en/dk/voice_pick.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"

// Banks and recordings made up here: none holds a sound.
using namespace en::dk;
using invented::BankSpec;
using invented::RecordingSpec;

namespace {

// One bank whose voices lead to recordings in files of their own, but for those that lie within it.
struct Voices {
  invented::Game game;
  BankSpec bank;
  std::vector<VoicedRow> rows;  // a row for each voice, ten times its number

  void line(std::uint32_t voice, const RecordingSpec& spec, bool inside = false) {
    const std::uint32_t number = 100'000 + voice;
    const invented::Bytes r = invented::recording(spec);
    if (inside) {
      bank.recordings.push_back({number, r});
    } else {
      game.put(recording_path(number, 0), r, false);
    }
    bank.line(voice, number, inside ? 0 : 2);
    rows.push_back({static_cast<std::int32_t>(voice * 10), {static_cast<std::int32_t>(voice), 0}});
  }
  VoiceBanks open() {
    game.put(voice_bank_path(100, 0), invented::sound_bank(bank), false);
    static_cast<void>(game.open());
    auto banks = VoiceBanks::open(*game.install);
    REQUIRE(banks);
    return std::move(*banks);
  }
  VoicePick pick(const VoiceBanks& banks, std::uint32_t nth = 0) const {
    auto p = pick_voice(*game.install, banks, {.rows = rows, .nth = nth});
    REQUIRE(p);
    return std::move(*p);
  }
};

std::vector<std::uint32_t> rows_of(const VoicePick& p) {
  std::vector<std::uint32_t> out;
  for (const auto& part : p.parts) out.push_back(part.row);
  return out;
}
using Rows = std::vector<std::uint32_t>;

}  // namespace

TEST_CASE("voice pick: one recording that fits alone, the one nearest to 8 s first") {
  Voices v;
  v.line(1, {.seconds = 6.5});
  v.line(2, {.seconds = 8.5}, true);
  v.line(3, {.seconds = 12});
  v.line(4, {.seconds = 9.9});
  v.line(5, {.seconds = 5.9});
  v.line(6, {.channels = 2, .seconds = 8});
  v.line(7, {.packing = 1, .seconds = 8, .head = 0x18});
  const VoiceBanks banks = v.open();
  const VoicePick p = v.pick(banks);
  CHECK(p.choices == 3);
  CHECK(rows_of(p) == Rows{1});
  CHECK(p.seconds == doctest::Approx(8.5));
  CHECK(p.parts[0].alone);
  CHECK_FALSE(p.parts[0].place.own);
  // The place is where the recording is, within the bank's file.
  const auto bytes = v.game.install->read_piece(p.parts[0].place.entry, p.parts[0].place.at, p.parts[0].place.bytes);
  REQUIRE(bytes);
  CHECK(*bytes == invented::recording({.seconds = 8.5}));
  CHECK(rows_of(v.pick(banks, 1)) == Rows{0});
  CHECK(rows_of(v.pick(banks, 2)) == Rows{3});
  CHECK(v.pick(banks, 1).parts[0].place.own == 0);
  CHECK(rows_of(v.pick(banks, 3)) == Rows{1});
}

TEST_CASE("voice pick: several of one rate, with a pause between, when none fits alone") {
  Voices v;
  v.line(1, {.seconds = 2});
  v.line(2, {.seconds = 4});
  v.line(3, {.rate = 44'100, .seconds = 5});
  v.line(4, {.seconds = 3});
  v.line(5, {.seconds = 0.5});
  const VoiceBanks banks = v.open();
  const VoicePick p = v.pick(banks);
  CHECK(rows_of(p) == Rows{1, 3});
  CHECK(p.seconds == doctest::Approx(4 + kVoicePause + 3));
  CHECK(p.choices == 4);
  CHECK(rows_of(v.pick(banks, 1)) == Rows{3, 0, 1});
  CHECK(v.pick(banks, 1).seconds == doctest::Approx(3 + 2 + 4 + 2 * kVoicePause));
  CHECK(rows_of(v.pick(banks, 2)) == Rows{0, 1});
  // The longest has another rate than all others: too short alone, but long enough for a voice, so it comes last.
  CHECK(rows_of(v.pick(banks, 3)) == Rows{2});
  CHECK(rows_of(v.pick(banks, 4)) == rows_of(p));
}

TEST_CASE("voice pick: a row's two voices don't both go into one sample") {
  Voices v;
  v.line(1, {.seconds = 5});
  v.line(2, {.seconds = 5});
  v.line(3, {.seconds = 4});
  v.rows = {{10, {1, 2}}, {30, {3, 3}}};
  const VoiceBanks banks = v.open();
  const VoicePick p = v.pick(banks);
  CHECK(rows_of(p) == Rows{0, 1});
  CHECK(p.parts[0].which == 0);
  CHECK(v.pick(banks, 1).parts[0].which == 1);
}

TEST_CASE("voice pick: a voice with one recording goes before one with several") {
  Voices v;
  v.line(1, {.seconds = 8});
  v.line(2, {.seconds = 7});
  v.line(3, {.seconds = 6.2});
  v.bank.events[0].actions.push_back(v.bank.actions[1].number);  // the first voice plays the second's as well
  v.rows.erase(v.rows.begin() + 1);
  const VoiceBanks banks = v.open();
  const VoicePick p = v.pick(banks);
  CHECK(p.choices == 3);
  CHECK(rows_of(p) == Rows{1});
  CHECK_FALSE(v.pick(banks, 1).parts[0].alone);
}

TEST_CASE("voice pick: none for who has no recording, and one that can't be read is passed over") {
  Voices v;
  v.line(1, {.seconds = 1.5});
  v.bank.line(2, 4'000);  // in no file
  v.bank.line(3, 4'001);
  v.game.put(recording_path(4'001, 0), invented::Bytes(300), false);
  v.rows.push_back({20, {2, 3}});
  v.rows.push_back({30, {77, -1}});  // no such event
  const VoiceBanks banks = v.open();
  const VoicePick p = v.pick(banks);
  CHECK(p.parts.empty());
  CHECK(p.choices == 0);
  const auto shorter = pick_voice(*v.game.install, banks, {.rows = v.rows, .least = 1, .most = 2, .best = 1});
  REQUIRE(shorter);
  CHECK(rows_of(*shorter) == Rows{0});

  CHECK(pick_voice(*v.game.install, banks, {})->parts.empty());
  CHECK(pick_voice(*v.game.install, banks, {.least = 9}).error().kind == FaultKind::Malformed);
  const std::vector<VoicedRow> many(kMostVoicedRows + 1);
  CHECK(pick_voice(*v.game.install, banks, {.rows = many}).error().kind == FaultKind::TooLarge);
}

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
