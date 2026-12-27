#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "en/dk/silent_voices.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/dk/voice_names.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"

// Banks, numbers and names made up here: none is one that the game is known to have.
using namespace en::dk;
using invented::BankSpec;

namespace {

void silent(BankSpec& b, std::uint32_t voice, float seconds) {
  b.line(voice, 4), b.sounds.back().packer = invented::kSilencePacker, b.sounds.back().settings = invented::silence(seconds);
}

struct Banks {
  invented::Game game;
  std::optional<VoiceBanks> open;

  void put(std::uint16_t number, const BankSpec& b, std::uint8_t folder = 0) {
    game.put(voice_bank_path(number, folder), invented::sound_bank(b), false);
  }
  void read() {
    static_cast<void>(game.open());
    auto all = VoiceBanks::open(*game.install);
    REQUIRE(all);
    open.emplace(std::move(*all));
  }
  using Told = std::vector<std::tuple<std::int32_t, std::uint32_t, bool>>;
  [[nodiscard]] Told told(std::int32_t of, std::size_t most = 8) const {
    Told out;
    for (const SilentVoice& s : silent_voices(*open, of, most)) out.emplace_back(s.voice, s.millis, s.own);
    return out;
  }
};
using Told = Banks::Told;

}  // namespace

TEST_CASE("silent voices: none is told of a bank whose group may hold something that couldn't be read") {
  const auto told = [](bool odd) {
    Banks b;
    BankSpec s;
    silent(s, 700'000'000, 4.0f);
    s.actions.back().target = 20, s.sounds.back().parent = 20;
    s.groups = {{.number = 20}};
    if (odd) s.others = {{2, invented::Bytes(10)}};
    b.put(700, s);
    b.read();
    return b.told(700'000'000);
  };
  CHECK(told(false).size() == 1);
  CHECK(told(true).empty());
}

TEST_CASE("names: the numbers whose name has a hash, met from both ends") {
  const std::uint32_t voices = sound_name_hash(kVoiceEvent);
  const auto has = [](const std::vector<std::uint64_t>& all, std::uint64_t n) {
    return std::find(all.begin(), all.end(), n) != all.end();
  };
  std::mt19937 rng(5);
  for (int i = 0; i < 20; ++i) {
    const std::uint32_t n = i == 0 ? 0 : i == 1 ? 999'999'999 : rng() % 1'000'000'000;
    const std::uint32_t name = sound_name_hash(voice_event_name(n));
    const auto found = numbers_of_name(name, voices, 9);
    CHECK(has(found, n));
    CHECK(std::is_sorted(found.begin(), found.end()));
    for (const std::uint64_t f : found) CHECK(sound_name_hash(voice_event_name(static_cast<std::uint32_t>(f))) == name);
    CHECK(found.size() < 8);  // by chance one in four has a second
  }
  for (const std::uint64_t n : {1'000'000'000ull, 1'712'000'130ull, 9'999'999'999ull}) {
    CHECK(has(numbers_of_name(sound_name_more(voices, std::to_string(n)), voices, 10), n));
  }
  CHECK_FALSE(has(numbers_of_name(sound_name_more(voices, "0712000130"), voices, 10), 712'000'130));  // no such digits
  // With few digits, against the plain way: every one tried.
  std::vector<std::uint32_t> events;
  for (std::uint32_t n = 0; n < 1'000; n += 37) events.push_back(sound_name_more(voices, std::to_string(71'000 + n)));
  std::sort(events.begin(), events.end());
  std::vector<std::uint64_t> met;
  for (const std::uint32_t e : events) {
    for (const std::uint64_t n : numbers_of_name(e, sound_name_more(voices, "71"), 3)) met.push_back(71'000 + n);
  }
  std::sort(met.begin(), met.end());
  CHECK(met == named_numbers(events, "Play_v", 71, 3));
  CHECK(met.size() == events.size());
  CHECK(numbers_of_name(voices, voices, 0) == std::vector<std::uint64_t>{0});
}

TEST_CASE("silent voices: the longest first, in the speaker's bank or the common one, and what isn't quite silent is none") {
  Banks b;
  BankSpec his, hers, common;
  his.line(710'000'001, 100);
  silent(his, 710'000'002, 4), silent(his, 710'000'003, 8.5f), silent(his, 710'000'004, 4);
  hers.line(720'000'001, 100);
  silent(hers, 720'000'002, 30);  // a third person's bank is of no use to him
  silent(common, 300, 8.5f), silent(common, 301, 12.25f), silent(common, 302, 0.5f);
  silent(common, 303, 0), silent(common, 304, 61);  // no length to speak of, and too long
  silent(common, 305, 20), common.sounds.back().settings = invented::Bytes(12, std::byte{0xff});  // no length
  silent(common, 306, 20), common.sounds.back().packer = 0x0064'0002;                             // a tone
  // Silence and then a recording, and silence and something of another bank.
  silent(common, 307, 21), common.line(308, 101), common.events.back().number = 9;
  common.events[common.events.size() - 2].actions.push_back(common.actions.back().number);
  silent(common, 309, 22), common.actions.push_back({77'777, 88'888}), common.events.back().actions.push_back(77'777);
  // Two silent ones, one after the other or one of the two: it lasts at least as long as the shorter.
  silent(common, 310, 15), silent(common, 311, 2.5f), common.events.back().number = 10;
  common.events[common.events.size() - 2].actions.push_back(common.actions.back().number);
  b.put(710, his), b.put(720, hers), b.put(kMainVoiceBank, common);
  b.read();
  const Told all{{301, 12'250, false}, {710'000'003, 8'500, true}, {300, 8'500, false}, {710'000'002, 4'000, true},
                 {310, 2'500, false}, {302, 500, false}};
  // Numbers by chance: one in four of the names has a second one, which may be lower.
  const Told his_own = b.told(710'000'001);
  REQUIRE(his_own.size() == all.size());
  for (std::size_t i = 0; i < all.size(); ++i) {
    CAPTURE(i);
    CHECK(std::get<1>(his_own[i]) == std::get<1>(all[i]));
    CHECK(std::get<2>(his_own[i]) == std::get<2>(all[i]));
    const auto* const plays = b.open->plays(std::get<0>(his_own[i]));
    REQUIRE(plays != nullptr);
    // Two of 4 s and two of 2.5 s: either will do.
    const bool either = std::get<1>(all[i]) == 4'000 || std::get<1>(all[i]) == 2'500;
    CHECK((either || plays == b.open->plays(std::get<0>(all[i]))));
  }
  CHECK(b.told(710'000'001, 2) == Told(his_own.begin(), his_own.begin() + 2));
  CHECK(b.told(710'000'001, 0).empty());
  // Somebody whose voice no bank has: only the common one is left.
  const Told nobody = b.told(5);
  REQUIRE(nobody.size() == 4);
  CHECK(nobody[0] == his_own[0]);
  CHECK(std::none_of(nobody.begin(), nobody.end(), [](const auto& t) { return std::get<2>(t); }));
}

TEST_CASE("silent voices: a voice in several banks counts in each, and a speaker of the common bank has it as their own") {
  Banks b;
  BankSpec early, his, common;
  silent(early, 710'000'009, 9);
  his.line(710'000'001, 100), silent(his, 710'000'009, 9), silent(his, 710'000'008, 7);
  common.line(1, 100), silent(common, 710'000'008, 7);
  b.put(3, early), b.put(710, his), b.put(kMainVoiceBank, common);
  b.read();
  const Told both = b.told(710'000'001);
  REQUIRE(both.size() == 2);
  CHECK(std::get<1>(both[0]) == 9'000);
  CHECK(std::get<2>(both[0]));
  CHECK(std::get<2>(both[1]));
  const Told common_one = b.told(1);
  REQUIRE(common_one.size() == 1);
  CHECK(common_one[0] == both[1]);
  const Told other = b.told(42);
  REQUIRE(other.size() == 1);
  CHECK_FALSE(std::get<2>(other[0]));
}

TEST_CASE("silent voices: of two numbers with one hash, the one that is known, and else the lower") {
  const std::uint32_t voices = sound_name_hash(kVoiceEvent);
  std::vector<std::uint64_t> both;
  for (std::uint32_t n = 710'000'000; both.size() < 2 || both[0] == 0; ++n) {
    both = numbers_of_name(sound_name_hash(voice_event_name(n)), voices, 9);
  }
  Banks b;
  BankSpec common;
  silent(common, static_cast<std::uint32_t>(both[0]), 6);
  b.put(kMainVoiceBank, common);
  b.read();
  const std::uint32_t event = common.events.back().number;
  const std::vector<std::int32_t> known{5, static_cast<std::int32_t>(both[1])}, others{5};
  CHECK(b.open->number_of(event) == static_cast<std::int32_t>(both[0]));
  CHECK(b.open->number_of(event, others) == static_cast<std::int32_t>(both[0]));
  CHECK(b.open->number_of(event, known) == known[1]);
  const auto told = silent_voices(*b.open, 5, 8, known);
  REQUIRE(told.size() == 1);
  CHECK(told[0].voice == known[1]);
}

TEST_CASE("silent voices: none, and one whose name leads to no number") {
  Banks b;
  BankSpec his;
  his.line(710'000'001, 100);
  b.put(710, his);
  b.read();
  CHECK(b.told(710'000'001).empty());

  Banks odd;
  BankSpec common;
  silent(common, 300, 6);
  // A name that is no voice's, and that no number of nine digits shares by chance.
  std::uint32_t name = 0;
  while (!numbers_of_name(name, sound_name_hash(kVoiceEvent), 9).empty()) ++name;
  common.events.back().number = name;
  odd.put(kMainVoiceBank, common);
  odd.read();
  CHECK(odd.told(300).empty());
  CHECK_FALSE(odd.open->number_of(name));
  CHECK_FALSE(odd.open->number_of(name + 1));
}
