// The numbers that turn with the view (lodestar_trial.hpp's TurnSeek) in the invented world: a strip somewhere behind the
// HUD's pointers is found by its number alone, with the way to it and what holds it; what stirs by itself, what only
// changed, what lies behind the save data and all text are left out; a pass begun while the view turns counts for nothing.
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
  std::uint32_t looks = 0, marks = 0, stage = 0;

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
    CHECK(u32() == 1);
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
          for (std::uint32_t n = u16(); n > 0; --n) {
            const std::uint32_t offset = u16();
            const int form = u8();
            std::int32_t v = 0;
            take(v);
            still[node][{offset, form}] = v;
          }
          break;
        }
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

}  // namespace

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
