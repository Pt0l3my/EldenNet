// The survey of the two stores of tables (lodestar_trial.hpp's TablesSeek) on invented stores: that it finds a
// table's shape from the numbers alone, in the shape EldenNet's reader assumes and in another, counts what it
// finds, looks ids up, and takes no text into its samples.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

using Seek = lodestar::TablesSeek;

struct Group {
  std::int32_t first = 0, last = 0;
};

// An invented line for an id: its length differs by the id, and it is nothing the game says.
std::u16string line_of(std::int32_t id) {
  if (id == 27) return u"Invented <i>twice</i>\nover";  // one with markup and two lines, for the names' search
  std::u16string s = u"Invented line";
  for (std::int32_t i = 0; i < id % 7; ++i) s += u" again";
  return s;
}

// A text table as EldenNet's reader assumes it: a spare number, the groups' count at 4, where the groups begin at
// 8 and where the offsets begin at 0x10 (eight bytes each); a group is twelve bytes (the index of its first
// string, its first id, its last id); an offset is eight bytes from the table's start, nothing for an id with no
// string. `skip`: every id that divides by it has none.
std::uint64_t text_assumed(FakeWorld& w, const std::vector<Group>& groups, std::int32_t skip) {
  std::uint32_t ids = 0;
  for (const Group& g : groups) ids += static_cast<std::uint32_t>(g.last - g.first + 1);
  const std::uint64_t groups_at = 0x18, offsets_at = (groups_at + groups.size() * 12 + 7) & ~std::uint64_t{7};
  std::uint64_t strings_at = offsets_at + std::uint64_t{ids} * 8;
  std::uint64_t size = strings_at;
  for (const Group& g : groups) {
    for (std::int32_t id = g.first; id <= g.last; ++id) size += (line_of(id).size() + 1) * 2;
  }
  const std::uint64_t at = w.mem.alloc(std::max<std::uint64_t>(size, 0x480));
  w.mem.put<std::uint32_t>(at + 0, 0x00010000u);
  w.mem.put<std::uint32_t>(at + 4, static_cast<std::uint32_t>(groups.size()));
  w.mem.put<std::uint64_t>(at + 8, groups_at);
  w.mem.put<std::uint64_t>(at + 0x10, offsets_at);
  std::uint32_t index = 0;
  for (std::size_t i = 0; i < groups.size(); ++i) {
    const Group& g = groups[i];
    w.mem.put<std::uint32_t>(at + groups_at + i * 12, index);
    w.mem.put<std::int32_t>(at + groups_at + i * 12 + 4, g.first);
    w.mem.put<std::int32_t>(at + groups_at + i * 12 + 8, g.last);
    for (std::int32_t id = g.first; id <= g.last; ++id, ++index) {
      if (skip != 0 && id % skip == 0) continue;
      w.mem.put<std::uint64_t>(at + offsets_at + std::uint64_t{index} * 8, strings_at);
      w.mem.put_utf16(at + strings_at, line_of(id));
      strings_at += (line_of(id).size() + 1) * 2;
    }
  }
  return at;
}

// Another shape: the groups' count at 0xC, the strings' count at 0x10, where the offsets begin at 0x18, the groups
// from 0x28, sixteen bytes each (the index, the first id, the last id, a spare), the offsets eight bytes each.
std::uint64_t text_other(FakeWorld& w, const std::vector<Group>& groups) {
  std::uint32_t ids = 0;
  for (const Group& g : groups) ids += static_cast<std::uint32_t>(g.last - g.first + 1);
  const std::uint64_t groups_at = 0x28, offsets_at = groups_at + groups.size() * 16;
  std::uint64_t strings_at = offsets_at + std::uint64_t{ids} * 8;
  std::uint64_t size = strings_at;
  for (const Group& g : groups) {
    for (std::int32_t id = g.first; id <= g.last; ++id) size += (line_of(id).size() + 1) * 2;
  }
  const std::uint64_t at = w.mem.alloc(std::max<std::uint64_t>(size, 0x480));
  w.mem.put<std::uint32_t>(at + 0, 1);  // a small number before the count: no count of groups
  w.mem.put<std::uint32_t>(at + 4, static_cast<std::uint32_t>(size));  // the block's length
  w.mem.put<std::uint32_t>(at + 0xC, static_cast<std::uint32_t>(groups.size()));
  w.mem.put<std::uint32_t>(at + 0x10, ids);
  w.mem.put<std::uint64_t>(at + 0x18, offsets_at);
  std::uint32_t index = 0;
  for (std::size_t i = 0; i < groups.size(); ++i) {
    const Group& g = groups[i];
    w.mem.put<std::uint32_t>(at + groups_at + i * 16, index);
    w.mem.put<std::int32_t>(at + groups_at + i * 16 + 4, g.first);
    w.mem.put<std::int32_t>(at + groups_at + i * 16 + 8, g.last);
    for (std::int32_t id = g.first; id <= g.last; ++id, ++index) {
      w.mem.put<std::uint64_t>(at + offsets_at + std::uint64_t{index} * 8, strings_at);
      w.mem.put_utf16(at + strings_at, line_of(id));
      strings_at += (line_of(id).size() + 1) * 2;
    }
  }
  return at;
}

// The game's own shape, as packages 51 to 53 showed it: `text_other`'s header and groups, but the header's word at 0x18
// is the address of the list of strings, and each of its entries is a string's place in the table, or nothing.
// `addresses`: another shape the survey is to tell from it, with each string's address there.
std::uint64_t text_loaded(FakeWorld& w, const std::vector<Group>& groups, std::int32_t skip, bool addresses = false) {
  const std::uint64_t at = text_other(w, groups);
  const std::uint64_t list = at + w.mem.get<std::uint64_t>(at + 0x18);
  w.mem.put<std::uint64_t>(at + 0x18, list);
  std::uint32_t index = 0;
  for (const Group& g : groups) {
    for (std::int32_t id = g.first; id <= g.last; ++id, ++index) {
      const std::uint64_t entry = list + std::uint64_t{index} * 8;
      const bool none = skip != 0 && id % skip == 0;
      w.mem.put<std::uint64_t>(entry, none ? 0 : (addresses ? at : 0) + w.mem.get<std::uint64_t>(entry));
    }
  }
  return at;
}

// A param table as EldenNet's reader assumes it: a sheet with a pointer to its row references at 0, their count
// at 8 and a row's size at 0xA (two bytes each); a reference is sixteen bytes (the id, a spare, the row's address).
std::uint64_t param_assumed(FakeWorld& w, std::uint32_t first_id, std::uint16_t rows, std::uint16_t row_size) {
  const std::uint64_t sheet = w.mem.alloc(0x100), refs = w.mem.alloc(std::max<std::size_t>(std::size_t{rows} * 16, 0x100));
  const std::uint64_t data = w.mem.alloc(std::max<std::size_t>(std::size_t{rows} * row_size, 0x100));
  w.mem.put<std::uint64_t>(sheet, refs);
  w.mem.put<std::uint16_t>(sheet + 8, rows);
  w.mem.put<std::uint16_t>(sheet + 0xA, row_size);
  for (std::uint32_t i = 0; i < rows; ++i) {
    w.mem.put<std::uint32_t>(refs + i * 16ull, first_id + i * 100);
    w.mem.put<std::uint64_t>(refs + i * 16ull + 8, data + std::uint64_t{i} * row_size);
    // A row's bytes, which the walk must never copy: a pattern no sample may hold.
    for (std::uint32_t b = 0; b + 4 <= row_size; b += 4) w.mem.put<std::uint32_t>(data + std::uint64_t{i} * row_size + b, 0xDA7ADA7Au);
  }
  return sheet;
}

// Another shape: one block. A header of 0x40 bytes with a label of the developers' at 0x10 and the rows' count at
// 0xA; the row references from 0x40, twenty-four bytes each (the id, a spare, the row's place from the block's
// start, a spare of eight bytes); the rows right after the references; and behind them the table's own name, whose
// place the header's first word gives.
std::string name_of(std::uint32_t first_id) { return "INVENTED_ROWS_" + std::to_string(first_id); }
std::uint32_t mark_of(std::string_view name) {
  std::uint32_t mark = 0x811C'9DC5u;
  for (const char c : name) mark = (mark ^ static_cast<std::uint8_t>(c)) * 0x0100'0193u;
  return mark;
}
std::uint64_t param_block(FakeWorld& w, std::uint32_t first_id, std::uint16_t rows, std::uint16_t row_size) {
  const std::uint64_t data_at = 0x40 + std::uint64_t{rows} * 24;
  const std::uint64_t at = w.mem.alloc(std::max<std::uint64_t>(data_at + std::uint64_t{rows} * row_size + 0x40, 0x900));
  const std::uint64_t end = data_at + std::uint64_t{rows} * row_size;
  const std::string name = name_of(first_id);
  w.mem.put<std::uint32_t>(at, static_cast<std::uint32_t>(end));
  w.mem.write(at + end, std::as_bytes(std::span<const char>(name.data(), name.size())));
  w.mem.put<std::uint16_t>(at + 0xA, rows);
  const std::string_view label = "INVENTED_PARAM_ST";
  w.mem.write(at + 0x10, std::as_bytes(std::span<const char>(label.data(), label.size())));
  for (std::uint32_t i = 0; i < rows; ++i) {
    w.mem.put<std::uint32_t>(at + 0x40 + i * 24ull, first_id + i * 10);
    w.mem.put<std::uint64_t>(at + 0x40 + i * 24ull + 8, data_at + std::uint64_t{i} * row_size);
    for (std::uint32_t b = 0; b + 4 <= row_size; b += 4) w.mem.put<std::uint32_t>(at + data_at + std::uint64_t{i} * row_size + b, 0xDA7ADA7Au);
  }
  return at;
}

struct Walk {
  FakeWorld w;
  std::uint64_t now = 5'000'000;
  Seek::Options options(std::string_view text, std::string_view params) {
    Seek::Options o;
    o.image = &w.sys->image();
    o.image_base = w.base;
    o.image_size = w.sys->image().size();
    o.text_rva = text.empty() ? 0 : static_cast<std::uint32_t>(w.at(std::string(text)) - w.base);
    o.params_rva = params.empty() ? 0 : static_cast<std::uint32_t>(w.at(std::string(params)) - w.base);
    return o;
  }
  // Steps until no pass is under way (or `most` steps): the steps made.
  int run(Seek& seek, int most = 4000, ReadBudget budget = ReadBudget{8192, 64u << 20}) {
    GuardedReader reader(*w.sys, budget);
    const auto gt = en::proto::GameThread::issue();
    int steps = 0;
    do {
      now += 30'000;
      reader.begin_tick();
      seek.step(gt, reader, now);
      ++steps;
    } while (seek.busy() && steps < most);
    // A few more, for the look-ups.
    for (int i = 0; i < 8; ++i) {
      now += 30'000;
      reader.begin_tick();
      seek.step(gt, reader, now);
    }
    return steps;
  }
};

// The rows of a store's flat list, `columns` each.
std::vector<std::vector<std::uint32_t>> rows_of(const std::vector<std::uint32_t>& flat, std::size_t columns) {
  std::vector<std::vector<std::uint32_t>> rows;
  for (std::size_t i = 0; i + columns <= flat.size(); i += columns) {
    rows.emplace_back(flat.begin() + static_cast<std::ptrdiff_t>(i), flat.begin() + static_cast<std::ptrdiff_t>(i + columns));
  }
  return rows;
}

bool any_word(const lodestar::TablesStore& s, std::uint32_t value) {
  for (const lodestar::TablesSample& t : s.samples) {
    if (t.what == Seek::kSampleClasses) continue;
    if (std::find(t.words.begin(), t.words.end(), value) != t.words.end()) return true;
  }
  return false;
}

}  // namespace

TEST_CASE("the tables' survey: an item by its kind's tables alone, the first with a string for it") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  const std::uint64_t book = w.mem.alloc(0x400), list = w.mem.alloc(24 * 8);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x10, list);
  w.mem.put<std::uint32_t>(book + 0x18, 24);
  w.mem.put<std::uint64_t>(list + 3 * 8, text_assumed(w, {{100, 104}, {200, 200}, {81100, 81105}, {90000, 90019}}, 0));
  w.mem.put<std::uint64_t>(list + 7 * 8, text_assumed(w, {{1, 3}, {10, 12}, {20, 29}}, 5));
  w.mem.put<std::uint64_t>(list + 9 * 8, text_assumed(w, {{5000, 5001}, {81100, 81101}, {81200, 81200}, {81300, 81340}}, 0));
  w.mem.put<std::uint64_t>(list + 12 * 8, text_assumed(w, {{7, 9}, {30, 33}, {40, 49}}, 0));  // (three alone make no list)
  auto o = k.options("st_menus", "st_game_state");
  o.items[0] = {9, 3};
  o.items[1] = {7};
  Seek seek(std::move(o));
  seek.again();
  using K = en::proto::ItemKind;
  for (int again = 0; again < 2; ++again) {
    seek.want_item(K::Goods, 81100);   // in both of the kind's tables: the first
    seek.want_item(K::Goods, 100);     // in the second
    seek.want_item(K::Goods, 11);      // in another kind's alone
    seek.want_item(K::Weapon, 10);     // in a group, with no string
    seek.want_item(K::Weapon, 11);
    seek.want_item(K::Ash, 100);       // a kind the job names no tables of: not asked
    seek.want_item(K::Goods, 0);
  }
  k.run(seek);
  const auto rows = rows_of(seek.found().item_lookups, 5);
  const auto units = [](std::uint32_t id) { return static_cast<std::uint32_t>(line_of(id).size()); };
  for (const auto& row : rows) CAPTURE(doctest::toString(row[0]) + " " + doctest::toString(row[1]) + " " + doctest::toString(row[2]) + " " + doctest::toString(row[3]) + " " + doctest::toString(row[4]));
  CHECK(rows == std::vector<std::vector<std::uint32_t>>{{0, 81100, 9, units(81100), 0}, {0, 100, 3, units(100), 0},
                                                        {0, 11, 0xFFFF'FFFF, 0xFFFF, 0}, {1, 10, 0xFFFF'FFFF, 0xFFFE, 0},
                                                        {1, 11, 7, units(11), 0}});
  CHECK(seek.found().items_wanted == 5);
}

TEST_CASE("the tables' survey: the two stores in the shape EldenNet's reader assumes, found from the numbers alone") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  // The text's store: at 0x10 a list of twenty-four entries, most of them nothing, its count at 0x18.
  const std::uint64_t book = w.mem.alloc(0x400), list = w.mem.alloc(24 * 8);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x10, list);
  w.mem.put<std::uint32_t>(book + 0x18, 24);
  const std::vector<Group> talk = {{100, 104}, {200, 200}, {81100, 81105}, {90000, 90019}};
  w.mem.put<std::uint64_t>(list + 3 * 8, text_assumed(w, talk, 0));
  w.mem.put<std::uint64_t>(list + 7 * 8, text_assumed(w, {{1, 3}, {10, 12}, {20, 29}}, 5));
  w.mem.put<std::uint64_t>(list + 9 * 8, text_assumed(w, {{5000, 5001}, {81100, 81101}, {81200, 81200}, {81300, 81340}}, 0));
  w.mem.put<std::uint64_t>(list + 12 * 8, text_assumed(w, {{7, 7}}, 0));           // one group: by the others' shape
  w.mem.put<std::uint64_t>(list + 15 * 8, w.mem.alloc(0x480));                     // an object that is no table
  // The params' store: the tables' count at 8, and at 0x10 a list of the tables' sheets.
  const std::uint64_t vault = w.mem.alloc(0x400), sheets = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), vault);
  w.mem.put<std::uint32_t>(vault + 8, 12);
  w.mem.put<std::uint64_t>(vault + 0x10, sheets);
  const std::uint16_t counts[] = {40, 9, 300, 8, 64, 1200, 12, 2};
  const std::uint32_t slots[] = {0, 1, 3, 4, 6, 8, 10, 11};
  for (std::size_t i = 0; i < 8; ++i) {
    w.mem.put<std::uint64_t>(sheets + slots[i] * 8ull,
                             param_assumed(w, 1000 * (static_cast<std::uint32_t>(i) + 1), counts[i], static_cast<std::uint16_t>(0x20 + 8 * i)));
  }
  Seek seek(k.options("st_menus", "st_game_state"));
  CHECK_FALSE(seek.busy());
  seek.again();
  CHECK(seek.busy());
  seek.want_text(81100);  // in two tables
  seek.want_text(4);      // in a group, with a string
  seek.want_text(10);     // in a group, with none (every fifth id of that table has none)
  seek.want_text(777);    // in no table
  seek.want_param(6000 + 300);  // the sixth table's fourth row
  seek.want_param(5);
  k.run(seek);
  const lodestar::TablesFound f = seek.found();
  REQUIRE(f.passes == 1);
  CHECK(f.asked == 1);
  CHECK_FALSE(f.capped);
  CHECK(f.cuts == 0);
  REQUIRE(f.pass_ms.size() == 1);

  // ---- text ----
  const lodestar::TablesStore& t = f.text;
  REQUIRE(t.there);
  CHECK(t.tables == 4);
  CHECK(t.failed == 1);
  const auto lists = rows_of(t.lists, 8);
  REQUIRE(lists.size() == 1);
  CHECK(lists[0][0] == 0x10);  // behind the store's word at 0x10
  CHECK(lists[0][3] == 16);    // as far as its last entry
  CHECK(lists[0][5] == 4);
  CHECK(lists[0][6] == 11);    // the nothings among them
  // The store's own number that may be the list's count: 24 at 0x18, past the last table's place.
  CHECK(t.counts == std::vector<std::uint32_t>{0, 0x18, 24});
  const auto shapes = rows_of(t.shapes, 9);
  REQUIRE(shapes.size() == 1);
  CHECK(shapes[0] == std::vector<std::uint32_t>{4, 4, 0x18, 0, 12, 0, 0, 0, 0});
  const auto paths = rows_of(t.paths, 4);
  REQUIRE(paths.size() == 1);
  CHECK(paths[0] == std::vector<std::uint32_t>{4, 0, 0, 0});  // straight behind the entry
  // What the header stores: where the groups begin, at 8, and where the offsets begin, at 0x10, eight bytes wide.
  bool groups_stored = false, offsets_stored = false;
  for (const auto& v : rows_of(t.stored, 4)) {
    if (v[0] == Seek::kStoredGroups && v[1] == 8) groups_stored = true;
    if (v[0] == Seek::kStoredOffsets && v[1] == 0x10 && v[2] == 8) offsets_stored = v[3] >= 3;
  }
  CHECK(groups_stored);
  CHECK(offsets_stored);
  const auto rows = rows_of(t.rows, Seek::kRowColumns);
  REQUIRE(rows.size() == 16);
  // (The rows come as the walk made them: the nothings first, then each entry as it was looked at.)
  const auto row = [&](std::uint32_t slot) {
    for (const auto& r : rows) {
      if (r[1] == slot) return r;
    }
    return std::vector<std::uint32_t>(Seek::kRowColumns, 0xDEADu);
  };
  CHECK(row(0)[3] == Seek::kNull);
  CHECK(row(15)[3] == Seek::kFailed);
  // list, entry, group, state, groups, ids, ids with a string, first id, last id, the two lengths.
  const std::uint32_t first_units = static_cast<std::uint32_t>(line_of(100).size()), last_units = static_cast<std::uint32_t>(line_of(90019).size());
  CHECK(row(3) == std::vector<std::uint32_t>{0, 3, 0, Seek::kTable, 4, 32, 32, 100, 90019, (first_units << 16) | last_units});
  CHECK(row(7)[4] == 3);
  CHECK(row(7)[5] == 16);
  CHECK(row(7)[6] == 13);  // 10, 20 and 25 have no string
  CHECK(row(12)[3] == Seek::kTable);
  CHECK(row(12)[4] == 1);
  CHECK(t.items == 4 + 3 + 4 + 1);
  CHECK(t.strings == 32 + 16 + 46 + 1);
  // The look-ups: id, list, entry, group, which of the table's groups, the string's units.
  const auto looked = rows_of(f.text_lookups, 6);
  REQUIRE(looked.size() == 5);
  CHECK(looked[0] == std::vector<std::uint32_t>{81100, 0, 3, 0, 2, static_cast<std::uint32_t>(line_of(81100).size())});
  CHECK(looked[1] == std::vector<std::uint32_t>{81100, 0, 9, 0, 1, static_cast<std::uint32_t>(line_of(81100).size())});
  CHECK(looked[2][0] == 4);
  CHECK(looked[2][1] == Seek::kNoPlace);  // 4 is in no group: the second table's first group ends at 3
  CHECK(looked[3] == std::vector<std::uint32_t>{10, 0, 7, 0, 1, 0xFFFE});
  CHECK(looked[4] == std::vector<std::uint32_t>{777, Seek::kNoPlace, 0, 0, 0, 0});

  // ---- params ----
  const lodestar::TablesStore& p = f.params;
  REQUIRE(p.there);
  const auto plists = rows_of(p.lists, 8);
  REQUIRE(plists.size() == 2);
  // The store's own object holds one word that leads to a table (through the list's first entry); the list behind
  // that word holds them all, eight bytes apart from its first to its last, with nothings between.
  CHECK(plists[0][0] == Seek::kNoPlace);
  CHECK(plists[0][5] == 1);
  CHECK(plists[1][0] == 0x10);
  CHECK(plists[1][1] == 0);
  CHECK(plists[1][2] == 8);
  CHECK(plists[1][5] == 8);
  // The store's number at 8 is the list's slots from its first table to its last: told as one that fits.
  REQUIRE(p.counts.size() == 3);
  CHECK(p.counts == std::vector<std::uint32_t>{1, 8, 12});
  const auto pshapes = rows_of(p.shapes, 9);
  REQUIRE(pshapes.size() == 1);
  // behind the block's first word, sixteen bytes a reference, the row's address at 8, eight bytes wide.
  CHECK(pshapes[0] == std::vector<std::uint32_t>{9, Seek::kNoPlace, 0, 1, 16, 0, 8, 8, 1});
  bool rows_stored = false;
  for (const auto& v : rows_of(p.stored, 4)) {
    if (v[0] == Seek::kStoredRows && v[1] == 8 && v[2] == 2) rows_stored = v[3] >= 6;
  }
  CHECK(rows_stored);
  std::uint32_t tables = 0;
  for (const auto& r : rows_of(p.rows, Seek::kRowColumns)) {
    if (r[0] != 1 || r[3] != Seek::kTable) continue;
    ++tables;
    const std::size_t i = static_cast<std::size_t>(std::find(std::begin(slots), std::end(slots), r[1] / 8) - std::begin(slots));
    REQUIRE(i < 8);
    CHECK(r[2] == 0);                       // straight behind the entry
    CHECK(r[4] == counts[i]);
    CHECK(r[5] == 0x20 + 8 * i);            // a row's size, from the references' step
    CHECK(r[7] == 1000 * (i + 1));
    CHECK(r[8] == 1000 * (i + 1) + (counts[i] - 1u) * 100);
  }
  CHECK(tables == 8);  // the one of two rows too: its header's count, where the others store theirs, says two
  const auto plooked = rows_of(f.param_lookups, 3);
  REQUIRE(plooked.size() >= 2);
  CHECK(plooked.back() == std::vector<std::uint32_t>{5, Seek::kNoPlace, 0});
  bool found_row = false;
  for (const auto& r : plooked) found_row = found_row || (r[0] == 6300 && r[1] == 1 && r[2] == 8 * 8);
  CHECK(found_row);
  // No sample holds a byte of a row, and every sample is short.
  CHECK_FALSE(any_word(p, 0xDA7ADA7Au));
  CHECK_FALSE(p.samples.empty());
  for (const lodestar::TablesSample& s : p.samples) CHECK(s.words.size() <= 64);
  CHECK(f.copies > 0);
}

TEST_CASE("the tables' survey: another shape, behind objects on the way; a label is taken out; a second pass; small steps") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  const std::uint64_t in_image = w.at("st_menus");  // an address in the image: never followed
  // Text: at 0x08 of the store a list of eight holders; a holder's word at 0x18 leads to the table.
  const std::uint64_t book = w.mem.alloc(0x400), list = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x08, list);
  std::vector<std::uint64_t> holders;
  for (std::uint32_t i = 0; i < 8; ++i) {
    const std::uint64_t holder = w.mem.alloc(0x100);
    holders.push_back(holder);
    w.mem.put<std::uint64_t>(holder, in_image);
    w.mem.put<std::uint64_t>(list + i * 8ull, holder);
    if (i == 2 || i == 5) continue;  // two holders hold nothing
    const std::int32_t from = static_cast<std::int32_t>(1000 * (i + 1));
    w.mem.put<std::uint64_t>(holder + 0x18, text_other(w, {{from, from + 9}, {from + 20, from + 20}, {from + 30, from + 49},
                                                            {from + 100, from + 100 + static_cast<std::int32_t>(i)}}));
  }
  // Params: at 0x20 of the store the beginning of a list of capsules (and at 0x28 its end); a capsule's word at
  // 0x70 leads to a file's object, whose word at 0x68 leads to the block.
  const std::uint64_t vault = w.mem.alloc(0x400), capsules = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), vault);
  w.mem.put<std::uint64_t>(vault + 0x20, capsules);
  w.mem.put<std::uint64_t>(vault + 0x28, capsules + 10 * 8);
  const std::uint16_t counts[] = {100, 9, 30, 2, 64, 2000, 12, 1, 500, 8};
  std::uint64_t third = 0;
  for (std::uint32_t i = 0; i < 10; ++i) {
    const std::uint64_t capsule = w.mem.alloc(0x100), file = w.mem.alloc(0x100);
    const std::uint64_t block = param_block(w, 100'000 * (i + 1), counts[i], static_cast<std::uint16_t>(0x10 + 4 * i));
    if (i == 2) third = block;
    w.mem.put<std::uint64_t>(capsule, in_image);
    w.mem.put<std::uint64_t>(capsule + 0x70, file);
    w.mem.put<std::uint64_t>(file, in_image);
    w.mem.put<std::uint64_t>(file + 0x68, block);
    w.mem.put<std::uint64_t>(capsules + i * 8ull, capsule);
  }
  Seek seek(k.options("st_menus", "st_game_state"));
  seek.again();
  seek.want_param(600'000 + 10 * 1999);  // the sixth table's last row
  k.run(seek);
  lodestar::TablesFound f = seek.found();
  REQUIRE(f.passes == 1);
  CHECK(f.dropped == 0);

  // ---- text ----
  CHECK(f.text.tables == 6);
  CHECK(f.text.failed == 2);
  const auto shapes = rows_of(f.text.shapes, 9);
  REQUIRE(shapes.size() == 1);
  CHECK(shapes[0] == std::vector<std::uint32_t>{6, 0xC, 0x28, 0, 16, 0, 0, 0, 0});
  const auto paths = rows_of(f.text.paths, 4);
  REQUIRE(paths.size() == 1);
  CHECK(paths[0] == std::vector<std::uint32_t>{6, 1, 0x18, 0});
  bool strings_stored = false, offsets_stored = false;
  for (const auto& v : rows_of(f.text.stored, 4)) {
    if (v[0] == Seek::kStoredStrings && v[1] == 0x10) strings_stored = v[3] == 6;
    if (v[0] == Seek::kStoredOffsets && v[1] == 0x18 && v[2] == 8) offsets_stored = v[3] == 6;
  }
  CHECK(strings_stored);
  CHECK(offsets_stored);
  const auto trows = rows_of(f.text.rows, Seek::kRowColumns);
  REQUIRE(trows.size() == 8);
  CHECK(trows[2][3] == Seek::kFailed);
  CHECK(trows[7][3] == Seek::kTable);
  CHECK(trows[7][4] == 4);
  CHECK(trows[7][5] == 10 + 1 + 20 + 8);
  CHECK(trows[7][7] == 8000);
  CHECK(trows[7][8] == 8107);
  // The samples hold no unit of a line: the header's sample ends before the first string, and the rule against
  // text was applied to every one.
  for (const lodestar::TablesSample& s : f.text.samples) {
    CAPTURE(s.what);
    for (std::size_t i = 0; i + 1 < s.words.size(); ++i) {
      // "In" of "Invented": 0x49, 0x6E as two units in one number.
      CHECK(s.words[i] != 0x006E0049u);
    }
  }
  CHECK_FALSE(f.text.samples.empty());

  // ---- params ----
  const auto plists = rows_of(f.params.lists, 8);
  REQUIRE(plists.size() >= 2);
  CHECK(plists[0][5] == 0);  // no table three pointers from a word of the store's own
  CHECK(plists[1][0] == 0x20);
  CHECK(plists[1][2] == 8);
  CHECK(plists[1][5] == 10);
  const auto pshapes = rows_of(f.params.shapes, 9);
  REQUIRE(pshapes.size() == 1);
  // in the block from 0x40, twenty-four bytes a reference, the row's place at 8, eight bytes wide, from the block's start.
  CHECK(pshapes[0] == std::vector<std::uint32_t>{10, Seek::kNoPlace, 0x40, 0, 24, 0, 8, 8, 0});
  const auto ppaths = rows_of(f.params.paths, 4);
  REQUIRE(ppaths.size() == 1);
  CHECK(ppaths[0] == std::vector<std::uint32_t>{10, 2, 0x70, 0x68});
  bool rows_stored = false, data_follows = false, named = false;
  for (const auto& v : rows_of(f.params.stored, 4)) {
    if (v[0] == Seek::kStoredRows && v[1] == 0xA && v[2] == 2) rows_stored = v[3] >= 7;
    if (v[0] == Seek::kStoredData && v[1] == Seek::kNoPlace) data_follows = v[3] == 10;
    if (v[0] == Seek::kStoredType && v[1] == 0) named = v[3] == 9;  // (of the table of one row the end is not known)
  }
  CHECK(rows_stored);
  CHECK(data_follows);
  CHECK(named);
  std::uint32_t tables = 0;
  for (const auto& r : rows_of(f.params.rows, Seek::kRowColumns)) {
    if (r[0] != 1 || r[3] != Seek::kTable) continue;
    const std::size_t i = r[1] / 8;
    REQUIRE(i < 10);
    ++tables;
    CHECK(r[2] == 2);  // two pointers followed
    CHECK(r[4] == counts[i]);
    CHECK(r[5] == (counts[i] > 1 ? 0x10 + 4 * i : 0u));
    CHECK(r[6] == 1);  // the block says its rows itself: its first row begins where its references end
    CHECK(r[7] == 100'000 * (i + 1));
    CHECK(r[9] == mark_of(name_of(r[7])));  // its own name's mark, and never the name
  }
  CHECK(tables == 10);
  CHECK(f.params.items == 100 + 9 + 30 + 2 + 64 + 2000 + 12 + 1 + 500 + 8);
  REQUIRE(f.param_lookups.size() == 3);
  CHECK(f.param_lookups == std::vector<std::uint32_t>{600'000 + 19'990, 1, 5 * 8});
  // The label in a block's header is taken out of its sample, and told by its place and length alone.
  bool header = false;
  for (const lodestar::TablesSample& s : f.params.samples) {
    if (s.what != Seek::kSampleHeader) continue;
    header = true;
    REQUIRE(s.words.size() == 0x40 / 4);
    for (std::size_t i = 4; i < 9; ++i) CHECK(s.words[i] == 0);
    REQUIRE(s.runs.size() >= 3);
    CHECK(s.runs[0] == 0x10);
    CHECK(s.runs[1] == 17);
  }
  CHECK(header);
  CHECK_FALSE(any_word(f.params, 0xDA7ADA7Au));
  CHECK_FALSE(any_word(f.params, 0x45564E49u));  // "INVE"
  // The objects on the way are sampled as far as the pointer that was followed, and no further.
  for (const lodestar::TablesSample& s : f.params.samples) {
    if (s.what == Seek::kSampleWay) CHECK(s.words.size() == 0x78 / 4);
    if (s.what == Seek::kSampleWay + 1) CHECK(s.words.size() == 0x70 / 4);
  }

  // A second pass over the same memory tells the same rows; a third, after a table changed, one row that differs.
  seek.again();
  k.run(seek);
  f = seek.found();
  REQUIRE(f.passes == 2);
  CHECK(f.differ == 0);
  CHECK(f.text.tables == 6);
  CHECK(f.params.tables == 10);
  w.mem.put<std::uint32_t>(third + 0x40 + 29 * 24, 300'000 + 10 * 29 + 5);  // its last row's id
  seek.again();
  k.run(seek);
  f = seek.found();
  REQUIRE(f.passes == 3);
  CHECK(f.differ == 1);
  REQUIRE(f.pass_ms.size() == 3);

  // The same walk in small steps (two hundred and fifty copies a step) finds the same, cut and taken up again many times.
  Seek slow(k.options("st_menus", "st_game_state"));
  slow.again();
  k.run(slow, 20000, ReadBudget{250, 8u << 20});
  const lodestar::TablesFound g = slow.found();
  REQUIRE(g.passes == 1);
  CHECK(g.cuts >= 3);
  CHECK(g.dropped == 0);
  CHECK(g.text.rows == f.text.rows);
  CHECK(g.params.rows == f.params.rows);
  // With a share no part of the walk fits, the walk still ends: what did not fit is counted, and nothing is told
  // that was not read.
  Seek starved(k.options("st_menus", "st_game_state"));
  starved.again();
  k.run(starved, 20000, ReadBudget{2, 8u << 20});
  const lodestar::TablesFound h = starved.found();
  CHECK(h.passes == 1);
  CHECK(h.dropped > 0);
  CHECK(h.text.tables == 0);
}

TEST_CASE("the tables' survey: the names' search finds a name's field from the rows, and names what stands near") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  const std::uint64_t book = w.mem.alloc(0x400), list = w.mem.alloc(24 * 8);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x10, list);
  w.mem.put<std::uint32_t>(book + 0x18, 24);
  // Two tables of names, some ids in both, and two more the job does not name.
  w.mem.put<std::uint64_t>(list + 3 * 8, text_assumed(w, {{100, 104}, {200, 200}, {80000, 80004}, {90000, 90019}}, 0));
  w.mem.put<std::uint64_t>(list + 7 * 8, text_assumed(w, {{1, 3}, {10, 12}, {20, 29}, {100, 104}}, 5));
  w.mem.put<std::uint64_t>(list + 9 * 8, text_assumed(w, {{5000, 5001}, {81100, 81101}, {81200, 81200}}, 0));
  w.mem.put<std::uint64_t>(list + 12 * 8, text_assumed(w, {{6000, 6001}, {6100, 6101}, {6200, 6200}}, 0));
  const std::uint64_t vault = w.mem.alloc(0x400), sheets = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), vault);
  w.mem.put<std::uint64_t>(vault + 0x10, sheets);
  w.mem.put<std::uint64_t>(sheets + 1 * 8, param_assumed(w, 505, 300, 0x20));
  w.mem.put<std::uint64_t>(sheets + 4 * 8, param_assumed(w, 7000, 64, 0x30));
  // The sheet of kinds: forty rows from 1000 on, a hundred apart, their name's number at 0x10; other fields that hold
  // a name's number by chance (one number in every row), numbers no table has, and nothing.
  const std::uint64_t kinds = param_assumed(w, 1000, 40, 0x40);
  const std::uint64_t data = w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(kinds) + 8);
  std::uint32_t nothing = 0, by_first = 0, by_second = 0;
  for (std::uint32_t i = 0; i < 40; ++i) {
    std::int32_t name = 0;
    if (i % 5 == 0) {
      name = i % 10 == 0 ? 0 : -1;
      ++nothing;
    } else if (i == 7) {
      name = 25;   // in a group, with no string
    } else if (i == 9) {
      name = 777;  // in no table
    } else if (i % 2 == 1) {
      name = 90000 + static_cast<std::int32_t>(i % 20);
      ++by_first;
    } else {
      name = 20 + static_cast<std::int32_t>(i % 10);
      ++by_second;
    }
    w.mem.put<std::int32_t>(data + i * 0x40ull + 0x10, name);
    w.mem.put<std::int32_t>(data + i * 0x40ull + 0x14, static_cast<std::int32_t>(100'000 + i));
    w.mem.put<std::int32_t>(data + i * 0x40ull + 0x20, 200);
  }
  w.mem.put<std::uint64_t>(sheets + 6 * 8, kinds);
  Seek::Options o = k.options("st_menus", "st_game_state");
  o.names = {11, 3, 7};  // the first of them is not there
  o.ranges = {7, 11, 9};  // nor the second of these
  Seek seek(o);
  seek.want_param(1300);
  seek.want_param(1500);  // its row names nothing
  seek.want_param(999'999);  // no row's
  seek.want_bar(27, 1700);
  seek.want_bar(25, 1700);
  seek.want_bar(102, 1800);     // in both
  seek.want_bar(102, 1800);     // asked once
  seek.want_bar(6100, 1800);    // in a table the job does not name
  seek.want_bar(0xFFFF'FFFFu, 1800);  // nobody: not asked
  seek.want_bar(0, 1800);
  for (int pass = 1; pass <= 2; ++pass) {
    CAPTURE(pass);
    seek.again();
    k.run(seek);
    const lodestar::TablesFound f = seek.found();
    REQUIRE(f.passes == static_cast<std::uint32_t>(pass));
    REQUIRE(f.names);
    const lodestar::TablesNames& n = *f.names;
    CHECK(n.left == 0);
    CHECK(n.bars_wanted == 4);
    // The ids of the tables named for it, by group, in the job's order; one that is not there has none.
    CHECK(rows_of(f.text_ranges, 3) == std::vector<std::vector<std::uint32_t>>{
                                           {7, 1, 3}, {7, 10, 12}, {7, 20, 29}, {7, 100, 104},
                                           {9, 5000, 5001}, {9, 81100, 81101}, {9, 81200, 81200}});
    CHECK(f.text_ranges_more == 0);
    const auto tables = rows_of(n.tables, 6);
    REQUIRE(tables.size() == 3);
    CHECK(tables[0] == std::vector<std::uint32_t>{11, 0, 0, 0, 0, 0});
    CHECK(tables[1] == std::vector<std::uint32_t>{3, 1, 31, 31, 100, 90019});
    CHECK(tables[2] == std::vector<std::uint32_t>{7, 1, 21, 17, 1, 104});  // 10, 20, 25 and 100 have no string
    // One sheet holds the kinds near: the list's row, the word, the rows, a row's size, the rows read, the kinds held.
    const auto told = rows_of(n.sheets, 6);
    REQUIRE(told.size() == 1);
    CHECK(told[0] == std::vector<std::uint32_t>{1, 6 * 8, 40, 0x40, 40, 2});
    const auto fields = rows_of(n.fields, 9);
    REQUIRE(fields.size() == 2);
    CHECK(fields[0][1] == 0x10);
    CHECK(fields[0][2] == nothing);
    CHECK(fields[0][3] == by_first + by_second);
    CHECK(fields[0][4] == 1);
    CHECK(fields[0][5] == 1);
    CHECK(fields[0][6] <= 14);  // its different numbers, a little under at times
    CHECK(fields[0][6] >= 11);
    CHECK(fields[0][7] == 1);
    CHECK(fields[0][8] == 2);
    CHECK(fields[1] == std::vector<std::uint32_t>{0, 0x20, 0, 40, 0, 0, 1, 1, 1});
    CHECK(rows_of(n.by, 4) == std::vector<std::vector<std::uint32_t>>{
                                  {0, 0x10, 1, by_first}, {0, 0x10, 2, by_second}, {0, 0x20, 1, 40}});
    // It stands out, so the kinds near are answered by it and by nothing else: no value of the field at 0x20, whose
    // number is a name's by chance.
    CHECK(n.verdict == Seek::kOneField);
    CHECK(n.sheet == 0);
    CHECK(n.at == 0x10);
    const auto units = [](std::int32_t id) { return static_cast<std::uint32_t>(line_of(id).size()); };
    constexpr std::uint32_t none = Seek::kNoPlace;
    const std::vector<std::vector<std::uint32_t>> answers = {
        {Seek::kAKind, 1300, 0, 0x10, 90003, 1, units(90003), 0},
        {Seek::kAKind, 1500, 0, 0x10, 0xFFFF'FFFFu, none, 0xFFFF, 0},
        {Seek::kABar, 1700, none, none, 27, 2, units(27), Seek::kMarkup | Seek::kLineEnd},
        {Seek::kABar, 1700, none, none, 25, none, 0xFFFF, 0},
        {Seek::kABar, 1800, none, none, 102, 1, units(102), 0},
        {Seek::kABar, 1800, none, none, 6100, none, 0xFFFF, 0},
    };
    CHECK(rows_of(n.answers, 8) == answers);
    // A bar's number is looked for in every table besides, the job's or not: 102 stands in two, 6100 in one the job
    // does not name.
    std::vector<std::vector<std::uint32_t>> where;
    for (const auto& r : rows_of(f.text_lookups, 6)) {
      if (r[0] == 102 || r[0] == 6100) where.push_back({r[0], r[2]});
    }
    CHECK(where == std::vector<std::vector<std::uint32_t>>{{102, 3}, {102, 7}, {6100, 12}});
  }
  // The search in small steps, each cut where its share of copies ends: the same is told.
  const lodestar::TablesNames whole = *seek.found().names;
  Seek slow(o);
  for (const std::uint32_t id : {1300u, 1500u, 999'999u}) slow.want_param(id);
  for (const std::uint32_t id : {27u, 25u, 102u, 6100u}) slow.want_bar(id, id < 100 ? 1700 : 1800);
  slow.again();
  GuardedReader wide(*w.sys, ReadBudget{8192, 64u << 20}), narrow(*w.sys, ReadBudget{10, 1u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint32_t steps = 0;
  while (steps < 2000 && (slow.found().passes == 0 || slow.found().names->left != 0 || slow.found().names->sheets.empty())) {
    GuardedReader& reader = slow.found().passes == 0 ? wide : narrow;
    k.now += 30'000;
    reader.begin_tick();
    slow.step(gt, reader, k.now);
    ++steps;
  }
  CHECK(steps >= 4);
  REQUIRE(slow.found().names);
  const lodestar::TablesNames told = *slow.found().names;
  CHECK(told.left == 0);
  CHECK(told.tables == whole.tables);
  CHECK(told.sheets == whole.sheets);
  CHECK(told.fields == whole.fields);
  CHECK(told.by == whole.by);
  CHECK(told.answers == whole.answers);
  // Two fields that name as many: both are told with their counts, and no row's value is written. The bars are answered.
  const auto twin = [&](std::uint32_t every, std::uint32_t verdict) {
    for (std::uint32_t i = 0; i < 40; ++i) {
      const auto name = w.mem.get<std::int32_t>(data + i * 0x40ull + 0x10);
      w.mem.put<std::int32_t>(data + i * 0x40ull + 0x30, i % every == 0 ? name : 0);
    }
    Seek two(o);
    two.want_param(1300);
    two.want_bar(27, 1700);
    two.again();
    k.run(two);
    const lodestar::TablesNames t = *two.found().names;
    CHECK(t.left == 0);
    CHECK(t.verdict == verdict);
    std::size_t near = 0, bars = 0;
    for (const auto& r : rows_of(t.answers, 8)) (r[0] == Seek::kAKind ? near : bars) += 1;
    CHECK(near == (verdict == Seek::kOneField ? 1 : 0));
    CHECK(bars == 1);
    bool told_too = false;
    for (const auto& r : rows_of(t.fields, 9)) told_too = told_too || r[1] == 0x30;
    CHECK(told_too);
  };
  twin(1, Seek::kTooClose);
  twin(4, Seek::kOneField);
  // And where the names' tables are not the ones the rows mean, nothing is taken: a number in every row that is a name's
  // by chance is no name's field.
  {
    Seek::Options wrong = o;
    wrong.names = {12};
    w.mem.put<std::int32_t>(data + 0x30, 0);
    for (std::uint32_t i = 0; i < 40; ++i) w.mem.put<std::int32_t>(data + i * 0x40ull + 0x30, 6000);
    Seek none_of(wrong);
    none_of.want_param(1300);
    none_of.again();
    k.run(none_of);
    const lodestar::TablesNames t = *none_of.found().names;
    CHECK(t.verdict == Seek::kNoField);
    CHECK(t.answers.empty());
    CHECK(rows_of(t.fields, 9) == std::vector<std::vector<std::uint32_t>>{{0, 0x30, 0, 40, 0, 0, 1, 0, 0}});
  }
  // Without the job's word there is no search, and no row is read.
  Seek plain(k.options("st_menus", "st_game_state"));
  plain.want_param(1300);
  plain.want_bar(27, 1700);
  plain.again();
  k.run(plain);
  CHECK_FALSE(plain.found().names);
  CHECK(plain.found().text_ranges.empty());
}

TEST_CASE("the tables' survey: the game's own shape: a list of one entry, tables whose entries are places, or addresses") {
  bool by_address = false;
  SUBCASE("places in the table: the game's") {}
  SUBCASE("addresses") { by_address = true; }
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  // The store: at 0x08 a list of one entry (its count at 0x10), which leads to the list of 512 tables (its count at
  // 0x14), most of them nothing, the first of them too.
  const std::uint64_t book = w.mem.alloc(0x400), outer = w.mem.alloc(0x40), list = w.mem.alloc(512 * 8);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x08, outer);
  w.mem.put<std::uint32_t>(book + 0x10, 1);
  w.mem.put<std::uint32_t>(book + 0x14, 512);
  w.mem.put<std::uint64_t>(outer, list);
  const std::uint32_t slots[] = {10, 11, 12, 13, 18, 19, 40, 328, 429};
  for (const std::uint32_t slot : slots) {
    const auto from = static_cast<std::int32_t>(1000 * slot);
    w.mem.put<std::uint64_t>(list + slot * 8ull,
                             text_loaded(w, {{from, from + 9}, {from + 20, from + 20}, {from + 30, from + 49}}, 7, by_address));
  }
  Seek::Options o = k.options("st_menus", "");
  o.names = {429, 18};
  o.ranges = {18};
  Seek seek(o);
  seek.want_text(18'020);
  seek.want_text(18'034);
  seek.want_text(429'003);
  seek.want_bar(18'031, 1700);
  for (int pass = 1; pass <= 2; ++pass) {
    CAPTURE(pass);
    seek.again();
    k.run(seek);
    const lodestar::TablesFound f = seek.found();
    REQUIRE(f.passes == static_cast<std::uint32_t>(pass));
    CHECK(f.dropped == 0);
    CHECK(f.text.tables == 9);
    CHECK(f.text.failed == 0);
    // The list stands behind the store's word 0x08, as a list within its one entry.
    const auto lists = rows_of(f.text.lists, 8);
    REQUIRE_FALSE(lists.empty());
    bool behind = false;
    for (const auto& l : lists) {
      if (l[5] != 9) continue;
      behind = l[0] == 0x08 && l[4] == 2;
    }
    CHECK(behind);
    // The number that may be the list's count: 512, at 0x14.
    bool counted = false;
    for (const auto& c : rows_of(f.text.counts, 3)) counted = counted || (c[1] == 0x14 && c[2] == 512);
    CHECK(counted);
    const auto shapes = rows_of(f.text.shapes, 9);
    REQUIRE(shapes.size() == 1);
    CHECK(shapes[0] == std::vector<std::uint32_t>{9, 0xC, 0x28, 0, 16, 0, 0, 0, 0});
    bool list_stored = false, addresses = false, places = false, length = false;
    for (const auto& v : rows_of(f.text.stored, 4)) {
      if (v[0] == Seek::kStoredListAt && v[1] == 0x18 && v[2] == 8) list_stored = v[3] == 9;
      if (v[0] == Seek::kStoredEntries && v[1] == 1) addresses = v[3] == 9;
      if (v[0] == Seek::kStoredLength && v[1] == 0x4) length = v[3] == 9;
      if (v[0] == Seek::kStoredEntries && v[1] == 0) places = v[3] == 9;
      CHECK(v[0] != Seek::kStoredOffsets);
    }
    CHECK(list_stored);
    CHECK(addresses == by_address);
    CHECK(places != by_address);
    CHECK(length);
    std::vector<std::uint32_t> found_at;
    for (const auto& r : rows_of(f.text.rows, Seek::kRowColumns)) {
      if (r[3] != Seek::kTable) continue;
      REQUIRE(r[2] != 0);
      found_at.push_back(r[2] - 1);
      const std::uint32_t from = 1000 * (r[2] - 1);
      std::uint32_t there = 0;
      for (std::uint32_t id = from; id <= from + 49; ++id) {
        if ((id > from + 9 && id < from + 20) || (id > from + 20 && id < from + 30)) continue;
        if (id % 7 != 0) ++there;
      }
      CHECK(r[4] == 3);
      CHECK(r[5] == 31);
      CHECK(r[6] == there);
      CHECK(r[7] == from);
      CHECK(r[8] == from + 49);
    }
    CHECK(found_at == std::vector<std::uint32_t>(std::begin(slots), std::end(slots)));
    // The look-ups, by either form: their lengths are right.
    std::uint32_t looked = 0;
    for (const auto& t : rows_of(f.text_lookups, 6)) {
      REQUIRE(t[1] != Seek::kNoPlace);
      CHECK(t[5] == line_of(static_cast<std::int32_t>(t[0])).size());
      ++looked;
    }
    CHECK(looked == 4);  // the bar's too
    // The bar's name, from the second of the job's tables.
    bool named = false;
    for (const auto& a : rows_of(f.names->answers, 8)) {
      if (a[0] == Seek::kABar && a[4] == 18'031) named = a[5] == 1 && a[6] == line_of(18'031).size();
    }
    CHECK(named);
    CHECK(rows_of(f.text_ranges, 3).size() == 3);
    // No sample holds a unit of a line.
    for (const lodestar::TablesSample& t : f.text.samples) {
      if (t.what == Seek::kSampleClasses) continue;
      for (const std::uint32_t word : t.words) CHECK(word != 0x006E0049u);
    }
  }
}

TEST_CASE("the tables' survey: the sheets' search tells which fields hold texts and flags, and which rows are near") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  // Texts: table 1 the lines, 18 the names of kinds, 19 the names of places, as the game's own shape has them.
  const std::uint64_t book = w.mem.alloc(0x400), outer = w.mem.alloc(0x40), list = w.mem.alloc(64 * 8);
  w.mem.put<std::uint64_t>(w.at("st_menus"), book);
  w.mem.put<std::uint64_t>(book + 0x08, outer);
  w.mem.put<std::uint64_t>(outer, list);
  const auto text = [&](std::uint32_t entry, const std::vector<Group>& groups, std::int32_t skip) {
    w.mem.put<std::uint64_t>(list + entry * 8ull, text_loaded(w, groups, skip));
  };
  text(1, {{40'000, 40'199}, {41'000, 41'049}, {42'000, 42'000}}, 7);
  text(18, {{18'000, 18'049}, {18'100, 18'100}, {18'200, 18'249}}, 0);
  text(19, {{61'000, 61'009}, {61'050, 61'099}, {62'000, 62'001}}, 9);
  for (std::uint32_t e = 30; e < 40; ++e) text(e, {{90'000'000, 90'000'004}, {90'000'010, 90'000'010}, {90'000'020, 90'000'021}}, 0);
  // Sheets, seventy-two bytes apart: 0 the kinds, 1 the lines, 2 the graces, 3 a sheet with nothing of ours.
  const std::uint64_t store = w.mem.alloc(0x4000);
  w.mem.put<std::uint64_t>(w.at("st_hud"), store);
  const std::uint16_t many = 60;
  std::array<std::uint64_t, 4> data{};
  const std::array<std::uint32_t, 4> first{1000, 500'000, 710'000, 3000};
  const std::array<std::uint16_t, 4> size{0x20, 0x30, 0x60, 0x20};
  for (std::size_t i = 0; i < 4; ++i) {
    const std::uint64_t at = param_block(w, first[i], many, size[i]);
    w.mem.put<std::uint64_t>(store + 0x88 + i * 0x48, at);
    data[i] = at + 0x40 + many * 24ull;
    for (std::uint32_t b = 0; b < std::uint32_t{many} * size[i]; b += 4) w.mem.put<std::uint32_t>(data[i] + b, 0);
  }
  const auto row = [&](std::size_t sheet, std::uint32_t i) { return data[sheet] + std::uint64_t{i} * size[sheet]; };
  for (std::uint32_t i = 0; i < many; ++i) {
    w.mem.put<std::uint32_t>(row(1, i) + 0x04, 40'000 + i);        // the line's text; one row's is no text's number
    w.mem.put<std::uint32_t>(row(1, i) + 0x10, 7);
    w.mem.put<std::uint32_t>(row(2, i) + 0x00, 7'000'000 + i);     // a flag
    w.mem.put<std::uint32_t>(row(2, i) + 0x08, i % 3 == 0 ? 0 : 61'050 + i % 50);
    w.mem.put<std::uint32_t>(row(2, i) + 0x10, 0x0000'0000u | 60u | (40u + i / 10) << 8 | 37u << 16);  // the map, byte by byte
    w.mem.put<float>(row(2, i) + 0x14, -100.0F + 20.0F * static_cast<float>(i % 10));
    w.mem.put<float>(row(2, i) + 0x18, 8.0F);
    w.mem.put<float>(row(2, i) + 0x1C, 30.0F);
    w.mem.put<std::uint32_t>(row(2, i) + 0x40, 12'345'000 + 1000 * i);  // no flag's number
  }
  w.mem.put<std::uint32_t>(row(1, 59) + 0x04, 123'456'789);
  Seek::Options o = k.options("st_menus", "st_hud");
  o.sheets = {1, 2, 9};
  bool dark = false;
  std::uint32_t asked = 0;
  o.flags = [&](const en::proto::GameThread&, std::uint32_t group, std::span<std::byte, 125> states) {
    ++asked;
    if (group != 7000) return 0;
    std::fill(states.begin(), states.end(), std::byte{0});
    if (dark) return 1;
    states[0] = std::byte{0xC0};  // the first two are set
    states[1] = std::byte{0x10};  // and 7,000,011
    return 1;
  };
  Seek seek(o);
  seek.want_line(500'030);             // the fourth row's
  seek.want_line(500'034);             // no row's: four above it
  seek.want_line(0);                   // no line
  seek.want_place(3, 0x3C292500u, {-78.0F, 9.0F, 31.0F});  // two metres and a bit from the twelfth row
  seek.want_place(4, 0x0B0A0000u, {0.0F, 0.0F, 0.0F});     // a map no row is in
  seek.want_place(5, 0x3C292600u, {-80.0F, 8.0F, -120.0F});  // a square north of the rows' own, near its southern side
  for (int pass = 1; pass <= 2; ++pass) {
    CAPTURE(pass);
    seek.again();
    k.run(seek);
    for (int i = 0; i < 40 && seek.found().sheets->left != 0; ++i) k.run(seek);
    const lodestar::TablesFound f = seek.found();
    REQUIRE(f.passes == static_cast<std::uint32_t>(pass));
    REQUIRE(f.params.tables == 4);
    REQUIRE(f.sheets);
    const lodestar::TablesSheets& t = *f.sheets;
    CHECK(t.left == 0);
    CHECK(t.lines == 2);
    using Row = std::vector<std::uint32_t>;
    const auto sheets = rows_of(t.sheets, 5);
    REQUIRE(sheets.size() == 3);
    CHECK(sheets[0] == Row{1, many, 0x30, many, 1});
    CHECK(sheets[1] == Row{2, many, 0x60, many, 1});
    CHECK(sheets[2] == Row{9, 0, 0, 0, 0});  // there is none
    const auto fields = rows_of(t.fields, 12);
    REQUIRE(fields.size() == 2);
    // The line's text: every row but one, all of table 1.
    CHECK(Row(fields[0].begin(), fields[0].begin() + 5) == Row{0, 0x04, 0, many - 1u, 1});
    CHECK(fields[0][5] > 50);
    CHECK(Row(fields[0].begin() + 6, fields[0].end()) == Row{1, many - 1u, 0xFFFF'FFFFu, 0, 0xFFFF'FFFFu, 0});
    // The grace's place: a third of them have none.
    CHECK(Row(fields[1].begin(), fields[1].begin() + 5) == Row{1, 0x08, 20, 40, 0});
    CHECK(Row(fields[1].begin() + 6, fields[1].begin() + 8) == Row{19, 40});
    const auto places = rows_of(t.places, 8);
    REQUIRE_FALSE(places.empty());
    CHECK(places[0] == Row{3, 1, 0x10, 1, 0x14, 710'110, 24, 10});
    // The squares beside: ten rows of the one to the west, the nearest 98 metres off, and four of the one to the east.
    CHECK(std::find(places.begin(), places.end(), Row{3, 1, 0x10, 3, 0x14, 710'090, 980, 14}) != places.end());
    // From the square to the north every row is in one beside.
    CHECK(std::find(places.begin(), places.end(), Row{5, 1, 0x10, 3, 0x14, 710'110, 1060, 24}) != places.end());
    for (const Row& p : places) CHECK((p[0] == 3 || (p[0] == 5 && p[3] == 3)));  // nothing near at the fourth press
    const auto arrivals = rows_of(t.arrivals, 5);
    REQUIRE(arrivals.size() == 3);
    CHECK(arrivals[0] == Row{3, 0x3C292500u, static_cast<std::uint32_t>(-780), 90, 310});
    // The answers: the line's row and its text's length; the line that is no row; the nearest rows' texts.
    const auto answers = rows_of(t.answers, 8);
    const auto has = [&](const Row& want) { return std::find(answers.begin(), answers.end(), want) != answers.end(); };
    CHECK(has({1, 500'030, 0, 500'030, 0, 0x04, 1, static_cast<std::uint32_t>(line_of(40'003).size())}));
    CHECK(has({1, 500'034, 0, 500'030, 4, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu}));
    CHECK(has({2, 3, 1, 710'110, 0, 0x08, 19, static_cast<std::uint32_t>(line_of(61'061).size())}));
    // The flags: the field's alone, three of the sixty set; the row near has the third of them.
    CHECK(rows_of(t.flags, 6).size() == 1);
    const Row flags = rows_of(t.flags, 6).at(0);
    CHECK(Row(flags.begin(), flags.begin() + 5) == Row{1, 0x00, 3, many - 3u, 0});
    CHECK(flags[5] > 50);
    const auto lit = rows_of(t.lit, 5);
    CHECK(std::find(lit.begin(), lit.end(), Row{3, 1, 710'110, 0x00, 1}) != lit.end());
  }
  CHECK(asked < 200);  // each group once a pass
  // Flags that never answer (the title): the search goes on without them, after a while.
  Seek::Options deaf = o;
  deaf.flags = [](const en::proto::GameThread&, std::uint32_t, std::span<std::byte, 125>) { return -1; };
  Seek waits(deaf);
  waits.want_line(500'030);
  waits.want_place(3, 0x3C292500u, {-78.0F, 9.0F, 31.0F});
  waits.again();
  for (int i = 0; i < 400 && (!waits.found().sheets || waits.found().sheets->sheets.empty() || waits.found().sheets->left != 0); ++i) {
    k.run(waits);
  }
  REQUIRE(waits.found().sheets);
  CHECK(waits.found().sheets->left == 0);
  CHECK(waits.found().sheets->flags.empty());
  CHECK_FALSE(waits.found().sheets->places.empty());
  CHECK_FALSE(waits.found().sheets->answers.empty());
  // Nothing asked for, nothing told; and in small steps the same comes out.
  Seek::Options none = k.options("st_menus", "st_hud");
  Seek plain(none);
  plain.want_line(500'030);
  plain.want_place(1, 0x3C292500u, {0.0F, 0.0F, 0.0F});
  plain.again();
  k.run(plain);
  CHECK_FALSE(plain.found().sheets);
  Seek slow(o);
  slow.want_line(500'030);
  slow.want_line(500'034);
  slow.want_place(3, 0x3C292500u, {-78.0F, 9.0F, 31.0F});
  slow.want_place(4, 0x0B0A0000u, {0.0F, 0.0F, 0.0F});
  slow.want_place(5, 0x3C292600u, {-80.0F, 8.0F, -120.0F});
  slow.again();
  k.run(slow, 20000, ReadBudget{700, 8u << 20});
  REQUIRE(slow.found().dropped == 0);
  // (One answer takes a row's number, its text's place and up to three pieces of the text in one turn.)
  for (int i = 0; i < 400 && (slow.found().sheets->sheets.empty() || slow.found().sheets->left != 0); ++i) {
    k.run(slow, 20000, ReadBudget{5, 8u << 20});
  }
  REQUIRE(slow.found().sheets->left == 0);
  const lodestar::TablesSheets one = *slow.found().sheets, other = *seek.found().sheets;
  CHECK(one.fields == other.fields);
  CHECK(one.places == other.places);
  CHECK(one.answers == other.answers);
  CHECK(one.flags == other.flags);
  CHECK(one.lit == other.lit);
  // Another character is loaded, who has lit no grace: at the same place the row's flag is told as it is by then.
  dark = true;
  seek.want_place(6, 0x3C292500u, {-78.0F, 9.0F, 31.0F});
  k.run(seek);
  for (int i = 0; i < 40 && seek.found().sheets->left != 0; ++i) k.run(seek);
  const auto later = rows_of(seek.found().sheets->lit, 5);
  const auto told = [&](const std::vector<std::uint32_t>& want) { return std::find(later.begin(), later.end(), want) != later.end(); };
  CHECK(told({3, 1, 710'110, 0x00, 1}));
  CHECK(told({6, 1, 710'110, 0x00, 0}));
}

TEST_CASE("the tables' survey: a store that is not there, or holds no table, is told as that, with what its words are") {
  Walk k;
  FakeWorld& w = k.w;
  w.world();
  // The text's static is empty; the params' holds an object with a number and one pointer to an object of numbers.
  const std::uint64_t vault = w.mem.alloc(0x400), other = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), vault);
  w.mem.put<std::uint32_t>(vault + 8, 77);
  w.mem.put<std::uint64_t>(vault + 0x10, other);
  w.mem.put<std::uint32_t>(other, 0x1234);
  w.mem.put_utf16(other + 0x40, u"Invented words");
  Seek seek(k.options("st_menus", "st_game_state"));
  seek.again();
  k.run(seek);
  const lodestar::TablesFound f = seek.found();
  REQUIRE(f.passes == 1);
  CHECK_FALSE(f.text.there);
  CHECK(f.text.rows.empty());
  CHECK(f.text.samples.empty());
  REQUIRE(f.params.there);
  CHECK(f.params.tables == 0);
  // The store's first bytes, then what stands behind its first pointer: its words' classes, and its first bytes.
  bool store = false, classes = false, values = false;
  for (const lodestar::TablesSample& s : f.params.samples) {
    if (s.what == Seek::kSampleStore) store = s.words.size() == 0x80 / 4 && s.words[2] == 77;
    if (s.what == Seek::kSampleClasses && s.list == 1 && s.slot == 0x10) classes = !s.words.empty() && s.words[0] == 3;  // a small number
    if (s.what == Seek::kSampleValues && s.list == 1 && s.slot == 0x10) values = s.words.size() == 0x30 / 4 && s.words[0] == 0x1234;
    for (const std::uint32_t word : s.words) {
      if (s.what != Seek::kSampleClasses) CHECK(word != 0x006E0049u);
    }
  }
  CHECK(store);
  CHECK(classes);
  CHECK(values);
  // A walker with no static at all does nothing and says so.
  Seek none(k.options("", ""));
  none.again();
  k.run(none);
  CHECK(none.found().passes == 1);
  CHECK_FALSE(none.found().params.there);
  CHECK(none.found().copies == 0);
}
