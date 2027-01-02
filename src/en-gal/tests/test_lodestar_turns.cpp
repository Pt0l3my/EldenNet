// The numbers that turn with the view (lodestar_trial.hpp's TurnSeek) in the invented world: a strip somewhere behind the
// HUD's pointers is found by its number alone, with the way to it and what holds it; what stirs by itself, what only
// changed, what lies behind the save data and all text are left out; a pass begun while the view turns counts for nothing.
// And the same search led by presses: a list's marker is found by what goes with its lines, and followed past both ends.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

using Seek = lodestar::TurnSeek;

// The file read back, as tools/tape/turns.py does.
struct File {
  struct Number {
    std::uint32_t node = 0, offset = 0, second = 0, second_offset = 0;
    std::uint8_t form = 0;
    bool way = false;
    std::array<float, 4> read{};
    std::vector<std::pair<float, float>> at;  // the heading, and the value told with it
  };
  struct Pass {
    std::uint32_t which = 0;
    float heading = 0;
    std::uint32_t read = 0, refused = 0, go_on = 0, more = 0, moved = 0;
  };
  std::map<std::uint32_t, std::vector<std::pair<std::uint32_t, std::uint32_t>>> ways;  // node: parent, word
  std::vector<Number> numbers;
  std::vector<Pass> passes;
  std::map<std::uint32_t, std::map<std::pair<std::uint32_t, int>, int>> still;  // node: offset and form, twentieths
  struct Stir {
    std::uint32_t offset = 0;
    int kind = 0;
    std::uint32_t value = 0;
    friend bool operator==(const Stir&, const Stir&) = default;
  };
  std::map<std::uint32_t, std::vector<Stir>> stirs;  // by node
  std::uint32_t stirs_over = 0;                      // how often it says that no more are told
  std::map<std::uint32_t, std::vector<std::vector<Stir>>> stands;  // by node: each time it was told
  struct Place {
    std::uint32_t node = 0, first = 0, second = 0;
    int form = 0, unit = 0;
  };
  std::vector<Place> places;
  std::vector<Number> turned;  // of a file with a switch: the view's, once the switch's search has begun
  struct Shop {
    std::uint32_t first = 0, last = 0;
    std::uint16_t met = 0, beside = 0;
    std::uint32_t rows = 0, places = 0;
  };
  std::vector<Shop> shops;
  struct Bag {
    std::uint32_t used = 0, known = 0;
    std::vector<BagThing> changed;
  };
  std::vector<Bag> bags;  // of the player's own things, each time some of them were told
  std::vector<std::uint32_t> keys;  // the entries' own numbers, in the order they were met
  std::uint32_t keys_more = 0;
  std::uint32_t looks = 0, marks = 0, stage = 0, schema = 0, stills = 0;

  explicit File(const std::vector<std::byte>& b) {
    std::size_t i = 0;
    const auto take = [&](auto& v) {
      REQUIRE(i + sizeof v <= b.size());
      std::memcpy(&v, b.data() + i, sizeof v);
      i += sizeof v;
    };
    const auto u8 = [&] { std::uint8_t v = 0; take(v); return v; };
    const auto u16 = [&] { std::uint16_t v = 0; take(v); return v; };
    const auto u32 = [&] { std::uint32_t v = 0; take(v); return v; };
    const auto f32 = [&] { float v = 0; take(v); return v; };
    REQUIRE(b.size() >= 16);
    CHECK(std::memcmp(b.data(), "ENTRN\0\0\1", 8) == 0);
    i = 8;
    schema = u32();
    CHECK(u32() == 16);
    float heading = -1;
    while (i < b.size()) {
      switch (u8()) {
        case 1:
          (void)u32();
          marks = u8();
          stage = u8();
          heading = f32();
          ++looks;
          break;
        case 2: {
          Pass p;
          p.which = u8();
          p.heading = f32();
          for (std::uint32_t* v : {&p.read, &p.refused, &p.go_on, &p.more, &p.moved}) *v = u32();
          passes.push_back(p);
          break;
        }
        case 3: {
          const std::uint32_t node = u32(), parent = u32(), word = u16();
          (void)u8();
          ways[node].emplace_back(parent, word);
          break;
        }
        case 4: {
          Number n;
          n.node = u32();
          n.offset = u16();
          n.form = u8();
          n.way = u8() != 0;
          take(n.read);
          numbers.push_back(n);
          break;
        }
        case 5:
          heading = f32();
          break;
        case 6:
          for (std::uint32_t n = u16(); n > 0; --n) {
            const std::uint16_t k = u16();
            REQUIRE(k < numbers.size());
            const float v = f32();
            numbers[k].at.emplace_back(heading, v);
          }
          break;
        case 7: {
          const std::uint16_t k = u16();
          REQUIRE(k < numbers.size());
          numbers[k].second = u32();
          numbers[k].second_offset = u16();
          break;
        }
        case 8: {
          const std::uint32_t node = u32();
          ++stills;
          still[node].clear();  // the last time it was told
          for (std::uint32_t n = u16(); n > 0; --n) {
            const std::uint32_t offset = u16();
            const int form = u8();
            std::int32_t v = 0;
            take(v);
            still[node][{offset, form}] = v;
          }
          break;
        }
        case 9: {
          const std::uint32_t node = u32();
          CHECK(stirs_over == 0);
          std::uint32_t n = u16();
          if (n == 0 && node == 0xFFFF'FFFF) ++stirs_over;
          for (; n > 0; --n) {
            Stir one;
            one.offset = u16();
            one.kind = u8();
            one.value = u32();
            stirs[node].push_back(one);
          }
          break;
        }
        case 10: {
          std::vector<Stir>& told = stands[u32()].emplace_back();
          for (std::uint32_t n = u16(); n > 0; --n) {
            Stir one;
            one.offset = u16();
            one.kind = u8();
            one.value = u32();
            told.push_back(one);
          }
          break;
        }
        case 11: {
          Place p;
          p.node = u32();
          p.first = u16();
          p.second = u16();
          p.form = u8();
          p.unit = u8();
          places.push_back(p);
          break;
        }
        case 12:
          CHECK(schema == 4);
          CHECK(turned.empty());
          turned = std::move(numbers);
          numbers.clear();
          passes.clear();
          still.clear();
          break;
        case 13: {
          CHECK((schema >= 5 && schema <= 7));
          const std::uint16_t which = u16();
          const std::uint32_t key = u32();
          if (which == 0) {
            CHECK(keys_more == 0);
            keys_more = key;
          } else {
            keys.push_back(key);
            CHECK(which == keys.size());
          }
          break;
        }
        case 15: {
          CHECK(schema == 7);
          Bag& one = bags.emplace_back();
          one.used = u32();
          one.known = u8();
          for (std::uint32_t n = u16(); n > 0; --n) {
            BagThing thing;
            thing.row = u16();
            thing.handle = u32();
            thing.thing = u32();
            thing.many = u32();
            thing.worn = u8() != 0;
            one.changed.push_back(thing);
          }
          break;
        }
        case 14:
          CHECK((schema == 6 || schema == 7));
          CHECK(shops.empty());
          shops.push_back({u32(), u32(), u16(), u16(), u32(), u32()});
          break;
        default:
          FAIL("a record of no kind");
      }
    }
  }
  // Where a part of a root's own object begins in it (nothing for another object).
  [[nodiscard]] std::uint32_t base(std::uint32_t node) const {
    const auto [parent, word] = ways.at(node).front();
    return parent == 0xFFFF'FFFFu ? word / 2 * Seek::kKeep : 0;
  }
  // The root and the words from it to an object, by the first way told of each step.
  [[nodiscard]] std::vector<std::uint32_t> way(std::uint32_t node) const {
    std::vector<std::uint32_t> words;
    for (;;) {
      const auto it = ways.find(node);
      REQUIRE(it != ways.end());
      const auto [parent, word] = it->second.front();
      if (parent == 0xFFFF'FFFFu) {
        words.push_back(word % 2);
        break;
      }
      words.push_back(base(parent) + word * 8);
      node = parent;
    }
    std::reverse(words.begin(), words.end());
    return words;
  }
  [[nodiscard]] const Number* at(std::uint8_t form, std::uint32_t offset, const std::vector<std::uint32_t>& path) const {
    for (const Number& n : numbers) {
      if (n.form == form && base(n.node) + n.offset == offset && way(n.node) == path) return &n;
    }
    return nullptr;
  }
};

// The HUD's object with a heading, and behind it a film of a few clips: a holder that stands still, and a strip in it.
struct Game {
  static constexpr std::uint32_t kHeading = 0x1074, kFilm = 0x1838, kClip = 0x40, kStrip = 0x18;
  FakeWorld w;
  GuardedReader reader;
  en::proto::GameThread gt = en::proto::GameThread::issue();
  std::uint64_t now = 5'000'000;
  std::uint64_t hud = 0, menus = 0, film = 0, clip = 0, strip = 0;
  float heading = 100;
  std::uint32_t ticks = 0;
  Seek::Options o;

  Game() : reader(*w.sys, ReadBudget{1u << 20, 1u << 30}) {
    w.world();
    hud = w.mem.alloc(0x2000);
    menus = w.mem.alloc(0x1000);
    film = w.mem.alloc(0x200);
    clip = w.mem.alloc(0x100);
    strip = w.mem.alloc(0x100);
    w.mem.put<std::uint64_t>(w.at("st_speech_a"), hud);
    w.mem.put<std::uint64_t>(w.at("st_speech_b"), menus);
    w.mem.put<std::uint64_t>(hud + kFilm, film);
    w.mem.put<std::uint64_t>(film + kClip, clip);
    w.mem.put<std::uint64_t>(clip + kStrip, strip);
    w.mem.put<float>(clip + 0x30, 960.0f);
    w.mem.put<float>(clip + 0x34, 54.25f);
    w.mem.put<double>(clip + 0x40, -312.5);
    o.image = &w.sys->image();
    o.image_base = w.base;
    o.image_size = w.sys->image().size();
    o.roots = {rva("st_speech_a"), rva("st_speech_b")};
    o.root_spans = {0x2000, 0x1000};
    o.heading_at = kHeading;
    o.save_slot = rva("st_save_data");
    o.lowest = 0x10000;
    view(100);
  }
  [[nodiscard]] std::uint32_t rva(const char* name) { return static_cast<std::uint32_t>(w.at(name) - w.base); }
  // What the game's own frame does with a new direction of the view.
  void view(float to) {
    heading = to;
    w.mem.put<float>(hud + kHeading, to);
    w.mem.put<float>(strip + 0x20, -4.0f * to);                              // the strip, in the clip's own unit
    w.mem.put<float>(strip + 0x24, 0.0f);                                    // with nothing behind it: no address
    w.mem.put<double>(strip + 0x28, 12.5 * to);                              // the same as a long fraction
    w.mem.put<std::int32_t>(strip + 0x30, static_cast<std::int32_t>(to) + 1);  // a frame's number
    w.mem.put<float>(strip + 0x40, std::sin(to * 0.0174533f));
  }
  void look(Seek& seek, int n = 1) {
    for (int i = 0; i < n; ++i) {
      ++ticks;
      w.mem.put<float>(strip + 0x50, 0.1f * static_cast<float>(ticks));  // a clock
      REQUIRE(seek.due(now));
      reader.begin_tick();
      seek.step(gt, reader, now);
      CHECK_FALSE(seek.due(now + 50'000));
      now += Seek::kEveryUs;
    }
  }
  // The five parts of the round, as a tester plays them.
  void play(Seek& seek, const std::function<void(int)>& before = {}) {
    if (seek.found().looks == 0) seek.mark();
    look(seek, 60);
    CHECK(seek.stage() == 1);
    int part = 2;
    for (const float to : {190.0f, 280.0f, 101.0f}) {
      if (before) before(part);
      view(to);
      look(seek, 20);
      CHECK(seek.stage() == static_cast<std::uint32_t>(part));
      ++part;
    }
    for (int i = 0; i < 40; ++i) {
      view(std::fmod(101.0f + 10.0f * static_cast<float>(i), 360.0f));
      look(seek);
    }
    CHECK(seek.stage() == 5);
  }
};

// The menus' object, and behind it a window that is there while a list is open: a control with the marker, and entries.
struct Menu {
  static constexpr std::uint32_t kWindow = 0x80, kControl = 0x30, kRows = 0x20, kMarked = 0x28, kRow = 0x40;
  static constexpr int kEntries = 5;
  FakeWorld w;
  GuardedReader reader;
  en::proto::GameThread gt = en::proto::GameThread::issue();
  std::uint64_t now = 5'000'000, menus = 0, window = 0, control = 0, rows = 0;
  int line = 0;  // 0: no list
  std::uint32_t ticks = 0, most = 0;  // the looks, and the most copies one of them made
  Seek::Options o;

  explicit Menu(std::array<std::uint8_t, 4> at = {1, 2, 3, 1}) : reader(*w.sys, ReadBudget{1u << 20, 1u << 30}) {
    w.world();
    menus = w.mem.alloc(0x1000);
    w.mem.put<std::uint64_t>(w.at("st_speech_b"), menus);
    o.image = &w.sys->image();
    o.image_base = w.base;
    o.image_size = w.sys->image().size();
    o.roots = {rva("st_speech_b"), 0};
    o.root_spans = {0x1000, 0};
    o.save_slot = rva("st_save_data");
    o.lowest = 0x10000;
    o.marker = {2, at};
  }
  [[nodiscard]] std::uint32_t rva(const char* name) { return static_cast<std::uint32_t>(w.at(name) - w.base); }
  void open() {
    window = w.mem.alloc(0x200);
    control = w.mem.alloc(0x100);
    rows = w.mem.alloc(0x40 * kEntries);
    w.mem.put<std::uint64_t>(window + kControl, control);
    w.mem.put<std::uint64_t>(control + kRows, rows);
    w.mem.put<std::uint8_t>(window + 0x51, 1);        // seen
    w.mem.put<float>(window + 0x54, 1.0f);            // how much of it shows
    w.mem.put<std::uint64_t>(menus + kWindow, window);
    mark(1);
  }
  void close() {
    w.mem.put<std::uint64_t>(menus + kWindow, 0);
    for (const std::uint64_t at : {window, control, rows}) w.mem.release(at);
    line = 0;
  }
  // The marker goes to a line, from 1.
  void mark(int to) {
    line = to;
    const auto n = static_cast<std::uint32_t>(to - 1);
    w.mem.put<std::uint32_t>(control + 0x40, n);
    w.mem.put<float>(control + 0x48, 312.0f + 36.5f * static_cast<float>(n));
    w.mem.put<std::uint64_t>(control + kMarked, rows + std::uint64_t{kRow} * n);
    for (std::uint32_t i = 0; i < kEntries; ++i) {
      w.mem.put<std::uint8_t>(rows + kRow * i + 0x12, i == n ? 1 : 0);
      w.mem.put<float>(rows + kRow * i + 0x18, i == n ? 1.0f : 0.4f);
    }
    // The words beside the list: one letter that goes by one a line, in either kind of text, and a line's end.
    const char16_t letter = static_cast<char16_t>(u'a' + n);
    w.mem.put<char16_t>(window + 0x80, letter);
    w.mem.put<char16_t>(window + 0x82, u'x');
    w.mem.put<std::uint32_t>(window + 0x88, letter);  // the last letter, and the end
    const std::array<char, 8> plain{'T', 'u', 'r', static_cast<char>('A' + n), 'B', 'C', 'D', 'E'};
    w.mem.put(window + 0x90, plain);
    // A word that is one thing on the first line and another on the rest, and would read as two plain fractions.
    w.mem.put(window + 0x98, n == 0 ? std::array<char, 4>{'B', 'U', 'Y', 'A'} : std::array<char, 4>{'S', 'E', 'L', 'B'});
    // What goes with the lines and is no marker's: a pointer to one thing or another, and a number that goes by two.
    w.mem.put<std::uint64_t>(control + 0x70, n == 0 ? rows : control);
    w.mem.put<std::uint32_t>(control + 0x78, 3 + 2 * n);
  }
  void look(Seek& seek, int n = 1) {
    for (int i = 0; i < n; ++i) {
      ++ticks;
      if (line != 0) w.mem.put<float>(control + 0x60, 0.001f * static_cast<float>(ticks % 900));  // a clock
      REQUIRE(seek.due(now));
      reader.begin_tick();
      seek.step(gt, reader, now);
      most = std::max(most, reader.copies());
      now += Seek::kEveryUs;
    }
  }
  // The four presses, each with the marker held still for a while after it.
  void play(Seek& seek, const std::function<void()>& opened = {}) {
    seek.mark();  // the press before the list
    look(seek, 5);
    CHECK(seek.stage() == 0);
    open();
    if (opened) opened();
    std::uint32_t part = 1;
    for (const std::uint8_t to : o.marker.at) {
      mark(to);
      look(seek, 3);  // before the press: nothing yet
      CHECK(seek.stage() == part - 1);
      seek.mark();
      look(seek, part == 1 ? 60 : 20);
      CHECK(seek.stage() == part);
      ++part;
    }
  }
};

}  // namespace

TEST_CASE("a place on the screen: found by its two numbers without a turn, near each other, in either order and form") {
  Game g;
  g.o.place = {-7, -435};
  g.o.objects = Seek::kMaxObjectsPlace;
  // The clip holds it in twentieths, as two rows of four would: 16 bytes apart. The strip in pixels, the other way round,
  // as long fractions; what the film leads to besides, as whole numbers.
  g.w.mem.put<float>(g.clip + 0x7C, -140.0f);
  g.w.mem.put<float>(g.clip + 0x8C, -8700.0f);
  g.w.mem.put<double>(g.strip + 0x60, -435.0);
  g.w.mem.put<double>(g.strip + 0x80, -7.0);
  const std::uint64_t whole = g.w.mem.alloc(0x400), far_apart = g.w.mem.alloc(0x200), one = g.w.mem.alloc(0x100);
  g.w.mem.put<std::uint64_t>(g.film + 0x80, whole);
  g.w.mem.put<std::int32_t>(whole + 0x300, -140);
  g.w.mem.put<std::int32_t>(whole + 0x304, -8700);
  g.w.mem.put<float>(whole + 0x10, 12.5f);
  // Too far from each other, and one of them alone: nothing is told of these.
  g.w.mem.put<std::uint64_t>(g.film + 0x88, far_apart);
  g.w.mem.put<float>(far_apart + 0x10, -140.0f);
  g.w.mem.put<float>(far_apart + 0x54, -8700.0f);
  g.w.mem.put<std::uint64_t>(g.film + 0x90, one);
  g.w.mem.put<float>(one + 0x20, -140.0f);
  g.w.mem.put<float>(one + 0x24, -8690.0f);
  Seek seek(g.o);
  g.look(seek, 10);
  CHECK(seek.stage() == 0);
  seek.mark();
  g.look(seek, 30);
  CHECK(seek.stage() == 5);
  lodestar::TurnsFound f = seek.found();
  CHECK(f.places == 3);
  CHECK(f.places_more == 0);
  CHECK(f.passes.empty());
  CHECK(f.kept_bytes == 0);
  std::vector<std::byte> bytes = seek.drain();
  {
    const File file(bytes);
    CHECK(file.schema == 3);
    CHECK(file.numbers.empty());
    REQUIRE(file.places.size() == 3);
    const auto at = [&](const std::vector<std::uint32_t>& path) {
      for (const File::Place& p : file.places) {
        if (file.way(p.node) == path) return p;
      }
      FAIL("no such way");
      return File::Place{};
    };
    const File::Place clip = at({0, Game::kFilm, Game::kClip}), strip = at({0, Game::kFilm, Game::kClip, Game::kStrip}),
                      other = at({0, Game::kFilm, 0x80});
    CHECK((clip.first == 0x7C && clip.second == 0x8C && clip.form == Seek::kF32 && clip.unit == 1));
    CHECK((strip.first == 0x80 && strip.second == 0x60 && strip.form == Seek::kF64 && strip.unit == 0));
    CHECK((other.first == 0x300 && other.second == 0x304 && other.form == Seek::kI32 && other.unit == 1));
    CHECK(file.stills == 3);
    CHECK(file.still.size() == 3);
    CHECK(file.still.at(clip.node).at({0x7C, Seek::kF32}) == -2800);
    CHECK(file.still.at(clip.node).at({0x30, Seek::kF32}) == 19200);
    CHECK(file.still.at(other.node).at({0x10, Seek::kF32}) == 250);  // and nothing past the first 512 bytes
    CHECK(file.still.at(other.node).size() == 1);
  }
  // Two seconds after a later press the same three once more, with what has changed; one that is another object now, no more.
  g.w.mem.put<float>(g.clip + 0x34, 0.0f);
  const std::uint64_t cls = 0x7777'0000'0001ull;
  g.w.mem.put<std::uint64_t>(whole, cls);
  seek.mark();
  g.look(seek, 19);
  std::vector<std::byte> more = seek.drain();
  bytes.insert(bytes.end(), more.begin(), more.end());
  CHECK(File(bytes).stills == 3);
  g.look(seek, 5);
  more = seek.drain();
  bytes.insert(bytes.end(), more.begin(), more.end());
  const File file(bytes);
  CHECK(file.stills == 5);
  CHECK(file.marks == 2);
  for (const File::Place& p : file.places) {
    if (p.unit == 1 && p.form == Seek::kF32) {
      CHECK(file.still.at(p.node).count({0x34, Seek::kF32}) == 0);
      CHECK(file.still.at(p.node).at({0x8C, Seek::kF32}) == -174000);
    }
  }
}

TEST_CASE("a place on the screen: counted from the picture's top left corner too, 1,920 by 1,080") {
  Game g;
  g.o.place = {-7, -435};
  g.w.mem.put<float>(g.clip + 0x7C, 953.0f);
  g.w.mem.put<float>(g.clip + 0x80, 105.0f);
  g.w.mem.put<std::int32_t>(g.strip + 0x64, 2100);
  g.w.mem.put<std::int32_t>(g.strip + 0x60, 19060);
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 30);
  CHECK(seek.found().places == 2);
  const File file(seek.drain());
  REQUIRE(file.places.size() == 2);
  std::vector<std::array<std::uint32_t, 4>> told;
  for (const File::Place& p : file.places) {
    told.push_back({p.first, p.second, static_cast<std::uint32_t>(p.form), static_cast<std::uint32_t>(p.unit)});
  }
  CHECK(std::count(told.begin(), told.end(), std::array<std::uint32_t, 4>{0x7C, 0x80, Seek::kF32, 2}) == 1);
  CHECK(std::count(told.begin(), told.end(), std::array<std::uint32_t, 4>{0x60, 0x64, Seek::kI32, 3}) == 1);
}

TEST_CASE("a place on the screen: counted from the middle of the upper edge, and at twice the size") {
  const auto told = [](float x, float y) {
    Game g;
    g.o.place = {-7, -435};
    g.w.mem.put<float>(g.clip + 0x7C, x);
    g.w.mem.put<float>(g.clip + 0x80, y);
    Seek seek(g.o);
    seek.mark();
    g.look(seek, 30);
    const File file(seek.drain());
    std::vector<int> units;
    for (const File::Place& p : file.places) {
      if (p.first == 0x7C && p.second == 0x80) units.push_back(p.unit);
    }
    return units;
  };
  CHECK(told(-7, 105) == std::vector<int>{4});
  CHECK(told(-140, 2100) == std::vector<int>{5});
  CHECK(told(-14, -870) == std::vector<int>{6});
  CHECK(told(1906, 210) == std::vector<int>{7});
  CHECK(told(-14, 210) == std::vector<int>{8});
  CHECK(told(-7, 104.9f).empty());
}

TEST_CASE("a place on the screen: with its room full, the walk still looks into all it has met") {
  // Round 69: the room for a million objects was full with a fifth of them looked into, and the rest never were.
  Game g;
  g.o.place = {-7, -435};
  const std::uint64_t row = g.w.mem.alloc(0x400);
  g.w.mem.put<std::uint64_t>(g.film + 0x100, row);
  std::uint64_t last = 0;
  for (std::uint32_t i = 0; i < 100; ++i) {
    last = g.w.mem.alloc(0x40);
    g.w.mem.put<std::uint64_t>(row + i * 8, last);
    for (std::uint32_t k = 0; k < 4; ++k) g.w.mem.put<std::uint64_t>(last + k * 8, g.w.mem.alloc(0x40));
  }
  Seek whole(g.o);
  whole.mark();
  g.look(whole, 30);
  CHECK(whole.found().places == 0);
  // The last of the hundred holds it, and those before it alone lead to more than there is room for.
  g.w.mem.put<float>(last + 0x30, -7.0f);
  g.w.mem.put<float>(last + 0x34, -435.0f);
  g.o.objects = 260;
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 30);
  CHECK(seek.stage() == 5);
  const lodestar::TurnsFound f = seek.found();
  REQUIRE(f.walked.size() >= 4);
  CHECK(f.walked[3] == 0);  // its room was full
  CHECK(f.walked[1] + f.walked[2] == f.walked[0]);
  CHECK(f.places == 1);
}

TEST_CASE("a place on the screen: sixty-four of what holds it at most, those nearest the root, and none is no fault") {
  Game g;
  g.o.place = {-7, -435};
  Seek none(g.o);
  none.mark();
  g.look(none, 30);
  CHECK(none.stage() == 5);
  CHECK(none.found().places == 0);
  CHECK(File(none.drain()).places.empty());
  const std::uint64_t row = g.w.mem.alloc(0x400);
  g.w.mem.put<std::uint64_t>(g.film + 0x100, row);
  for (std::uint32_t i = 0; i < 70; ++i) {
    const std::uint64_t at = g.w.mem.alloc(0x40);
    g.w.mem.put<std::uint64_t>(row + i * 8, at);
    g.w.mem.put<float>(at + 0x10, -7.0f);
    g.w.mem.put<float>(at + 0x14, -435.0f);
  }
  g.w.mem.put<float>(g.film + 0x20, -7.0f);
  g.w.mem.put<float>(g.film + 0x1C, -435.0f);
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 30);
  CHECK(seek.found().places == 71);
  CHECK(seek.found().places_more == 7);
  const File file(seek.drain());
  CHECK(file.places.size() == 64);
  CHECK(std::any_of(file.places.begin(), file.places.end(), [&](const File::Place& p) { return file.way(p.node) == std::vector<std::uint32_t>{0, Game::kFilm}; }));
}

TEST_CASE("the numbers that turn with the view: a strip is found by them, with the way to it and what holds it") {
  Game g;
  Seek seek(g.o);
  g.look(seek, 40);
  CHECK(seek.stage() == 0);  // it waits for the first press
  CHECK(seek.found().walked.empty());
  seek.mark();
  g.play(seek);
  const lodestar::TurnsFound f = seek.found();
  CHECK(f.stage == 5);
  CHECK(f.again == 0);
  CHECK(f.unread == 0);
  CHECK(f.turned >= 380);
  CHECK_FALSE(f.deepest);
  CHECK_FALSE(f.full);
  REQUIRE(f.walked.size() == 12);
  CHECK(f.walked[3] == Seek::kWhole);
  CHECK(f.walked[0] == 4 + 4);  // the HUD's parts, the three behind it, and a fraction that could be an address here
  CHECK(f.walked[2] == 1);      // which is none
  CHECK(f.by_depth[0] == 4 + 2);
  REQUIRE(f.passes.size() == 24);
  const std::vector<std::byte> bytes = seek.drain();
  CHECK(f.bytes == bytes.size());
  CHECK(seek.drain().empty());
  const File file(bytes);
  CHECK(file.schema == 1);
  CHECK_FALSE(f.by_marks);
  CHECK(file.stirs.empty());
  CHECK(file.marks == 1);
  CHECK(file.stage == 5);
  CHECK(f.followed == file.numbers.size());
  REQUIRE(file.passes.size() == 4);
  CHECK(file.passes[1].heading == 190.0f);

  const std::vector<std::uint32_t> way{0, Game::kFilm, Game::kClip, Game::kStrip};
  const File::Number* strip = file.at(Seek::kF32, 0x20, way);
  REQUIRE(strip != nullptr);
  CHECK(strip->read == std::array<float, 4>{-400, -760, -1120, -404});
  CHECK(strip->at.size() >= 40);
  for (const auto& [heading, v] : strip->at) CHECK(v == doctest::Approx(-4.0f * heading));
  REQUIRE(file.at(Seek::kF64, 0x28, way) != nullptr);
  CHECK(file.at(Seek::kF64, 0x28, way)->read[1] == 2375.0f);
  REQUIRE(file.at(Seek::kI32, 0x30, way) != nullptr);
  CHECK(file.at(Seek::kI32, 0x30, way)->read[2] == 281.0f);
  CHECK(file.at(Seek::kF32, 0x40, way) != nullptr);  // a sine comes back as well: the fit with the heading tells it apart
  CHECK(file.at(Seek::kF32, 0x50, way) == nullptr);  // the clock
  const File::Number* own = file.at(Seek::kF32, Game::kHeading, {0});  // the heading itself, deep in the HUD's own object
  REQUIRE(own != nullptr);
  CHECK(own->read == std::array<float, 4>{100, 190, 280, 101});
  CHECK(own->second == 0);
  // What holds the strip: its place, once, in twentieths.
  const auto& holder = file.still.at(file.ways.at(strip->node).front().first);
  CHECK(holder.at({0x30, Seek::kF32}) == 19200);
  CHECK(holder.at({0x34, Seek::kF32}) == 1085);
  CHECK(holder.at({0x40, Seek::kF64}) == -6250);
}

TEST_CASE("the numbers that turn with the view: what only changed, or did not come back, is let go") {
  Game g;
  const std::uint64_t other = g.w.mem.alloc(0x100);
  g.w.mem.put<std::uint64_t>(g.film + 0x48, other);
  g.w.mem.put<float>(other + 0x10, 5.0f);
  g.w.mem.put<float>(other + 0x18, 5.0f);
  g.w.mem.put<float>(other + 0x20, 5.0f);
  Seek seek(g.o);
  g.play(seek, [&](int part) {
    g.w.mem.put<float>(other + 0x10, 5.0f + static_cast<float>(part));                 // another each time, never back
    g.w.mem.put<float>(other + 0x18, part == 4 ? 5.0f : 9.0f);                         // the same in two directions
    if (part == 3) g.w.mem.put<float>(other + 0x20, 8.0f);                             // not changed in the second
  });
  const File file(seek.drain());
  const std::vector<std::uint32_t> way{0, Game::kFilm, 0x48};
  for (const File::Number& n : file.numbers) CHECK(file.way(n.node) != way);
  CHECK(file.at(Seek::kF32, 0x20, {0, Game::kFilm, Game::kClip, Game::kStrip}) != nullptr);
}

TEST_CASE("the numbers that turn with the view: text gives no number, neither where it turns nor where it stands") {
  Game g;
  const std::string words = "Turn left by the mossy WALL, FACE BAD CAFE DEED FEED";
  const std::u16string wide = u"Turn left by the mossy WALL";
  const auto say = [&](std::uint64_t at, std::size_t from) {
    const std::string part = words.substr(from) + words.substr(0, from);
    g.w.mem.write(at, std::as_bytes(std::span(part)));
  };
  say(g.clip + 0x80, 0);
  g.w.mem.write(g.film + 0x80, std::as_bytes(std::span(wide)));
  Seek seek(g.o);
  g.play(seek);
  const File file(seek.drain());
  const File::Number* strip = file.at(Seek::kF32, 0x20, {0, Game::kFilm, Game::kClip, Game::kStrip});
  REQUIRE(strip != nullptr);
  const std::uint32_t clip = file.ways.at(strip->node).front().first, film = file.ways.at(clip).front().first;
  REQUIRE(file.still.count(clip) == 1);
  for (const auto& [place, v] : file.still.at(clip)) CHECK((place.first < 0x80 || place.first >= 0x80 + words.size()));
  if (file.still.count(film) != 0) {
    for (const auto& [place, v] : file.still.at(film)) CHECK((place.first < 0x80 || place.first >= 0x80 + 2 * wide.size()));
  }
}

TEST_CASE("the numbers that turn with the view: a view that moves begins the pass anew, and a wrong direction is waited out") {
  Game g;
  g.o.look_us = 0;
  std::uint64_t clock = 0;
  g.o.clock = [](void* self) { return *static_cast<std::uint64_t*>(self) += 10; };  // eight reads a look
  g.o.clock_self = &clock;
  for (int i = 0; i < 200; ++i) g.w.mem.put<std::uint64_t>(g.menus + 8u * static_cast<unsigned>(i), g.w.mem.alloc(0x1000));
  Seek seek(g.o);
  seek.mark();
  for (int i = 0; i < 400 && seek.stage() < 1; ++i) {
    if (i % 60 == 59 && i < 200) g.view(g.heading + 1.0f);
    g.look(seek);
  }
  CHECK(seek.stage() == 1);
  CHECK(seek.found().again > 0);
  const float first = g.heading;
  g.view(first + 30.0f);  // not far enough
  g.look(seek, 100);
  CHECK(seek.stage() == 1);
  g.view(first + 90.0f);
  g.look(seek, 100);
  CHECK(seek.stage() == 2);
  g.view(first - 20.0f);  // too near the first
  g.look(seek, 100);
  CHECK(seek.stage() == 2);
  g.view(first + 180.0f);
  g.look(seek, 200);
  CHECK(seek.stage() == 3);
  g.view(first + 25.0f);  // not back yet
  g.look(seek, 100);
  CHECK(seek.stage() == 3);
  g.view(first + 5.0f);
  g.look(seek, 200);
  CHECK(seek.stage() == 4);
  const File file(seek.drain());
  CHECK(file.at(Seek::kF32, 0x20, {0, Game::kFilm, Game::kClip, Game::kStrip}) != nullptr);
}

TEST_CASE("the numbers that turn with the view: an object made anew for each picture is found by its way") {
  Game g;
  Seek seek(g.o);
  std::vector<std::byte> copy(0x100);
  g.play(seek, [&](int) {
    const std::uint64_t anew = g.w.mem.alloc(0x100);
    REQUIRE(g.w.mem.read(g.strip, copy));
    g.w.mem.write(anew, copy);
    g.w.mem.put<std::uint64_t>(g.clip + Game::kStrip, anew);
    g.strip = anew;  // the old one keeps what it read last
  });
  const File file(seek.drain());
  const File::Number* strip = file.at(Seek::kF32, 0x20, {0, Game::kFilm, Game::kClip, Game::kStrip});
  REQUIRE(strip != nullptr);
  CHECK(strip->way);
  CHECK(strip->read == std::array<float, 4>{-400, -760, -1120, -404});
  for (const auto& [heading, v] : strip->at) CHECK(v == doctest::Approx(-4.0f * heading));
}

TEST_CASE("the numbers that turn with the view: the save data's are not entered, the statics' own come last, caps are told") {
  Game g;
  const std::uint64_t save = g.w.mem.get<std::uint64_t>(g.w.at("st_save_data"));
  REQUIRE(save != 0);
  g.w.mem.put<std::uint64_t>(g.film + 0x60, save);
  const std::uint64_t world = g.w.mem.alloc(0x100);
  g.w.mem.put<std::uint64_t>(g.w.at("st_talk_world"), world);
  g.w.mem.put<std::uint64_t>(g.film + 0x68, world);
  // The image's written part: one that holds the statics used here.
  const std::array<std::uint32_t, 3> at{g.rva("st_speech_a"), g.rva("st_speech_b"), g.rva("st_talk_world")};
  const std::uint32_t from = *std::min_element(at.begin(), at.end()) & ~7u;
  g.o.data = {{from, *std::max_element(at.begin(), at.end()) + 8 - from}};
  const auto turn_too = [&](int) {
    g.w.mem.put<float>(save + 0x40, 3.0f * g.heading);
    g.w.mem.put<float>(world + 0x40, 3.0f * g.heading);
  };
  {
    Seek seek(g.o);
    seek.mark();
    turn_too(0);
    g.look(seek, 60);
    for (const float to : {190.0f, 280.0f, 101.0f}) {
      g.view(to);
      turn_too(0);
      g.look(seek, 20);
    }
    CHECK(seek.stage() == 4);
    const lodestar::TurnsFound f = seek.found();
    CHECK(f.statics >= 1);
    CHECK(f.late_left == 0);
    REQUIRE(f.walked.size() == 12);
    CHECK(f.walked[8] >= 1);
    const File file(seek.drain());
    CHECK(file.at(Seek::kF32, 0x40, {0, Game::kFilm, 0x68}) != nullptr);
    for (const File::Number& n : file.numbers) CHECK(file.way(n.node) != std::vector<std::uint32_t>{0, Game::kFilm, 0x60});
  }
  g.o.objects = 16;
  g.view(100);
  for (int i = 0; i < 40; ++i) g.w.mem.put<std::uint64_t>(g.hud + 8u * static_cast<unsigned>(i), g.w.mem.alloc(0x40));
  Seek small(g.o);
  small.mark();
  g.look(small, 60);
  const lodestar::TurnsFound f = small.found();
  REQUIRE(f.walked.size() == 12);
  CHECK(f.walked[0] == 12);
  CHECK(f.walked[3] == Seek::kFull);
  CHECK(f.walked[0] + f.walked[4] + f.walked[8] <= 16);
}

TEST_CASE("the numbers that turn with the view: what lies past the most steps is not entered, and the round says so") {
  Game g;
  std::vector<std::uint64_t> chain{g.hud};  // an object behind each other one, two steps longer than the search goes
  for (std::uint32_t i = 0; i < Seek::kDepth + 2; ++i) {
    const std::uint64_t to = g.w.mem.alloc(0x40);
    g.w.mem.put<std::uint64_t>(chain.back() + (i == 0 ? 0x900 : 0x8), to);
    chain.push_back(to);
  }
  const auto turn_too = [&] {
    for (std::size_t i = 1; i < chain.size(); ++i) g.w.mem.put<float>(chain[i] + 0x20, 3.0f * g.heading);
  };
  Seek seek(g.o);
  seek.mark();
  turn_too();
  g.look(seek, 60);
  for (const float to : {190.0f, 280.0f, 101.0f}) {
    g.view(to);
    turn_too();
    g.look(seek, 20);
  }
  CHECK(seek.stage() == 4);
  const lodestar::TurnsFound f = seek.found();
  CHECK(f.deepest);
  REQUIRE(f.by_depth.size() == Seek::kDepth + 1);
  CHECK(f.by_depth[Seek::kDepth] == 1);  // the chain's last one that is entered
  const File file(seek.drain());
  std::size_t longest = 0;
  for (const File::Number& n : file.numbers) longest = std::max(longest, file.way(n.node).size());
  CHECK(longest == Seek::kDepth + 1);  // the root, and as many steps as there may be
}

TEST_CASE("the numbers that turn with the view: after a loading all of it begins anew, and a world gone is not read on") {
  Game g;
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 60);
  g.view(190);
  g.look(seek, 20);
  CHECK(seek.stage() == 2);
  // The same world made anew: every object stands elsewhere, and the old ones are gone.
  const auto anew = [&] {
    const std::array<std::uint64_t, 4> old{g.hud, g.film, g.clip, g.strip};
    g.hud = g.w.mem.alloc(0x2000);
    g.film = g.w.mem.alloc(0x200);
    g.clip = g.w.mem.alloc(0x100);
    g.strip = g.w.mem.alloc(0x100);
    g.w.mem.put<std::uint64_t>(g.hud + Game::kFilm, g.film);
    g.w.mem.put<std::uint64_t>(g.film + Game::kClip, g.clip);
    g.w.mem.put<std::uint64_t>(g.clip + Game::kStrip, g.strip);
    g.w.mem.put<std::uint64_t>(g.w.at("st_speech_a"), g.hud);
    for (const std::uint64_t at : old) g.w.mem.release(at);
  };
  anew();
  g.view(100);
  g.look(seek, 2);
  CHECK(seek.stage() == 0);
  g.play(seek);
  CHECK(seek.found().again == 1);
  const std::vector<std::byte> bytes = seek.drain();
  const File file(bytes);
  CHECK(file.at(Seek::kF32, 0x20, {0, Game::kFilm, Game::kClip, Game::kStrip}) != nullptr);
  const std::uint64_t changes = seek.found().changes;
  anew();
  g.view(140);
  g.look(seek, 20);
  CHECK(seek.stage() == 5);
  CHECK(seek.found().changes == changes);
}

// The same film, and what the game does with it when its HUD is put away: a bit of a byte beside the clip's strip, how much
// of the clip shows, a small number, a window that is there or not; and the same bit in an object that nothing turns in.
struct Hud : Game {
  std::uint64_t lamp = 0, window = 0;
  Hud() {
    lamp = w.mem.alloc(0x100);
    window = w.mem.alloc(0x100);
    w.mem.put<std::uint64_t>(hud + 0x700, lamp);
    w.mem.put<std::uint8_t>(clip + 0x71, 0x83);
    w.mem.put<std::uint8_t>(lamp + 0x27, 0x90);  // so that the word is no address of the made-up memory
    o.after = {3, {1, 2, 1, 2}};
    shown(true);
  }
  std::uint32_t times = 0;
  void shown(bool on) {
    ++times;
    w.mem.put<std::uint8_t>(clip + 0x70, on ? 0xC3 : 0xC1);
    w.mem.put<float>(clip + 0x74, on ? 1.0f : 0.0f);
    w.mem.put<std::uint32_t>(clip + 0x78, on ? 2 : 5);
    w.mem.put<std::uint64_t>(film + 0x60, on ? window : 0);
    w.mem.put<std::uint8_t>(lamp + 0x22, on ? 0x11 : 0x01);
    // What is another each time, and what stays as it was put away the first time.
    w.mem.put<std::uint32_t>(clip + 0x80, times);
    if (!on) w.mem.put<std::uint32_t>(clip + 0x84, 1);
    // A letter that goes with it, among three others: more than one bit of it is another.
    w.mem.put(clip + 0x88, on ? std::array<char, 4>{'S', 'H', 'O', 'W'} : std::array<char, 4>{'S', 'H', 'O', 'P'});
  }
  void press(Seek& seek, bool on, int looks) {
    shown(on);
    seek.mark();
    look(seek, looks);
  }
};

TEST_CASE("a switch after the view: what goes with it is told over the same objects, with how each went on") {
  Hud g;
  Seek seek(g.o);
  g.play(seek);
  seek.mark();
  g.look(seek, 20);
  CHECK(seek.stage() == 5);
  const std::uint64_t changes = seek.found().changes;
  for (const auto& [on, looks, stage] : {std::tuple(true, 60, 6), std::tuple(false, 20, 7), std::tuple(true, 20, 8), std::tuple(false, 20, 9)}) {
    g.press(seek, on, looks);
    CHECK(seek.stage() == static_cast<std::uint32_t>(stage));
  }
  CHECK_FALSE(seek.found().missed);
  CHECK(seek.found().changes > changes);
  g.shown(true);
  g.look(seek, 3);
  CHECK(seek.stage() == 10);
  g.shown(false);
  g.look(seek, 3);
  const File file(seek.drain());
  CHECK(file.schema == 4);
  CHECK(file.stage == 10);
  CHECK(file.passes.size() == 4);
  const std::vector<std::uint32_t> clip{0, Game::kFilm, Game::kClip}, film{0, Game::kFilm}, lamp{0, 0x700};
  // The view's numbers are told as ever, and followed no further than their own search.
  CHECK(std::any_of(file.turned.begin(), file.turned.end(), [&](const File::Number& n) {
    return n.offset == 0x20 && n.form == Seek::kF32 && file.way(n.node) == std::vector<std::uint32_t>{0, Game::kFilm, Game::kClip, Game::kStrip};
  }));
  REQUIRE(file.numbers.size() == 5);
  const auto went = [&](std::uint8_t form, std::uint32_t offset, const std::vector<std::uint32_t>& path, float on, float away) {
    const File::Number* n = file.at(form, offset, path);
    REQUIRE(n != nullptr);
    CHECK(n->read == std::array<float, 4>{on, away, on, away});
    REQUIRE(n->at.size() == 3);
    CHECK(n->at[0].second == away);
    CHECK(n->at[1].second == on);
    CHECK(n->at[2].second == away);
  };
  went(Seek::kBit, 0x70, clip, 2, -2);
  went(Seek::kF32, 0x74, clip, 1, 0);
  went(Seek::kI32, 0x78, clip, 2, 5);
  went(Seek::kThere, 0x60, film, 1, 0);
  went(Seek::kBit, 0x22, lamp, 5, -5);
  // Of what holds them, the numbers that could be a place.
  const File::Number* bit = file.at(Seek::kBit, 0x70, clip);
  CHECK(file.still.at(bit->node).at({0x30, Seek::kF32}) == 19200);
}

TEST_CASE("a switch after the view: where more goes with it than there is room for, what turned with the view stays") {
  Hud g;
  // A step nearer than the clip, seventy objects full of numbers that go with it, and none that turns.
  std::vector<std::uint64_t> rows;
  for (std::uint32_t i = 0; i < 70; ++i) {
    rows.push_back(g.w.mem.alloc(0x200));
    g.w.mem.put<std::uint64_t>(g.hud + 0x800 + i * 8, rows.back());
  }
  const auto fill = [&](bool on) {
    const std::vector<float> all(0x80, on ? 3.5f : 1.25f);
    for (const std::uint64_t row : rows) g.w.mem.write(row, std::as_bytes(std::span(all)));
  };
  fill(true);
  Seek seek(g.o);
  g.play(seek);
  seek.mark();
  g.look(seek, 20);
  for (const bool on : {true, false, true, false}) {
    fill(on);
    g.press(seek, on, on ? 60 : 20);
  }
  CHECK(seek.stage() == 9);
  CHECK(seek.found().followed == Seek::kMaxFollowed);
  CHECK(seek.found().followed_more >= 70 * 0x80 - Seek::kMaxFollowed);
  const File file(seek.drain());
  CHECK(file.at(Seek::kBit, 0x70, {0, Game::kFilm, Game::kClip}) != nullptr);
  CHECK(file.at(Seek::kF32, 0x74, {0, Game::kFilm, Game::kClip}) != nullptr);
}

TEST_CASE("a switch after the view: an object that moved while the view turned is gone through where it stands now") {
  Hud g;
  Seek seek(g.o);
  std::vector<std::byte> copy(0x100);
  g.play(seek, [&](int part) {
    if (part != 2) return;
    const std::uint64_t anew = g.w.mem.alloc(0x100);
    REQUIRE(g.w.mem.read(g.clip, copy));
    g.w.mem.write(anew, copy);
    g.w.mem.put<std::uint64_t>(g.film + Game::kClip, anew);
    g.w.mem.release(g.clip);
    g.clip = anew;
  });
  seek.mark();
  g.look(seek, 5);
  for (const bool on : {true, false, true, false}) g.press(seek, on, on ? 60 : 20);
  CHECK(seek.stage() == 9);
  const File file(seek.drain());
  CHECK(file.at(Seek::kBit, 0x70, {0, Game::kFilm, Game::kClip}) != nullptr);
}

TEST_CASE("a switch after the view: a press too soon, another world and a view not turned to its end tell nothing") {
  for (const int what : {0, 1, 2}) {
    CAPTURE(what);
    Hud g;
    Seek seek(g.o);
    if (what == 2) {  // the presses go on while the view's search waits for its second direction
      seek.mark();
      g.look(seek, 60);
      seek.mark();
      for (const bool on : {true, false, true, false}) g.press(seek, on, 20);
      CHECK(seek.stage() == 1);
      CHECK_FALSE(seek.found().missed);
      g.view(190);
      g.look(seek, 20);
      CHECK(seek.stage() == 2);  // which goes on by itself
      continue;
    }
    g.play(seek);
    seek.mark();
    g.press(seek, true, 60);
    CHECK(seek.stage() == 6);
    if (what == 0) {
      g.press(seek, false, 2);
      g.press(seek, true, 60);
    } else {
      const std::uint64_t hud = g.w.mem.alloc(0x2000);
      g.w.mem.put<std::uint64_t>(g.w.at("st_speech_a"), hud);
      g.press(seek, false, 20);
    }
    CHECK(seek.stage() == 6);
    CHECK(seek.found().missed);
    CHECK(File(seek.drain()).numbers.empty());
  }
}

TEST_CASE("the marker of a list: it is found by its lines, followed past both ends, and found again when the list opens anew") {
  Menu g;
  Seek seek(g.o);
  g.play(seek);
  // Past the first line it goes round to the last, and on from there.
  for (const int to : {5, 4, 5, 1}) {
    g.mark(to);
    g.look(seek, 3);
  }
  CHECK(seek.stage() == 5);
  // The shop: the window is there and not seen; then the list is back; then it closes, and opens anew elsewhere.
  g.w.mem.put<std::uint8_t>(g.window + 0x51, 0);
  g.w.mem.put<float>(g.window + 0x54, 0.0f);
  g.look(seek, 5);
  g.w.mem.put<std::uint8_t>(g.window + 0x51, 1);
  g.w.mem.put<float>(g.window + 0x54, 1.0f);
  g.look(seek, 5);
  g.close();
  g.look(seek, 5);
  g.open();
  g.look(seek, 5);
  g.mark(2);
  g.look(seek, 5);
  g.w.mem.put<std::uint32_t>(g.control + 0x40, 0xFFFF'FFFF);  // no line at all
  g.look(seek, 5);

  const lodestar::TurnsFound f = seek.found();
  CHECK(f.by_marks);
  CHECK_FALSE(f.missed);
  CHECK(f.stirs > 0);
  CHECK(f.cut == 0);
  const File file(seek.drain());
  CHECK(file.schema == 2);
  REQUIRE(file.passes.size() == 4);
  CHECK(file.passes[2].heading == 3.0f);
  const std::vector<std::uint32_t> control{0, Menu::kWindow, Menu::kControl}, rows{0, Menu::kWindow, Menu::kControl, Menu::kRows};
  const auto told = [](const File::Number& n) {
    std::vector<float> v;
    for (const auto& [line, one] : n.at) v.push_back(one);
    return v;
  };
  const float gone = Seek::kGone;
  const File::Number* index = file.at(Seek::kI32, 0x40, control);
  REQUIRE(index != nullptr);
  CHECK(index->read == std::array<float, 4>{0, 1, 2, 0});
  CHECK(told(*index) == std::vector<float>{0, 4, 3, 4, 0, gone, 0, 1, -1});
  const File::Number* place = file.at(Seek::kF32, 0x48, control);
  REQUIRE(place != nullptr);
  CHECK(place->read == std::array<float, 4>{312, 348.5f, 385, 312});
  const File::Number* marked = file.at(Seek::kPointer, Menu::kMarked, control);
  REQUIRE(marked != nullptr);
  CHECK(marked->read == std::array<float, 4>{0, 64, 128, 0});  // how far it moved, and never where it stands
  CHECK(told(*marked)[1] == 256);
  const File::Number* first = file.at(Seek::kU8, 0x12, rows);  // the first entry's own: on, off, off, on
  REQUIRE(first != nullptr);
  CHECK(first->read == std::array<float, 4>{1, 0, 0, 1});
  CHECK(file.at(Seek::kF32, 0x18, rows) != nullptr);
  CHECK(file.at(Seek::kF32, 0x60, control) == nullptr);  // the clock
  CHECK(file.at(Seek::kPointer, 0x70, control) == nullptr);
  CHECK(file.at(Seek::kI32, 0x78, control) == nullptr);

  // Of the window: that it was not seen for a while, that it went and came back.
  const std::uint32_t window = file.ways.at(index->node).front().first;
  std::vector<File::Stir> seen, share, went;
  for (const File::Stir& one : file.stirs.at(window)) {
    if (one.kind == Seek::kNone) went.push_back(one);
    else if (one.offset == 0x50) seen.push_back(one);
    else if (one.offset == 0x54) share.push_back(one);
  }
  CHECK(seen == std::vector<File::Stir>{{0x50, Seek::kBytes, 0x100}, {0x50, Seek::kBytes, 0}, {0x50, Seek::kBytes, 0x100}});
  CHECK(share == std::vector<File::Stir>{{0x54, Seek::kShare, 0x3F80'0000}, {0x54, Seek::kBytes, 0}, {0x54, Seek::kShare, 0x3F80'0000}});
  CHECK(went.size() == 1);
}

TEST_CASE("the marker of a list: how many entries it holds, as it is first seen and as it opens anew") {
  Menu g;
  // The control keeps the number of its entries, their bytes from the first to the end, and what is no number of any:
  // two short texts side by side in either kind, two words that lead nowhere, a pair too far apart, and one that goes down.
  // Something does stand where the texts would lead, taken for pointers: they are refused as texts, not as leading nowhere.
  g.w.mem.map(0x0000'0063'00E9'0068, std::vector<std::byte>(0x40));
  g.w.mem.map(0x0000'6665'6463'6268, std::vector<std::byte>(0x40));
  const auto keep = [&](std::uint32_t entries) {
    g.w.mem.put<float>(g.control + 0x50, 1.0f);  // the two together look like a pointer, and lead nowhere
    g.w.mem.put<std::uint32_t>(g.control + 0x54, entries);
    g.w.mem.put<std::uint64_t>(g.control + 0x88, g.rows);
    g.w.mem.put<std::uint64_t>(g.control + 0x90, g.rows + Menu::kRow * entries);
    g.w.mem.put<std::uint64_t>(g.control + 0xA0, 0x0000'0063'00E9'0068);  // two of three letters, one with an accent, two bytes each
    g.w.mem.put<std::uint64_t>(g.control + 0xA8, 0x0000'0063'00E9'0070);
    g.w.mem.put<std::uint64_t>(g.control + 0xB0, 0x0000'6665'6463'6268);  // the like, one byte a letter
    g.w.mem.put<std::uint64_t>(g.control + 0xB8, 0x0000'6665'6463'6270);
    g.w.mem.put<std::uint64_t>(g.control + 0xC8, 0x0000'0123'4567'8900);  // nothing is there
    g.w.mem.put<std::uint64_t>(g.control + 0xD0, 0x0000'0123'4567'8940);
    g.w.mem.put<std::uint64_t>(g.control + 0xE0, g.rows);
    g.w.mem.put<std::uint64_t>(g.control + 0xE8, g.rows + Seek::kMostBetween + 8);
    g.w.mem.put<std::uint64_t>(g.control + 0xF0, g.rows);
  };
  Seek seek(g.o);
  g.play(seek, [&] { keep(Menu::kEntries); });
  g.close();
  g.look(seek, 5);
  g.open();
  keep(3);
  g.look(seek, 5);
  const File file(seek.drain());
  const File::Number* index = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl});
  REQUIRE(index != nullptr);
  const auto& told = file.stands.at(index->node);
  REQUIRE(told.size() == 2);
  // (0x78: the fixture's own number.) Of its many pointers no half is told, though the upper one is a small number here.
  CHECK(told[0] == std::vector<File::Stir>{{0x54, Seek::kFour, 5}, {0x78, Seek::kFour, 3}, {0x88, Seek::kBetween, 0x140}});
  CHECK(told[1] == std::vector<File::Stir>{{0x54, Seek::kFour, 3}, {0x78, Seek::kFour, 3}, {0x88, Seek::kBetween, 0xC0}});
}

TEST_CASE("the marker of a list: no letter that goes with the lines is told, in either kind of text") {
  Menu g;
  Seek seek(g.o);
  g.play(seek);
  for (const int to : {4, 5, 1}) {
    g.mark(to);
    g.look(seek, 3);
  }
  const File file(seek.drain());
  const std::vector<std::uint32_t> window{0, Menu::kWindow};
  for (const File::Number& n : file.numbers) CHECK(file.way(n.node) != window);
  const File::Number* index = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl});
  REQUIRE(index != nullptr);
  const auto it = file.stirs.find(file.ways.at(index->node).front().first);
  if (it != file.stirs.end()) {
    for (const File::Stir& one : it->second) CHECK((one.offset < 0x80 || one.kind == Seek::kOther));
  }
  for (const auto& told : file.stands.at(file.ways.at(index->node).front().first)) {
    for (const File::Stir& one : told) CHECK(one.offset < 0x80);
  }
}

TEST_CASE("the marker of a list: each entry's own number, and nothing that only looks like one") {
  Menu g;
  g.o.keys = true;
  constexpr std::array<std::uint32_t, 5> kShopRows{4'100'525, 4'100'526, 4'100'527, 4'100'530, 4'100'540};
  // Where the rows stand: among the process's other objects, and by themselves. Both lower halves would do as numbers.
  const std::uint64_t entries = 0x0000'7FF4'0112'3450, far = 0x0000'7FF9'0112'3450;
  for (const std::uint64_t at : {entries, far}) g.w.mem.map(at, std::vector<std::byte>(0x200));
  constexpr std::array<std::uint32_t, 5> kThings{0x4000'06A4, 50'000'000, 0x4000'2070, 0x2000'03E8, 1'000'000};
  // What goes with the lines as well and is none: two letters of two bytes, here of two alphabets; four letters, and two
  // with the text's end; a fraction; the lower half of an address; a number too great for any thing; a small one.
  const auto lit = [&](int to) {
    g.mark(to);
    const auto n = static_cast<std::uint32_t>(to - 1);
    g.w.mem.put<std::uint32_t>(g.control + 0x80, kShopRows[n]);
    g.w.mem.put<std::uint32_t>(g.control + 0x84, kThings[n]);
    g.w.mem.put<std::uint32_t>(g.control + 0x88, 0x0061'0041 + 3 * n * n);
    g.w.mem.put<std::uint32_t>(g.control + 0x8C, 0x0430'0410 + 3 * n * n);
    g.w.mem.put<std::uint32_t>(g.control + 0x90, 0x2061'6263 + 5 * n * n);
    g.w.mem.put<std::uint32_t>(g.control + 0x94, 0x0000'6263 + 5 * n * n);
    g.w.mem.put<float>(g.control + 0x98, 100.0f + 7.0f * static_cast<float>(n * n));
    g.w.mem.put<std::uint64_t>(g.control + 0xA0, 0x0000'7FF6'1200'0000 + std::uint64_t{0x1230} * n * n);
    g.w.mem.put<std::uint64_t>(g.control + 0xB8, entries + std::uint64_t{52} * n);  // to the lit good's row, which no eight divides
    g.w.mem.put<std::uint64_t>(g.control + 0xC0, far + 4 + std::uint64_t{56} * n);  // to one far from all others, between two eights
    g.w.mem.put<std::uint64_t>(g.control + 0xC8, entries + 0x0010'0000 + std::uint64_t{52} * n * n);  // near them, and nothing is there
    g.w.mem.put<std::uint32_t>(g.control + 0xA8, 0x8000'1000 + 3 * n * n);
    g.w.mem.put<std::uint32_t>(g.control + 0xAC, 200 + 3 * n * n);
    g.w.mem.put<std::uint32_t>(g.control + 0xB0, n == 1 ? 4'100'600 : 4'100'700);  // the same on two of the lines
  };
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 5);
  g.open();
  for (const std::uint8_t to : g.o.marker.at) {
    lit(to);
    g.look(seek, 3);
    seek.mark();
    g.look(seek, to == 1 && seek.stage() == 0 ? 60 : 20);
  }
  REQUIRE(seek.stage() == 4);
  for (const int to : {2, 4, 5, 1}) {
    lit(to);
    g.look(seek, 3);
  }
  g.w.mem.put<std::uint32_t>(g.control + 0x80, 0xFFFF'FFFF);  // nothing is lit
  g.w.mem.put<std::uint32_t>(g.control + 0x84, 0);
  g.look(seek, 3);
  const File file(seek.drain());
  CHECK(file.schema == 5);
  const std::vector<std::uint32_t> control{0, Menu::kWindow, Menu::kControl};
  const auto told = [&](const File::Number& n) {
    std::vector<std::int64_t> v;
    for (const float one : n.read) v.push_back(one > 0 ? file.keys.at(static_cast<std::size_t>(one) - 1) : static_cast<std::int64_t>(one));
    for (const auto& [line, one] : n.at) v.push_back(one > 0 ? file.keys.at(static_cast<std::size_t>(one) - 1) : static_cast<std::int64_t>(one));
    return v;
  };
  std::vector<std::uint32_t> places;
  for (const File::Number& n : file.numbers) {
    if (n.form == Seek::kKey) places.push_back(n.offset);
  }
  CHECK(places == std::vector<std::uint32_t>{0x80, 0x84});
  const File::Number* row = file.at(Seek::kKey, 0x80, control);
  const File::Number* thing = file.at(Seek::kKey, 0x84, control);
  REQUIRE(row != nullptr);
  REQUIRE(thing != nullptr);
  const auto r = [&](std::size_t i) { return std::int64_t{kShopRows[i]}; };
  const auto k = [&](std::size_t i) { return std::int64_t{kThings[i]}; };
  CHECK(told(*row) == std::vector<std::int64_t>{r(0), r(1), r(2), r(0), r(0), r(1), r(3), r(4), r(0), -1});
  CHECK(told(*thing) == std::vector<std::int64_t>{k(0), k(1), k(2), k(0), k(0), k(1), k(3), k(4), k(0), 0});
  CHECK(file.keys.size() == 10);  // each once
  CHECK(file.keys_more == 0);
  CHECK(file.at(Seek::kI32, 0x40, control) != nullptr);  // and the line as before
}

TEST_CASE("the marker of a list: an entry's own number behind the pointer that goes along, and no more places than there is room for") {
  Menu g;
  g.o.keys = true;
  // Each entry an object of its own, with its number; and a great table that holds another number for each line in every word.
  std::array<std::uint64_t, 3> entries{};
  for (std::size_t i = 0; i < entries.size(); ++i) {
    entries[i] = g.w.mem.alloc(0x80);
    g.w.mem.put<std::uint32_t>(entries[i] + 0x24, static_cast<std::uint32_t>(4'100'525 + i));
  }
  const std::uint64_t table = g.w.mem.alloc(0x800);
  const auto lit = [&](int to) {
    g.mark(to);
    const auto n = static_cast<std::uint32_t>(to - 1);
    g.w.mem.put<std::uint64_t>(g.control + 0xC0, entries[n]);
    g.w.mem.put<std::uint64_t>(g.control + 0xC8, table);
    for (std::uint32_t w = 0; w < 0x800; w += 4) g.w.mem.put<std::uint32_t>(table + w, 1'900'000 + w + 100'003 * n);
  };
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 5);
  g.open();
  for (const std::uint8_t to : g.o.marker.at) {
    lit(to);
    g.look(seek, 3);
    seek.mark();
    g.look(seek, seek.stage() == 0 ? 60 : 20);
  }
  REQUIRE(seek.stage() == 4);
  const File file(seek.drain());
  const File::Number* own = file.at(Seek::kKey, 0x24, {0, Menu::kWindow, Menu::kControl, 0xC0});
  REQUIRE(own != nullptr);
  CHECK(own->way);
  CHECK(file.keys.at(static_cast<std::size_t>(own->read[2]) - 1) == 4'100'527);
  CHECK(std::count_if(file.numbers.begin(), file.numbers.end(), [](const File::Number& n) { return n.form == Seek::kKey; }) == Seek::kMaxKeysOne + 1);
  CHECK(file.keys_more == 512 - Seek::kMaxKeysOne);
  CHECK(file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl}) != nullptr);
}

TEST_CASE("the marker of a list: two letters may be an entry's number where another line has a plain one beside them") {
  Menu g;
  g.o.keys = true;
  constexpr std::array<std::uint32_t, 3> kBeside{1700, 0x3A5C, 0x4F21}, kAlone{0x3A5C, 0x4F21, 0x6162},
      kGreat{50'000'000, 0x3A5C, 0x4F21}, kFour{1700, 0x3A5C, 0x6162'6364};
  const auto lit = [&](int to) {
    g.mark(to);
    const auto n = static_cast<std::size_t>(to - 1);
    g.w.mem.put<std::uint32_t>(g.control + 0x80, kBeside.at(n));
    g.w.mem.put<std::uint32_t>(g.control + 0x84, kAlone.at(n));
    g.w.mem.put<std::uint32_t>(g.control + 0x88, kGreat.at(n));
    g.w.mem.put<std::uint32_t>(g.control + 0x8C, kFour.at(n));
  };
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 5);
  g.open();
  for (const std::uint8_t to : g.o.marker.at) {
    lit(to);
    g.look(seek, 3);
    seek.mark();
    g.look(seek, seek.stage() == 0 ? 60 : 20);
  }
  REQUIRE(seek.stage() == 4);
  lit(2);
  g.look(seek, 3);
  const File file(seek.drain());
  const File::Number* one = file.at(Seek::kKey, 0x80, {0, Menu::kWindow, Menu::kControl});
  REQUIRE(one != nullptr);
  CHECK(one->read == std::array<float, 4>{1, 2, 3, 1});
  CHECK(one->at.back().second == 2);  // the letters' own later too
  CHECK(file.keys == std::vector<std::uint32_t>{1700, 0x3A5C, 0x4F21});
  CHECK(std::ranges::count_if(file.numbers, [](const File::Number& n) { return n.form == Seek::kKey; }) == 1);
}

TEST_CASE("the marker of a list: the walk may begin at one window, which then has the room before all else") {
  Menu g;
  // Behind the menus' object, ahead of the window's own pointer, a crowd that fills the room.
  const std::uint64_t crowd = g.w.mem.alloc(0x800);
  for (std::uint32_t w = 0; w < 0x800; w += 8) g.w.mem.put<std::uint64_t>(crowd + w, g.w.mem.alloc(0x40));
  g.w.mem.put<std::uint64_t>(g.menus + 0x20, crowd);
  g.o.objects = 64;
  for (const bool way : {false, true}) {
    CAPTURE(way);
    Seek::Options o = g.o;
    if (way) {
      o.way = {Menu::kWindow};
      o.way_n = 1;
    }
    Seek seek(o);
    seek.mark();
    g.look(seek, 5);
    seek.mark();  // the press came, and the window is late
    g.look(seek, 60);
    CHECK(seek.stage() == (way ? 0 : 1));
    if (!way) continue;
    CHECK(seek.found().walked.empty());
    g.open();
    g.look(seek, 60);
    CHECK(seek.stage() == 1);
    REQUIRE(seek.found().walked.size() >= 4);
    CHECK(seek.found().walked[0] < 10);  // the menus' object and the window's own
    CHECK(seek.found().walked[3] != Seek::kFull);
    for (const int to : {2, 3, 1}) {
      g.mark(to);
      g.look(seek, 3);
      seek.mark();
      g.look(seek, 20);
    }
    CHECK(seek.stage() == 4);
    g.close();
    g.look(seek, 3);
    g.open();
    g.mark(4);
    g.look(seek, 3);
    const File file(seek.drain());
    const File::Number* index = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl});
    REQUIRE(index != nullptr);
    CHECK(index->read == std::array<float, 4>{0, 1, 2, 0});
    CHECK(index->at.back().second == 3);  // found by its way in the window that opened anew
    for (const auto& [node, of] : file.ways) CHECK((file.base(node) + of.front().second * 8 != 0x20 || of.front().first != 0));
  }
}

TEST_CASE("the marker of a list: the walk may begin at what two pointers of the menus lead to, and goes with them") {
  constexpr std::uint32_t kTop = 0x8E0, kHolder = 0x9F0, kSpin = 0xE8, kNumber = 0x40;  // (in the root's second part)
  Menu g;
  // Ahead of both a crowd that fills the room, as in rounds 73 to 76.
  const std::uint64_t crowd = g.w.mem.alloc(0x800);
  for (std::uint32_t w = 0; w < 0x800; w += 8) g.w.mem.put<std::uint64_t>(crowd + w, g.w.mem.alloc(0x40));
  g.w.mem.put<std::uint64_t>(g.menus + 0x20, crowd);
  const std::array<std::uint64_t, 2> page{g.w.mem.alloc(0x100), g.w.mem.alloc(0x100)};
  const auto point = [&](std::uint64_t top, std::uint64_t holder) {
    g.w.mem.put<std::uint64_t>(g.menus + kTop, top);
    g.w.mem.put<std::uint64_t>(g.menus + kHolder, holder);
  };
  std::uint64_t spin = 0;
  const auto box = [&](std::int32_t number) {
    const std::uint64_t top = g.w.mem.alloc(0x100), holder = g.w.mem.alloc(0x200);
    spin = g.w.mem.alloc(0x80);
    g.w.mem.put<std::uint64_t>(holder + kSpin, spin);
    g.w.mem.put(spin + kNumber - 4, std::array<std::int32_t, 4>{14, number, 1, 10});
    point(top, holder);
  };
  g.o.objects = 64;
  for (const auto& [tops, one] : {std::pair(false, false), std::pair(true, false), std::pair(true, true)}) {
    CAPTURE(tops);
    CAPTURE(one);  // the first leads nowhere as the walk begins
    Seek::Options o = g.o;
    if (tops) {
      o.tops = {kTop, kHolder};
      o.tops_n = 2;
    }
    point(0, 0);
    Seek seek(o);
    seek.mark();
    g.look(seek, 5);
    seek.mark();  // the press came, and neither leads anywhere yet
    g.look(seek, 60);
    CHECK(seek.stage() == (tops ? 0 : 1));
    if (tops) CHECK(seek.found().walked.empty());
    box(1);
    if (one) g.w.mem.put<std::uint64_t>(g.menus + kTop, 0);
    g.look(seek, 60);
    CHECK(seek.stage() == 1);
    if (tops) {
      REQUIRE(seek.found().walked.size() >= 4);
      CHECK(seek.found().walked[0] == (one ? 4 : 5));  // the menus' second part, the two, the number's own, and two numbers
      CHECK(seek.found().walked[3] != Seek::kFull);
    }
    for (const int to : {2, 3, 1}) {
      g.w.mem.put<std::int32_t>(spin + kNumber, to);
      g.look(seek, 3);
      seek.mark();
      g.look(seek, 20);
    }
    if (tops) CHECK(seek.stage() == 4);
    point(page[0], page[1]);  // the box is gone: the page's own again
    g.look(seek, 3);
    box(4);
    g.look(seek, 3);
    const File file(seek.drain());
    const File::Number* number = file.at(Seek::kI32, kNumber, {0, kHolder, kSpin});
    if (!tops) {
      CHECK(number == nullptr);  // the crowd had the room
      continue;
    }
    REQUIRE(number != nullptr);
    CHECK(number->read == std::array<float, 4>{1, 2, 3, 1});
    CHECK(number->at.back().second == 4);  // found by its way in the box that opened anew
    CHECK(std::ranges::any_of(number->at, [](const auto& told) { return told.second == Seek::kGone; }));  // and gone between
  }
}

TEST_CASE("the marker of a list: what lies behind the one window has all the room there is") {
  for (const bool top : {false, true}) {  // (by its way, or as the control on top)
    CAPTURE(top);
    Menu g;
    g.o.objects = 64;
    (top ? g.o.tops[0] : g.o.way[0]) = Menu::kWindow;
    (top ? g.o.tops_n : g.o.way_n) = 1;
    Seek seek(g.o);
    seek.mark();
    g.look(seek, 5);
    g.open();
    for (std::uint32_t w = 0; w < 6; ++w) {  // six with eight behind each: the entries come after three quarters of the room
      const std::uint64_t one = g.w.mem.alloc(0x40);
      g.w.mem.put<std::uint64_t>(g.window + 8 * w, one);
      for (std::uint32_t k = 0; k < 8; ++k) g.w.mem.put<std::uint64_t>(one + 8 * k, g.w.mem.alloc(0x40));
    }
    g.look(seek, 3);
    seek.mark();
    g.look(seek, 60);
    CHECK(seek.stage() == 1);
    REQUIRE(seek.found().walked.size() >= 4);
    CHECK(seek.found().walked[0] > 2 + 6 + 48);
    CHECK(seek.found().walked[3] != Seek::kFull);
  }
}

TEST_CASE("the marker of a list: words on the way have half of the file's room, and the numbers go on to the end") {
  Menu g;
  g.o.bytes = 6000;
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 5);
  g.open();
  for (const int to : {1, 2, 3, 1}) {
    g.mark(to);
    g.look(seek, 3);
    seek.mark();
    g.look(seek, 60);
  }
  REQUIRE(seek.stage() >= 4);
  // Sixteen words of the window that go at every look: each is told two hundred times at most, which would be the file.
  for (std::uint32_t i = 0; i < 150; ++i) {
    for (std::uint32_t k = 0; k < 16; ++k) g.w.mem.put<std::uint32_t>(g.window + 0x100 + 4 * k, 1 + i % 2);
    g.look(seek, 1);
  }
  g.mark(3);
  g.look(seek, 3);
  const lodestar::TurnsFound f = seek.found();
  CHECK_FALSE(f.full);
  const File file(seek.drain());
  CHECK(file.stirs_over == 1);
  CHECK(!file.stirs.empty());
  const File::Number* number = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl});
  REQUIRE(number != nullptr);
  CHECK(number->at.back().second == 2);
}

// A shop's page: each good an entry of its own that stands still, with its row's number and its thing's.
struct Shop : Menu {
  static constexpr std::uint32_t kFirst = 4'100'525, kList = 0x50;
  std::vector<Seek::Row> table;  // ours, and two others': one with a few of the same things, one with its own
  std::uint64_t list = 0;
  static std::uint32_t thing(std::uint32_t i) { return i % 3 == 0 ? 0x4000'0600 + 50 * i : i % 3 == 1 ? 1'000'000 + 10'000 * i : 0x1000'2710 + 100 * i; }
  Shop() {
    o.keys = o.shops = true;
    o.way = {kWindow};
    o.way_n = 1;
    for (std::uint32_t i = 0; i < 12; ++i) table.push_back({kFirst + i, thing(i)});
    for (std::uint32_t i = 0; i < 12; ++i) table.push_back({kFirst + 200 + i, i < 3 ? thing(i) : 0x4000'4000 + i});
    for (std::uint32_t i = 0; i < 12; ++i) table.push_back({kFirst + 400 + i, 0x4000'5000 + i});
  }
  // Nine goods; the table has twelve, and the rest are not offered yet.
  void fill(std::uint32_t from = 0, std::uint32_t n = 9) {
    list = w.mem.alloc(0x200);
    w.mem.put<std::uint64_t>(control + kList, list);
    for (std::uint32_t i = 0; i < n; ++i) {
      w.mem.put<std::uint32_t>(list + 0x20 * i, table[from + i].row);
      w.mem.put<std::uint32_t>(list + 0x20 * i + 4, 1);
      w.mem.put<std::uint32_t>(list + 0x20 * i + 0x10, table[from + i].thing);
      w.mem.put<std::uint32_t>(list + 0x20 * i + 0x14, 40 + i);  // a price
    }
  }
  // `lit`: after each press. `wait`: ten looks after the first of them, and once more when its copies are made.
  void run(Seek& seek, const std::function<void(int)>& lit = {}, const std::function<void(bool)>& wait = {}) {
    seek.mark();
    look(seek, 5);
    open();
    fill();
    for (const std::uint8_t to : o.marker.at) {
      mark(to);
      if (lit) lit(to);
      look(seek, 3);
      seek.mark();
      const bool copies = seek.stage() == 0;
      if (copies && wait) {
        look(seek, 10);
        wait(true);
      }
      look(seek, copies ? 60 : 20);
      if (copies && wait) wait(false);
    }
  }
};

TEST_CASE("the marker of a shop: the goods' own numbers that stand still, by the merchant's rows and the things they sell") {
  Shop g;
  // What is no good's: a number of the process's addresses whose lower half is a row's; one that stood still and is
  // another at the end; one that stirred while the page stood still; a row of somebody else's shop; and all the rows of
  // one in an object that the image itself points to as well, which is not the window's.
  const std::uint64_t world = g.w.mem.alloc(0x100);
  g.w.mem.put<std::uint64_t>(g.w.at("st_talk_world"), world);
  for (std::uint32_t i = 0; i < 12; ++i) g.w.mem.put<std::uint32_t>(world + 8 * i, Shop::kFirst + 400 + i);
  const std::uint32_t from = std::min(g.rva("st_speech_b"), g.rva("st_talk_world")) & ~7u;
  g.o.data = {{from, std::max(g.rva("st_speech_b"), g.rva("st_talk_world")) + 8 - from}};
  int pressed = 0;
  const auto stir = [&](bool first) { g.w.mem.put<std::uint32_t>(g.control + 0xC0, Shop::kFirst + (first ? 7 : 6)); };
  const auto lit = [&](int to) {
    if (++pressed == 1) stir(false);
    g.w.mem.put<std::uint64_t>(g.control + 0xC8, world);
    g.w.mem.put<std::uint64_t>(g.control + 0x90, 0x0000'7FF6'0000'0000ull + Shop::kFirst + 3);
    g.w.mem.put<std::uint64_t>(g.control + 0x98, (g.control & ~std::uint64_t{0xFFFF'FFFF}) + Shop::kFirst + 4);
    g.w.mem.put<std::uint64_t>(g.control + 0xB8, g.w.base + 0x600);  // and one of the image's own: the first thing's
    g.w.mem.put<std::uint32_t>(g.control + 0xA0, pressed < 4 ? Shop::kFirst + 5 : 0);
    g.w.mem.put<std::uint32_t>(g.control + 0xA8, Shop::kFirst + 411);
    g.w.mem.put<std::uint32_t>(g.control + 0xB0, Shop::kFirst + static_cast<std::uint32_t>(to) - 1);  // the lit one's
  };
  Seek seek(g.o);
  CHECK(seek.wants_rows());
  // The table is read meanwhile: the first copy waits for it.
  const auto wait = [&](bool first) {
    if (!first) return stir(false);
    CHECK(seek.wants_rows());
    seek.rows(g.table);
    CHECK_FALSE(seek.wants_rows());
    g.look(seek, 8);
    stir(true);
  };
  g.run(seek, lit, wait);
  REQUIRE(seek.stage() == 4);
  REQUIRE(seek.found().walked.size() == 12);
  CHECK(seek.found().walked[8] >= 1);
  g.look(seek, 3);
  const File file(seek.drain());
  CHECK(file.schema == 6);
  REQUIRE(file.shops.size() == 1);
  CHECK(file.shops[0].first == Shop::kFirst);
  CHECK(file.shops[0].last == Shop::kFirst + 8);
  CHECK(file.shops[0].met == 9);
  CHECK(file.shops[0].beside == 3);  // the things that the second sells too
  CHECK(file.shops[0].rows == 36);
  const auto told = [&](float one) { return one > 0 ? file.keys.at(static_cast<std::size_t>(one) - 1) : 0u; };
  const std::vector<std::uint32_t> list{0, Menu::kWindow, Menu::kControl, Shop::kList}, control{0, Menu::kWindow, Menu::kControl};
  for (std::uint32_t i = 0; i < 9; ++i) {
    CAPTURE(i);
    const File::Number* row = file.at(Seek::kKey, 0x20 * i, list);
    const File::Number* thing = file.at(Seek::kKey, 0x20 * i + 0x10, list);
    REQUIRE(row != nullptr);
    REQUIRE(thing != nullptr);
    for (const float one : row->read) CHECK(told(one) == Shop::kFirst + i);
    for (const float one : thing->read) CHECK(told(one) == Shop::thing(i));
  }
  const File::Number* lit_row = file.at(Seek::kKey, 0xB0, control);
  REQUIRE(lit_row != nullptr);
  CHECK(told(lit_row->read[1]) == Shop::kFirst + 1);
  CHECK(std::ranges::count_if(file.numbers, [](const File::Number& n) { return n.form == Seek::kKey; }) == 19);
}

TEST_CASE("the marker of a shop: no merchant is told from a few rows, from two alike or without the table, and the search goes on") {
  for (const int how : {0, 1, 2, 3}) {
    CAPTURE(how);
    Shop g;
    Seek seek(g.o);
    if (how < 2) seek.rows(g.table);
    if (how == 2) seek.rows({});
    seek.mark();
    g.look(seek, 5);
    g.open();
    if (how == 0) g.fill(5, 3);
    else g.fill(0, 12);
    if (how == 1) {  // as many of another's
      const std::uint64_t other = g.w.mem.alloc(0x40);
      for (std::uint32_t i = 0; i < 12; ++i) g.w.mem.put<std::uint32_t>(other + 4 * i, Shop::kFirst + 400 + i);
      g.w.mem.put<std::uint64_t>(g.control + 0x58, other);
    }
    for (const std::uint8_t to : g.o.marker.at) {
      g.mark(to);
      g.look(seek, 3);
      seek.mark();
      g.look(seek, seek.stage() == 0 ? how == 3 ? 160 : 60 : 20);  // (without an answer the first copy waits ten seconds)
    }
    CHECK(seek.stage() == 4);
    const File file(seek.drain());
    REQUIRE(file.shops.size() == 1);
    CHECK(file.shops[0].first == 0);
    CHECK(file.shops[0].last == 0);
    CHECK(file.shops[0].met == (how == 0 ? 3 : how == 1 ? 12 : 0));
    CHECK(file.shops[0].beside == (how == 1 ? 12 : 0));
    CHECK(file.shops[0].rows == (how < 2 ? 36 : 0));
    CHECK(std::ranges::none_of(file.numbers, [](const File::Number& n) { return n.form == Seek::kKey; }));
    CHECK(file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl}) != nullptr);
  }
}

TEST_CASE("the marker of a shop: rows by small numbers, a page made anew at each press, and a crowd of the same numbers") {
  const auto told = [](const File& file, const std::vector<std::uint32_t>& way) {
    std::size_t n = 0;
    for (const File::Number& one : file.numbers) n += one.form == Seek::kKey && file.way(one.node) == way ? 1 : 0;
    return n;
  };
  const std::vector<std::uint32_t> list{0, Menu::kWindow, Menu::kControl, Shop::kList};
  {  // numbers that would read as two letters, were they not rows of his
    Shop g;
    for (Seek::Row& one : g.table) one.row -= Shop::kFirst - 0x4141;
    Seek seek(g.o);
    seek.rows(g.table);
    g.run(seek);
    const File file(seek.drain());
    REQUIRE(file.shops.size() == 1);
    CHECK(file.shops[0].first == 0x4141);
    REQUIRE(file.at(Seek::kKey, 0x20, list) != nullptr);
    for (const float one : file.at(Seek::kKey, 0x20, list)->read) {
      REQUIRE(one > 0);
      CHECK(file.keys.at(static_cast<std::size_t>(one) - 1) == 0x4142);
    }
    CHECK(told(file, list) == 18);
  }
  {  // the same goods in another place after each press, the last one too
    Shop g;
    Seek seek(g.o);
    seek.rows(g.table);
    int pressed = 0;
    g.run(seek, [&](int) {
      if (++pressed == 1) return;
      for (std::uint32_t at = 0; at < 0x200; at += 4) g.w.mem.put<std::uint32_t>(g.list + at, 0);
      g.fill();
    });
    CHECK(told(File(seek.drain()), list) == 18);
  }
  {  // an object nearer the window that is full of them: it has its share and no more, and a look its share of reads
    Shop g;
    Seek seek(g.o);
    seek.rows(g.table);
    const std::uint64_t crowd = g.w.mem.alloc(0x800);
    for (std::uint32_t i = 0; i < 0x200; ++i) g.w.mem.put<std::uint32_t>(crowd + 4 * i, Shop::kFirst + i % 9);
    int pressed = 0;
    g.run(seek, [&](int) {
      if (++pressed == 1) g.w.mem.put<std::uint64_t>(g.window + 0x8, crowd);
    });
    const File file(seek.drain());
    CHECK(told(file, {0, Menu::kWindow, 0x8}) == Seek::kMaxStillOne);
    CHECK(told(file, list) == 18);
  }
  {  // and with a clock no look goes through all of them at once
    Shop g;
    const std::uint64_t crowd = g.w.mem.alloc(0x800);
    for (std::uint32_t i = 0; i < 0x200; ++i) g.w.mem.put<std::uint32_t>(crowd + 4 * i, Shop::kFirst + i % 9);
    std::uint64_t clock = 0;
    g.o.look_us = 0;
    g.o.clock = [](void* self) { return *static_cast<std::uint64_t*>(self) += 10; };  // eight reads a look
    g.o.clock_self = &clock;
    Seek seek(g.o);
    seek.rows(g.table);
    seek.mark();
    g.look(seek, 5);
    g.open();
    g.fill();
    g.w.mem.put<std::uint64_t>(g.window + 0x8, crowd);
    for (const std::uint8_t to : g.o.marker.at) {
      g.mark(to);
      g.look(seek, 3);
      seek.mark();
      g.look(seek, 200);
    }
    CHECK(seek.stage() == 5);
    CHECK(told(File(seek.drain()), list) == 18);
    CHECK(g.most <= 72);  // (what follows afterwards takes up to 64, an object each)
  }
}

TEST_CASE("the marker of a shop: a reader with little to give takes several looks for it, and tells the same") {
  std::vector<std::size_t> told;
  for (const std::size_t copies : {std::size_t{1} << 20, std::size_t{24}}) {
    Shop g;
    GuardedReader slow(*g.w.sys, ReadBudget{static_cast<std::uint32_t>(copies), 1u << 30});
    Seek seek(g.o);
    seek.rows(g.table);
    const auto look = [&](int n) {
      for (int i = 0; i < n; ++i) {
        slow.begin_tick();
        seek.step(g.gt, slow, g.now);
        g.now += Seek::kEveryUs;
      }
    };
    seek.mark();
    look(5);
    g.open();
    g.fill();
    for (const std::uint8_t to : g.o.marker.at) {
      g.mark(to);
      look(3);
      seek.mark();
      look(200);
    }
    CHECK(seek.stage() == 4);
    const File file(seek.drain());
    REQUIRE(file.shops.size() == 1);
    CHECK(file.shops[0].met == 9);
    told.push_back(static_cast<std::size_t>(std::ranges::count_if(file.numbers, [](const File::Number& n) { return n.form == Seek::kKey; })));
  }
  CHECK(told == std::vector<std::size_t>{18, 18});
}

// A page of the player's own things: each an entry that names its row in the list they stand in, by its place, by a pointer
// to it and by its handle. The second and the third are two of one weapon.
struct Own : Menu {
  static constexpr std::uint32_t kStep = 0x18, kRooms = 200, kPage = 0x50;
  static constexpr std::array<std::uint32_t, 5> kOnPage{150, 41, 7, 90, 12};
  std::uint64_t things = 0, page = 0;
  BagSeen bag;
  Own() {
    o.keys = o.own = true;
    o.way = {kWindow};
    o.way_n = 1;
    things = w.mem.alloc(std::size_t{kRooms} * kStep);
    bag.at = things;
    bag.rooms = kRooms;
    bag.step = kStep;
    bag.whole = bag.worn_known = true;
    bag.things = {{7, 0x8080'0031, 3'000'000, 1, true},   {12, 0xB000'0834, 0x4000'0834, 14, false}, {41, 0x8080'0032, 3'000'000, 1, false},
                  {90, 0xA000'044C, 0x2000'044C, 1, false}, {150, 0x9080'0033, 0x1000'2710, 1, false}};
    bag.used = 5;
    put();
  }
  void put() {
    for (std::uint32_t r = 0; r < kRooms; ++r) {
      const auto it = std::ranges::find(bag.things, r, &BagThing::row);
      const BagThing one = it != bag.things.end() ? *it : BagThing{};
      w.mem.put<std::uint32_t>(things + std::uint64_t{r} * kStep, one.handle);
      w.mem.put<std::uint32_t>(things + std::uint64_t{r} * kStep + 4, one.thing);
      w.mem.put<std::uint32_t>(things + std::uint64_t{r} * kStep + 8, one.many);
    }
  }
  [[nodiscard]] const BagThing& on(std::uint32_t entry) const { return *std::ranges::find(bag.things, kOnPage.at(entry), &BagThing::row); }
  void fill() {
    page = w.mem.alloc(0x200);
    w.mem.put<std::uint64_t>(control + kPage, page);
    for (std::uint32_t i = 0; i < kOnPage.size(); ++i) {
      w.mem.put<std::uint64_t>(page + 0x20 * i, things + std::uint64_t{on(i).row} * kStep);
      w.mem.put<std::uint32_t>(page + 0x20 * i + 0x8, on(i).handle);
      w.mem.put<std::uint32_t>(page + 0x20 * i + 0x10, on(i).thing);
      w.mem.put<std::uint32_t>(page + 0x20 * i + 0x14, on(i).row);  // told of the lit one alone: a small number is many things
    }
  }
  void light(int to) {
    mark(to);
    const BagThing& one = on(static_cast<std::uint32_t>(to - 1));
    w.mem.put<std::uint64_t>(control + 0x80, things + std::uint64_t{one.row} * kStep);
    w.mem.put<std::uint32_t>(control + 0x88, one.handle);
    w.mem.put<std::uint32_t>(control + 0x8C, one.row);
    w.mem.put<std::uint32_t>(control + 0x90, one.thing);
    // What only looks like one: a handle that the list has not, a row that is free, a pointer into a row, and a handle that
    // is half of an address.
    w.mem.put<std::uint32_t>(control + 0x98, 0x8080'0100u + one.row);
    w.mem.put<std::uint32_t>(control + 0x9C, one.row + 1);
    w.mem.put<std::uint64_t>(control + 0xA0, things + std::uint64_t{one.row} * kStep + 8);
    w.mem.put<std::uint64_t>(control + 0xA8, 0x0000'7FF6'0000'0000ull + one.handle);
  }
  void run(Seek& seek, bool tell = true) {
    seek.mark();
    look(seek, 5);
    open();
    fill();
    for (const std::uint8_t to : o.marker.at) {
      light(to);
      if (tell && seek.wants_bag(now)) seek.carried(&bag, now);
      look(seek, 3);
      seek.mark();
      look(seek, seek.stage() == 0 ? 160 : 20);
    }
  }
};

TEST_CASE("the marker of the player's own things: which of two alike is lit, by its handle, its row and a pointer to it") {
  Own g;
  Seek seek(g.o);
  CHECK(seek.wants_bag(g.now));
  seek.carried(nullptr, g.now);  // not read this time: asked again a second later
  CHECK_FALSE(seek.wants_bag(g.now));
  CHECK(seek.wants_bag(g.now + Seek::kBagEveryUs));
  g.now += Seek::kBagEveryUs;
  g.run(seek);
  REQUIRE(seek.stage() == 4);
  g.light(4);
  g.look(seek, 3);
  const File file(seek.drain());
  CHECK(file.schema == 7);
  const std::vector<std::uint32_t> control{0, Menu::kWindow, Menu::kControl}, page{0, Menu::kWindow, Menu::kControl, Own::kPage};
  const auto key = [&](float one) { return one > 0 ? file.keys.at(static_cast<std::size_t>(one) - 1) : 0u; };
  const File::Number *pointer = file.at(Seek::kRowAt, 0x80, control), *handle = file.at(Seek::kKey, 0x88, control),
                     *row = file.at(Seek::kRow, 0x8C, control);
  REQUIRE((pointer != nullptr && handle != nullptr && row != nullptr));
  const std::array<std::uint32_t, 4> lit{0, 1, 2, 0};
  for (std::size_t i = 0; i < lit.size(); ++i) {
    CHECK(pointer->read[i] == static_cast<float>(Own::kOnPage[lit[i]]));
    CHECK(row->read[i] == static_cast<float>(Own::kOnPage[lit[i]]));
    CHECK(key(handle->read[i]) == g.on(lit[i]).handle);
  }
  for (const File::Number* one : {pointer, row}) CHECK(one->at.back().second == static_cast<float>(Own::kOnPage[3]));
  CHECK(key(handle->at.back().second) == g.on(3).handle);
  // The thing's own number, the same on two of the lines: told as what it read, for the first line's is a thing of theirs.
  const File::Number* thing = file.at(Seek::kKey, 0x90, control);
  REQUIRE(thing != nullptr);
  for (std::size_t i = 0; i < lit.size(); ++i) CHECK(key(thing->read[i]) == g.on(lit[i]).thing);
  CHECK(thing->read[1] == thing->read[2]);
  // What only looks like one of them is not told.
  for (const std::uint32_t offset : {0x98u, 0x9Cu, 0xA0u, 0xA8u}) {
    CAPTURE(offset);
    for (const int form : {int{Seek::kKey}, int{Seek::kRow}, int{Seek::kRowAt}}) CHECK(file.at(form, offset, control) == nullptr);
  }
  CHECK(std::ranges::find(file.keys, 0x8080'0100u + Own::kOnPage[1]) == file.keys.end());
  // The page's own list, by all that names a thing and stands still; its rows' small numbers are told of no list.
  for (std::uint32_t i = 0; i < Own::kOnPage.size(); ++i) {
    CAPTURE(i);
    const File::Number *to = file.at(Seek::kRowAt, 0x20 * i, page), *of = file.at(Seek::kKey, 0x20 * i + 8, page),
                       *what = file.at(Seek::kKey, 0x20 * i + 0x10, page);
    REQUIRE((to != nullptr && of != nullptr && what != nullptr));
    for (std::size_t k = 0; k < 4; ++k) {
      CHECK(to->read[k] == static_cast<float>(Own::kOnPage[i]));
      CHECK(key(of->read[k]) == g.on(i).handle);
      CHECK(key(what->read[k]) == g.on(i).thing);
    }
    CHECK(file.at(Seek::kRow, 0x20 * i + 0x14, page) == nullptr);
  }
  CHECK(std::ranges::count_if(file.numbers, [](const File::Number& n) { return n.form == Seek::kKey || n.form == Seek::kRowAt; }) == 18);
  REQUIRE(file.shops.size() == 1);
  CHECK((file.shops[0].first == 0 && file.shops[0].last == 0 && file.shops[0].met == 5 && file.shops[0].rows == 5));
  // The list is told whole, once, and is no part of the walk.
  REQUIRE(file.bags.size() == 1);
  CHECK((file.bags[0].used == 5 && file.bags[0].known == 3 && file.bags[0].changed == g.bag.things));
  for (const auto& [node, of] : file.ways) CHECK((file.way(node).size() < 5 || file.way(node)[3] != Own::kPage));
}

TEST_CASE("the marker of the player's own things: a sale, a thing taken up and one put on are told as they change") {
  Own g;
  Seek seek(g.o);
  g.run(seek);
  REQUIRE(seek.stage() == 4);
  const auto tell = [&] {
    g.now += Seek::kBagEveryUs;
    seek.carried(&g.bag, g.now);
  };
  tell();  // nothing changed: nothing is told
  g.bag.things[1].many = 13;
  g.bag.things[2].worn = true;
  tell();
  g.bag.things.erase(g.bag.things.begin() + 4);                                  // the last of its kind is sold
  g.bag.things.insert(g.bag.things.begin(), {3, 0xC080'0040, 0x8000'2710, 1, false});  // and an ash taken up
  g.bag.used = 6;  // the game counts one more meanwhile
  g.bag.whole = false;
  tell();
  // The game's own count alone: told, with no row.
  g.bag.used = 5;
  tell();
  // The one sold is known by its handle all the same, and the ash by its own from now on.
  g.w.mem.put<std::uint32_t>(g.control + 0x88, 0x9080'0034);
  g.look(seek, 1);
  g.w.mem.put<std::uint32_t>(g.control + 0x88, 0x9080'0033);
  g.look(seek, 3);
  g.w.mem.put<std::uint32_t>(g.control + 0x88, 0xC080'0040);
  g.w.mem.put<std::uint32_t>(g.control + 0x8C, 3);
  g.w.mem.put<std::uint64_t>(g.control + 0x80, g.things + 3 * Own::kStep);
  g.look(seek, 3);
  const File file(seek.drain());
  REQUIRE(file.bags.size() == 4);
  CHECK((file.bags[3].used == 5 && file.bags[3].known == 2 && file.bags[3].changed.empty()));
  const auto& handles = file.at(Seek::kKey, 0x88, {0, Menu::kWindow, Menu::kControl})->at;
  REQUIRE(handles.size() == 4);  // the first thing's, one that nobody has, the one sold, and the ash's
  CHECK(handles[1].second == Seek::kGone);
  CHECK(file.keys.at(static_cast<std::size_t>(handles[2].second) - 1) == 0x9080'0033);
  CHECK(file.bags[1].changed == std::vector<BagThing>{{12, 0xB000'0834, 0x4000'0834, 13, false}, {41, 0x8080'0032, 3'000'000, 1, true}});
  CHECK(file.bags[2].changed == std::vector<BagThing>{{3, 0xC080'0040, 0x8000'2710, 1, false}, {150, 0, 0, 0, false}});
  CHECK((file.bags[2].used == 6 && file.bags[2].known == 2));
  const std::vector<std::uint32_t> control{0, Menu::kWindow, Menu::kControl};
  CHECK(file.at(Seek::kRow, 0x8C, control)->at.back().second == 3.0f);
  CHECK(file.at(Seek::kRowAt, 0x80, control)->at.back().second == 3.0f);
  CHECK(file.keys.at(static_cast<std::size_t>(file.at(Seek::kKey, 0x88, control)->at.back().second) - 1) == 0xC080'0040);
}

TEST_CASE("the marker of the player's own things: rows that stand evenly, the first row, and places that are none of them") {
  Own g;
  // The list with something of the page's just before it; its things on the page at rows 0, 10 and 20.
  const std::uint64_t ahead = g.w.mem.alloc(0x2000);
  g.w.mem.put<std::uint32_t>(ahead + 0x10, 7);
  g.bag.at = g.things = ahead + 0x100;
  for (std::size_t i = 0; i < 5; ++i) g.bag.things[i].row = std::array<std::uint32_t, 5>{0, 10, 20, 30, 41}[i];
  g.put();
  const auto at = [&](std::uint32_t row) { return g.things + std::uint64_t{row} * Own::kStep; };
  const std::uint64_t crowd = g.w.mem.alloc(0x800), lit = g.w.mem.alloc(0x400), names = g.w.mem.alloc(0x40);
  for (std::uint32_t i = 0; i < 0x100; ++i) g.w.mem.put<std::uint64_t>(crowd + 8 * i, at(30));
  g.w.mem.put<std::uint32_t>(names, 0x1000'2710);  // the fifth by its number alone
  int pressed = 0;
  const auto light = [&](int to) {
    g.mark(to);
    const std::uint32_t row = 10 * static_cast<std::uint32_t>(to - 1);
    g.w.mem.put<std::uint64_t>(g.control + 0x58, ahead);
    g.w.mem.put<std::uint64_t>(g.control + 0x70, crowd);
    g.w.mem.put<std::uint64_t>(g.control + 0x78, lit);
    for (std::uint32_t w = 0; w < 0x400; w += 8) g.w.mem.put<std::uint64_t>(lit + w, at(row));
    g.w.mem.put<std::uint64_t>(g.control + 0x68, names);
    g.w.mem.put<std::uint64_t>(g.control + 0x80, at(row));
    g.w.mem.put<std::uint64_t>(g.control + 0x88, at(row + 1));  // free ones
    g.w.mem.put<std::uint32_t>(g.control + 0x90, row);
    g.w.mem.put<std::uint64_t>(g.control + 0xA0, at(++pressed < 4 ? 30 : 41));  // stood still until the last press
  };
  const auto stir = [&](bool now) { g.w.mem.put<std::uint64_t>(g.control + 0xA8, at(now ? 41 : 30)); };
  Seek seek(g.o);
  seek.carried(&g.bag, g.now);
  seek.mark();
  g.look(seek, 5);
  g.open();
  stir(false);
  for (const std::uint8_t to : g.o.marker.at) {
    light(to);
    g.look(seek, 3);
    seek.mark();
    if (pressed == 1) {
      g.look(seek, 10);
      stir(true);
      g.look(seek, 40);
      stir(false);
    }
    g.look(seek, 20);
  }
  REQUIRE(seek.stage() == 4);
  const File file(seek.drain());
  const std::vector<std::uint32_t> control{0, Menu::kWindow, Menu::kControl};
  for (const auto& [form, offset] : {std::pair{Seek::kRowAt, 0x80u}, std::pair{Seek::kRow, 0x90u}}) {
    CAPTURE(offset);
    const File::Number* one = file.at(form, offset, control);
    REQUIRE(one != nullptr);
    CHECK(one->read == std::array<float, 4>{0, 10, 20, 0});
  }
  for (const std::uint32_t offset : {0x88u, 0xA0u, 0xA8u}) {
    CAPTURE(offset);
    CHECK(file.at(Seek::kRowAt, offset, control) == nullptr);
  }
  const auto told = [&](const std::vector<std::uint32_t>& way) {
    return std::ranges::count_if(file.numbers, [&](const File::Number& n) { return n.form >= Seek::kKey && file.way(n.node) == way; });
  };
  CHECK(told({0, Menu::kWindow, Menu::kControl, 0x58}) == 0);  // what stands ahead of the list ends where that begins
  CHECK(told({0, Menu::kWindow, Menu::kControl, 0x70}) == Seek::kMaxStillOne);
  CHECK(told({0, Menu::kWindow, Menu::kControl, 0x78}) == Seek::kMaxKeysOne);
  CHECK(told({0, Menu::kWindow, Menu::kControl, 0x68}) == 1);
  REQUIRE(file.shops.size() == 1);
  CHECK(file.shops[0].met == 3);  // the first, the crowd's and the fifth
}

TEST_CASE("the marker of the player's own things: the first copy waits for the list, and goes on without it after a while") {
  Own g;
  Seek seek(g.o);
  seek.mark();
  g.look(seek, 5);
  g.open();
  g.fill();
  g.light(1);
  g.look(seek, 3);
  seek.mark();
  g.look(seek, 60);
  CHECK(seek.stage() == 0);  // no list yet
  g.look(seek, 120);
  CHECK(seek.stage() == 1);
  for (const int to : {2, 3, 1}) {
    g.light(to);
    g.look(seek, 3);
    seek.mark();
    g.look(seek, 20);
  }
  CHECK(seek.stage() == 4);
  const File file(seek.drain());
  CHECK(file.bags.empty());
  CHECK(std::ranges::none_of(file.numbers, [](const File::Number& n) { return n.form >= Seek::kKey; }));
  CHECK(file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl}) != nullptr);
}

TEST_CASE("the marker of a list: an object full of small numbers tells no more of them than the record has room for") {
  for (const bool odd : {false, true}) {
    CAPTURE(odd);
    Menu g;
    Seek seek(g.o);
    const auto full = [&] {
      for (std::uint32_t w = 0x100; w < 0x1000; w += 4) g.w.mem.put<std::uint32_t>(g.control + w, 1 + w % 5);
    };
    seek.mark();
    g.look(seek, 5);
    g.open();
    g.control = g.w.mem.alloc(0x1000);
    g.w.mem.put<std::uint64_t>(g.window + Menu::kControl, g.control);
    g.w.mem.put<std::uint64_t>(g.control + Menu::kRows, g.rows);
    full();
    if (odd) g.w.mem.put<std::uint32_t>(g.control + 0x14, 7);  // one beside nothing: an odd number of them before the pairs
    for (const std::uint8_t to : g.o.marker.at) {
      g.mark(to);
      g.look(seek, 3);
      seek.mark();
      g.look(seek, seek.stage() == 0 ? 60 : 20);
    }
    REQUIRE(seek.stage() == 4);
    g.look(seek, 2);
    const File file(seek.drain());
    const std::uint32_t node = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl})->node;
    REQUIRE_FALSE(file.stands.at(node).empty());
    CHECK(file.stands.at(node).front().size() <= Seek::kMostStands);
    CHECK(file.stands.at(node).front().size() >= Seek::kMostStands - 1);
  }
}

TEST_CASE("the marker of a list: a question with two answers is enough") {
  Menu g({1, 2, 1, 2});
  Seek seek(g.o);
  g.play(seek);
  g.mark(1);
  g.look(seek, 3);
  CHECK(seek.stage() == 5);
  const File file(seek.drain());
  const File::Number* index = file.at(Seek::kI32, 0x40, {0, Menu::kWindow, Menu::kControl});
  REQUIRE(index != nullptr);
  CHECK(index->read == std::array<float, 4>{0, 1, 0, 1});
  CHECK(file.at(Seek::kPointer, Menu::kMarked, {0, Menu::kWindow, Menu::kControl}) != nullptr);
}

TEST_CASE("the marker of a list: a press before its line was copied ends the search, and the round says so") {
  Menu g;
  Seek seek(g.o);
  seek.mark();
  g.open();
  seek.mark();
  g.look(seek, 60);
  CHECK(seek.stage() == 1);
  g.mark(2);
  seek.mark();
  g.look(seek, 2);  // too short: the marker must have stood still
  g.mark(3);
  seek.mark();
  g.look(seek, 60);
  CHECK(seek.stage() == 1);
  CHECK(seek.found().missed);
  g.mark(1);
  seek.mark();
  g.look(seek, 60);
  CHECK(seek.stage() == 1);
  const File file(seek.drain());
  CHECK(file.numbers.empty());
  CHECK(file.passes.size() == 1);
}
