// The numbers that turn with the view (lodestar_trial.hpp's TurnSeek and its file's format; the compass, O280).
//
// A walk breadth first from the HUD's object and the menus', then copies of what it met, one for each direction of the
// view, compared with the first. Of those copies nothing leaves this file but the numbers that turned and came back.
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <mutex>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

namespace en::gal::lodestar {

namespace {

using Seek = TurnSeek;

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

// The turn from one direction to another, in degrees, 0 to 180.
float apart(float a, float b) {
  const float d = std::fabs(a - b);
  return d > 180.0f ? 360.0f - d : d;
}

bool counts(double v) { return std::isfinite(v) && (v == 0 || (std::fabs(v) >= Seek::kLeast && std::fabs(v) <= Seek::kMost)); }

// The number of one form that stands in a word of eight bytes, at `offset` in it; nothing where it could be none.
std::optional<double> number(std::uint64_t word, std::uint32_t offset, std::uint8_t form) {
  switch (form) {
    case Seek::kF64: {
      const double v = std::bit_cast<double>(word);
      return counts(v) ? std::optional(v) : std::nullopt;
    }
    case Seek::kF32: {
      const double v = std::bit_cast<float>(static_cast<std::uint32_t>(word >> (offset * 8)));
      return counts(v) ? std::optional(v) : std::nullopt;
    }
    case Seek::kI32: {
      const auto v = static_cast<std::int32_t>(static_cast<std::uint32_t>(word >> (offset * 8)));
      return v >= -Seek::kMostWhole && v <= Seek::kMostWhole ? std::optional<double>(v) : std::nullopt;
    }
    default:
      return static_cast<double>(static_cast<std::int16_t>(static_cast<std::uint16_t>(word >> (offset * 8))));
  }
}

// Whether bytes could be letters, one byte each: some that end in "=" to "G" would read as a number a place could have.
bool letters(std::span<const std::byte> bytes) {
  return std::all_of(bytes.begin(), bytes.end(), [](std::byte b) { return std::to_integer<unsigned>(b) - 0x20u < 0x5Fu; });
}

// A number that stands still, in whole twentieths: nothing where it could be no place, or could be letters.
std::optional<std::int32_t> twentieths(std::span<const std::byte> bytes) {
  double v = 0;
  if (bytes.size() == 8) {
    std::memcpy(&v, bytes.data(), 8);
  } else {
    float one = 0;
    std::memcpy(&one, bytes.data(), 4);
    v = one;
  }
  if (!std::isfinite(v) || std::fabs(v) < Seek::kStillLeast || std::fabs(v) > Seek::kStillMost || letters(bytes)) return std::nullopt;
  return static_cast<std::int32_t>(std::lround(v * 20.0));
}

constexpr std::uint32_t kNobody = 0xFFFF'FFFFu;

}  // namespace

struct TurnSeek::Impl {
  struct Node {
    std::uint64_t at = 0;
    std::uint32_t parent = kNobody;
    std::uint16_t word = 0;
    std::uint8_t depth = 0, others = 0;
    std::uint32_t kept = 0;  // where its copy stands in `store`, in words of eight bytes
    std::uint32_t span = 0;  // the bytes of it: up to the object that begins next
  };
  struct Other {
    std::uint32_t node = 0, parent = 0;
    std::uint16_t word = 0;
  };
  // A pointer to what a static of the image points to: entered when the rest is done.
  struct Late {
    std::uint64_t at = 0;
    std::uint32_t parent = 0;
    std::uint16_t word = 0;
    std::uint8_t depth = 0;
  };
  // Eight bytes that differed in the second direction, and what they read in each.
  struct Entry {
    std::uint32_t node = 0;
    std::uint16_t offset = 0;
    std::uint8_t quiet = 0;   // the four-byte halves that did not differ while the view stood still
    std::uint8_t halves = 0;  // of them, those that differed in every direction so far
    bool way = false;         // its object had moved: found by its way at every look
    std::array<std::uint64_t, 3> read{};
  };
  struct Number {
    std::uint32_t node = 0;
    std::uint16_t offset = 0;
    std::uint8_t form = 0;
    bool way = false;
    float last = kGone;
  };

  Options o;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0, due_us = 0, now_us = 0, look_began = 0;
  std::uint32_t reads = 0;  // of this look
  std::vector<std::byte> buffer;
  std::uint64_t save_at = 0, sheet_at = 0;
  std::array<std::uint64_t, kRoots> root_at{};

  // The statics' pointers, read a stretch at a look.
  std::vector<std::uint64_t> statics;
  std::size_t statics_part = 0;
  std::uint32_t statics_next = 0;
  bool statics_read = false;

  // The walk.
  std::vector<Node> nodes;
  std::vector<Other> others;
  std::vector<Late> late;
  std::vector<std::uint32_t> table;  // the nodes by address, open addressing: a node's number and one, 0 empty
  int table_shift = 0;
  std::size_t next = 0, room = 0, late_next = 0, tier_from = 0;
  std::uint32_t tier = 0, tier_refused = 0, tier_read = 0;
  std::uint64_t walk_ends_us = 0;
  bool walked = false;

  // The copies. `by`: the objects with a copy, by address. A bit of `noisy` is four bytes that differed while the view
  // stood still.
  std::vector<std::uint32_t> by;
  std::vector<std::byte> store;
  std::vector<std::uint64_t> noisy;
  std::uint32_t pass = 0;  // under way: 0 the first copy, 1 the second of the first direction, 2 to 4; 5: none is left
  std::size_t at = 0;      // of `by`, or of `entries`
  bool begun = false;
  std::uint64_t wait_us = 0;  // the second copy of the first direction begins no sooner
  float pass_heading = -1;
  std::uint32_t pass_reads = 0, pass_refused = 0, pass_more = 0;
  std::array<float, 5> headings{-1, -1, -1, -1, -1};  // by the stages: of 1 to 4
  std::vector<Entry> entries, kept_entries;
  std::vector<std::pair<std::uint32_t, std::uint64_t>> moved;  // objects that stand elsewhere now, by number
  std::vector<std::uint8_t> has_moved;  // by object
  std::size_t moved_next = 0;

  std::vector<Number> numbers;
  std::vector<std::uint32_t> holders;  // the objects on the way to one, whose numbers that stand still are told once
  std::size_t holders_next = 0, follow_next = 0;
  float follow_heading = -1, turned = 0;
  std::atomic<std::uint32_t> reached{0};

  float heading = -1, still_from = -1;
  std::uint32_t still = 0;

  mutable std::mutex mutex;  // `out`, `f`
  Out out;
  TurnsFound f;

  explicit Impl(Options options) : o(std::move(options)) {
    buffer.resize(kSpan);
    o.objects = std::clamp<std::size_t>(o.objects, 16, kMaxObjects);
    table.assign(std::bit_ceil(o.objects) * 2, 0);
    table_shift = 64 - std::countr_zero(table.size());
    f.by_depth.assign(kDepth + 1, 0);
    out.raw("ENTRN\0\0\1", 8);
    out.u32(1);
    out.u32(16);
  }

  // Another HUD's object is another world's: what was met behind the first is gone, and so is all that was made of it.
  void begin_anew() {
    if (tier != 0) ++f.again;
    nodes.clear();
    others.clear();
    late.clear();
    statics.clear();
    std::fill(table.begin(), table.end(), 0);
    statics_part = next = room = late_next = tier_from = 0;
    statics_next = tier = tier_refused = tier_read = 0;
    statics_read = walked = begun = false;
    by.clear();
    store.clear();
    noisy.clear();
    entries.clear();
    kept_entries.clear();
    moved.clear();
    has_moved.clear();
    moved_next = at = 0;
    pass = 0;
    headings.fill(-1);
    reached.store(0, std::memory_order_release);
    f.stage = f.statics = f.late_left = f.kept_more = 0;
    f.kept_bytes = 0;
    f.deepest = false;
    f.walked.clear();
    f.passes.clear();
    f.by_depth.assign(kDepth + 1, 0);
  }

  // An address an object may stand at. A number with nothing behind it reads as a low one.
  [[nodiscard]] bool may_stand(std::uint64_t a) const { return plausible(a) && a >= o.lowest && !in_image(a); }
  [[nodiscard]] bool in_image(std::uint64_t a) const { return a >= o.image_base && a - o.image_base < o.image_size; }
  // Whether this look has had its share of time (asked after each read, for one read may be slow).
  [[nodiscard]] bool spent(const GuardedReader& reader) const {
    if (reader.spent()) return true;
    return o.clock != nullptr ? reads % 8 == 7 && o.clock(o.clock_self) - look_began >= o.look_us : reads >= kStepReads;
  }

  bool read(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t a, std::span<std::byte> into) {
    ++reads;
    return plausible(a) && reader.copy_into(gt, proto::Group::Session, a, into, 8).has_value();
  }
  std::uint64_t pointer(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t a) {
    std::array<std::byte, 8> raw{};
    if (!read(gt, reader, a & ~std::uint64_t{7}, raw)) return 0;
    const std::uint64_t v = word64(raw, 0);
    return plausible(v) ? v : 0;
  }

  void read_heading(const proto::GameThread& gt, GuardedReader& reader) {
    heading = -1;
    std::array<std::byte, 8> raw{};
    if (root_at[0] == 0 || !read(gt, reader, root_at[0] + (o.heading_at & ~7u), raw)) return;
    float v = 0;
    std::memcpy(&v, raw.data() + o.heading_at % 8, 4);
    if (std::isfinite(v) && v >= 0.0f && v <= 360.0f) heading = v;
  }

  // ---- The walk

  // The node at an address, or the place in the table where it would stand.
  std::uint32_t& place_of(std::uint64_t a) {
    std::size_t i = static_cast<std::size_t>((a >> 3) * 0x9E37'79B9'7F4A'7C15ull >> table_shift);
    while (table[i] != 0 && nodes[table[i] - 1].at != a) i = (i + 1) & (table.size() - 1);
    return table[i];
  }
  std::uint32_t node_at(std::uint64_t a) { return place_of(a) - 1; }  // kNobody: none

  // Whether an address lies in a root's own object, whose parts stand for all of it.
  [[nodiscard]] bool in_root(std::uint64_t a) const {
    for (std::size_t i = 0; i < kRoots; ++i) {
      if (root_at[i] != 0 && a - root_at[i] < o.root_spans[i]) return true;
    }
    return false;
  }

  void add(std::uint64_t a, std::uint32_t parent, std::uint32_t word, std::uint32_t depth) {
    if (parent != kNobody && in_root(a)) return;
    std::uint32_t& place = place_of(a);
    if (place != 0) {
      Node& n = nodes[place - 1];
      if (parent != kNobody && n.parent != kNobody && n.others < kMaxOthers) {
        ++n.others;
        others.push_back({place - 1, parent, static_cast<std::uint16_t>(word)});
      }
      return;
    }
    if (nodes.size() >= room) return;
    Node n;
    n.at = a;
    n.parent = parent;
    n.word = static_cast<std::uint16_t>(word);
    n.depth = static_cast<std::uint8_t>(depth);
    nodes.push_back(n);
    place = static_cast<std::uint32_t>(nodes.size());
    ++f.by_depth[depth];
  }

  void read_statics() {
    for (std::uint32_t n = 0; !statics_read && n < 256; ++n) {
      if (o.image == nullptr || statics_part >= o.data.size() || statics.size() >= kMaxStatics) {
        statics_read = true;
        break;
      }
      const std::uint32_t size = std::min<std::uint32_t>(kSpan, o.data[statics_part].size - statics_next) & ~7u;
      if (size == 0) {
        ++statics_part;
        statics_next = 0;
        continue;
      }
      const auto part = std::span(buffer).first(size);
      if (o.image->read(std::uint64_t{o.data[statics_part].rva} + statics_next, part)) {
        for (std::uint32_t w = 0; w < size; w += 8) {
          const std::uint64_t to = word64(part, w);
          if (may_stand(to) && std::find(root_at.begin(), root_at.end(), to) == root_at.end()) statics.push_back(to);
        }
      }
      statics_next += size;
      if (o.clock != nullptr && n % 8 == 7 && o.clock(o.clock_self) - look_began >= o.look_us) break;
    }
    if (!statics_read) return;
    std::sort(statics.begin(), statics.end());
    statics.erase(std::unique(statics.begin(), statics.end()), statics.end());
    f.statics = static_cast<std::uint32_t>(statics.size());
  }

  // The next root's walk, then that of what the statics point to; false when there is no more.
  bool next_tier(std::uint32_t how) {
    if (tier != 0) {
      f.walked.insert(f.walked.end(), {static_cast<std::uint32_t>(nodes.size() - tier_from), tier_read, tier_refused, how});
    }
    if (tier > kRoots || how == kLate) return false;
    tier_from = nodes.size();
    tier_read = tier_refused = 0;
    next = nodes.size();
    ++tier;
    if (tier <= kRoots) {
      // The HUD's own takes three quarters of the room at most, and the menus' what the HUD's has left.
      room = tier == 1 ? o.objects / 4 * 3 : o.objects;
      if (const std::uint64_t a = root_at[tier - 1]; a != 0) {
        for (std::uint32_t p = 0; p * kKeep < o.root_spans[tier - 1]; ++p) add(a + p * kKeep, kNobody, tier - 1 + p * kRoots, 0);
      }
    } else {
      room = o.objects;
    }
    return true;
  }

  void visit(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t k) {
    // Whole, or (near the end of what is there) as much as reads; most that do not read are no address at all.
    std::uint32_t got = read(gt, reader, nodes[k].at, buffer) ? kSpan : 0;
    if (got == 0 && !reader.spent() && read(gt, reader, nodes[k].at, std::span(buffer).first(kLeastSpan))) {
      got = kLeastSpan;
      for (std::uint32_t n = kSpan / 2; n > kLeastSpan && got == kLeastSpan; n /= 2) {
        if (read(gt, reader, nodes[k].at, std::span(buffer).first(n))) got = n;
      }
      if (got == kLeastSpan) (void)read(gt, reader, nodes[k].at, std::span(buffer).first(got));
    }
    if (reader.spent()) return;
    if (got == 0) {
      ++tier_refused;
      return;
    }
    ++tier_read;
    if (nodes[k].parent == kNobody) got = std::min(got, kKeep);  // the next part has the rest
    const std::span<const std::byte> bytes = std::span<const std::byte>(buffer).first(got);
    const std::uint32_t depth = nodes[k].depth + 1u;
    for (std::uint32_t w = 0; w + 8 <= got; w += 8) {
      const std::uint64_t to = word64(bytes, w);
      if (!may_stand(to) || to == save_at || to == sheet_at || to == nodes[k].at) continue;
      if (depth > kDepth) {
        f.deepest = true;
        return;
      }
      if (tier <= kRoots && std::binary_search(statics.begin(), statics.end(), to)) {
        if (late.size() < kMaxStatics) late.push_back({to, k, static_cast<std::uint16_t>(w / 8), static_cast<std::uint8_t>(depth)});
        continue;
      }
      add(to, k, w / 8, depth);
    }
  }

  void walk(const proto::GameThread& gt, GuardedReader& reader) {
    if (tier == 0) {
      walk_ends_us = now_us + o.walk_most_us;
      (void)next_tier(kWhole);
    }
    for (;;) {
      if (now_us >= walk_ends_us) {
        (void)next_tier(kLate);
        break;
      }
      const bool full = nodes.size() >= room;
      if (!full && next < nodes.size()) {
        if (spent(reader)) return;
        visit(gt, reader, static_cast<std::uint32_t>(next));
        if (reader.spent()) return;  // this object again at the next look
        ++next;
        continue;
      }
      if (!full && tier > kRoots && late_next < late.size()) {
        const Late& l = late[late_next++];
        add(l.at, l.parent, l.word, l.depth);
        continue;
      }
      if (!next_tier(full ? kFull : kWhole)) break;
    }
    f.late_left = static_cast<std::uint32_t>(late.size() - late_next);
    keep_room();
    walked = true;
  }

  // How much of each object is copied: up to the one that begins next, so that nothing is copied twice; and where all of
  // it is more than there is room for, the objects fewest steps away (the walk's own order).
  void keep_room() {
    std::vector<std::uint32_t> all(nodes.size());
    for (std::uint32_t k = 0; k < all.size(); ++k) all[k] = k;
    std::sort(all.begin(), all.end(), [&](std::uint32_t a, std::uint32_t b) { return nodes[a].at < nodes[b].at; });
    for (std::size_t i = 0; i < all.size(); ++i) {
      const std::uint64_t gap = i + 1 < all.size() ? nodes[all[i + 1]].at - nodes[all[i]].at : kKeep;
      nodes[all[i]].span = static_cast<std::uint32_t>(std::min<std::uint64_t>(gap, kKeep));
    }
    std::size_t bytes = 0;
    for (Node& n : nodes) {
      if (bytes + n.span > o.kept) {
        n.span = 0;
        ++f.kept_more;
        continue;
      }
      bytes += n.span;
    }
    std::uint32_t words = 0;
    for (const std::uint32_t k : all) {
      if (nodes[k].span == 0) continue;
      nodes[k].kept = words;
      words += nodes[k].span / 8;
      by.push_back(k);
    }
    store.assign(std::size_t{words} * 8, std::byte{0});
    noisy.assign(std::size_t{words} * 2 / 64 + 1, 0);
    f.kept_bytes = store.size();
  }

  // ---- The passes

  [[nodiscard]] std::uint64_t first(const Node& n, std::uint32_t offset) const {
    return word64(store, (std::size_t{n.kept} + offset / 8) * 8);
  }
  [[nodiscard]] std::uint8_t halves(const Node& n, std::uint32_t offset) const {
    const std::size_t bit = (std::size_t{n.kept} + offset / 8) * 2;
    return static_cast<std::uint8_t>(~(noisy[bit / 64] >> (bit % 64)) & 3u);
  }
  static std::uint8_t differs(std::uint64_t a, std::uint64_t b) {
    const std::uint64_t d = a ^ b;
    return static_cast<std::uint8_t>(((d & 0xFFFF'FFFFu) != 0 ? 1 : 0) | (d >> 32 != 0 ? 2 : 0));
  }

  // What one pass makes of an object's bytes.
  void take(std::uint32_t k, std::span<const std::byte> bytes, bool way) {
    Node& n = nodes[k];
    if (pass == 0) {
      std::memcpy(store.data() + std::size_t{n.kept} * 8, bytes.data(), bytes.size());
      return;
    }
    for (std::uint32_t w = 0; w + 8 <= bytes.size(); w += 8) {
      const std::uint64_t now = word64(bytes, w), was = first(n, w);
      if (now == was) continue;
      if (pass == 1) {
        const std::size_t bit = (std::size_t{n.kept} + w / 8) * 2;
        noisy[bit / 64] |= std::uint64_t{differs(now, was)} << (bit % 64);
        continue;
      }
      // An object that stands elsewhere now: what draws such pictures may be made anew for each of them.
      if (may_stand(now) && may_stand(was) && halves(n, w) == 3) {
        const std::uint32_t child = node_at(was);
        if (child != kNobody && nodes[child].parent == k && nodes[child].word == w / 8 && nodes[child].span != 0) {
          if (has_moved[child] == 0) moved.emplace_back(child, now);
          has_moved[child] = 1;
          continue;
        }
      }
      const auto good = static_cast<std::uint8_t>(differs(now, was) & halves(n, w));
      if (good == 0) continue;
      if (entries.size() >= kMaxEntries) {
        ++pass_more;
        continue;
      }
      entries.push_back({k, static_cast<std::uint16_t>(w), halves(n, w), good, way, {now, 0, 0}});
    }
  }

  // The objects by address, as many in one copy as lie in one stretch; true when all are done.
  bool sweep(const proto::GameThread& gt, GuardedReader& reader) {
    while (at < by.size()) {
      if (spent(reader)) return false;
      const std::uint64_t from = nodes[by[at]].at;
      std::size_t end = at;
      std::uint64_t to = from;
      while (end < by.size() && nodes[by[end]].at + nodes[by[end]].span - from <= kSpan) {
        to = nodes[by[end]].at + nodes[by[end]].span;
        ++end;
      }
      const auto size = static_cast<std::size_t>(to - from);
      const bool whole = read(gt, reader, from, std::span(buffer).first(size));
      for (std::size_t i = at; i < end; ++i) {
        const std::uint32_t k = by[i];
        Node& n = nodes[k];
        if (n.span == 0) {
          ++pass_refused;
          continue;
        }
        if (whole) {
          ++pass_reads;
          take(k, std::span<const std::byte>(buffer).subspan(static_cast<std::size_t>(n.at - from), n.span), false);
          continue;
        }
        // One by one, and of the first copy as much as reads.
        while (!read(gt, reader, n.at, std::span(buffer).first(n.span))) {
          if (reader.spent()) return false;
          if (pass != 0 || n.span <= 8) {
            if (pass == 0) n.span = 0;
            break;
          }
          n.span = n.span / 2 & ~7u;
        }
        if (n.span == 0) {
          ++pass_refused;
          continue;
        }
        ++pass_reads;
        take(k, std::span<const std::byte>(buffer).first(n.span), false);
      }
      at = end;
    }
    // Those that stand elsewhere now, and what of theirs does.
    while (moved_next < moved.size()) {
      if (spent(reader)) return false;
      const auto [k, a] = moved[moved_next];
      if (read(gt, reader, a, std::span(buffer).first(nodes[k].span))) {
        ++pass_reads;
        take(k, std::span<const std::byte>(buffer).first(nodes[k].span), true);
      } else {
        ++pass_refused;
      }
      ++moved_next;
    }
    return true;
  }

  // Where an object stands now: at its address, or, had it moved, where its way leads.
  std::uint64_t now_at(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t k, bool way) {
    if (!way) return nodes[k].at;
    const std::uint32_t parent = nodes[k].parent;
    if (parent == kNobody) return nodes[k].at;
    const std::uint64_t holder = now_at(gt, reader, parent, has_moved[parent] != 0);
    return holder != 0 ? pointer(gt, reader, holder + std::uint64_t{nodes[k].word} * 8) : 0;
  }

  // The entries once more, an object at a time; true when all are done. `judge` says whether one goes on.
  template <class Judge>
  bool again(const proto::GameThread& gt, GuardedReader& reader, Judge judge) {
    while (at < entries.size()) {
      if (spent(reader)) return false;
      std::size_t end = at;
      while (end < entries.size() && entries[end].node == entries[at].node && entries[end].way == entries[at].way) ++end;
      const Node& n = nodes[entries[at].node];
      const std::uint64_t a = now_at(gt, reader, entries[at].node, entries[at].way);
      if (a != 0 && read(gt, reader, a, std::span(buffer).first(n.span))) {
        ++pass_reads;
        for (std::size_t i = at; i < end; ++i) {
          Entry e = entries[i];
          e.read[pass - 2] = word64(buffer, e.offset);
          if (judge(e, first(n, e.offset))) kept_entries.push_back(e);
        }
      } else {
        ++pass_refused;
      }
      at = end;
    }
    return true;
  }

  // Whether a number is as near its first value, among all it read, as the view is to its first direction; and in what
  // form it is one.
  void judge_back(const Entry& e, std::uint64_t was) {
    const float off = apart(pass_heading, headings[1]);
    const double share = 0.02 + 2.0 * off / kApart;
    const auto fits = [&](std::uint32_t offset, std::uint8_t form) {
      const auto a = number(was, offset, form), b = number(e.read[0], offset, form), c = number(e.read[1], offset, form),
                 d = number(e.read[2], offset, form);
      if (!a || !b || !c || !d || *a == *b || *a == *c || *b == *c) return false;
      const double wide = std::max(std::fabs(*b - *a), std::fabs(*c - *a));
      const double slack = form == kI32 || form == kI16 ? 1.0 : 0.0;
      if (std::fabs(*d - *a) > wide * share + slack) return false;
      // Whole numbers a step or two apart come back by chance.
      return slack == 0.0 || wide >= 4.0;
    };
    const auto found = [&](std::uint32_t offset, std::uint8_t form) {
      Number n;
      n.node = e.node;
      n.offset = static_cast<std::uint16_t>(e.offset + offset);
      n.form = form;
      n.way = e.way;
      numbers.push_back(n);
    };
    for (std::uint32_t h = 0; h < 2; ++h) {
      if ((e.halves >> h & 1) == 0) continue;
      bool half = false;
      for (const std::uint8_t form : {kF32, kI32}) {
        if (half || !fits(h * 4, form)) continue;
        found(h * 4, form);
        half = true;
      }
      for (std::uint32_t q = 0; q < 2 && !half; ++q) {
        if (fits(h * 4 + q * 2, kI16)) found(h * 4 + q * 2, kI16);
      }
    }
    // (The upper half of a long fraction reads as a short one that rises with it: both are told.)
    if (e.quiet == 3 && fits(0, kF64)) found(0, kF64);
  }

  void begin_pass() {
    at = 0;
    pass_heading = heading;
    pass_reads = pass_refused = pass_more = 0;
    begun = true;
    kept_entries.clear();
    if (pass == 2) {
      entries.clear();
      moved.clear();
      moved_next = 0;
      has_moved.assign(nodes.size(), 0);
    }
    if (pass == 4) numbers.clear();
  }

  void end_pass() {
    begun = false;
    std::uint32_t go_on = 0;
    if (pass == 1) {
      for (const std::uint64_t bits : noisy) go_on += static_cast<std::uint32_t>(std::popcount(bits));  // here: those left out
    } else if (pass == 2) {
      go_on = static_cast<std::uint32_t>(entries.size());
    } else if (pass == 3) {
      std::swap(entries, kept_entries);
      go_on = static_cast<std::uint32_t>(entries.size());
    } else if (pass == 4) {
      go_on = static_cast<std::uint32_t>(numbers.size());
    }
    if (pass != 0) {
      const auto elsewhere = static_cast<std::uint32_t>(moved.size());
      f.passes.insert(f.passes.end(), {pass, pass_reads, pass_refused, go_on, pass_more, elsewhere});
      out.u8(2);
      out.u8(pass);
      out.f32(pass_heading);
      out.u32(pass_reads);
      out.u32(pass_refused);
      out.u32(go_on);
      out.u32(pass_more);
      out.u32(elsewhere);
      headings[pass] = pass_heading;
      reached.store(pass, std::memory_order_release);
      f.stage = pass;
    }
    if (pass == 4) tell();
    ++pass;
    at = 0;
  }

  // Whether the view stands where the next pass wants it.
  [[nodiscard]] bool wanted() const {
    if (heading < 0 || still < kStillLooks) return false;
    if (pass == 1) return true;
    if (pass == 4) return apart(heading, headings[1]) <= kBack;
    for (std::uint32_t p = 1; p < pass; ++p) {
      if (apart(heading, headings[p]) < kApart) return false;
    }
    return true;
  }

  void passes(const proto::GameThread& gt, GuardedReader& reader) {
    if (begun && (heading < 0 || apart(heading, pass_heading) > kSteady)) {
      begun = false;
      ++f.again;
      if (pass == 1) pass = 0;  // both copies of the first direction
      if (pass == 0) std::fill(noisy.begin(), noisy.end(), 0);
      return;
    }
    if (!begun) {
      if (pass == 0 ? heading < 0 || still < kStillLooks : pass == 1 ? false : !wanted()) return;
      begin_pass();
    }
    if (pass == 1 && now_us < wait_us) return;
    bool done = false;
    if (pass <= 2) {
      done = sweep(gt, reader);
    } else if (pass == 3) {
      done = again(gt, reader, [&](Entry& e, std::uint64_t was) {
        e.halves &= static_cast<std::uint8_t>(differs(e.read[1], was) & differs(e.read[1], e.read[0]));
        return e.halves != 0;
      });
    } else {
      done = again(gt, reader, [&](const Entry& e, std::uint64_t was) {
        judge_back(e, was);
        return true;
      });
    }
    if (!done) return;
    // The second copy comes a while after, and goes by the first one's heading: the view must not have moved meanwhile.
    const float was = pass_heading;
    end_pass();
    if (pass == 1) {
      begin_pass();
      pass_heading = was;
      wait_us = now_us + kBetweenUs;
    }
  }

  // The numbers that turned and came back: the ways to them, and what they read in each direction.
  void tell() {
    // Those nearest the roots, and before them all what can be more than a turn's sine or cosine.
    const auto of = [&](const Number& n) {
      return std::lower_bound(kept_entries.begin(), kept_entries.end(), n, [](const Entry& e, const Number& x) {
        return std::tuple(e.node, e.way, e.offset + 0) < std::tuple(x.node, x.way, x.offset & ~7);
      });
    };
    std::sort(kept_entries.begin(), kept_entries.end(), [](const Entry& a, const Entry& b) {
      return std::tuple(a.node, a.way, a.offset) < std::tuple(b.node, b.way, b.offset);
    });
    const auto values = [&](const Number& n) {
      const Entry& e = *of(n);
      const std::uint32_t in = n.offset % 8;
      return std::array<double, 4>{number(first(nodes[n.node], e.offset), in, n.form).value_or(0), number(e.read[0], in, n.form).value_or(0),
                                   number(e.read[1], in, n.form).value_or(0), number(e.read[2], in, n.form).value_or(0)};
    };
    std::vector<std::pair<std::uint32_t, Number>> ranked;
    ranked.reserve(numbers.size());
    for (const Number& n : numbers) {
      const auto v = values(n);
      const bool unit = std::all_of(v.begin(), v.end(), [](double x) { return std::fabs(x) <= 1.0001; });
      ranked.emplace_back((unit ? 256u : 0u) + nodes[n.node].depth, n);
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    if (ranked.size() > kMaxFollowed) {
      f.followed_more = static_cast<std::uint32_t>(ranked.size() - kMaxFollowed);
      ranked.resize(kMaxFollowed);
    }
    numbers.clear();
    std::vector<std::uint8_t> held(nodes.size(), 0);
    for (const auto& [rank, n] : ranked) {
      numbers.push_back(n);
      for (std::uint32_t k = n.node; k != kNobody && held[k] == 0; k = nodes[k].parent) {
        held[k] = 1;
        if (holders.size() < kMaxHolders) holders.push_back(k);
        else ++f.holders_more;
      }
    }
    std::sort(numbers.begin(), numbers.end(), [](const Number& a, const Number& b) {
      return std::tuple(a.node, a.way, a.offset, a.form) < std::tuple(b.node, b.way, b.offset, b.form);
    });
    f.followed = static_cast<std::uint32_t>(numbers.size());

    // The object that begins next before a number's own, near enough to be the one it belongs to.
    const auto before = [&](std::uint32_t k) {
      if (nodes[k].parent == kNobody) return kNobody;
      const auto it = std::lower_bound(by.begin(), by.end(), nodes[k].at, [&](std::uint32_t b, std::uint64_t a) { return nodes[b].at < a; });
      return it == by.begin() || nodes[k].at - nodes[*(it - 1)].at >= kSpan ? kNobody : *(it - 1);
    };
    std::vector<std::uint8_t> wanted_nodes(nodes.size(), 0);
    std::vector<std::uint32_t> open;
    const auto want = [&](std::uint32_t k) {
      for (; k != kNobody && wanted_nodes[k] == 0; k = nodes[k].parent) {
        wanted_nodes[k] = 1;
        open.push_back(k);
      }
    };
    for (const Number& n : numbers) {
      want(n.node);
      want(before(n.node));
    }
    std::sort(others.begin(), others.end(), [](const Other& a, const Other& b) { return a.node < b.node; });
    const auto others_of = [&](std::uint32_t k) {
      return std::equal_range(others.begin(), others.end(), Other{k, 0, 0}, [](const Other& a, const Other& b) { return a.node < b.node; });
    };
    // Every other parent of an object on the first way to a number, with the first way to that parent; no further.
    const std::vector<std::uint32_t> on_the_way = open;
    for (const std::uint32_t k : on_the_way) {
      const auto [a, b] = others_of(k);
      for (auto it = a; it != b; ++it) want(it->parent);
    }
    const auto node = [&](std::uint32_t k, std::uint32_t parent, std::uint32_t word) {
      out.u8(3);
      out.u32(k);
      out.u32(parent);
      out.u16(word);
      out.u8(nodes[k].depth);
    };
    for (std::uint32_t k = 0; k < nodes.size(); ++k) {
      if (wanted_nodes[k] != 0) node(k, nodes[k].parent, nodes[k].word);
    }
    for (const Other& x : others) {
      if (wanted_nodes[x.node] != 0 && wanted_nodes[x.parent] != 0) node(x.node, x.parent, x.word);
    }
    for (const Number& n : numbers) {
      out.u8(4);
      out.u32(n.node);
      out.u16(n.offset);
      out.u8(n.form);
      out.u8(n.way ? 1 : 0);
      for (const double v : values(n)) out.f32(static_cast<float>(v));
    }
    for (std::size_t i = 0; i < numbers.size(); ++i) {
      const std::uint32_t second = before(numbers[i].node);
      const std::uint64_t offset = second == kNobody ? 0 : nodes[numbers[i].node].at - nodes[second].at + numbers[i].offset;
      if (second == kNobody || offset >= kSpan) continue;
      out.u8(7);
      out.u16(static_cast<std::uint32_t>(i));
      out.u32(second);
      out.u16(static_cast<std::uint32_t>(offset));
    }
    // Given back to the system: the copies can be a quarter of a gigabyte (and a vector set to {} keeps its room).
    std::vector<Entry>().swap(entries);
    std::vector<Entry>().swap(kept_entries);
    std::vector<std::byte>().swap(store);
    std::vector<std::uint64_t>().swap(noisy);
  }

  // The numbers that stand still in the objects on the way to one that turned: of what holds it, and of what holds that.
  bool tell_holders(const proto::GameThread& gt, GuardedReader& reader) {
    for (; holders_next < holders.size(); ++holders_next) {
      if (spent(reader)) return false;
      const std::uint32_t k = holders[holders_next];
      const std::uint64_t a = now_at(gt, reader, k, has_moved[k] != 0);
      std::uint32_t got = 0;
      for (std::uint32_t n = kHolderSpan; a != 0 && n >= kLeastSpan && got == 0; n /= 2) {
        if (read(gt, reader, a, std::span(buffer).first(n))) got = n;
      }
      if (reader.spent()) return false;
      std::vector<std::tuple<std::uint16_t, std::uint8_t, std::int32_t>> still_ones;
      const std::span<const std::byte> bytes = std::span<const std::byte>(buffer).first(got);
      for (std::uint32_t w = 0; w < got; w += 4) {
        if (const auto v = twentieths(bytes.subspan(w, 4))) still_ones.emplace_back(w, kF32, *v);
        if (w % 8 != 0) continue;
        if (const auto v = twentieths(bytes.subspan(w, 8))) still_ones.emplace_back(w, kF64, *v);
      }
      ++f.holders;
      if (still_ones.empty()) continue;
      out.u8(8);
      out.u32(k);
      out.u16(static_cast<std::uint32_t>(still_ones.size()));
      for (const auto& [offset, form, v] : still_ones) {
        out.u16(offset);
        out.u8(form);
        out.u32(static_cast<std::uint32_t>(v));
      }
    }
    return true;
  }

  // ---- What came back, followed

  void follow(const proto::GameThread& gt, GuardedReader& reader) {
    if (heading < 0) return;  // the world is gone, and what stood in it
    if (follow_heading >= 0) turned += apart(heading, follow_heading);
    follow_heading = heading;
    f.turned = static_cast<std::uint32_t>(turned);
    if (turned >= kEnough) {
      reached.store(5, std::memory_order_release);
      f.stage = 5;
    }
    if (!tell_holders(gt, reader) || numbers.empty()) return;
    std::vector<std::pair<std::uint16_t, float>> moves;
    const auto tell_moves = [&] {
      if (moves.empty()) return;
      out.u8(6);
      out.u16(static_cast<std::uint32_t>(moves.size()));
      for (const auto& [n, v] : moves) {
        out.u16(n);
        out.f32(v);
      }
      f.changes += moves.size();
      moves.clear();
    };
    std::uint32_t objects = 0;
    std::size_t done = 0;
    while (done < numbers.size()) {
      if (spent(reader)) {
        ++f.cut;
        break;
      }
      // The view turns while a long list is read.
      if (++objects % 64 == 0) {
        tell_moves();
        read_heading(gt, reader);
        out.u8(5);
        out.f32(heading);
      }
      const std::size_t from = follow_next;
      std::size_t end = from;
      while (end < numbers.size() && numbers[end].node == numbers[from].node && numbers[end].way == numbers[from].way) ++end;
      const std::uint32_t low = numbers[from].offset & ~7u, high = (numbers[end - 1].offset & ~7u) + 8;
      const std::uint64_t a = now_at(gt, reader, numbers[from].node, numbers[from].way);
      const bool there = a != 0 && read(gt, reader, a + low, std::span(buffer).first(high - low));
      for (std::size_t i = from; i < end; ++i) {
        Number& n = numbers[i];
        float v = kGone;
        if (there) {
          const auto one = number(word64(buffer, (n.offset & ~7u) - low), n.offset % 8, n.form);
          if (one) v = static_cast<float>(*one);
        }
        if (v == n.last) continue;
        n.last = v;
        moves.emplace_back(static_cast<std::uint16_t>(i), v);
      }
      done += end - from;
      follow_next = end == numbers.size() ? 0 : end;
    }
    tell_moves();
  }
};

TurnSeek::TurnSeek(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
TurnSeek::~TurnSeek() = default;

void TurnSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

bool TurnSeek::due(std::uint64_t now_us) const noexcept { return now_us >= impl_->due_us; }

void TurnSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  m.due_us = now_us + kEveryUs;
  m.now_us = now_us;
  m.reads = 0;
  m.look_began = m.o.clock != nullptr ? m.o.clock(m.o.clock_self) : 0;
  const std::lock_guard lock(m.mutex);
  if (m.f.bytes + m.out.bytes.size() >= kMaxBytes) {
    m.f.full = true;
    return;
  }
  std::array<std::uint64_t, kRoots> roots{};
  for (std::size_t i = 0; i < kRoots; ++i) roots[i] = slot_of(m.o.image, m.o.roots[i]);
  if (roots[0] != 0 && roots[0] != m.root_at[0] && m.pass <= 4) {
    if (m.root_at[0] != 0) m.begin_anew();
    m.root_at = roots;
  }
  if (m.root_at[0] == 0 || roots[0] != m.root_at[0]) {
    m.heading = -1;
  } else {
    m.read_heading(gt, reader);
  }
  ++m.f.looks;
  if (m.heading < 0) ++m.f.unread;
  if (m.heading >= 0 && m.still_from >= 0 && apart(m.heading, m.still_from) <= kSteady) {
    ++m.still;
  } else {
    m.still = 0;
    m.still_from = m.heading;
  }
  m.out.u8(1);
  m.out.u32(static_cast<std::uint32_t>((now_us - m.began_us) / 1000));
  m.out.u8(std::min(m.marks.load(std::memory_order_acquire), 255u));
  m.out.u8(m.reached.load(std::memory_order_acquire));
  m.out.f32(m.heading);
  if (!m.walked) {
    if (m.heading < 0 || m.marks.load(std::memory_order_acquire) == 0) return;  // no world yet, or no press
    m.save_at = slot_of(m.o.image, m.o.save_slot);
    m.sheet_at = m.save_at != 0 && m.o.sheet_word != kNotRead ? m.pointer(gt, reader, m.save_at + m.o.sheet_word) : 0;
    if (!m.statics_read) {
      m.read_statics();
    } else {
      m.walk(gt, reader);
    }
  } else if (m.pass <= 4) {
    m.passes(gt, reader);
  } else {
    m.follow(gt, reader);
  }
}

std::uint32_t TurnSeek::stage() const noexcept { return impl_->reached.load(std::memory_order_acquire); }

TurnsFound TurnSeek::found() const {
  const std::lock_guard lock(impl_->mutex);
  TurnsFound f = impl_->f;
  f.bytes += impl_->out.bytes.size();
  return f;
}

std::vector<std::byte> TurnSeek::drain() {
  const std::lock_guard lock(impl_->mutex);
  std::vector<std::byte> more = std::move(impl_->out.bytes);
  impl_->out.bytes.clear();
  impl_->f.bytes += more.size();
  return more;
}

}  // namespace en::gal::lodestar
