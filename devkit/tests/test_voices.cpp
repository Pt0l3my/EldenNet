#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "en/dk/recording.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/dk/voice_count.hpp"
#include "invented_game.hpp"
#include "invented_sound.hpp"

// Banks and recordings made up here: none holds a sound.
using namespace en::dk;
using invented::BankSpec;
using invented::Bytes;
using invented::RecordingSpec;

namespace {

SoundBank bank(const BankSpec& spec) {
  auto b = open_sound_bank(invented::sound_bank(spec));
  REQUIRE(b);
  return std::move(*b);
}

en::proto::Expected<std::uint32_t, Fault> checked(const RecordingSpec& spec) {
  const Bytes r = invented::recording(spec);
  const auto head = read_recording(r, r.size());
  REQUIRE(head);
  return check_recording(r, *head);
}

}  // namespace

TEST_CASE("sound bank: the hash of a name, in whichever letters") {
  CHECK(sound_name_hash("") == 2'166'136'261u);
  CHECK(sound_name_hash("a") == 0x050c5d7eu);  // FNV-1's published value
  CHECK(sound_name_hash("Play_V000000001") == sound_name_hash("play_v000000001"));
  CHECK(voice_event_name(1) == "Play_v000000001");
  CHECK(voice_event_name(1'234'567'890) == "Play_v1234567890");
}

TEST_CASE("sound bank: from an event to its recordings, alone, in a group and in a group of groups") {
  BankSpec s;
  s.recordings = {{900, Bytes(40)}, {901, Bytes(3)}};
  s.sounds = {{.number = 1, .recording = 900, .lies = 0},
              {.number = 2, .recording = 902, .parent = 20, .lies = 2, .effects = 3},
              {.number = 3, .recording = 901, .parent = 21, .lies = 1},
              {.number = 4, .recording = 77, .parent = 21, .lies = 0, .packer = 0x0065'0002}};
  s.groups = {{.number = 20, .parent = 30, .kind = 5}, {.number = 21, .parent = 30, .kind = 9},
              {.number = 30, .kind = 7}};
  s.actions = {{101, 1}, {102, 20}, {103, 30}, {104, 1, 0x0102}, {105, 4'000}};
  s.events = {{201, {101}}, {202, {102, 101}}, {203, {103, 102}}, {204, {104}}, {205, {105, 999}}, {206, {}}};
  s.others = {{14, Bytes(30)}, {200, Bytes(0)}};
  const SoundBank b = bank(s);
  CHECK(b.version() == kSoundBankVersion);
  CHECK(b.number() == 77);
  CHECK(b.entries() == 4 + 3 + 5 + 6 + 2);
  CHECK(b.odd() == 0);
  CHECK(b.elsewhere() == 1);
  CHECK_FALSE(b.cut_short());
  REQUIRE(b.recordings().size() == 2);
  CHECK(b.recordings()[1].bytes == 3);
  CHECK(b.recordings()[1].at == b.recordings()[0].at + 48);
  REQUIRE(b.sounds().size() == 4);
  CHECK(b.sounds()[1].parent == 20);
  CHECK(b.sounds()[1].lies == SoundBank::Lies::InFile);
  CHECK(b.sounds()[1].recorded());
  CHECK_FALSE(b.sounds()[3].recorded());
  CHECK(b.sounds()[3].parent == 21);
  using Which = std::vector<std::uint32_t>;
  std::vector<Which> plays;
  for (const auto& e : b.events()) plays.push_back(e.sounds);
  CHECK(plays == std::vector<Which>{{0}, {0, 1}, {1, 2, 3}, {}, {}, {}});
}

TEST_CASE("sound bank: what the maker of a sound is told, with the sound or in an entry of its own") {
  using invented::kSilencePacker;
  constexpr std::uint32_t kTone = 0x0064'0002;
  BankSpec s;
  const auto made = [&](std::uint32_t source, Bytes told, std::uint32_t packer = kSilencePacker) {
    s.sounds.push_back({.number = static_cast<std::uint32_t>(s.sounds.size()) + 1, .recording = source, .packer = packer,
                        .settings = std::move(told)});
  };
  made(1, invented::silence(6.5f));
  made(70, {}), made(71, {}), made(72, {}), made(73, {});  // apart, another maker's, of another kind, nowhere
  made(2, invented::silence(-1)), made(3, invented::silence(std::numeric_limits<float>::quiet_NaN()));
  made(4, invented::silence(1e9f)), made(5, Bytes(11)), made(6, invented::silence(2), kTone);
  made(70, invented::silence(3));  // its own go before
  s.settings = {{70, kSilencePacker, invented::silence(9)}, {71, kTone, invented::silence(9)},
                {72, kSilencePacker, invented::silence(9), 16}};
  const SoundBank b = bank(s);
  CHECK(b.odd() == 0);
  std::vector<std::tuple<std::uint32_t, bool, std::optional<float>>> told;
  for (const auto& sound : b.sounds()) {
    CHECK(sound.made());
    told.emplace_back(sound.settings.bytes, sound.settings.apart, sound.settings.seconds);
  }
  constexpr std::nullopt_t kNo = std::nullopt;
  CHECK(told == decltype(told){{12, false, 6.5f}, {12, true, 9.0f}, {0, false, kNo}, {12, true, 9.0f}, {0, false, kNo},
                               {12, false, kNo}, {12, false, kNo}, {12, false, kNo}, {11, false, kNo}, {12, false, kNo},
                               {12, false, 3.0f}});
  CHECK(b.sounds()[0].maker() == kSilenceMaker);
  s = {}, s.others = {{16, Bytes(5)}, {17, Bytes(8, std::byte{1})}};
  CHECK(bank(s).odd() == 2);
}

TEST_CASE("sound bank: an event with more actions than one byte tells, and a group within itself") {
  BankSpec s;
  s.sounds = {{.number = 1, .recording = 900, .parent = 20}};
  s.groups = {{.number = 20, .parent = 21}, {.number = 21, .parent = 20}};
  s.actions = {{101, 21}};
  s.events = {{201, std::vector<std::uint32_t>(300, 101)}};
  const SoundBank b = bank(s);
  CHECK(b.odd() == 0);
  REQUIRE(b.events().size() == 1);
  CHECK(b.events()[0].sounds == std::vector<std::uint32_t>{0});
}

TEST_CASE("sound bank: an event may play more than was read when an entry on its way is too short") {
  BankSpec s;
  s.sounds = {{.number = 10, .recording = 900, .parent = 20}, {.number = 11, .recording = 901}};
  s.groups = {{.number = 20}};
  // 201 plays the group, 202 a sound by itself, 203 a sound and what action 1 does.
  s.actions = {{101, 20}, {102, 11}};
  s.events = {{201, {101}}, {202, {102}}, {203, {102, 1}}};
  const auto more = [&s](std::vector<std::pair<std::uint8_t, Bytes>> others) {
    s.others = std::move(others);
    const SoundBank b = bank(s);
    REQUIRE(b.events().size() == 3);
    CHECK(b.odd() == s.others.size());
    CHECK(b.events()[0].sounds == std::vector<std::uint32_t>{0});
    CHECK(b.events()[2].sounds == std::vector<std::uint32_t>{1});
    return std::vector<bool>{b.events()[0].more, b.events()[1].more, b.events()[2].more};
  };
  CHECK(more({}) == std::vector<bool>{false, false, false});  // an action that isn't there does nothing known
  CHECK(more({{2, Bytes(10)}}) == std::vector<bool>{true, false, false});
  CHECK(more({{5, Bytes(1)}}) == std::vector<bool>{true, false, false});
  CHECK(more({{3, Bytes(1)}}) == std::vector<bool>{false, false, true});
  CHECK(more({{4, Bytes(1, std::byte{9})}}) == std::vector<bool>{false, false, false});

  // A sound that lies deeper than groups are followed.
  BankSpec deep;
  deep.sounds = {{.number = 10, .recording = 900, .parent = 1'000}};
  for (std::uint32_t i = 0; i < 40; ++i) deep.groups.push_back({.number = 1'000 + i, .parent = i == 39 ? 0 : 1'001 + i});
  deep.actions = {{101, 1'039}, {102, 1'010}};
  deep.events = {{201, {101}}, {202, {102}}};
  const SoundBank d = bank(deep);
  CHECK(d.events()[0].sounds.empty());
  CHECK(d.events()[0].more);
  CHECK(d.events()[1].sounds.size() == 1);
}

TEST_CASE("sound bank: what is none is refused, and an entry too short is told") {
  const Bytes whole = [] {
    BankSpec s;
    s.recordings = {{900, Bytes(40)}};
    s.line(7, 900, 0), s.line(8, 901);
    return invented::sound_bank(s);
  }();
  REQUIRE(open_sound_bank(whole));
  for (std::size_t n = 0; n < whole.size(); ++n) {
    const auto cut = open_sound_bank(std::span(whole).first(n));
    // Between two of its parts a file may end.
    if (cut) CHECK((n == 28 || n == 48 || n == 96 || n + 13 == whole.size()));
  }
  Bytes other = whole;
  std::reverse(other.begin() + 8, other.begin() + 12);
  CHECK(open_sound_bank(other).error().kind == FaultKind::Unsupported);
  CHECK(open_sound_bank(whole, {.max_entries = 5}).error().kind == FaultKind::TooLarge);
  CHECK(open_sound_bank(whole, {.max_recordings = 0}).error().kind == FaultKind::TooLarge);

  BankSpec old;
  old.version = 134;
  old.recordings = {{900, Bytes(40)}};
  old.line(7, 900, 0);
  const SoundBank o = bank(old);
  CHECK(o.version() == 134);
  CHECK(o.recordings().size() == 1);
  CHECK(o.entries() == 0);

  BankSpec odd;
  odd.others = {{2, Bytes(10)}, {3, Bytes(1)}, {4, Bytes(1, std::byte{9})}, {5, Bytes(1)}};
  CHECK(bank(odd).odd() == 4);
  CHECK(bank(odd).entries() == 4);

  BankSpec wide;
  for (std::uint32_t i = 1; i <= 20; ++i) wide.sounds.push_back({.number = i, .recording = i, .parent = 90});
  wide.groups = {{.number = 90}};
  wide.actions = {{101, 90}};
  wide.events = {{201, {101}}, {202, {101}}};
  const auto few = open_sound_bank(invented::sound_bank(wide), {.max_steps = 45});
  REQUIRE(few);
  CHECK(few->cut_short());
  CHECK(few->events()[0].sounds.size() == 20);
  CHECK(few->events()[1].sounds.empty());
}

TEST_CASE("recording: the head, and the packets to the very end") {
  for (const std::uint16_t channels : {std::uint16_t{1}, std::uint16_t{2}}) {
    const Bytes r = invented::recording({.channels = channels, .rate = 24'000, .seconds = 7.5, .seek = 12, .between = true});
    const auto head = read_recording(std::span(r).first(200), r.size());
    REQUIRE(head);
    CHECK(head->packing == kVorbisPacking);
    CHECK(head->channels == channels);
    CHECK(head->rate == 24'000);
    CHECK(head->seconds() == doctest::Approx(7.5));
    REQUIRE(head->vorbis);
    CHECK(head->vorbis->largest == 200);
    const auto packets = check_recording(r, *head);
    REQUIRE(packets);
    CHECK(*packets == 4);
  }
  CHECK(*checked({.packets = {}}) == 0);
}

TEST_CASE("recording: another packing has a head and no packets to read") {
  const Bytes r = invented::recording({.packing = 1, .channels = 2, .rate = 8'000, .seconds = 2, .head = 0x18});
  const auto head = read_recording(r, r.size());
  REQUIRE(head);
  CHECK_FALSE(head->vorbis);
  CHECK(head->seconds() == doctest::Approx(2));
  CHECK(check_recording(r, *head).error().kind == FaultKind::Unsupported);
  const Bytes other = invented::recording({.head = 0x40});  // our packing, and another head than the known one
  CHECK_FALSE(read_recording(other, other.size())->vorbis);
}

TEST_CASE("recording: a book past the last, a bit too many, a packet too large or cut are told") {
  CHECK(checked({.book = 598}).error().kind == FaultKind::Malformed);
  REQUIRE(checked({}));
  CHECK_FALSE(checked({.too_many = 8}));
  CHECK_FALSE(checked({.packets = {40, 201}}));
  Bytes r = invented::recording();
  const auto head = read_recording(r, r.size());
  REQUIRE(head);
  CHECK_FALSE(check_recording(std::span(r).first(r.size() - 1), *head));
  Recording shorter = *head;
  shorter.data_bytes -= 1;
  CHECK_FALSE(check_recording(r, shorter));
  shorter.data_bytes -= 121;  // the last packet with its length
  REQUIRE(check_recording(r, shorter));
  CHECK(*check_recording(r, shorter) == 3);
  Recording wide = *head;
  wide.vorbis->large_block = 14;
  CHECK_FALSE(check_recording(r, wide));

  for (std::size_t n = 0; n < 94; ++n) CHECK_FALSE(read_recording(std::span(r).first(n), r.size()));
  CHECK_FALSE(read_recording(r, r.size() - 1));  // the packets reach past the end
  r[3] = std::byte{'X'};
  CHECK(read_recording(r, r.size()).error().kind == FaultKind::Unsupported);
}

TEST_CASE("the voices' count: banks, recordings, the way from a row, and who has enough") {
  invented::Game game;
  BankSpec first, second;
  // Voices 11 to 16 last 6 s and lie in files, 17 lasts 2 s and lies in the bank; 18's recording is nowhere.
  for (std::uint32_t v = 11; v <= 16; ++v) {
    first.line(v, 100'000 + v);
    game.put(recording_path(100'000 + v, 0), invented::recording({.seconds = 6}), false);
  }
  first.recordings = {{70, invented::recording({.channels = 2, .seconds = 2})}, {71, Bytes(30)}};
  first.line(17, 70, 0), first.line(18, 555), first.line(19, 71, 0);
  second.line(21, 200'021);
  second.sounds.push_back({.number = 9, .recording = 3, .packer = 0x0065'0002});
  second.actions.push_back({10, 9});
  second.events.push_back({sound_name_hash(voice_event_name(22)), {10}});
  game.put(recording_path(200'021, 5), invented::recording({.seconds = 12, .too_many = 8}), false);
  game.put(voice_bank_path(100, 0), invented::sound_bank(first), false);
  game.put(voice_bank_path(kMainVoiceBank, 1), invented::sound_bank(second), false);
  game.put(voice_bank_path(101, 0), Bytes(20), false);
  static_cast<void>(game.open());

  std::vector<VoicedRow> rows;
  for (std::int32_t v = 11; v <= 23; ++v) rows.push_back({v * 10, {v, v == 11 ? 21 : v == 12 ? 12 : -1}});
  rows.push_back({500, {0, 0}});
  const std::vector<std::vector<std::int32_t>> people{
      {110, 120, 130, 140, 150}, {110}, {170, 180, 999}, {}, {120, 130, 140, 150, 160}, {500}};
  const auto c = count_voices(*game.install, {.rows = rows, .people = people});
  REQUIRE(c);
  CHECK(c->banks == 3);
  CHECK(c->unread == 1);
  CHECK(c->why->kind == FaultKind::Malformed);
  CHECK(c->bank_folders == std::array<std::uint32_t, kVoiceFolders>{2, 1, 0, 0});
  CHECK(c->bank_archives == std::vector<std::uint32_t>{3});
  REQUIRE(c->versions.size() == 1);
  CHECK(c->versions[0].banks == 2);
  CHECK(c->versions[0].sounds == 11);
  CHECK(c->versions[0].events == 11);
  CHECK(c->recordings == 10);
  CHECK(c->made == 1);
  CHECK(c->lies == std::array<std::uint32_t, 3>{2, 0, 8});
  CHECK(c->places == std::array<std::uint32_t, 8>{6, 0, 0, 0, 0, 1, 0, 0});
  CHECK(c->file_archives == std::vector<std::uint32_t>{7});
  CHECK(c->missing == 1);
  CHECK(c->headless == 1);
  CHECK(c->unlike == 0);
  REQUIRE(c->forms.size() == 2);
  CHECK(c->forms[0].recordings == 7);
  CHECK(c->forms[0].channels == 1);
  CHECK(c->forms[1].channels == 2);
  CHECK(c->lengths == std::array<std::uint32_t, kVoiceLengths>{1, 0, 7, 0, 0});
  CHECK(c->checked == 8);
  CHECK(c->whole == 7);
  CHECK(c->broken_why->kind == FaultKind::Malformed);
  // Of the rows, 20 and 23 have no event, 22 no sound that was recorded, 18 no recording, 19 no head.
  CHECK(c->ways[0].voiced == 13);
  CHECK(c->ways[0].event == 11);
  CHECK(c->ways[0].sound == 10);
  CHECK(c->ways[0].recording == 9);
  CHECK(c->ways[0].head == 8);
  CHECK(c->ways[1].voiced == 2);
  CHECK(c->ways[1].head == 2);
  CHECK(c->same == 1);
  using Has = VoiceCount::Has;
  CHECK(c->people == std::vector<Has>{Has::Enough, Has::Some, Has::None, Has::NoRow, Has::Enough, Has::None});

  const auto few = count_voices(*game.install, {.checked = 2});
  REQUIRE(few);
  CHECK(few->checked == 2);
  CHECK(few->people.empty());
}

TEST_CASE("the voices' count: what nobody hears, how long, in how many banks, and who has one") {
  invented::Game game;
  BankSpec first, second;
  const auto made = [](BankSpec& b, std::uint32_t voice, float seconds) {
    b.line(voice, 4), b.sounds.back().packer = invented::kSilencePacker, b.sounds.back().settings = invented::silence(seconds);
  };
  const auto file = [&](std::uint32_t recording, double seconds, std::vector<std::uint16_t> packets, std::uint32_t largest) {
    game.put(recording_path(recording, 0),
             invented::recording({.seconds = seconds, .packets = std::move(packets), .largest = largest}), false);
  };
  first.line(11, 100'011), file(100'011, 6, {40, 3, 200, 120}, 200);  // heard: 371 bytes in 6 s, as invented ones are
  first.line(12, 100'012), file(100'012, 20, std::vector<std::uint16_t>(900, 1), 1);
  made(first, 13, 4), made(first, 14, 4);
  second.line(21, 100'021), file(100'021, 1, std::vector<std::uint16_t>(60, 100), 100);
  made(second, 22, 40);
  second.sounds.push_back({.number = 9, .recording = 3, .packer = 0x0064'0002});  // a tone, that no event plays
  game.put(voice_bank_path(100, 0), invented::sound_bank(first), false);
  game.put(voice_bank_path(kMainVoiceBank, 0), invented::sound_bank(second), false);
  static_cast<void>(game.open());

  const std::vector<VoicedRow> rows{{110, {11, 11}}, {120, {12, 13}}, {130, {13, -1}}, {210, {21, 0}}};
  const std::vector<std::vector<std::int32_t>> people{{110}, {210}, {110, 210}, {999}, {}};
  const auto c = count_voices(*game.install, {.rows = rows, .people = people});
  REQUIRE(c);
  CHECK(c->made == 4);
  CHECK(c->learnt == 0);
  using Four = std::array<std::uint32_t, 3>;
  const auto reached = [](const VoiceCount::Reached& r) { return Four{r.sounds, r.banks, r.rows}; };
  REQUIRE(c->made_so.size() == 3);  // the tone first, by its maker's number
  CHECK(c->made_so[0].maker == 100);
  CHECK(c->made_so[0].settings == 6);
  CHECK(c->made_so[0].length == kVoiceLengths);
  CHECK(reached(c->made_so[0]) == Four{1, 0, 0});
  CHECK(c->made_so[1].maker == kSilenceMaker);
  CHECK(c->made_so[1].length == 1);
  CHECK(reached(c->made_so[1]) == Four{2, 1, 2});
  CHECK(c->made_so[2].length == 4);
  CHECK(reached(c->made_so[2]) == Four{1, 1, 0});
  REQUIRE(c->packed.size() == 3);
  CHECK(c->packed[0].thin == 0);  // the silent one: 900 packets of one byte, each with two of its length
  CHECK(c->packed[0].packet == 0);
  CHECK(c->packed[0].length == 3);
  CHECK(reached(c->packed[0]) == Four{1, 1, 1});
  CHECK(c->packed[1].packet == 3);
  CHECK(reached(c->packed[1]) == Four{1, 1, 1});
  CHECK(c->packed[2].thin == 5);  // 6,120 bytes in one second
  CHECK(c->packed[2].packet == 2);
  CHECK(c->packed[2].length == 0);
  // Any length, 3 s, 5, 15 and 30.
  CHECK(reached(c->silent[0]) == Four{4, 2, 2});
  CHECK(reached(c->silent[1]) == Four{4, 2, 2});
  CHECK(reached(c->silent[2]) == Four{2, 2, 1});
  CHECK(reached(c->silent[3]) == Four{2, 2, 1});
  CHECK(reached(c->silent[4]) == Four{1, 1, 0});
  std::vector<std::uint32_t> own;
  for (const auto& s : c->silent) {
    own.push_back(s.people);
    CHECK(s.common == 1);
  }
  CHECK(own == std::vector<std::uint32_t>{3, 3, 3, 3, 2});
}

TEST_CASE("the voices' count: without a bank there is nothing to count") {
  invented::Game game;
  game.put("/something/else", Bytes(5), false);
  static_cast<void>(game.open());
  CHECK(count_voices(*game.install, {}).error().kind == FaultKind::NotFound);
}
