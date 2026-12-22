// The watch of small numbers (lodestar_trial.hpp's SmallWatch) on an invented object: that it tells a word's small
// values and its changes with their times and spans, and never a number that could be a letter.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

using Watch = lodestar::SmallWatch;

std::vector<std::vector<std::uint32_t>> rows6(const std::vector<std::uint32_t>& flat) {
  std::vector<std::vector<std::uint32_t>> rows;
  for (std::size_t i = 0; i + 6 <= flat.size(); i += 6) {
    rows.emplace_back(flat.begin() + static_cast<std::ptrdiff_t>(i), flat.begin() + static_cast<std::ptrdiff_t>(i + 6));
  }
  return rows;
}

}  // namespace

TEST_CASE("the watch of small numbers: a state's values and changes are told, and nothing that could be a letter") {
  FakeWorld w;
  w.world();
  const std::uint64_t menus = w.mem.alloc(0x1000);
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  Watch::Options o;
  o.image = &w.sys->image();
  o.objects.push_back({static_cast<std::uint32_t>(w.at("st_menus") - w.base), 0x1000});
  o.objects.push_back({static_cast<std::uint32_t>(w.at("st_game_state") - w.base), 0x400});  // holds no object here
  Watch watch(std::move(o));
  GuardedReader reader(*w.sys, ReadBudget{64, 1u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 9'000'000;
  const auto look = [&] {
    REQUIRE(watch.due(now));
    reader.begin_tick();
    watch.step(gt, reader, now);
    CHECK_FALSE(watch.due(now + 50'000));
    now += Watch::kEveryUs;
  };
  // A state at 0xC0: 1, then 3, then nothing held (all ones), then 1 again. An id at 0xC4 that is no small number.
  // Invented text at 0x200 (never told), and a word at 0x300 that is small, then a letter, then small again.
  w.mem.put<std::uint32_t>(menus + 0xC0, 1);
  w.mem.put<std::uint32_t>(menus + 0xC4, 81'100);
  w.mem.put_utf16(menus + 0x200, u"Invented");
  w.mem.put<std::uint32_t>(menus + 0x300, 2);
  look();
  look();
  w.mem.put<std::uint32_t>(menus + 0xC0, 3);
  w.mem.put<std::uint32_t>(menus + 0x300, u'Q');
  look();
  watch.mark();
  w.mem.put<std::uint32_t>(menus + 0xC0, 0xFFFF'FFFFu);
  w.mem.put<std::uint32_t>(menus + 0xC4, 5);
  w.mem.put<std::uint32_t>(menus + 0x300, 4);
  look();
  watch.mark();
  w.mem.put<std::uint32_t>(menus + 0xC0, 1);
  w.mem.put<std::uint32_t>(menus + 0xC4, 6);
  look();
  const lodestar::SmallFound f = watch.found();
  CHECK(f.looks == 5);
  CHECK(f.absent == 5);  // the second object, at every look
  CHECK(f.looks_by == std::vector<std::uint32_t>{3, 1, 1});
  CHECK(f.events_more == 0);
  const auto words = rows6(f.words);
  // The state: values 1 and 3, all ones seen, three changes, never anything else.
  REQUIRE(words.size() == 2);
  CHECK(words[0] == std::vector<std::uint32_t>{0, 0xC0, (1u << 1) | (1u << 3), 1, 3, 0});
  // The id: told only from where it read small (5, then 6): one change, and three looks of something else.
  CHECK(words[1] == std::vector<std::uint32_t>{0, 0xC4, (1u << 5) | (1u << 6), 0, 1, 3});
  const auto events = rows6(f.events);
  REQUIRE(events.size() == 4);
  CHECK(events[0] == std::vector<std::uint32_t>{200, 0, 0, 0xC0, 1, 3});
  CHECK(events[1] == std::vector<std::uint32_t>{300, 1, 0, 0xC0, 3, 0xFFFF'FFFFu});
  CHECK(events[2] == std::vector<std::uint32_t>{400, 2, 0, 0xC0, 0xFFFF'FFFFu, 1});
  CHECK(events[3] == std::vector<std::uint32_t>{400, 2, 0, 0xC4, 5, 6});
  // The word that held a letter between two small values: no change is told across the letter, so no row.
  for (const auto& row : words) CHECK(row[1] != 0x300);
  // No number of 32 or more, save all ones, stands anywhere but in a column of offsets, times or counts.
  for (const auto& e : events) {
    CHECK((e[4] < Watch::kSmall || e[4] == 0xFFFF'FFFFu));
    CHECK((e[5] < Watch::kSmall || e[5] == 0xFFFF'FFFFu));
  }
}

TEST_CASE("the watch of small numbers: a word's share of events and the cap are kept, and the rest counted") {
  FakeWorld w;
  w.world();
  const std::uint64_t menus = w.mem.alloc(0x1000);
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  Watch::Options o;
  o.image = &w.sys->image();
  o.objects.push_back({static_cast<std::uint32_t>(w.at("st_menus") - w.base), 0x40});
  Watch watch(std::move(o));
  GuardedReader reader(*w.sys, ReadBudget{64, 1u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 1'000'000;
  for (std::uint32_t i = 0; i < 100; ++i) {
    w.mem.put<std::uint32_t>(menus + 8, i % 2);
    reader.begin_tick();
    watch.step(gt, reader, now);
    now += Watch::kEveryUs;
  }
  for (std::uint32_t i = 0; i < 20; ++i) watch.mark();  // more marks than spans: the last span takes the rest
  reader.begin_tick();
  watch.step(gt, reader, now);
  const lodestar::SmallFound f = watch.found();
  CHECK(f.looks == 101);
  CHECK(f.looks_by.size() == Watch::kSpans);
  CHECK(f.events.size() == Watch::kWordEvents * 6);
  CHECK(f.events_more == 99 - Watch::kWordEvents);
  REQUIRE(f.words.size() == 6);
  CHECK(f.words[4] == 99);
}
