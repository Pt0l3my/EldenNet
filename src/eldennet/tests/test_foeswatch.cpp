// The foes watch's tally (foeswatch.hpp): the reader's looks in, the round's places, episodes and changes out.
#include <doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "en/proto/watch.hpp"
#include "en/shell/foeswatch.hpp"

namespace {

using en::gal::FoesLook;
using en::gal::WorldFoes;
using en::shell::FoesMoments;
using en::shell::FoesWatch;
namespace pw = en::proto::watch;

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

// ---- The round's moments (K264) ----

namespace {

FoesMoments::Menus menus_of(std::uint32_t kinds, std::uint64_t menu_up, std::uint64_t npc_menu, std::uint64_t hud) {
  FoesMoments::Menus m;
  m.asked = true;
  m.leads = {menu_up, npc_menu, hud};
  m.open_kinds = kinds;
  m.subtitle_bit = 0x20;
  return m;
}

// A round of looks every 200 ms: the watch's look, then the moments'.
struct Round {
  std::unique_ptr<WorldFoes> out = std::make_unique<WorldFoes>();
  FoesWatch watch;
  FoesMoments moments;
  std::uint64_t ms = 0;
  FoesMoments::Menus menus;  // not asked, unless a case sets them
  FoesMoments::Scene scene;  // no one near, unless a case sets it
  std::uint32_t look(const FoesLook& l, std::uint32_t self_hp = 500) {
    ms += 200;
    const FoesWatch::Self self = self_of(self_hp);
    watch.look(l, self, ms, *out);
    return moments.look(watch.happened(), self, scene, menus, ms, *out);
  }
};

TEST_CASE("the foes watch: what a look brought is told by the places' rows") {
  Round r;
  (void)r.look(look_of({hit_of(kFoe, 0x10, 1000), hit_of(kOther, 0x20, 800)}));
  CHECK(r.watch.happened().opened_n == 2);
  CHECK(r.watch.happened().closed_n == 0);
  CHECK(r.watch.happened().falling_n == 0);
  (void)r.look(look_of({hit_of(kFoe, 0x10, 900), hit_of(kOther, 0x20, 800)}));
  CHECK(r.watch.happened().opened_n == 0);
  REQUIRE(r.watch.happened().falling_n == 1);
  CHECK(r.watch.happened().falling[0] == 0);
  (void)r.look(look_of({hit_of(kOther, 0x20, 800)}));
  REQUIRE(r.watch.happened().closed_n == 1);
  CHECK(r.watch.happened().closed[0] == 0);
  CHECK(r.watch.happened().falling_n == 0);
}

TEST_CASE("the moments: an episode's start and its end are moments, the end told first, each within its allowance") {
  Round r;
  CHECK(r.look(look_of({hit_of(kFoe, 0x10, 1000)})) == pw::kMomentEpisodeOpen);
  CHECK(r.look(look_of({hit_of(kFoe, 0x10, 1000)})) == pw::kMomentNone);
  // One place ends as another starts: two rows, and the end is the one told.
  CHECK(r.look(look_of({hit_of(kOther, 0x20, 800)})) == pw::kMomentEpisodeClose);
  REQUIRE(r.out->moment_n == 3);
  CHECK(r.out->moments[0].kind == pw::kMomentEpisodeOpen);
  CHECK(r.out->moments[0].told);
  CHECK(r.out->moments[0].what == 0);
  CHECK(r.out->moments[0].ms == 200);
  CHECK(r.out->moments[1].kind == pw::kMomentEpisodeClose);
  CHECK(r.out->moments[1].told);
  CHECK(r.out->moments[2].kind == pw::kMomentEpisodeOpen);
  CHECK_FALSE(r.out->moments[2].told);
  CHECK(r.out->moments[2].what == 1);
  CHECK(r.out->moments_by[pw::kMomentEpisodeOpen] == 2);
  CHECK(r.out->moments_told[pw::kMomentEpisodeOpen] == 1);
  CHECK(r.out->moments_told[pw::kMomentEpisodeClose] == 1);
  (void)r.look(look_of({}));
  // A place that names a character at every blow: its allowance, then counted and not told.
  Round busy;
  std::uint32_t opens = 0, closes = 0;
  for (int i = 0; i < 20; ++i) {
    if (busy.look(look_of({hit_of(kFoe, 0x10, 1000)})) == pw::kMomentEpisodeOpen) ++opens;
    if (busy.look(look_of({})) == pw::kMomentEpisodeClose) ++closes;
  }
  CHECK(opens == FoesMoments::kOpensAPlace);
  CHECK(closes == FoesMoments::kClosesAPlace);
  CHECK(busy.out->moments_held[pw::kMomentEpisodeOpen] == 20 - FoesMoments::kOpensAPlace);
  CHECK(busy.out->moments_held[pw::kMomentEpisodeClose] == 20 - FoesMoments::kClosesAPlace);
  CHECK(busy.out->moment_n == FoesMoments::kOpensAPlace + FoesMoments::kClosesAPlace);
}

TEST_CASE("the moments: the main player's health at nothing, once each time it comes there, and before all else") {
  Round r;
  // Nothing at the first reading is no fall (the title, a load).
  CHECK(r.look(look_of({}), 0) == pw::kMomentNone);
  CHECK(r.look(look_of({hit_of(kFoe, 0x10, 1000)}), 500) == pw::kMomentEpisodeOpen);
  CHECK(r.look(look_of({}), 0) == pw::kMomentHealthZero);
  REQUIRE(r.out->moment_n == 3);
  CHECK(r.out->moments[1].kind == pw::kMomentHealthZero);
  CHECK(r.out->moments[1].told);
  CHECK(r.out->moments[2].kind == pw::kMomentEpisodeClose);
  CHECK_FALSE(r.out->moments[2].told);
  CHECK(r.look(look_of({}), 0) == pw::kMomentNone);
  CHECK(r.look(look_of({}), 500) == pw::kMomentNone);
  CHECK(r.look(look_of({}), 0) == pw::kMomentHealthZero);
  // Health that was not read is no nothing.
  Round unread;
  FoesWatch::Self none;
  unread.watch.look(look_of({}), self_of(500), 200, *unread.out);
  (void)unread.moments.look(unread.watch.happened(), self_of(500), unread.scene, unread.menus, 200, *unread.out);
  unread.watch.look(look_of({}), none, 400, *unread.out);
  CHECK(unread.moments.look(unread.watch.happened(), none, unread.scene, unread.menus, 400, *unread.out) ==
        pw::kMomentNone);
}

TEST_CASE("the moments: ten seconds on inside an open episode of falling health, and not of health that stands") {
  Round r;
  (void)r.look(look_of({hit_of(kFoe, 0x10, 1000)}));
  // Health that stands: sixty seconds and no moment.
  for (int i = 0; i < 300; ++i) CHECK(r.look(look_of({hit_of(kFoe, 0x10, 1000)})) == pw::kMomentNone);
  // It falls: the first comes ten seconds after the fall began, then every ten.
  std::vector<std::uint64_t> at;
  const std::uint64_t fell = r.ms + 200;
  for (int i = 0; i < 150; ++i) {
    const std::uint32_t kind = r.look(look_of({hit_of(kFoe, 0x10, 900)}));
    if (kind != pw::kMomentNone) {
      CHECK(kind == pw::kMomentEpisode);
      at.push_back(r.ms);
    }
  }
  REQUIRE(at.size() == 2);
  CHECK(at[0] == fell + 10'000);
  CHECK(at[1] == fell + 20'000);
  // The place's allowance.
  std::uint32_t told = 2;
  for (int i = 0; i < 50 * 30; ++i) told += r.look(look_of({hit_of(kFoe, 0x10, 900)})) == pw::kMomentEpisode ? 1 : 0;
  CHECK(told == FoesMoments::kEveryAPlace);
  CHECK(r.out->moments_held[pw::kMomentEpisode] > 0);
}

TEST_CASE("the moments: a watched flag's change, within the flag's allowance") {
  Round r;
  std::vector<std::uint8_t> states(4, 1);  // answered, not set
  r.watch.flags(states, self_of(500), 100, *r.out);
  CHECK(r.moments.flags(r.watch.happened(), 100, *r.out) == pw::kMomentNone);
  states[2] = 3;
  r.watch.flags(states, self_of(500), 5100, *r.out);
  CHECK(r.moments.flags(r.watch.happened(), 5100, *r.out) == pw::kMomentFlag);
  REQUIRE(r.out->moment_n == 1);
  CHECK(r.out->moments[0].kind == pw::kMomentFlag);
  CHECK(r.out->moments[0].what == 2);
  CHECK(r.out->moments[0].ms == 5100);
  // The same answers again: nothing.
  r.watch.flags(states, self_of(500), 10100, *r.out);
  CHECK(r.moments.flags(r.watch.happened(), 10100, *r.out) == pw::kMomentNone);
  // A flag that turns all evening.
  std::uint32_t told = 1;
  for (int i = 0; i < 40; ++i) {
    states[2] = states[2] == 3 ? 1 : 3;
    r.watch.flags(states, self_of(500), 20000 + 5000 * static_cast<std::uint64_t>(i), *r.out);
    told += r.moments.flags(r.watch.happened(), 20000, *r.out) == pw::kMomentFlag ? 1 : 0;
  }
  CHECK(told == FoesMoments::kChangesAFlag);
  CHECK(r.out->moments_held[pw::kMomentFlag] == 41 - FoesMoments::kChangesAFlag);
}

TEST_CASE("the moments: the menus by value, their states, and a state that stood half a second") {
  Round r;
  const FoesLook nothing = look_of({});
  r.menus = menus_of(0, 0x0100'0000, 0, 3);
  // The first state is where the round began: no moment.
  for (int i = 0; i < 10; ++i) CHECK(r.look(nothing) == pw::kMomentNone);
  // A talk's subtitle comes and goes: the subtitle's bit alone is no change.
  r.menus = menus_of(0x20, 0x0100'0000, 0, 3);
  for (int i = 0; i < 10; ++i) CHECK(r.look(nothing) == pw::kMomentNone);
  // The map: the menus' number. Told once it stood half a second.
  r.menus = menus_of(0x100, 0x0200'0000, 0, 0);
  const std::uint64_t came = r.ms + 200;
  CHECK(r.look(nothing) == pw::kMomentNone);
  CHECK(r.look(nothing) == pw::kMomentNone);
  CHECK(r.look(nothing) == pw::kMomentNone);
  CHECK(r.look(nothing) == pw::kMomentMenu);
  CHECK(r.ms == came + 600);
  CHECK(r.look(nothing) == pw::kMomentNone);
  // A lead alone: an NPC's page under its list (the number as before).
  r.menus = menus_of(0x100, 0x0200'0000, 1, 0);
  std::uint32_t kind = pw::kMomentNone;
  for (int i = 0; i < 5; ++i) kind = std::max(kind, r.look(nothing));
  CHECK(kind == pw::kMomentLead);
  // A state that does not stand is none: two looks of another, then back.
  r.menus = menus_of(0x10, 0x0200'0000, 0, 1);
  CHECK(r.look(nothing) == pw::kMomentNone);
  CHECK(r.look(nothing) == pw::kMomentNone);
  r.menus = menus_of(0x100, 0x0200'0000, 1, 0);
  for (int i = 0; i < 5; ++i) CHECK(r.look(nothing) == pw::kMomentNone);
  // The low bytes of menu_up and the high bits of hud_state are not part of a state.
  r.menus = menus_of(0x100, 0x0200'1234, 1, 0x40);
  for (int i = 0; i < 5; ++i) CHECK(r.look(nothing) == pw::kMomentNone);
  // By value.
  CHECK(r.out->menus_on);
  CHECK(r.out->menus_asked == r.out->looks);
  CHECK(r.out->menus_read[WorldFoes::kMenuOpenKinds] == r.out->looks);
  bool found = false;
  for (std::uint32_t i = 0; i < r.out->menu_row_n; ++i) {
    const WorldFoes::MenuRow& row = r.out->menu_rows[i];
    if (row.which != WorldFoes::kMenuOpenKinds || row.value != 0x20) continue;
    found = true;
    CHECK(row.looks == 10);
    CHECK(row.first_ms == 2200);
    CHECK(row.last_ms == 4000);
  }
  CHECK(found);
  // The states: the subtitle's look is the first state's.
  REQUIRE(r.out->menu_state_n == 4);
  CHECK(r.out->menu_states[0].looks == 20);
  CHECK(r.out->menu_states[0].stood == 1);
  CHECK(r.out->menu_states[0].told == 0);
  CHECK(r.out->menu_states[1].kinds == 0x100);
  CHECK(r.out->menu_states[1].menu_up == 2);
  CHECK(r.out->menu_states[1].told == 1);
  CHECK(r.out->menu_states[2].npc_menu == 1);
  CHECK(r.out->menu_states[2].told == 1);
  CHECK(r.out->menu_states[2].stood == 2);
  CHECK(r.out->menu_states[3].stood == 0);
  // A state's allowance: the map opened and closed ten times.
  Round often;
  std::uint32_t told = 0;
  for (int i = 0; i < 10; ++i) {
    often.menus = menus_of(0, 0x0100'0000, 0, 3);
    for (int k = 0; k < 5; ++k) told += often.look(nothing) != pw::kMomentNone ? 1 : 0;
    often.menus = menus_of(0x100, 0x0200'0000, 0, 0);
    for (int k = 0; k < 5; ++k) told += often.look(nothing) != pw::kMomentNone ? 1 : 0;
  }
  CHECK(told == 2 * FoesMoments::kTimesAState);
  CHECK(often.out->moments_held[pw::kMomentMenu] == 19 - 2 * FoesMoments::kTimesAState);
  // A look that lacks one of the four has no state, and the next begins anew.
  Round lacks;
  lacks.menus = menus_of(0, 0x0100'0000, 0, 3);
  for (int i = 0; i < 5; ++i) (void)lacks.look(nothing);
  lacks.menus = menus_of(0x100, 0x0200'0000, 0, 0);
  (void)lacks.look(nothing);
  (void)lacks.look(nothing);
  lacks.menus.leads[2].reset();
  CHECK(lacks.look(nothing) == pw::kMomentNone);
  lacks.menus = menus_of(0x100, 0x0200'0000, 0, 0);
  CHECK(lacks.look(nothing) == pw::kMomentNone);
  CHECK(lacks.look(nothing) == pw::kMomentNone);
  CHECK(lacks.look(nothing) == pw::kMomentNone);
  CHECK(lacks.look(nothing) == pw::kMomentMenu);
}

TEST_CASE("the moments: the rows' cap counts what it dropped, by kind all the same") {
  Round r;
  // Sixty-four places, each opening and closing six times, is 768 rows; flags fill the rest.
  std::vector<std::uint8_t> states(200, 1);
  r.watch.flags(states, self_of(500), 100, *r.out);
  (void)r.moments.flags(r.watch.happened(), 100, *r.out);
  std::uint64_t ms = 1000;
  for (int turn = 0; turn < 16; ++turn) {
    for (std::size_t from = 0; from < states.size(); from += 16) {
      for (std::size_t i = from; i < from + 16 && i < states.size(); ++i) states[i] = states[i] == 3 ? 1 : 3;
      r.watch.flags(states, self_of(500), ms, *r.out);
      (void)r.moments.flags(r.watch.happened(), ms, *r.out);
      ms += 5000;
    }
  }
  CHECK(r.out->moments_by[pw::kMomentFlag] == 200 * 16);
  CHECK(r.out->moment_n == WorldFoes::kMoments);
  CHECK(r.out->moments_more == 200 * 16 - WorldFoes::kMoments);
  CHECK(r.out->moments_told[pw::kMomentFlag] == 16 * 13);
}

TEST_CASE("the moments: each carries its reference, where and when it was and who was near") {
  // The scene of a list: the six nearest, nearest first; the ones with no distance last, in the list's order.
  const std::array<FoesMoments::Near, 9> list = {{
      {101, 20'100'000, 12.34f, true, false},
      {102, 20'200'000, 3.06f, false, false},
      {0, 0, -1.0f, false, false},  // nothing of it read
      {104, 20'400'000, 0.0f, true, true},
      {105, 20'500'000, 7000.0f, false, false},  // past what a row holds
      {106, 20'600'000, 3.04f, true, false},
      {107, 20'700'000, 50.0f, false, false},
      {108, 20'800'000, 49.96f, false, true},
      {109, 20'900'000, 80.0f, false, false},
  }};
  const FoesMoments::Scene scene = FoesMoments::scene_of(list);
  REQUIRE(scene.near_n == WorldFoes::kMomentNear);
  const std::array<std::uint32_t, 6> order = {104, 106, 102, 101, 107, 108};  // a tie keeps the list's order
  const std::array<std::uint16_t, 6> tenths = {0, 30, 31, 123, 500, 500};
  for (std::size_t i = 0; i < order.size(); ++i) {
    CAPTURE(i);
    CHECK(scene.nearest[i].entity == order[i]);
    CHECK(scene.nearest[i].dist_dm == tenths[i]);
  }
  CHECK(scene.nearest[0].dead);
  CHECK(scene.nearest[0].on_screen);
  CHECK_FALSE(scene.nearest[2].on_screen);
  CHECK(scene.nearest[5].dead);
  // A short list: its ones with no distance after the others.
  const FoesMoments::Scene few = FoesMoments::scene_of(std::span(list).subspan(2, 3));
  REQUIRE(few.near_n == 3);
  CHECK(few.nearest[0].entity == 104);
  CHECK(few.nearest[1].entity == 0);
  CHECK(few.nearest[1].dist_dm == WorldFoes::kNoDistance);
  CHECK(few.nearest[2].entity == 105);
  CHECK(few.nearest[2].dist_dm == WorldFoes::kNoDistance);
  CHECK(FoesMoments::scene_of({}).near_n == 0);

  // A look's moment carries that look's frame.
  Round r;
  r.scene = scene;
  REQUIRE(r.look(look_of({hit_of(kFoe, 0x10, 1000)}), 420) == pw::kMomentEpisodeOpen);
  REQUIRE(r.out->moment_n == 1);
  const WorldFoes::Moment& open = r.out->moments[0];
  CHECK(open.block == 0x0A0B'0C00u);
  CHECK(open.hour == 9);
  CHECK(open.minute == 30);
  CHECK(open.hp_read);
  CHECK(open.hp == 420);
  REQUIRE(open.near_n == 6);
  CHECK(open.nearest[1].entity == 106);
  CHECK(open.nearest[1].param == 20'600'000);
  CHECK(open.nearest[3].dist_dm == 123);
  // A reading of the flags has no frame of its own: its moment carries the last look's.
  std::vector<std::uint8_t> states(4, 1);
  r.watch.flags(states, self_of(420), r.ms, *r.out);
  (void)r.moments.flags(r.watch.happened(), r.ms, *r.out);
  states[2] = 3;
  r.watch.flags(states, self_of(420), r.ms + 100, *r.out);
  REQUIRE(r.moments.flags(r.watch.happened(), r.ms + 100, *r.out) == pw::kMomentFlag);
  REQUIRE(r.out->moment_n == 2);
  const WorldFoes::Moment& flag = r.out->moments[1];
  CHECK(flag.what == 2);
  CHECK(flag.block == 0x0A0B'0C00u);
  CHECK(flag.hp == 420);
  CHECK(flag.near_n == 6);
  CHECK(flag.nearest[0].entity == 104);
  // A frame that read neither the health nor the clock, with no one near: the row says so.
  Round bare;
  FoesWatch::Self none;
  bare.watch.look(look_of({hit_of(kFoe, 0x10, 1000)}), none, 200, *bare.out);
  REQUIRE(bare.moments.look(bare.watch.happened(), none, bare.scene, bare.menus, 200, *bare.out) ==
          pw::kMomentEpisodeOpen);
  const WorldFoes::Moment& alone = bare.out->moments[0];
  CHECK(alone.block == 0);
  CHECK(alone.hour == WorldFoes::kNoTime);
  CHECK_FALSE(alone.hp_read);
  CHECK(alone.near_n == 0);
}

}  // namespace
