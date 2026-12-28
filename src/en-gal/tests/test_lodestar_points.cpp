// The points that move with a body (lodestar_trial.hpp's PointsSeek) in the invented world: that a walk finds a joint
// and a mark by their places alone, tells the way to each and how each moves, enters nobody else's object and nothing
// of the save data, and writes nothing that is not a number of its own.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

using Seek = lodestar::PointsSeek;

// The file read back, as tools/tape/points.py does.
struct File {
  struct Point {
    std::uint32_t node = 0, offset = 0, second = 0, second_offset = 0;
    std::uint8_t shape = 0;
    std::vector<std::array<int, 3>> at;  // every place told, in order
  };
  struct Subject {
    std::uint8_t slot = 0;
    std::uint32_t kind = 0, entity = 0;
    std::map<std::uint32_t, std::vector<std::pair<std::uint32_t, std::uint32_t>>> ways;  // node: parent, word
    std::vector<Point> points;
    std::vector<std::array<float, 8>> poses;
    std::uint32_t broken = 0, objects = 0;
    int whole = -1;
  };
  std::vector<Subject> subjects;
  std::vector<std::pair<int, int>> slots;
  std::uint32_t looks = 0, marks = 0;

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
    REQUIRE(b.size() >= 16);
    CHECK(std::memcmp(b.data(), "ENPTS\0\0\1", 8) == 0);
    i = 8;
    CHECK(u32() == 1);
    CHECK(u32() == 16);
    while (i < b.size()) {
      const std::uint8_t type = u8();
      if (type == 1) {
        (void)u32();
        marks = u8();
        ++looks;
        continue;
      }
      if (type == 9) {
        const int slot = u8();
        slots.emplace_back(slot, u8());
        continue;
      }
      const std::uint8_t s = u8();
      if (type == 2) {
        REQUIRE(s == subjects.size());
        Subject one;
        one.slot = u8();
        one.kind = u32();
        one.entity = u32();
        subjects.push_back(one);
        continue;
      }
      REQUIRE(s < subjects.size());
      Subject& of = subjects[s];
      if (type == 3) {
        const std::uint32_t node = u32(), parent = u32(), word = u16();
        (void)u8();
        of.ways[node].emplace_back(parent, word);
      } else if (type == 4) {
        const std::uint32_t node = u32(), n = u16();
        for (std::uint32_t k = 0; k < n; ++k) {
          Point p;
          p.node = node;
          p.offset = u16() * 4u;
          p.shape = u8();
          of.points.push_back(p);
        }
      } else if (type == 5) {
        std::array<float, 8> pose{};
        for (int k = 0; k < 7; ++k) take(pose[static_cast<std::size_t>(k)]);
        pose[7] = static_cast<float>(static_cast<std::int32_t>(u32()));
        of.poses.push_back(pose);
      } else if (type == 6) {
        const std::uint32_t n = u16();
        for (std::uint32_t k = 0; k < n; ++k) {
          const std::uint16_t p = u16();
          std::array<std::int16_t, 3> v{};
          take(v);
          REQUIRE(p < of.points.size());
          of.points[p].at.push_back({v[0], v[1], v[2]});
        }
      } else if (type == 7) {
        (void)u32(), (void)u32(), (void)u16();
        ++of.broken;
      } else if (type == 8) {
        of.objects = u32();
        (void)u32();
        of.whole = u8();
        (void)u32();
      } else if (type == 10) {
        const std::uint16_t p = u16();
        REQUIRE(p < of.points.size());
        of.points[p].second = u32();
        of.points[p].second_offset = u16() * 4u;
      } else {
        FAIL("a record of no kind");
      }
    }
  }
  // The words from the body to a point's object, by the first way told of each step.
  static std::vector<std::uint32_t> way(const Subject& s, std::uint32_t node) {
    std::vector<std::uint32_t> words;
    while (node != 0) {
      const auto it = s.ways.find(node);
      REQUIRE(it != s.ways.end());
      words.push_back(it->second.front().second * 8);
      node = it->second.front().first;
    }
    std::reverse(words.begin(), words.end());
    return words;
  }
  static const Point* at(const Subject& s, std::uint8_t shape, std::uint32_t offset, const std::vector<std::uint32_t>& path) {
    for (const Point& p : s.points) {
      if (p.shape == shape && p.offset == offset && way(s, p.node) == path) return &p;
    }
    return nullptr;
  }
};

// A body's rig, two steps from it: a list of joints in the body's own axes, and a mark in the world.
struct Rig {
  static constexpr std::uint32_t kAt = 0x38, kJoints = 0x18, kMark = 0x20, kMarkAt = 0x44, kHead = 100;
  std::uint64_t rig = 0, joints = 0, mark = 0;
  std::array<float, 3> feet{};

  Rig(FakeWorld& w, std::uint64_t body, const std::array<float, 3>& at) : feet(at) {
    rig = w.mem.alloc(0x100);
    joints = w.mem.alloc(0x2000);
    mark = w.mem.alloc(0x80);
    w.mem.put<std::uint64_t>(body + kAt, rig);
    w.mem.put<std::uint64_t>(rig + kJoints, joints);
    w.mem.put<std::uint64_t>(rig + kMark, mark);
    for (std::uint32_t k = 0; k <= kHead; ++k) joint(w, k, 0.02f, 0.4f + 0.012f * static_cast<float>(k), 0.03f);
    head(w, 1.6f);
  }
  void joint(FakeWorld& w, std::uint32_t k, float x, float y, float z) const {
    const float v[12] = {x, y, z, 1.0f, 0.0f, 0.6f, 0.0f, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f};
    for (std::uint32_t c = 0; c < 12; ++c) w.mem.put<float>(joints + 48u * k + 4u * c, v[c]);
  }
  void head(FakeWorld& w, float up) const {
    joint(w, kHead, 0.01f, up, 0.05f);
    w.mem.put<float>(mark + kMarkAt, feet[0] + 0.05f);
    w.mem.put<float>(mark + kMarkAt + 4, feet[1] + up + 0.1f);
    w.mem.put<float>(mark + kMarkAt + 8, feet[2] - 0.05f);
  }
};

struct Game {
  FakeWorld w;
  GuardedReader reader;
  en::proto::GameThread gt = en::proto::GameThread::issue();
  std::uint64_t now = 5'000'000;
  Seek::Options o;

  Game() : reader(*w.sys, ReadBudget{1u << 20, 1u << 30}) {
    w.world();
    o.image = &w.sys->image();
    o.image_base = w.base;
    o.image_size = w.sys->image().size();
    o.manager_slot = static_cast<std::uint32_t>(w.at("st_characters") - w.base);
    o.main_player_word = 0x10;
    o.parts_at = 0x30;
    o.motion_at = 0x8;
    o.pos_at = 0x10;
    o.save_slot = static_cast<std::uint32_t>(w.at("st_save_data") - w.base);
    o.few_points = 0;  // these bodies have few, and are whole from the start
  }
  [[nodiscard]] std::uint64_t motion(std::uint64_t body) {
    return w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(body + 0x30) + 0x8);
  }
  [[nodiscard]] std::array<float, 3> feet(std::uint64_t body) {
    const std::uint64_t m = motion(body);
    return {w.mem.get<float>(m + 0x10), w.mem.get<float>(m + 0x14), w.mem.get<float>(m + 0x18)};
  }
  void look(Seek& seek, int n = 1) {
    for (int i = 0; i < n; ++i) {
      REQUIRE(seek.due(now));
      reader.begin_tick();
      seek.step(gt, reader, now);
      CHECK_FALSE(seek.due(now + 50'000));
      now += Seek::kEveryUs;
    }
  }
};

}  // namespace

TEST_CASE("the points of a body: a joint and a mark are found by their places, with the way to each, and followed") {
  Game g;
  const Rig rig(g.w, g.w.player, g.feet(g.w.player));
  Seek seek(g.o);
  g.look(seek, 12);
  seek.mark();
  rig.head(g.w, 0.85f);  // the player sits
  g.look(seek, 3);
  rig.head(g.w, 1.601f);  // and stands again
  g.look(seek, 3);
  rig.head(g.w, 1.602f);  // a millimetre is no move
  g.look(seek, 3);
  const lodestar::PointsFound f = seek.found();
  CHECK(f.looks == 21);
  CHECK(f.subjects == 1);
  CHECK_FALSE(f.full);
  CHECK(f.breaks == 0);
  const std::vector<std::byte> bytes = seek.drain();
  CHECK(f.bytes == bytes.size());
  CHECK(seek.drain().empty());
  const File file(bytes);
  CHECK(file.marks == 1);
  REQUIRE(file.subjects.size() == 1);
  const File::Subject& me = file.subjects[0];
  CHECK(me.slot == 0);
  CHECK(me.whole == 1);
  REQUIRE(f.walked.size() == 8);
  CHECK(f.walked[7] == 1);
  CHECK(f.points == me.points.size());
  // The joint: a place and a turn, in the body's own axes, far down a list longer than one copy.
  const File::Point* head = File::at(me, Seek::kTurnAfter, 48 * Rig::kHead, {Rig::kAt, Rig::kJoints});
  REQUIRE(head != nullptr);
  REQUIRE(head->at.size() == 3);
  CHECK(head->at[0] == std::array<int, 3>{10, 1600, 50});
  CHECK(head->at[1] == std::array<int, 3>{10, 850, 50});
  CHECK(head->at[2] == std::array<int, 3>{10, 1601, 50});
  const File::Point* still = File::at(me, Seek::kTurnAfter, 48 * 50, {Rig::kAt, Rig::kJoints});
  REQUIRE(still != nullptr);
  CHECK(still->at.size() == 1);
  // The mark: three numbers in the world, told from the feet.
  const File::Point* mark = File::at(me, Seek::kWorld | Seek::kPlain, Rig::kMarkAt, {Rig::kAt, Rig::kMark});
  REQUIRE(mark != nullptr);
  REQUIRE(mark->at.size() == 3);
  CHECK(mark->at[0] == std::array<int, 3>{50, 1700, -50});
  CHECK(mark->at[1] == std::array<int, 3>{50, 950, -50});
  // Each place once, whoever's copy ran over it.
  std::vector<std::pair<std::uint32_t, std::uint32_t>> places;
  for (const File::Point& p : me.points) places.emplace_back(p.node, p.offset);
  std::sort(places.begin(), places.end());
  CHECK(std::adjacent_find(places.begin(), places.end()) == places.end());
}

TEST_CASE("the points of a body: a turn as rows and as columns, and the numbers that are no place") {
  Game g;
  const auto feet = g.feet(g.w.player);
  const std::uint64_t rig = g.w.mem.alloc(0x400);
  g.w.mem.put<std::uint64_t>(g.w.player + 0x38, rig);
  const auto put = [&](std::uint32_t at, std::initializer_list<float> v) {
    for (const float x : v) {
      g.w.mem.put<float>(rig + at, x);
      at += 4;
    }
  };
  // A matrix of four rows, its last the place; one of three rows, its last column the place, in the world.
  put(0x40, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0.1f, 1.5f, 0.2f, 1});
  put(0x100, {0, 0, 1, feet[0] + 0.1f, 0, 1, 0, feet[1] + 1.4f, -1, 0, 0, feet[2] + 0.2f});
  put(0x180, {2, 0, 0, 0, 0, 0, 2, 0, 0, -2, 0, 0, 0.1f, 1.7f, 0.3f, 1});  // of a body twice as large
  put(0x200, {0.1f, 1.5f, 0.2f});                                  // three numbers alone in the body's axes
  put(0x240, {feet[0], feet[1] + 3.5f, feet[2]});                  // too high
  put(0x280, {feet[0] + 1.3f, feet[1] + 1.5f, feet[2]});           // too far off
  put(0x2C0, {1.0e-30f, 1.5f, 0.2f, 0, 0, 0, 0, 1});               // an address's bits
  Seek seek(g.o);
  g.look(seek, 10);
  const File file(seek.drain());
  REQUIRE(file.subjects.size() == 1);
  std::vector<std::pair<std::uint32_t, std::uint32_t>> got;
  for (const File::Point& p : file.subjects[0].points) {
    if (File::way(file.subjects[0], p.node) == std::vector<std::uint32_t>{0x38}) got.emplace_back(p.offset, p.shape);
  }
  CHECK(got == std::vector<std::pair<std::uint32_t, std::uint32_t>>{
                   {0x70, Seek::kRows}, {0x10C, Seek::kColumn | Seek::kWorld}, {0x1B0, Seek::kRows}});
  for (const File::Point& p : file.subjects[0].points) {
    if (p.shape == (Seek::kColumn | Seek::kWorld)) CHECK(p.at.front() == std::array<int, 3>{100, 1400, 200});
  }
}

TEST_CASE("the points of a body: on a known road a joint that a person's proportions stretch is kept, a crooked one never") {
  Game g;
  const auto feet = g.feet(g.w.player);
  const std::uint64_t rig = g.w.mem.alloc(0x400);
  g.w.mem.put<std::uint64_t>(g.w.player + 0x38, rig);
  const auto put = [&](std::uint32_t at, const std::array<float, 9>& m, float up) {
    const std::array<float, 3> place{feet[0] + 0.1f, feet[1] + up, feet[2] + 0.2f};
    for (std::uint32_t r = 0; r < 3; ++r) {
      for (std::uint32_t c = 0; c < 3; ++c) g.w.mem.put<float>(rig + at + 16 * r + 4 * c, m[3 * r + c]);
      g.w.mem.put<float>(rig + at + 16 * r + 12, place[r]);
    }
  };
  const float q = std::sqrt(0.5f);  // an eighth of a turn
  put(0x100, {q, -q, 0, q, q, 0, 0, 0, 1}, 1.3f);
  put(0x180, {1.2f * q, -0.9f * q, 0, 1.2f * q, 0.9f * q, 0, 0, 0, 1}, 1.4f);  // broader one way and narrower another
  put(0x200, {1, 0.5f, 0, 0, 1, 0, 0, 0, 1}, 1.5f);                            // its columns lean
  put(0x280, {1.2f * q, -0.1f * q, 0, 1.2f * q, 0.1f * q, 0, 0, 0, 1}, 1.6f);  // as good as flat
  const auto found = [&](std::uint32_t only) {
    g.o.only_word = only;
    Seek seek(g.o);
    g.look(seek, 25);
    const File file(seek.drain());
    REQUIRE(file.subjects.size() == 1);
    std::array<bool, 4> got{};
    for (std::uint32_t k = 0; k < 4; ++k) {
      got[k] = File::at(file.subjects[0], Seek::kColumn | Seek::kWorld, 0x10C + 0x80 * k, {0x38}) != nullptr;
    }
    return got;
  };
  CHECK(found(0x38) == std::array{true, true, false, false});
  CHECK(found(Seek::kNotRead) == std::array{true, false, false, false});
}

TEST_CASE("the points of a body: a search told where to begin enters that one pointer of the body, and goes less deep") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  // A second way to the rig, a rig beside it, and a mark on the known road that is a step too deep.
  g.w.mem.put<std::uint64_t>(g.w.player + 0x48, mine.rig);
  const std::uint64_t beside = g.w.mem.alloc(0x80);
  g.w.mem.put<std::uint64_t>(g.w.player + 0x50, beside);
  std::uint64_t last = mine.rig;
  const auto mark = [&](std::uint64_t object) {
    g.w.mem.put<float>(object + 0x20, mine.feet[0]);
    g.w.mem.put<float>(object + 0x24, mine.feet[1] + 1.2f);
    g.w.mem.put<float>(object + 0x28, mine.feet[2]);
  };
  mark(beside);
  std::array<std::uint64_t, 4> chain{};  // two to five steps from the body
  for (std::uint64_t& at : chain) {
    at = g.w.mem.alloc(0x80);
    g.w.mem.put<std::uint64_t>(last + (last == mine.rig ? 0x48 : 0x8), at);
    mark(last = at);
  }
  const auto steps = [&](std::uint32_t only) {
    g.o.only_word = only;
    Seek seek(g.o);
    g.look(seek, 25);
    const File file(seek.drain());
    REQUIRE(file.subjects.size() == 1);
    const File::Subject& s = file.subjects[0];
    CHECK(s.whole == 1);
    CHECK(File::at(s, Seek::kWorld, Rig::kMarkAt, {Rig::kAt, Rig::kMark}) != nullptr);
    std::array<bool, 3> told{};
    std::vector<std::uint32_t> path{Rig::kAt, 0x48, 0x8, 0x8};
    told[0] = File::at(s, Seek::kWorld, 0x20, path) != nullptr;
    path.push_back(0x8);
    told[1] = File::at(s, Seek::kWorld, 0x20, path) != nullptr;
    told[2] = File::at(s, Seek::kWorld, 0x20, {0x50}) != nullptr;
    for (const auto& [node, ways] : s.ways) {
      for (const auto& [parent, word] : ways) CHECK((only == Seek::kNotRead || parent != 0 || word * 8 == only));
    }
    return told;
  };
  CHECK(steps(Seek::kNotRead) == std::array{true, true, true});
  CHECK(steps(Rig::kAt) == std::array{true, false, false});
}

TEST_CASE("the points of a body: a great one's head lies beyond a person's bounds, and is found within the wider ones") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  const std::uint64_t head = g.w.mem.alloc(0x80);
  g.w.mem.put<std::uint64_t>(mine.rig + 0x48, head);
  const auto put = [&](float aside, float above) {
    g.w.mem.put<float>(head + 0x20, mine.feet[0] + aside);
    g.w.mem.put<float>(head + 0x24, mine.feet[1] + above);
    g.w.mem.put<float>(head + 0x28, mine.feet[2]);
  };
  const auto found = [&](float reach, float highest) {
    g.o.reach = reach;
    g.o.highest = highest;
    Seek seek(g.o);
    g.look(seek, 25);
    const File file(seek.drain());
    REQUIRE(file.subjects.size() == 1);
    return File::at(file.subjects[0], Seek::kWorld, 0x20, {Rig::kAt, 0x48}) != nullptr;
  };
  for (const auto& [aside, above] : {std::pair{2.5f, 1.5f}, std::pair{0.5f, 4.5f}, std::pair{3.5f, 7.5f}}) {
    put(aside, above);
    CHECK_FALSE(found(Seek::kReach, Seek::kHighest));
    CHECK(found(Seek::kWideReach, Seek::kWideHighest));
  }
  for (const auto& [aside, above] : {std::pair{4.5f, 1.5f}, std::pair{0.5f, 8.5f}}) {
    put(aside, above);
    CHECK_FALSE(found(Seek::kWideReach, Seek::kWideHighest));
  }
}

TEST_CASE("the points of a body: on a known road the joints are kept before places alone, where there is no room for all") {
  Game g;
  const std::array<float, 3> feet = g.feet(g.w.player);
  constexpr std::uint32_t kFull = 15, kSize = 0x4000;
  std::array<std::uint64_t, kFull> full{};  // before the joints in memory, and as many steps away
  for (std::uint64_t& at : full) {
    at = g.w.mem.alloc(kSize);
    for (std::uint32_t w = 0; w + 12 <= kSize; w += 12) {
      g.w.mem.put<float>(at + w, feet[0] + 0.3f);
      g.w.mem.put<float>(at + w + 4, feet[1] + 1.1f);
      g.w.mem.put<float>(at + w + 8, feet[2] - 0.2f);
    }
  }
  const Rig mine(g.w, g.w.player, feet);
  for (std::uint32_t k = 0; k < kFull; ++k) g.w.mem.put<std::uint64_t>(mine.rig + 0x48 + 8 * k, full[k]);
  const auto kept = [&](std::uint32_t only) {
    g.o.only_word = only;
    Seek seek(g.o);
    g.look(seek, 25);
    const File file(seek.drain());
    REQUIRE(file.subjects.size() == 1);
    CHECK(seek.found().points == Seek::kMaxPoints);
    CHECK(seek.found().points_more > 0);
    std::uint32_t n = 0;
    for (std::uint32_t k = 0; k <= Rig::kHead; ++k) {
      n += File::at(file.subjects[0], Seek::kTurnAfter, 48 * k, {Rig::kAt, Rig::kJoints}) != nullptr ? 1 : 0;
    }
    return n;
  };
  CHECK(kept(Rig::kAt) == Rig::kHead + 1);
  CHECK(kept(Seek::kNotRead) < Rig::kHead + 1);
}

TEST_CASE("the points of a body: one of a low kind with whom the game offers a talk is one who can speak") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  const Rig theirs(g.w, g.w.npcs[1], g.feet(g.w.npcs[1]));
  const Rig animal(g.w, g.w.npcs[0], g.feet(g.w.npcs[0]));
  Seek seek(g.o);
  std::array<Seek::Near, 2> near{{{g.w.npc_handles[0], g.w.npcs[0], 0, 46'900'008, 1.0f, false},
                                  {g.w.npc_handles[1], g.w.npcs[1], 1234, 46'040'220, 3.0f, false}}};
  seek.nearby(near);
  g.look(seek, 1);
  near[1].distance = -1.0f;  // the tester has come to stand before them
  seek.nearby(near);
  g.look(seek, 25);
  const lodestar::PointsFound f = seek.found();
  REQUIRE(f.walked.size() == 24);
  CHECK(f.walked[8 + 2] == 46'040'220);  // before the animal, though that was the nearer at first
  CHECK(f.walked[16 + 2] == 46'900'008);
  CHECK(seek.held().talker);
  near[1].distance = 3.0f;  // and stays so when they step back
  seek.nearby(near);
  g.look(seek, 1);
  CHECK(seek.held().talker);
}

TEST_CASE("the points of a body: a job that names the kinds it is made for spends no place on anybody else") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  const Rig theirs(g.w, g.w.npcs[1], g.feet(g.w.npcs[1]));
  g.o.only_kinds = {44'900'008, 41'109'010};
  Seek seek(g.o);
  // Far more beasts pass than there is room for bodies, each another; and one of them stays at hand.
  std::array<Seek::Near, 2> near{{{0, g.w.npcs[0], 0, 60'600'010, -1.0f, false},
                                  {g.w.npc_handles[1], g.w.npcs[1], 1234, 41'109'010, 30.0f, false}}};
  for (std::uint64_t k = 0; k < 2 * Seek::kMaxSubjects; ++k) {
    near[0].handle = 0x7700'0000 + k;
    seek.nearby(near);
    g.look(seek, 1);
  }
  CHECK(seek.found().subjects == 1);
  CHECK(seek.found().walked.empty());  // nor is the player walked: only where they stand is told
  near[1].distance = 5.0f;
  seek.nearby(near);
  g.look(seek, 25);
  const lodestar::PointsFound f = seek.found();
  CHECK(f.subjects == 2);
  CHECK(f.subjects_more == 0);
  REQUIRE(f.walked.size() == 8);
  CHECK(f.walked[2] == 41'109'010);
  CHECK(seek.held().talker);  // the one the job is made for, though of a low kind and offered no talk
  CHECK_FALSE(seek.held().player);
  const File file(seek.drain());
  REQUIRE(file.subjects.size() == 2);
  CHECK(file.subjects[0].points.empty());
  CHECK(file.subjects[0].poses.size() > 60);
  CHECK(File::at(file.subjects[1], Seek::kTurnAfter, 48 * Rig::kHead, {Rig::kAt, Rig::kJoints}) != nullptr);
}

TEST_CASE("the points of a body: one that is hardly there yet is walked again, and nothing is told of it before") {
  Game g;
  const Rig rig(g.w, g.w.player, g.feet(g.w.player));
  const auto behind = g.w.mem.get<std::uint64_t>(g.w.player + Rig::kAt);
  g.w.mem.put<std::uint64_t>(g.w.player + Rig::kAt, 0);
  g.o.only_word = Rig::kAt;  // the road to what draws it, and there is nothing at its end
  g.o.few_points = 16;
  Seek seek(g.o);
  g.look(seek, 12);
  CHECK(seek.found().walked.empty());
  CHECK(seek.found().left == 1);
  g.w.mem.put<std::uint64_t>(g.w.player + Rig::kAt, behind);
  g.look(seek, 25);
  const lodestar::PointsFound f = seek.found();
  CHECK(f.left == 1);
  REQUIRE(f.walked.size() == 8);
  CHECK(f.walked[6] > 90);
  const File file(seek.drain());
  CHECK(File::at(file.subjects[0], Seek::kTurnAfter, 48 * Rig::kHead, {Rig::kAt, Rig::kJoints}) != nullptr);
}

TEST_CASE("the points of a body: a body that never has points is given up after a few walks, and told so") {
  Game g;
  const Rig rig(g.w, g.w.player, g.feet(g.w.player));
  g.w.mem.put<std::uint64_t>(g.w.player + Rig::kAt, 0);
  g.o.only_word = Rig::kAt;
  g.o.few_points = 16;
  Seek seek(g.o);
  g.look(seek, 120);
  const lodestar::PointsFound f = seek.found();
  CHECK(f.left == Seek::kMostWalks - 1);
  REQUIRE(f.walked.size() == 8);
  CHECK(f.walked[6] < 16);
}

TEST_CASE("the points of a body: the nearest are walked too, by the same way, and nobody's object is another's") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  const Rig theirs(g.w, g.w.npcs[1], g.feet(g.w.npcs[1]));
  theirs.head(g.w, 0.9f);  // they sit
  // The player's rig leads to that character: the walk does not go on into it.
  g.w.mem.put<std::uint64_t>(mine.rig + 0x40, g.w.npcs[1]);
  Seek seek(g.o);
  const std::array<Seek::Near, 3> near{{{g.w.npc_handles[1], g.w.npcs[1], 1234, 30002, 2.0f, false},
                                        {g.w.npc_handles[2], g.w.npcs[2], 1235, 30003, 30.0f, false},    // too far
                                        {g.w.npc_handles[3], g.w.npcs[3], 1236, 30004, 3.0f, true}}};    // dead
  seek.nearby(near);
  g.look(seek, 25);
  const File file(seek.drain());
  REQUIRE(file.subjects.size() == 2);
  CHECK(file.subjects[1].kind == 30002);
  CHECK(file.subjects[1].entity == 1234);
  const std::vector<std::uint32_t> way{Rig::kAt, Rig::kMark};
  const File::Point* a = File::at(file.subjects[0], Seek::kWorld, Rig::kMarkAt, way);
  const File::Point* b = File::at(file.subjects[1], Seek::kWorld, Rig::kMarkAt, way);
  REQUIRE(a != nullptr);
  REQUIRE(b != nullptr);
  CHECK(a->at.front()[1] == 1700);
  CHECK(b->at.front()[1] == 1000);
  for (const File::Point& p : file.subjects[0].points) {
    const auto path = File::way(file.subjects[0], p.node);
    CHECK_FALSE((path.size() >= 2 && path[0] == Rig::kAt && path[1] == 0x40));
  }
  // The player steps up to them: the game offers a talk, and their distance reads below zero. They keep their slot.
  (void)seek.drain();
  const std::array<Seek::Near, 1> hand{{{g.w.npc_handles[1], g.w.npcs[1], 1234, 30002, -1.0f, false}}};
  const std::array<std::byte, 3> empty{std::byte{9}, std::byte{1}, std::byte{0xFF}};
  const auto let_go = [&](const std::vector<std::byte>& told) {
    return std::search(told.begin(), told.end(), empty.begin(), empty.end()) != told.end();
  };
  const std::uint32_t before = seek.found().changes;
  seek.nearby(hand);
  theirs.head(g.w, 1.0f);
  g.look(seek, 3);
  CHECK(seek.found().subjects == 2);
  CHECK(seek.found().changes >= before + 2);  // their head and the mark over it, and nobody else's moved
  CHECK_FALSE(let_go(seek.drain()));
  // They leave: the slot is free, and nothing more is told of them.
  seek.nearby({});
  g.look(seek, 2);
  CHECK(let_go(seek.drain()));
}

TEST_CASE("the points of a body: a way that leads elsewhere is told, and a new world's bodies are walked anew") {
  Game g;
  const Rig rig(g.w, g.w.player, g.feet(g.w.player));
  Seek seek(g.o);
  g.look(seek, 10);
  CHECK(seek.found().breaks == 0);
  g.w.mem.put<std::uint64_t>(rig.rig + Rig::kMark, 0);
  g.look(seek, 4);
  CHECK(seek.found().breaks >= 1);
  g.w.loading();
  g.look(seek, 2);
  g.w.world();
  g.look(seek, 10);
  const lodestar::PointsFound f = seek.found();
  CHECK(f.left == 0);
  CHECK(f.subjects == 2);
  CHECK(f.walked.size() == 16);
  const File file(seek.drain());
  CHECK(file.subjects[0].broken >= 1);
  CHECK(file.subjects[1].whole == 1);
}

TEST_CASE("the points of a body: the save data and the sheet are not entered, and no text can be written") {
  Game g;
  const auto feet = g.feet(g.w.player);
  const Rig rig(g.w, g.w.player, feet);
  // Behind the body: the save data's object and the sheet, each with a point that would be kept.
  const std::uint64_t save = g.w.instance("save_data"), sheet = g.w.mem.alloc(0x100), hall = g.w.mem.alloc(0x100);
  g.o.sheet_word = 0x18;
  g.w.mem.put<std::uint64_t>(save + 0x18, sheet);
  g.w.mem.put<std::uint64_t>(rig.rig + 0x60, hall);
  g.w.mem.put<std::uint64_t>(hall + 0x8, save);
  g.w.mem.put<std::uint64_t>(hall + 0x10, sheet);
  g.w.mem.put_utf16(hall + 0x40, u"Invented Name");
  for (const std::uint64_t at : {sheet + 0x40, hall + 0x80}) {
    g.w.mem.put<float>(at, feet[0]);
    g.w.mem.put<float>(at + 4, feet[1] + 1.0f);
    g.w.mem.put<float>(at + 8, feet[2]);
  }
  Seek seek(g.o);
  g.look(seek, 12);
  const std::vector<std::byte> bytes = seek.drain();
  const File file(bytes);
  bool in_hall = false;
  for (const File::Point& p : file.subjects[0].points) {
    const auto path = File::way(file.subjects[0], p.node);
    if (path == std::vector<std::uint32_t>{Rig::kAt, 0x60}) in_hall = in_hall || p.offset == 0x80;
    CHECK_FALSE(path == std::vector<std::uint32_t>{Rig::kAt, 0x60, 0x10});
    CHECK_FALSE(path == std::vector<std::uint32_t>{Rig::kAt, 0x60, 0x8});
  }
  CHECK(in_hall);
  const std::u16string_view name = u"Invented";
  const auto* raw = reinterpret_cast<const std::byte*>(name.data());
  CHECK(std::search(bytes.begin(), bytes.end(), raw, raw + 6) == bytes.end());
}

// Behind the body, far more addresses than a walk has room for, as in the game (round 54): each of `n` objects of a
// long block, a little apart as a heap has them, leads to eight others.
static void crowd(Game& g, std::uint64_t body, std::uint32_t n) {
  const std::uint64_t block = g.w.mem.alloc(std::size_t{n} * 0x100);
  std::uint32_t any = 1;
  const auto next = [&] { return (any = any * 1'103'515'245u + 12'345u) >> 8; };
  std::vector<std::uint64_t> at(n);
  for (std::uint32_t k = 0; k < n; ++k) at[k] = block + std::uint64_t{k} * 0x100 + 16 * (next() % 12);
  for (const std::uint64_t object : at) {
    for (std::uint32_t w = 0; w < 8; ++w) g.w.mem.put<std::uint64_t>(object + 8 * w, at[next() % n]);
  }
  g.w.mem.put<std::uint64_t>(body + 0x40, at[0]);
}

TEST_CASE("the points of a body: a walk that meets more than it has room for ends all the same, and soon") {
  Game g;
  const Rig rig(g.w, g.w.player, g.feet(g.w.player));
  crowd(g, g.w.player, 20'000);
  g.o.objects = g.o.objects_near = 8'192;  // the room is full with a part of them, and the table no larger than it must be
  Seek seek(g.o);
  g.look(seek, 12);
  const lodestar::PointsFound f = seek.found();
  REQUIRE(f.walked.size() == 8);
  CHECK(f.walked[3] == 8'192);
  CHECK(f.walked[7] == 0);
  CHECK(f.under_way.empty());
  // No search of the table was long: with its home in half of it alone, the last ones went through thousands.
  CHECK(f.probes_most > 0);
  CHECK(f.probes_most < 64);
  const File file(seek.drain());
  CHECK(file.subjects[0].whole == 0);
  CHECK(File::at(file.subjects[0], Seek::kTurnAfter, 48 * Rig::kHead, {Rig::kAt, Rig::kJoints}) != nullptr);
  CHECK(seek.held().player);
  CHECK_FALSE(seek.held().talker);
}

TEST_CASE("the points of a body: a walk ends by its time, the nearest objects found; and those who can speak come first") {
  Game g;
  const Rig mine(g.w, g.w.player, g.feet(g.w.player));
  const Rig theirs(g.w, g.w.npcs[1], g.feet(g.w.npcs[1]));
  crowd(g, g.w.player, 60'000);
  g.o.walk_most_us = 5 * Seek::kEveryUs;
  Seek seek(g.o);
  // The nearest is an animal; the one behind it can speak.
  const std::array<Seek::Near, 2> near{{{g.w.npc_handles[0], g.w.npcs[0], 0, 46'900'008, 1.0f, false},
                                        {g.w.npc_handles[1], g.w.npcs[1], 1234, Seek::kPeople + 10'000, 3.0f, false}}};
  seek.nearby(near);
  g.look(seek, 8);
  // Under way, and the report says so.
  lodestar::PointsFound f = seek.found();
  CHECK(f.walked.empty());
  REQUIRE(f.under_way.size() == 4);
  CHECK(f.under_way[0] == 0);
  CHECK(f.under_way[1] > 0);
  CHECK(f.under_way[2] > f.under_way[1]);
  CHECK_FALSE(seek.held().player);
  g.look(seek, 20);
  f = seek.found();
  REQUIRE(f.walked.size() == 24);
  CHECK(f.walked[1] == 0);
  CHECK(f.walked[7] == 2);
  CHECK(f.walked[8 + 2] == Seek::kPeople + 10'000);
  CHECK(f.walked[16 + 2] == 46'900'008);
  CHECK(f.left == 0);
  CHECK(seek.held().player);
  CHECK(seek.held().talker);
  seek.nearby({});
  g.look(seek, 1);
  CHECK(seek.held().player);
  CHECK_FALSE(seek.held().talker);
  const File file(seek.drain());
  const std::vector<std::uint32_t> way{Rig::kAt, Rig::kMark};
  for (const File::Subject& s : file.subjects) {
    if (s.kind != 46'900'008) CHECK(File::at(s, Seek::kWorld, Rig::kMarkAt, way) != nullptr);
  }
  CHECK(file.subjects[0].whole == 2);
}
