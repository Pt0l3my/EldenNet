#include <doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/paths.hpp"
#include "en/dk/speaker_count.hpp"
#include "invented_game.hpp"
#include "invented_map.hpp"
#include "invented_sound.hpp"

// Banks, recordings, texts and maps made up here: none holds a sound, and no number is one of the game's.
using namespace en::dk;

namespace {

struct Counted {
  invented::Game game;
  invented::BankSpec bank;

  Counted() {
    for (std::uint32_t n = 1; n <= 4; ++n) {
      game.put(recording_path(n, 0), invented::recording({.seconds = 2.0 * n}), false);  // 2, 4, 6 and 8 s
    }
    bank.line(712'000'001, 1), bank.line(712'000'002, 2), bank.line(712'100'003, 3), bank.line(713'000'001, 4);
    bank.line(713'000'002, 9), bank.line(714'000'001, 4);  // the first of these isn't there; no text has the second's number
  }
  void texts(TextLayer layer, const std::vector<std::pair<std::int32_t, invented::Bytes>>& tables) {
    invented::BinderSpec b;
    b.form = 0x2e;  // with their numbers
    for (const auto& [id, bytes] : tables) b.files.push_back({id, "x.fmg", bytes});
    game.put(text_path("engus", TextBinder::Menus, layer), invented::binder(b), false);
  }
  en::proto::Expected<SpeakerCount, Fault> count(const SpeakerCountAsk& ask = {}) {
    if (!bank.events.empty()) game.put(voice_bank_path(100, 0), invented::sound_bank(bank), false);
    const GameFiles files = game.open();
    game.install->keep_rows();
    return count_speakers(*game.install, files, ask);
  }
};
constexpr std::uint32_t kNumbers = 6;  // of the texts below

invented::Bytes spoken() {  // 712000003 has no voice; 712100003 has one, and no text
  return invented::text_table({{712'000'001, {u"a", u"b", u"c"}}, {712'100'003, {std::nullopt}}, {713'000'001, {u"d", u"e"}}});
}

}  // namespace

TEST_CASE("speaker count: the texts' numbers, the sheet's voices, and what each finds") {
  Counted c;
  c.texts(TextLayer::Base, {{1, spoken()}});
  c.texts(TextLayer::Second, {{1, spoken()}, {2, spoken()}, {360, invented::text_table({{900, {u"f"}}})}});
  const std::vector<VoicedRow> rows = {{5'000, {712'000'001, 0}}, {5'001, {712'000'002, 712'100'003}},
                                       {5'002, {713'000'002, 0}}, {5'003, {714'000'001, 712'000'001}}, {5'004, {77, -1}}};
  const auto read = c.count({.rows = rows, .people = {}});
  INFO((read ? std::string() : describe(read.error())));
  REQUIRE(read);
  const auto& t = read->tables[0];
  CHECK((t.there && t.numbers == kNumbers && t.texts == 5 && t.voiced == 5 && t.said == 4 && t.mute == 1));
  CHECK((read->tables[1].there && read->tables[1].numbers == 1 && read->tables[1].voiced == 0));
  CHECK(!read->tables[2].there);
  CHECK((read->sheet.voices == 6 && read->sheet.event == 5 && read->sheet.said == 4 && read->sheet.found == 3));
  CHECK((read->speakers.speakers == 2 && read->speakers.sayings == 4 && read->speakers.fitting == 3));
  CHECK((read->speakers.passed_over == 1 && read->speakers.beyond == 1 && read->speakers.standing == 0));
  CHECK((read->speakers.maps == 0 && read->speakers.bodies == 0 && read->people.empty()));
}

TEST_CASE("speaker count: whether a person's voices begin as their talks do") {
  Counted c;
  c.texts(TextLayer::Base, {{1, spoken()}});
  invented::PlacementSpec map;
  map.models = {{2, "c0000"}};
  for (const auto& [row, talk] : {std::pair{40, 712'000'010}, std::pair{41, 712'000'010}, std::pair{42, 799'000'000}}) {
    invented::PlacedPart part{2, 0};
    part.character = Placement::Character{row, talk, false, {}, false};
    map.parts.push_back(part);
  }
  c.game.put(placement_path({12, 3, 0, 0}), invented::placement(map));
  const std::vector<VoicedRow> rows = {{5'000, {712'000'001, 712'000'001}}, {5'001, {712'000'002, 0}}, {5'002, {712'100'003, 0}},
                                       {5'003, {714'000'001, 0}}, {5'004, {713'000'002, 0}}};
  const std::vector<SpeakerCountAsk::Person> people = {
      {{712'000'010, 712'005'000}, {5'000, 5'001, 5'002, 5'003, 5'004, 6'000}},
      {{1'000}, {5'003}},
      {{713'000'000, 715'000'000}, {}}};
  const auto read = c.count({.rows = rows, .people = people});
  INFO((read ? std::string() : describe(read.error())));
  REQUIRE(read);
  REQUIRE(read->people.size() == 3);
  const auto& first = read->people[0];
  CHECK((first.voices == 4 && first.alike == 3 && first.closer == 2 && first.beginnings == 2));
  CHECK((first.speakers == 1 && first.fitting == 2));
  const auto& second = read->people[1];
  CHECK((second.voices == 1 && second.alike == 0 && second.closer == 0 && second.beginnings == 1 && second.speakers == 0));
  const auto& third = read->people[2];
  CHECK((third.voices == 0 && third.beginnings == 0 && third.speakers == 1 && third.fitting == 1));
  const auto& s = read->speakers;
  CHECK((s.maps == 1 && s.unread == 0 && s.bodies == 3 && s.theirs == 2 && s.standing == 1));
}

TEST_CASE("speaker count: whose line the scripts say it is, by the numbers alone and by the sheet") {
  Counted c;
  c.bank = {};
  // Ten times their rows' numbers: 71200000 to 71200002, 71300000. The last is of a row that no script comes to.
  c.bank.line(712'000'000, 1), c.bank.line(712'000'010, 2), c.bank.line(712'000'020, 3), c.bank.line(713'000'000, 4);
  c.bank.line(714'000'000, 4);
  c.texts(TextLayer::Base, {{1, invented::text_table({{712'000'000, {u"a"}}, {712'000'010, {u"b"}}, {712'000'020, {u"c"}},
                                                      {713'000'000, {u"d"}}, {714'000'000, {u"e"}}})}});
  // The sheet gives the third voice to another row, and has the fourth's row not at all.
  const std::vector<VoicedRow> rows = {{5'000, {712'000'020, 0}}, {71'200'000, {712'000'000, 0}}, {71'200'001, {712'000'010, 0}}};
  const std::vector<SpeakerCountAsk::Person> people = {{{712'000'100}, {}}, {{712'600'100}, {}}, {{1'000}, {}}, {{9}, {}}};
  const auto read = c.count({.rows = rows, .people = people,
                             .named = {{1'000, {5'000, 71'300'000}}, {712'000'100, {71'200'000}}, {712'600'100, {71'200'000, 71'200'002}}}});
  INFO((read ? std::string() : describe(read.error())));
  REQUIRE(read);
  const auto& t = read->told;
  CHECK((t.none == 1 && t.one == 2 && t.several == 2));
  CHECK((t.both == 4 && t.numbers == 2 && t.sheet == 1));
  REQUIRE(read->theirs.size() == 4);
  const auto is = [&](std::size_t i, SpeakerCount::Theirs w) {
    const SpeakerCount::Theirs& p = read->theirs[i];
    return p.voices == w.voices && p.both == w.both && p.shared == w.shared && p.beginnings == w.beginnings && p.alike == w.alike;
  };
  CHECK(is(0, {2, 2, 2, 1, 2}));
  CHECK(is(1, {3, 2, 2, 1, 3}));
  CHECK(is(2, {1, 0, 0, 1, 0}));
  CHECK(is(3, {}));
}

TEST_CASE("speaker count: nothing to count") {
  Counted no_text;
  no_text.texts(TextLayer::Base, {{2, spoken()}});
  CHECK(no_text.count().error().kind == FaultKind::NotFound);
  Counted no_bank;
  no_bank.bank = {};
  no_bank.texts(TextLayer::Base, {{1, spoken()}});
  CHECK(no_bank.count().error().kind == FaultKind::NotFound);
  Counted torn;
  torn.texts(TextLayer::First, {{1, invented::Bytes(60)}});
  torn.texts(TextLayer::Base, {{1, spoken()}});
  CHECK(!torn.count());
}
