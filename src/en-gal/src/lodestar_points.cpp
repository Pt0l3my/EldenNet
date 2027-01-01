// The points that move with a body (lodestar_trial.hpp's PointsSeek and its file's format; Engine's K915).
//
// A walk breadth first from a character's object. Of a copy nothing is kept but where a point stands in it, so the
// walk may pass through any object of the game's: what is written are offsets, a shape's number and millimetres.
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

namespace en::gal::lodestar {

namespace {

using Seek = PointsSeek;

bool plausible(std::uint64_t at) { return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd; }

std::uint64_t word64(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  std::memcpy(&v, bytes.data() + at, 8);
  return v;
}

std::uint64_t slot_of(const ByteSource* image, std::uint32_t rva) {
  if (image == nullptr || rva == 0) return 0;
  std::array<std::byte, 8> raw{};
  if (!image->read(rva, raw)) return 0;
  const std::uint64_t at = word64(raw, 0);
  return plausible(at) ? at : 0;
}

// The numbers of a copy as floats: one outside `n` reads as no number.
struct Floats {
  const std::byte* from;
  std::size_t n;
  float operator()(std::size_t i) const {
    if (i >= n) return NAN;
    float v = 0;
    std::memcpy(&v, from + i * 4, 4);
    return v;
  }
};

// A number a place is made of: finite, and either nothing or not smaller than any place's grain. An address's or a
// small count's bits read as a number far below that.
bool grain(float v) { return std::isfinite(v) && (v == 0.0f || std::fabs(v) > 1e-6f); }

float dot(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// Three rows of a turn: each square to the others, and all of one length: one, or a large or small body's scale.
bool is_turn(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c) {
  const float size = dot(a, a), slack = 0.02f * size;
  if (!(size > 0.1f && size < 25.0f)) return false;
  return std::fabs(dot(b, b) - size) < slack && std::fabs(dot(c, c) - size) < slack && std::fabs(dot(a, b)) < slack &&
         std::fabs(dot(a, c)) < slack && std::fabs(dot(b, c)) < slack;
}
// Three rows of a turn that is stretched along its own axes: the columns stand square to each other, each of a length of
// its own, and the rows lean. A person's proportions draw a joint so (round 55: two of one man's were missing).
bool is_stretched(const std::array<float, 3>& a, const std::array<float, 3>& b, const std::array<float, 3>& c) {
  std::array<std::array<float, 3>, 3> column{};
  std::array<float, 3> size{};
  for (std::size_t i = 0; i < 3; ++i) {
    column[i] = {a[i], b[i], c[i]};
    size[i] = dot(column[i], column[i]);
    if (!(size[i] > 0.1f && size[i] < 25.0f)) return false;
  }
  const auto square = [&](std::size_t p, std::size_t q) {
    return std::fabs(dot(column[p], column[q])) < 0.02f * std::sqrt(size[p] * size[q]);
  };
  return square(0, 1) && square(0, 2) && square(1, 2);
}
bool is_quaternion(float x, float y, float z, float w) {
  return std::fabs(x * x + y * y + z * z + w * w - 1.0f) < 2e-3f;
}

struct Hit {
  std::uint32_t offset = 0;  // bytes from the object's beginning
  std::uint8_t shape = 0;
};

// Every place in `bytes` (which begin `base` into their object) from `from` up to `to` where a point stands.
template <class Fn>
void scan(std::span<const std::byte> bytes, std::uint32_t base, std::uint32_t from, std::uint32_t to,
          const std::array<float, 3>& feet, float reach, float highest, bool stretched, const Fn& hit) {
  const Floats f{bytes.data(), bytes.size() / 4};
  const auto in_world = [&](float x, float y, float z) {
    const float dx = x - feet[0], dy = y - feet[1], dz = z - feet[2];
    return dy >= Seek::kLowest && dy <= highest && dx * dx + dz * dz <= reach * reach &&
           grain(x) && grain(y) && grain(z) && !(x == 0.0f && z == 0.0f);
  };
  // In the body's axes a place exactly on the upright axis is left out: it is a row of a plain turn, (0, 1, 0).
  const auto in_axes = [&](float x, float y, float z) {
    return y >= Seek::kLowest && y <= highest && x * x + z * z <= reach * reach && grain(x) && grain(z) && !(x == 0.0f && z == 0.0f);
  };
  for (std::uint32_t at = from; at + 12 <= to; at += 4) {
    const std::size_t i = (at - base) / 4;
    const float x = f(i), y = f(i + 1);
    // Three numbers on end. Most words fail here, at the first two.
    const bool world = in_world(x, y, f(i + 2)), own = !world && in_axes(x, y, f(i + 2));
    if (world || own) {
      std::uint8_t form = Seek::kPlain;
      if (is_quaternion(f(i + 4), f(i + 5), f(i + 6), f(i + 7))) {
        form = Seek::kTurnAfter;
      } else if (i >= 12 && is_turn({f(i - 12), f(i - 11), f(i - 10)}, {f(i - 8), f(i - 7), f(i - 6)},
                                    {f(i - 4), f(i - 3), f(i - 2)})) {
        form = Seek::kRows;
      } else if (i >= 4 && is_quaternion(f(i - 4), f(i - 3), f(i - 2), f(i - 1))) {
        form = Seek::kTurnBefore;
      }
      // In the body's own axes three numbers alone could be anything: only a joint, with its turn, is kept.
      if (world || form != Seek::kPlain) hit(Hit{at, static_cast<std::uint8_t>(form | (world ? Seek::kWorld : 0))});
    }
    // The last numbers of three rows of four.
    if (i >= 3 && i + 8 < f.n) {
      const float cy = f(i + 4), cz = f(i + 8);
      const bool column_world = in_world(x, cy, cz), column_own = !column_world && in_axes(x, cy, cz);
      const std::array<float, 3> a{f(i - 3), f(i - 2), f(i - 1)}, b{f(i + 1), f(i + 2), f(i + 3)},
          c{f(i + 5), f(i + 6), f(i + 7)};
      if ((column_world || column_own) && (is_turn(a, b, c) || (stretched && is_stretched(a, b, c)))) {
        hit(Hit{at, static_cast<std::uint8_t>(Seek::kColumn | (column_world ? Seek::kWorld : 0))});
      }
    }
  }
}

struct Out {
  std::vector<std::byte> bytes;
  void raw(const void* p, std::size_t n) {
    const auto* b = static_cast<const std::byte*>(p);
    bytes.insert(bytes.end(), b, b + n);
  }
  void u8(std::uint32_t v) { bytes.push_back(static_cast<std::byte>(v & 0xFF)); }
  void u16(std::uint32_t v) { raw(&v, 2); }
  void u32(std::uint32_t v) { raw(&v, 4); }
  void f32(float v) { raw(&v, 4); }
};

constexpr std::uint32_t kOverlap = 0x80;  // between two copies of one long object: a joint is read whole in one of them
constexpr std::uint8_t kEmpty = 0xFF;
constexpr std::size_t kMaxPlaces = std::size_t{1} << 18;  // met on one walk, before each is counted once

std::int16_t millimetres(float v) {
  if (!std::isfinite(v)) return Seek::kGone;
  return static_cast<std::int16_t>(std::lround(std::clamp(v * 1000.0f, -32766.0f, 32766.0f)));
}

}  // namespace

struct PointsSeek::Impl {
  struct Node {
    std::uint64_t at = 0;
    std::uint32_t parent = 0;
    std::uint16_t word = 0;
    std::uint8_t depth = 0, others = 0;
  };
  struct Other {
    std::uint32_t node = 0, parent = 0;
    std::uint16_t word = 0;
  };
  struct Point {
    std::uint32_t offset = 0;
    std::uint8_t shape = 0;
    bool told = false;
    std::array<std::int16_t, 3> last{};
  };
  struct Kept {
    std::uint64_t at = 0;
    std::uint32_t from = 0, to = 0, first = 0, n = 0;  // the bytes its points stand in; its points
  };
  struct Link {
    std::uint64_t at = 0, to = 0;  // the word's address, and what it led to
    std::uint32_t node = 0, parent = 0;
    std::uint16_t word = 0;
    bool broken = false;
  };
  struct Subject {
    std::uint8_t number = 0, slot = 0;
    std::uint64_t body = 0, handle = 0;
    std::uint32_t entity = 0, param = 0;
    bool walked = false;
    bool speaks = false;  // by its kind, or by a talk that the game has offered with it
    bool past = false;  // of a world that is gone: an object at its address now is another
    std::uint32_t walks = 0;     // made so far
    std::uint64_t again_us = 0;  // no walk before this
    std::vector<Kept> kept;
    std::vector<Point> points;
    std::vector<Link> links;
    std::size_t next_kept = 0, next_link = 0;
  };
  struct Pose {
    std::array<float, 3> feet{};
    std::array<float, 4> turn{};
    std::int32_t animation = -1;
  };
  struct Slot {
    std::uint8_t subject = kEmpty;
    std::array<float, 3> feet{};
    std::uint32_t still = 0;
  };

  Options o;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0, due_us = 0;
  std::vector<Near> near;
  std::vector<Subject> subjects;
  std::array<Slot, kSlots> slots;
  std::array<std::uint64_t, kMaxClasses> classes{};  // the first words of characters' objects: none is entered on a walk
  std::size_t classes_n = 0;
  std::vector<std::byte> buffer;
  std::uint64_t save_at = 0, sheet_at = 0, turned_away = 0;

  // The walk under way.
  std::uint8_t walking = kEmpty;
  std::vector<Node> nodes;
  std::vector<Other> others;
  std::vector<std::uint32_t> table;  // the nodes by address, open addressing: a node's number and one, 0 empty
  int table_shift = 0;               // of an address's product, so that a search may begin anywhere in the table
  std::size_t next = 0, most = kMaxObjects;
  std::uint32_t walk_refused = 0, walk_more = 0;
  bool capped = false;
  std::uint64_t now_us = 0, walk_ends_us = 0;
  std::uint32_t walk_looks = 0;
  Held held;
  // Where a point stood, by its own address: a copy runs on into what lies behind the object it was made of, so one
  // point is met through many. Whose it is, is told when the walk is over.
  std::vector<std::pair<std::uint64_t, std::uint8_t>> places;
  bool places_full = false;

  mutable std::mutex mutex;  // `out`, `f`
  Out out;
  PointsFound f;

  explicit Impl(Options options) : o(std::move(options)) {
    buffer.resize(kMaxSpan);
    // Twice the most objects at the least, so that a search ends soon however full a walk is.
    table.assign(std::bit_ceil(std::max({o.objects, o.objects_near, std::size_t{16}}) * 2), 0);
    table_shift = 64 - std::countr_zero(table.size());
    out.raw("ENPTS\0\0\1", 8);
    out.u32(1);
    out.u32(16);
  }

  [[nodiscard]] std::uint64_t clock() const { return o.clock != nullptr ? o.clock(o.clock_self) : 0; }
  [[nodiscard]] bool in_image(std::uint64_t at) const { return at >= o.image_base && at - o.image_base < o.image_size; }

  bool read(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t at, std::span<std::byte> into) {
    return plausible(at) && reader.copy_into(gt, proto::Group::Session, at, into, 8).has_value();
  }
  std::uint64_t pointer(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t at) {
    std::array<std::byte, 8> raw{};
    if (!read(gt, reader, at & ~std::uint64_t{7}, raw)) return 0;
    const std::uint64_t v = word64(raw, 0);
    return plausible(v) ? v : 0;
  }

  bool read_pose(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t body, Pose& pose) {
    const std::uint64_t holder = pointer(gt, reader, body + o.parts_at);
    const std::uint64_t motion = holder != 0 ? pointer(gt, reader, holder + o.motion_at) : 0;
    if (motion == 0) return false;
    std::array<std::byte, 0x100> raw{};
    const bool turns = o.turn_at != kNotRead;
    const std::uint32_t span = (std::max(o.pos_at + 12, turns ? o.turn_at + 16 : 0u) + 7) & ~7u;
    if (span > raw.size() || !read(gt, reader, motion, std::span(raw).first(span))) return false;
    std::memcpy(pose.feet.data(), raw.data() + o.pos_at, 12);
    if (turns) std::memcpy(pose.turn.data(), raw.data() + o.turn_at, 16);
    if (turns && !is_quaternion(pose.turn[0], pose.turn[1], pose.turn[2], pose.turn[3])) pose.turn = {};
    for (const float v : pose.feet) {
      if (!std::isfinite(v) || std::fabs(v) > 1e5f) return false;
    }
    if (pose.feet[0] == 0.0f && pose.feet[1] == 0.0f && pose.feet[2] == 0.0f) return false;
    if (o.number_at != kNotRead) {
      if (const std::uint64_t part = pointer(gt, reader, holder + o.animation_at); part != 0) {
        std::array<std::byte, 8> word{};
        if (read(gt, reader, part + (o.number_at & ~7u), word)) std::memcpy(&pose.animation, word.data() + o.number_at % 8, 4);
      }
    }
    return true;
  }

  void learn_class(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t body) {
    std::array<std::byte, 8> raw{};
    if (!read(gt, reader, body, raw)) return;
    const std::uint64_t word = word64(raw, 0);
    if (!in_image(word)) return;
    const auto end = classes.begin() + static_cast<std::ptrdiff_t>(classes_n);
    if (classes_n < classes.size() && std::find(classes.begin(), end, word) == end) classes[classes_n++] = word;
  }

  // The subject this body is, made if it is new. kEmpty: there is no room for one more.
  std::uint8_t subject_of(std::uint8_t slot, std::uint64_t body, const Near& one) {
    for (const Subject& s : subjects) {
      if (!s.past && s.body == body && s.handle == one.handle && s.param == one.param) return s.number;
    }
    if (subjects.size() >= kMaxSubjects) {
      if (std::exchange(turned_away, body) != body) ++f.subjects_more;
      return kEmpty;
    }
    Subject s;
    s.number = static_cast<std::uint8_t>(subjects.size());
    s.slot = slot;
    s.body = body;
    s.handle = one.handle;
    s.entity = one.entity;
    s.param = one.param;
    out.u8(2);
    out.u8(s.number);
    out.u8(slot);
    out.u32(s.param);
    out.u32(s.entity);
    subjects.push_back(std::move(s));
    ++f.subjects;
    return subjects.back().number;
  }

  void seat(std::uint8_t slot, std::uint8_t subject) {
    if (slots[slot].subject == subject) return;
    slots[slot] = {};
    slots[slot].subject = subject;
    out.u8(9);
    out.u8(slot);
    out.u8(subject);
  }

  // Whether a kind's points are looked for: every kind's, or those the job names.
  [[nodiscard]] bool named(std::uint32_t kind) const {
    return o.only_kinds.empty() || std::find(o.only_kinds.begin(), o.only_kinds.end(), kind) != o.only_kinds.end();
  }

  void choose(const proto::GameThread& gt, GuardedReader& reader) {
    const std::uint64_t manager = slot_of(o.image, o.manager_slot);
    const std::uint64_t body = manager != 0 ? pointer(gt, reader, manager + o.main_player_word) : 0;
    if (body == 0) {
      for (std::uint8_t k = 0; k < kSlots; ++k) seat(k, kEmpty);
      for (Subject& s : subjects) s.past = true;
      return;
    }
    learn_class(gt, reader, body);
    seat(0, subject_of(0, body, Near{}));
    // (The one the game offers a talk with has a distance below zero there: as near as can be. Round 54 let go of him.)
    const auto stands = [&](const Subject& s, float within) {
      return std::any_of(near.begin(), near.end(), [&](const Near& one) {
        return one.at == s.body && one.handle == s.handle && !one.dead && one.distance <= within;
      });
    };
    for (std::uint8_t k = 1; k < kSlots; ++k) {
      if (slots[k].subject != kEmpty && !stands(subjects[slots[k].subject], kLeaveAt)) seat(k, kEmpty);
    }
    // The nearest who are in no slot yet, for the slots that are free.
    std::vector<const Near*> by;
    for (const Near& one : near) {
      if (one.at == 0 || one.at == body || one.dead || !(one.distance <= kNearTo)) continue;
      if (!named(one.param)) {
        learn_class(gt, reader, one.at);
        continue;
      }
      by.push_back(&one);
    }
    std::sort(by.begin(), by.end(), [](const Near* a, const Near* b) { return a->distance < b->distance; });
    for (const Near* one : by) {
      learn_class(gt, reader, one->at);
      const bool seated = std::any_of(slots.begin(), slots.end(), [&](const Slot& s) {
        return s.subject != kEmpty && subjects[s.subject].body == one->at;
      });
      if (seated) continue;
      for (std::uint8_t k = 1; k < kSlots; ++k) {
        if (slots[k].subject != kEmpty) continue;
        if (const std::uint8_t s = subject_of(k, one->at, *one); s != kEmpty) seat(k, s);
        break;
      }
    }
    for (const Near& one : near) {
      if (o.only_kinds.empty() ? one.param < kPeople && !(one.distance < 0) : !named(one.param)) continue;
      for (Subject& s : subjects) {
        if (!s.past && s.body == one.at && s.handle == one.handle) s.speaks = true;
      }
    }
  }

  // The node at `at`, or 0xFFFFFFFF; `made`: it is new.
  std::uint32_t node_of(std::uint64_t at, bool& made) {
    std::size_t h = static_cast<std::size_t>((at >> 3) * 0x9E37'79B9'7F4A'7C15ull >> table_shift);
    std::uint32_t probes = 0;
    for (; table[h] != 0; h = (h + 1) & (table.size() - 1), ++probes) {
      if (nodes[table[h] - 1].at == at) break;
    }
    f.probes_most = std::max(f.probes_most, probes);
    if (table[h] != 0) return table[h] - 1;
    if (nodes.size() >= most) {
      capped = true;
      return 0xFFFF'FFFFu;
    }
    made = true;
    nodes.push_back({at, 0, 0, 0, 0});
    table[h] = static_cast<std::uint32_t>(nodes.size());
    return table[h] - 1;
  }

  void begin_walk(std::uint8_t subject) {
    walking = subject;
    nodes.clear();
    others.clear();
    places.clear();
    places_full = false;
    const bool player = subjects[subject].slot == 0;
    most = player ? o.objects : o.objects_near;
    walk_ends_us = now_us + (player ? o.walk_most_us : o.near_most_us);
    walk_looks = 0;
    std::fill(table.begin(), table.end(), 0);
    next = 0;
    walk_refused = walk_more = 0;
    capped = false;
    bool made = false;
    (void)node_of(subjects[subject].body, made);
  }

  // One object of the walk.
  void visit(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t k, const std::array<float, 3>& feet) {
    const std::uint64_t at = nodes[k].at;
    std::uint32_t got = 0;
    for (std::uint32_t n = kSpan; n >= kLeastSpan; n /= 2) {
      if (read(gt, reader, at, std::span(buffer).first(n))) {
        got = n;
        break;
      }
      if (reader.spent()) return;
    }
    if (got == 0) {
      ++walk_refused;
      return;
    }
    const std::span<const std::byte> bytes = std::span<const std::byte>(buffer).first(got);
    if (k != 0) {
      const auto end = classes.begin() + static_cast<std::ptrdiff_t>(classes_n);
      if (std::find(classes.begin(), end, word64(bytes, 0)) != end) return;  // somebody else's object
    }
    const bool one_road = o.only_word != kNotRead;
    if (nodes[k].depth < (one_road ? kFromDepth : kDepth)) {
      for (std::uint32_t w = 0; w + 8 <= got; w += 8) {
        if (one_road && k == 0 && w != o.only_word) continue;
        const std::uint64_t to = word64(bytes, w);
        if (!plausible(to) || in_image(to) || to == save_at || to == sheet_at) continue;
        bool made = false;
        const std::uint32_t child = node_of(to, made);
        if (child == 0xFFFF'FFFFu || child == 0) continue;
        if (made) {
          nodes[child].parent = k;
          nodes[child].word = static_cast<std::uint16_t>(w / 8);
          nodes[child].depth = static_cast<std::uint8_t>(nodes[k].depth + 1);
        } else if (nodes[child].others < kMaxOthers) {
          ++nodes[child].others;
          others.push_back({child, k, static_cast<std::uint16_t>(w / 8)});
        }
      }
    }
    // Its points; an object whose last bytes held one is read on.
    std::uint32_t base = 0, from = 0, last_hit = 0, hits = 0;
    const auto hit = [&](const Hit& h) {
      last_hit = h.offset;
      ++hits;
      if (places.size() >= kMaxPlaces && !places_full) {
        tidy();
        places_full = places.size() > kMaxPlaces / 4 * 3;  // hardly one was met twice: it is not worth another sort
      }
      if (places.size() < kMaxPlaces) {
        places.emplace_back(at + h.offset, h.shape);
      } else {
        ++walk_more;
      }
    };
    for (std::span<const std::byte> part = bytes;;) {
      const auto have = static_cast<std::uint32_t>(part.size());
      const bool may_go_on = have == kSpan && base + kSpan < kMaxSpan;
      const std::uint32_t to = base + have - (may_go_on ? 48 : 0);
      const std::uint32_t before = hits;
      scan(part, base, from, to, feet, o.reach, o.highest, o.only_word != kNotRead, hit);
      if (!may_go_on || hits == before || last_hit + 0x100 < to) break;
      from = to - 8;  // the last place looked at began 12 bytes before the end
      base += kSpan - kOverlap;
      std::uint32_t want = std::min(kSpan, kMaxSpan - base);
      while (want > kOverlap && !read(gt, reader, at + base, std::span(buffer).first(want))) want /= 2;
      if (want <= kOverlap) break;
      part = std::span<const std::byte>(buffer).first(want);
    }
  }

  // Each place once, by its address (with the shape it was first met with).
  void tidy() {
    std::stable_sort(places.begin(), places.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    places.erase(std::unique(places.begin(), places.end(), [](const auto& a, const auto& b) { return a.first == b.first; }),
                 places.end());
  }

  // Whose each place is: the closest object that begins at or before it, and the one before that as a second way.
  // Where there are more points than the room for them, those of the objects fewest steps away; on a known road (with its
  // wider bounds) the joints, which have a turn beside them, before places alone.
  struct Owned {
    std::uint64_t at = 0;
    std::uint32_t node = 0, second = 0;  // `second`: 0 none (the body itself is never a second way)
    std::uint8_t shape = 0;
  };
  std::vector<Owned> owners() {
    tidy();
    std::vector<std::uint32_t> by(nodes.size());
    for (std::uint32_t k = 0; k < by.size(); ++k) by[k] = k;
    std::sort(by.begin(), by.end(), [&](std::uint32_t a, std::uint32_t b) { return nodes[a].at < nodes[b].at; });
    std::vector<Owned> all;
    all.reserve(places.size());
    std::size_t n = 0;  // of `by`: the nodes that begin at or before the place
    for (const auto& [at, shape] : places) {
      while (n < by.size() && nodes[by[n]].at <= at) ++n;
      if (n == 0 || at - nodes[by[n - 1]].at >= kMaxSpan) continue;
      Owned one{at, by[n - 1], 0, shape};
      if (n >= 2 && at - nodes[by[n - 2]].at < kMaxSpan) one.second = by[n - 2];
      all.push_back(one);
    }
    const auto rank = [&](const Owned& one) {
      const bool alone = o.only_word != kNotRead && (one.shape & 7) == kPlain;
      return std::pair{alone, nodes[one.node].depth};
    };
    std::stable_sort(all.begin(), all.end(), [&](const Owned& a, const Owned& b) { return rank(a) < rank(b); });
    if (all.size() > kMaxPoints) {
      walk_more += static_cast<std::uint32_t>(all.size() - kMaxPoints);
      all.resize(kMaxPoints);
    }
    std::sort(all.begin(), all.end(), [&](const Owned& a, const Owned& b) { return a.node != b.node ? a.node < b.node : a.at < b.at; });
    return all;
  }

  // The walk is over, by itself or by its time: the ways to the objects that hold a point, and the points, are written.
  void end_walk(Subject& s) {
    const std::uint32_t how = next < nodes.size() ? 2u : capped ? 0u : 1u;
    std::vector<std::uint8_t> wanted(nodes.size(), 0);
    const std::vector<Owned> all = owners();
    if (all.size() < o.few_points && ++s.walks < kMostWalks) {  // hardly there yet: nothing is told of this walk
      s.again_us = now_us + kAgainUs;
      ++f.left;
      walking = kEmpty;
      return;
    }
    for (const Owned& one : all) wanted[one.node] = wanted[one.second] = 1;
    std::vector<std::uint32_t> first_other(nodes.size(), 0);
    std::sort(others.begin(), others.end(), [](const Other& a, const Other& b) { return a.node < b.node; });
    for (std::size_t i = others.size(); i-- > 0;) first_other[others[i].node] = static_cast<std::uint32_t>(i) + 1;
    std::vector<std::uint32_t> open;
    for (std::uint32_t k = 0; k < nodes.size(); ++k) {
      if (wanted[k] != 0) open.push_back(k);
    }
    while (!open.empty()) {
      const std::uint32_t k = open.back();
      open.pop_back();
      const auto want = [&](std::uint32_t parent) {
        if (wanted[parent] == 0) {
          wanted[parent] = 1;
          open.push_back(parent);
        }
      };
      if (k == 0) continue;
      want(nodes[k].parent);
      for (std::uint32_t i = first_other[k]; i != 0 && i <= others.size() && others[i - 1].node == k; ++i) want(others[i - 1].parent);
    }
    const auto link = [&](std::uint32_t k, std::uint32_t parent, std::uint32_t word) {
      out.u8(3);
      out.u8(s.number);
      out.u32(k);
      out.u32(parent);
      out.u16(word);
      out.u8(nodes[k].depth);
      s.links.push_back({nodes[parent].at + std::uint64_t{word} * 8, nodes[k].at, k, parent,
                         static_cast<std::uint16_t>(word), false});
    };
    for (std::uint32_t k = 1; k < nodes.size(); ++k) {
      if (wanted[k] != 0) link(k, nodes[k].parent, nodes[k].word);
    }
    for (const Other& x : others) {
      if (wanted[x.node] != 0) link(x.node, x.parent, x.word);
    }
    for (std::size_t i = 0; i < all.size();) {
      std::size_t end = i;
      while (end < all.size() && all[end].node == all[i].node) ++end;
      Kept kept;
      kept.at = nodes[all[i].node].at;
      kept.first = static_cast<std::uint32_t>(s.points.size());
      kept.n = static_cast<std::uint32_t>(end - i);
      kept.from = static_cast<std::uint32_t>(all[i].at - kept.at);
      out.u8(4);
      out.u8(s.number);
      out.u32(all[i].node);
      out.u16(kept.n);
      for (std::size_t j = i; j < end; ++j) {
        const auto offset = static_cast<std::uint32_t>(all[j].at - kept.at);
        kept.to = std::max(kept.to, offset + ((all[j].shape & 7) == kColumn ? 36u : 12u));
        s.points.push_back({offset, all[j].shape, false, {}});
        out.u16(offset / 4);
        out.u8(all[j].shape);
      }
      s.kept.push_back(kept);
      i = end;
    }
    for (std::size_t i = 0; i < all.size(); ++i) {
      if (all[i].second == 0) continue;
      out.u8(10);
      out.u8(s.number);
      out.u16(static_cast<std::uint32_t>(i));
      out.u32(all[i].second);
      out.u16(static_cast<std::uint32_t>((all[i].at - nodes[all[i].second].at) / 4));
    }
    out.u8(8);
    out.u8(s.number);
    out.u32(static_cast<std::uint32_t>(next));
    out.u32(walk_refused);
    out.u8(how);
    out.u32(walk_more);
    f.objects += next;
    f.refused += walk_refused;
    f.kept += static_cast<std::uint32_t>(s.kept.size());
    f.points += static_cast<std::uint32_t>(s.points.size());
    f.points_more += walk_more;
    std::uint32_t deepest = 0;
    for (std::size_t k = 0; k < next; ++k) deepest = std::max<std::uint32_t>(deepest, nodes[k].depth);
    f.walked.insert(f.walked.end(), {s.number, s.slot, s.param, static_cast<std::uint32_t>(next), deepest,
                                     static_cast<std::uint32_t>(s.kept.size()), static_cast<std::uint32_t>(s.points.size()),
                                     how});
    s.walked = true;
    walking = kEmpty;
  }

  void walk(const proto::GameThread& gt, GuardedReader& reader) {
    if (walking == kEmpty) {
      // The player first, then whoever can speak, then the others.
      const Slot* first = nullptr;
      const auto turn = [&](const Slot& slot) {
        const Subject& s = subjects[slot.subject];
        return s.slot == 0 ? 0 : s.speaks ? 1 : 2;
      };
      for (const Slot& slot : slots) {
        if (slot.subject == kEmpty || slot.still < kStillLooks) continue;
        const Subject& s = subjects[slot.subject];
        if (s.walked || now_us < s.again_us || (s.slot == 0 && !o.only_kinds.empty())) continue;
        if (first == nullptr || turn(slot) < turn(*first)) first = &slot;
      }
      if (first == nullptr) return;
      begin_walk(first->subject);
    }
    Subject& s = subjects[walking];
    const bool here = std::any_of(slots.begin(), slots.end(), [&](const Slot& x) { return x.subject == walking; });
    Pose pose;
    if (!here || !read_pose(gt, reader, s.body, pose)) {
      // It left before its walk was over: what was found is dropped, and it is walked anew should it come back.
      s.kept.clear();
      s.points.clear();
      ++f.left;
      walking = kEmpty;
      return;
    }
    ++walk_looks;
    if (now_us >= walk_ends_us) {
      end_walk(s);
      return;
    }
    const std::uint64_t began = clock();
    const std::uint32_t share = s.slot == 0 || s.speaks ? o.walk_us : o.follow_us;
    for (std::uint32_t done = 0; next < nodes.size(); ++next, ++done) {
      if (o.clock != nullptr ? done % 16 == 15 && clock() - began >= share : done >= kStepObjects) return;
      if (reader.spent()) return;
      if (done % 64 == 63) (void)read_pose(gt, reader, s.body, pose);
      visit(gt, reader, static_cast<std::uint32_t>(next), pose.feet);
    }
    end_walk(s);
  }

  void follow(const proto::GameThread& gt, GuardedReader& reader) {
    const std::uint64_t began = clock();
    held = {};
    bool cut = false;
    std::vector<std::pair<std::uint32_t, std::array<std::int16_t, 3>>> moves;
    for (Slot& slot : slots) {
      if (slot.subject == kEmpty) continue;
      Subject& s = subjects[slot.subject];
      Pose pose;
      if (!read_pose(gt, reader, s.body, pose)) {
        slot.still = 0;
        continue;
      }
      float moved = 0;
      for (int i = 0; i < 3; ++i) moved = std::max(moved, std::fabs(pose.feet[static_cast<std::size_t>(i)] - slot.feet[static_cast<std::size_t>(i)]));
      slot.still = moved < 0.03f ? slot.still + 1 : 0;
      slot.feet = pose.feet;
      out.u8(5);
      out.u8(s.number);
      for (const float v : pose.feet) out.f32(v);
      for (const float v : pose.turn) out.f32(v);
      out.u32(static_cast<std::uint32_t>(pose.animation));
      if (!s.walked || s.kept.empty()) continue;
      if (s.slot == 0) held.player = true;
      else if (s.speaks) held.talker = true;
      moves.clear();
      std::size_t n = 0;
      for (; n < s.kept.size(); ++n, s.next_kept = (s.next_kept + 1) % s.kept.size()) {
        if ((o.clock != nullptr && n % 16 == 15 && clock() - began >= o.follow_us) || reader.spent()) {
          cut = true;
          break;
        }
        // The feet move while a long list is read.
        if (n % 64 == 63) (void)read_pose(gt, reader, s.body, pose);
        const Kept& kept = s.kept[s.next_kept];
        const std::uint32_t from = kept.from & ~7u, to = (kept.to + 7) & ~7u;
        const bool there = read(gt, reader, kept.at + from, std::span(buffer).first(to - from));
        const Floats v{buffer.data(), std::size_t{to - from} / 4};
        for (std::uint32_t i = 0; i < kept.n; ++i) {
          Point& p = s.points[kept.first + i];
          std::array<std::int16_t, 3> now{kGone, kGone, kGone};
          if (there) {
            const std::size_t at = (p.offset - from) / 4, step = (p.shape & 7) == kColumn ? 4 : 1;
            for (std::size_t c = 0; c < 3; ++c) {
              now[c] = millimetres(v(at + c * step) - ((p.shape & kWorld) != 0 ? pose.feet[c] : 0.0f));
            }
            if (now[0] == kGone || now[1] == kGone || now[2] == kGone) now = {kGone, kGone, kGone};
          }
          bool tell = !p.told;
          for (std::size_t c = 0; c < 3; ++c) tell = tell || std::abs(int{now[c]} - int{p.last[c]}) >= static_cast<int>(kStepMm);
          if (!tell) continue;
          p.told = true;
          p.last = now;
          moves.emplace_back(kept.first + i, now);
        }
      }
      for (std::size_t i = 0; i < moves.size(); i += 0xFFFF) {
        const std::size_t m = std::min<std::size_t>(moves.size() - i, 0xFFFF);
        out.u8(6);
        out.u8(s.number);
        out.u16(static_cast<std::uint32_t>(m));
        for (std::size_t j = i; j < i + m; ++j) {
          out.u16(moves[j].first);
          out.raw(moves[j].second.data(), 6);
        }
      }
      f.changes += moves.size();
      // Whether the ways still lead where they did, some at a look.
      for (std::uint32_t c = 0; c < kLinkChecks && c < s.links.size() && !reader.spent(); ++c) {
        Link& l = s.links[s.next_link];
        s.next_link = (s.next_link + 1) % s.links.size();
        std::array<std::byte, 8> raw{};
        if (l.broken || (read(gt, reader, l.at, raw) && word64(raw, 0) == l.to)) continue;
        l.broken = true;
        ++f.breaks;
        out.u8(7);
        out.u8(s.number);
        out.u32(l.node);
        out.u32(l.parent);
        out.u16(l.word);
      }
    }
    if (cut) ++f.turns_cut;
  }
};

PointsSeek::PointsSeek(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
PointsSeek::~PointsSeek() = default;

void PointsSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

void PointsSeek::nearby(std::span<const Near> now_near) {
  impl_->near.assign(now_near.begin(), now_near.begin() + static_cast<std::ptrdiff_t>(std::min(now_near.size(), kMaxNear)));
}

bool PointsSeek::due(std::uint64_t now_us) const noexcept { return now_us >= impl_->due_us; }

void PointsSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  m.due_us = now_us + kEveryUs;
  m.now_us = now_us;
  const std::lock_guard lock(m.mutex);
  if (m.f.bytes + m.out.bytes.size() >= kMaxBytes) {
    m.f.full = true;
    return;
  }
  ++m.f.looks;
  m.out.u8(1);
  m.out.u32(static_cast<std::uint32_t>((now_us - m.began_us) / 1000));
  m.out.u8(std::min(m.marks.load(std::memory_order_acquire), 255u));
  m.save_at = slot_of(m.o.image, m.o.save_slot);
  m.sheet_at = m.save_at != 0 ? m.pointer(gt, reader, m.save_at + m.o.sheet_word) : 0;
  m.choose(gt, reader);
  m.follow(gt, reader);
  m.walk(gt, reader);
}

PointsSeek::Held PointsSeek::held() const noexcept { return impl_->held; }

PointsFound PointsSeek::found() const {
  const std::lock_guard lock(impl_->mutex);
  PointsFound f = impl_->f;
  f.bytes += impl_->out.bytes.size();
  if (impl_->walking != kEmpty) {
    f.under_way = {impl_->walking, static_cast<std::uint32_t>(impl_->next), static_cast<std::uint32_t>(impl_->nodes.size()),
                   impl_->walk_looks};
  }
  return f;
}

std::vector<std::byte> PointsSeek::drain() {
  const std::lock_guard lock(impl_->mutex);
  std::vector<std::byte> more = std::move(impl_->out.bytes);
  impl_->out.bytes.clear();
  impl_->f.bytes += more.size();
  return more;
}

}  // namespace en::gal::lodestar
