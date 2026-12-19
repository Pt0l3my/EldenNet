// The foes watch's tally (foeswatch.hpp): the reader's looks in, the round's places, episodes and changes out.
#include <doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "en/shell/foeswatch.hpp"

namespace {

using en::gal::FoesLook;
using en::gal::WorldFoes;
using en::shell::FoesWatch;

constexpr std::uint64_t kFoe = 0xFFFF'FFFF'1040'0007ull, kOther = 0xFFFF'FFFF'1040'0009ull;

FoesLook::Hit hit_of(std::uint64_t handle, std::uint32_t at, std::uint32_t hp, std::int32_t behind = 0x28) {
  FoesLook::Hit h;
  h.behind = behind;
  h.at = at;
  h.handle = handle;
  h.entity = 14000800;
  h.param = 47100038;
  h.hp_read = true;
  h.hp = hp;
  h.hp_max = 1000;
  for (std::size_t i = 0; i < FoesLook::kWords; ++i) h.words[i] = 0x100u + static_cast<std::uint32_t>(i);
  h.words_have = 0xFFFF'FFFFu;
  return h;
}

FoesLook look_of(std::vector<FoesLook::Hit> hits) {
  FoesLook l;
  l.asked = true;
  l.read = true;
  l.head_bytes = 0x3000;
  l.children = 40;
  l.words_guarded = true;
  for (const FoesLook::Hit& h : hits) l.hits[l.hit_n++] = h;
  return l;
}

FoesWatch::Self self_of(std::uint32_t hp) {
  FoesWatch::Self s;
  s.hp_read = true;
  s.hp = hp;
  s.block = 0x0A0B'0C00u;
  s.clock = true;
  s.hour = 9;
  s.minute = 30;
  return s;
}

TEST_CASE("the foes watch: a place naming one character is one episode, and its end names the outcome") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  watch.look(look_of({hit_of(kFoe, 0x10, 1000)}), self_of(500), 1000, *out);
  FoesLook second = look_of({hit_of(kFoe, 0x10, 400)});
  second.hits[0].words[3] = 0x999;  // a word that moves
  second.hits[0].words_have &= ~(1u << 5);  // and one this look could not read
  second.hits[0].words_out = 1u << 7;       // and one the text rule took out of this look
  second.words_text = 1;
  second.words_name = 2;
  second.words_account = 3;
  watch.look(second, self_of(450), 2000, *out);
  // A look whose hits kept no word (the name was not there for the text rule) is counted.
  FoesLook third = look_of({hit_of(kFoe, 0x10, 0)});
  third.words_guarded = false;
  watch.look(third, self_of(450), 3000, *out);
  REQUIRE(out->place_n == 1);
  REQUIRE(out->episode_n == 1);
  const WorldFoes::Episode& e = out->episodes[0];
  CHECK(e.outcome == WorldFoes::kOpen);
  CHECK(e.looks == 3);
  std::array<std::uint64_t, FoesLook::kWatched> ask{};
  REQUIRE(watch.open_handles(ask) == 1);
  CHECK(ask[0] == kFoe);

  // The place is empty: the character is still near, with no health.
  FoesLook empty = look_of({});
  empty.watched[0] = FoesLook::Watched{kFoe, true, false, true, 0};
  empty.watched_n = 1;
  FoesWatch::Self later = self_of(450);
  later.minute = 31;
  watch.look(empty, later, 4000, *out);
  CHECK(out->looks == 4);
  CHECK(out->looks_read == 4);
  CHECK(out->head_most == 0x3000);
  CHECK(out->children_most == 40);
  CHECK(out->places[0].behind == 0x28);
  CHECK(out->places[0].at == 0x10);
  CHECK(out->places[0].kind == FoesLook::kHandle);
  CHECK(out->places[0].episodes == 1);
  CHECK(e.entity == 14000800);
  CHECK(e.first_ms == 1000);
  CHECK(e.last_ms == 3000);
  CHECK(e.gone_ms == 4000);
  CHECK(e.hp_first == 1000);
  CHECK(e.hp_last == 0);
  CHECK(e.hp_least == 0);
  CHECK(e.hp_max == 1000);
  CHECK(e.hp_gone_read);
  CHECK(e.self_hp_read);
  CHECK(e.self_hp_gone == 450);
  CHECK(e.block == 0x0A0B'0C00u);
  CHECK(e.hour == 9);
  CHECK(e.minute == 30);
  CHECK(e.minute_gone == 31);
  CHECK(e.outcome == WorldFoes::kFelled);
  CHECK(e.words[3] == 0x103);                   // as the first look read it
  CHECK((e.words_still & (1u << 3)) == 0);      // it moved
  CHECK((e.words_have & (1u << 5)) == 0);       // not read in every look
  CHECK((e.words_still & (1u << 5)) == 0);
  CHECK((e.words_still | (1u << 3) | (1u << 5)) == 0xFFFF'FFFFu);
  CHECK(e.words_out == (1u << 7));              // taken out in some look
  CHECK(out->words_unguarded == 1);
  CHECK(out->words_text == 1);
  CHECK(out->words_name == 2);
  CHECK(out->words_account == 3);
  CHECK(watch.open_handles(ask) == 0);
}

TEST_CASE("the foes watch: died when the main player's health read nothing, left otherwise") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  watch.look(look_of({hit_of(kFoe, 0x10, 900), hit_of(kOther, 0x30, 700)}), self_of(500), 1000, *out);
  watch.look(look_of({hit_of(kOther, 0x30, 700)}), self_of(0), 2000, *out);  // the first ends as the player falls
  watch.look(look_of({}), self_of(500), 3000, *out);                         // the second ends on its own
  REQUIRE(out->episode_n == 2);
  CHECK(out->place_n == 2);
  CHECK(out->episodes[0].outcome == WorldFoes::kDied);
  CHECK(out->episodes[0].self_zero_seen);
  CHECK_FALSE(out->episodes[0].hp_gone_read);
  // The second was open while the player's health read nothing: died too, by the round's rule.
  CHECK(out->episodes[1].outcome == WorldFoes::kDied);

  watch.look(look_of({hit_of(kOther, 0x30, 700)}), self_of(500), 4000, *out);
  watch.look(look_of({}), self_of(500), 5000, *out);
  REQUIRE(out->episode_n == 3);
  CHECK(out->episodes[2].outcome == WorldFoes::kLeft);
  CHECK(out->places[1].episodes == 2);
}

TEST_CASE("the foes watch: the dead bit fells, a look that read nothing ends every episode, and one place can "
          "name another character") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  FoesLook::Hit dead = hit_of(kFoe, 0x10, 300);
  dead.hp_read = false;
  dead.dead = true;
  watch.look(look_of({dead}), self_of(500), 1000, *out);
  watch.look(look_of({hit_of(kOther, 0x10, 300)}), self_of(500), 2000, *out);  // the same place, another character
  FoesLook::Hit by_entity = hit_of(kOther, 0x10, 300);
  by_entity.kind = FoesLook::kEntity;  // the same word by another kind is another place
  watch.look(look_of({hit_of(kOther, 0x10, 300), by_entity}), self_of(500), 2500, *out);
  FoesLook unread;
  unread.asked = true;
  watch.look(unread, self_of(500), 3000, *out);
  REQUIRE(out->episode_n == 3);
  CHECK(out->place_n == 2);
  CHECK(out->places[1].kind == FoesLook::kEntity);
  CHECK(out->looks == 4);
  CHECK(out->looks_read == 3);
  CHECK(out->episodes[0].outcome == WorldFoes::kFelled);
  CHECK_FALSE(out->episodes[0].hp_read);
  CHECK(out->episodes[0].gone_ms == 2000);
  CHECK(out->episodes[1].outcome == WorldFoes::kLeft);
  CHECK(out->episodes[1].gone_ms == 3000);
}

TEST_CASE("the foes watch: every cap counts what it dropped") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  // One place past its cap: each further character there is counted once, however long it stays.
  for (std::uint32_t i = 0; i < WorldFoes::kPerPlace + 2; ++i) {
    watch.look(look_of({hit_of(kFoe + i, 0x10, 100)}), self_of(500), 1000 + 2 * i, *out);
    watch.look(look_of({hit_of(kFoe + i, 0x10, 100)}), self_of(500), 1001 + 2 * i, *out);
  }
  CHECK(out->episode_n == WorldFoes::kPerPlace);
  CHECK(out->places[0].episodes == WorldFoes::kPerPlace);
  CHECK(out->places[0].dropped == 2);
  CHECK(out->episodes_dropped == 2);

  // The round's last rows are for a place's first episodes: with the open rows used up, a place that has had
  // its first ones is refused, and a new place is still taken.
  {
    auto full = std::make_unique<WorldFoes>();
    FoesWatch busy;
    std::uint64_t ms = 1000;
    const std::size_t open_rows = WorldFoes::kEpisodes - WorldFoes::kReserve;
    for (std::uint32_t place = 0; full->episode_n < open_rows; ++place) {
      for (std::uint32_t i = 0; i < WorldFoes::kPerPlace && full->episode_n < open_rows; ++i) {
        busy.look(look_of({hit_of(kFoe + i, 0x10 + 8 * place, 100)}), self_of(500), ms++, *full);
      }
    }
    busy.look(look_of({}), self_of(500), ms++, *full);
    REQUIRE(full->episode_n == open_rows);
    CHECK(full->episodes_dropped == 0);
    busy.look(look_of({hit_of(kOther, 0x10, 100)}), self_of(500), ms++, *full);  // the first place again: refused
    CHECK(full->episode_n == open_rows);
    CHECK(full->episodes_dropped == 1);
    busy.look(look_of({hit_of(kOther, 0x7000, 100)}), self_of(500), ms++, *full);  // a new place: taken
    CHECK(full->episode_n == open_rows + 1);
    CHECK(full->episodes_dropped == 1);
  }

  // More places than the round keeps.
  auto wide = std::make_unique<WorldFoes>();
  FoesWatch other;
  for (std::uint32_t i = 0; i < WorldFoes::kPlaces + 3; ++i) {
    other.look(look_of({hit_of(kFoe, 0x10 + 8 * i, 100)}), self_of(500), 1000 + i, *wide);
  }
  CHECK(wide->place_n == WorldFoes::kPlaces);
  CHECK(wide->places_dropped == 3);
  FoesLook more = look_of({});
  more.more = 7;
  more.self_hits = 2;
  other.look(more, self_of(500), 9000, *wide);
  CHECK(wide->hits_more == 7);
  CHECK(wide->self_hits == 2);
}

TEST_CASE("the foes watch: the flags' first answers and their changes") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  const std::array<std::uint8_t, 4> none{0, 0, 0, 0};
  watch.flags(none, self_of(500), 500, *out);
  CHECK(out->flags_asked == 4);
  CHECK(out->flag_reads == 0);
  const std::array<std::uint8_t, 4> first{1, 3, 0, 1};  // answered and clear; answered and set; no answer; clear
  watch.flags(first, self_of(500), 1000, *out);
  CHECK(out->flag_reads == 1);
  CHECK(out->flag_valid.count() == 3);
  CHECK(out->flag_first[1]);
  CHECK(out->change_n == 0);
  const std::array<std::uint8_t, 4> second{3, 3, 3, 0};
  FoesWatch::Self s = self_of(500);
  s.hour = 21;
  s.minute = 5;
  watch.flags(second, s, 2000, *out);
  // Flag 2 answers for the first time, set, after others had answered: told as a change, and marked. Flag 3 gave
  // no answer.
  REQUIRE(out->change_n == 2);
  CHECK(out->changes[1].flag == 2);
  CHECK(out->changes[1].set);
  CHECK(out->changes[1].first_answer);
  CHECK(out->changes[0].flag == 0);
  CHECK(out->changes[0].set);
  CHECK_FALSE(out->changes[0].first_answer);
  CHECK(out->changes[0].ms == 2000);
  CHECK(out->changes[0].hour == 21);
  CHECK(out->changes[0].minute == 5);
  CHECK_FALSE(out->flag_first[0]);
  CHECK(out->flag_now[0]);
  CHECK(out->flag_first[2]);
  CHECK(out->flag_changes[0] == 1);
  CHECK(out->flag_changes[2] == 1);
  CHECK(out->flag_changes[1] == 0);
  // A flag that keeps turning keeps its own share of the rows and no more: the rest is counted, with the flag,
  // and another flag's one change still has its row.
  for (std::uint32_t i = 0; i < 100; ++i) {
    const std::array<std::uint8_t, 4> turn{static_cast<std::uint8_t>(i % 2 == 0 ? 1 : 3), 3, 3, 0};
    watch.flags(turn, s, 3000 + i, *out);
  }
  CHECK(out->flag_changes[0] == 101);
  CHECK(out->change_n == WorldFoes::kChangesAFlag + 1);
  CHECK(out->changes_dropped == 101 - WorldFoes::kChangesAFlag);
  const std::array<std::uint8_t, 4> other{3, 1, 3, 0};
  watch.flags(other, s, 4000, *out);
  REQUIRE(out->change_n == WorldFoes::kChangesAFlag + 2);
  CHECK(out->changes[out->change_n - 1].flag == 1);
  CHECK_FALSE(out->changes[out->change_n - 1].set);
  CHECK(out->flag_changes[1] == 1);
}

TEST_CASE("the foes watch: the time between two looks, and a stretch away counted apart") {
  auto out = std::make_unique<WorldFoes>();
  auto look = std::make_unique<FoesLook>();
  FoesWatch watch;
  for (const std::uint64_t ms : {1000u, 1200u, 1400u, 2000u, 3100u, 3300u, 60000u, 60200u}) {
    watch.look(*look, self_of(500), ms, *out);
  }
  CHECK(out->looks == 8);
  CHECK(out->gap_most_ms == 1100);
  CHECK(out->gaps_half_s == 2);
  CHECK(out->gaps_one_s == 1);
  CHECK(out->gaps_away == 1);
}

}  // namespace

TEST_CASE("the foes watch: health that was never read is no zero: such an episode ends as left, not felled") {
  auto out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  FoesLook::Hit blind = hit_of(kFoe, 0x10, 0);
  blind.hp_read = false;  // the copy of its health was refused: the hit's zero is no reading
  watch.look(look_of({blind}), self_of(500), 1000, *out);
  watch.look(look_of({blind}), self_of(500), 2000, *out);
  // It leaves the place; the look after still finds it near, and its health is refused again.
  FoesLook after = look_of({});
  after.watched[0].handle = kFoe;
  after.watched[0].nearby = true;
  after.watched[0].hp_read = false;
  after.watched[0].hp = 0;
  after.watched_n = 1;
  watch.look(after, self_of(500), 3000, *out);
  REQUIRE(out->episode_n == 1);
  const WorldFoes::Episode& e = out->episodes[0];
  CHECK(e.outcome == WorldFoes::kLeft);
  CHECK_FALSE(e.hp_read);
  CHECK_FALSE(e.hp_gone_read);
  CHECK_FALSE(e.dead_seen);
}
