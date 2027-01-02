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
#include <map>
#include <mutex>
#include <optional>
#include <set>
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

// The forms that tell which entry is lit, and not where the marker stands.
constexpr bool of_entry(std::uint8_t form) { return form == Seek::kKey || form == Seek::kRow || form == Seek::kRowAt; }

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
    case Seek::kI16:
      return static_cast<double>(static_cast<std::int16_t>(static_cast<std::uint16_t>(word >> (offset * 8))));
    default:  // a marker's alone, and read by marked()
      return std::nullopt;
  }
}

// Whether bytes could be letters, one byte each: some that end in "=" to "G" would read as a number a place could have.
bool letters(std::span<const std::byte> bytes) {
  return std::all_of(bytes.begin(), bytes.end(), [](std::byte b) { return std::to_integer<unsigned>(b) - 0x20u < 0x5Fu; });
}

// Whether a word could be a short text and its end, in one byte a letter or in two (the letters of our languages).
bool short_text(std::uint64_t word) {
  bool one = true, two = true;
  for (unsigned i = 0; i < 8; ++i) {
    const auto b = static_cast<unsigned>(word >> (i * 8) & 0xFF);
    one = one && (b == 0 || b - 0x20u < 0x5Fu);
  }
  for (unsigned i = 0; i < 4; ++i) two = two && (word >> (i * 16) & 0xFFFF) < 0x250;
  return one || two;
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

// What may be the number of a table's row or of a thing (whose kind stands in its four highest bits), and nothing else: a
// text's letters by two bytes or by one, its end, a fraction and an address must not be taken for one. `two`: two letters
// of one byte each may be one, for another line's number at the same place is none.
std::optional<std::uint32_t> key_of(std::uint32_t v, bool two = false) {
  const std::uint32_t kind = v >> 28, rest = v & 0x0FFF'FFFF, low = v & 0xFFFF, high = v >> 16;
  if (v < Seek::kLeastKey || (kind != 4 && kind > 2) || rest >= (kind == 4 ? 0x0010'0000u : 0x0800'0000u)) return std::nullopt;
  const auto letter = [](std::uint32_t unit) { return unit - 0x20u < 0x5E0u; };
  if (letter(low) && letter(high)) return std::nullopt;
  std::uint32_t left = v;  // letters of one byte each, and nothing behind them
  while ((left & 0xFF) - 0x20u < 0x5Fu) left >>= 8;
  return left == 0 && !(two && high == 0) ? std::nullopt : std::optional(v);
}

// What a marker's number reads, as marked() below tells it; `base`: where a pointer led with the marker on its first line,
// and of an entry's own number 1 where two letters may be one.
// Whole numbers are told below kSmall alone, and all ones as -1; a fraction only where its bytes could not be letters.
std::optional<double> marked(std::uint64_t word, std::uint32_t offset, std::uint8_t form, std::uint64_t base) {
  std::array<std::byte, 8> bytes{};
  std::memcpy(bytes.data(), &word, 8);
  const std::span<const std::byte> at = std::span(bytes).subspan(offset);
  switch (form) {
    case Seek::kF32:
      return letters(at.first(4)) ? std::nullopt : number(word, offset, form);
    case Seek::kF64:
      return letters(at) ? std::nullopt : number(word, offset, form);
    case Seek::kI32:
    case Seek::kU8: {
      const std::uint32_t none = form == Seek::kU8 ? 0xFFu : 0xFFFF'FFFFu;
      const std::uint32_t v = static_cast<std::uint32_t>(word >> (offset * 8)) & none;
      if (v == none) return -1.0;
      return v < Seek::kSmall ? std::optional<double>(v) : std::nullopt;
    }
    case Seek::kPointer: {
      const double by = static_cast<double>(static_cast<std::int64_t>(word - base));
      return plausible(word) && std::fabs(by) <= Seek::kMostApart ? std::optional(by) : std::nullopt;
    }
    case Seek::kBit: {  // `base`: which
      const double which = static_cast<double>(base) + 1;
      return (word >> (offset * 8 + base) & 1) != 0 ? which : -which;
    }
    case Seek::kThere:
      return word == 0 ? std::optional(0.0) : plausible(word) ? std::optional(1.0) : std::nullopt;
    case Seek::kKey: {
      const auto v = static_cast<std::uint32_t>(word >> (offset * 8));
      if (v == 0 || v == 0xFFFF'FFFFu) return v == 0 ? 0.0 : -1.0;
      const auto key = key_of(v, base == 1);
      return key ? std::optional<double>(*key) : std::nullopt;
    }
    default:
      return std::nullopt;
  }
}

// Whether four values go with the lines the marker stood on: by the same step a line, or one of the lines apart from the
// rest, which are alike. A whole number (or a pointer) must fit exactly, and the first by one a line.
enum class Goes : std::uint8_t { No, ByLine, OneApart };
Goes goes_with(const std::array<double, 4>& v, const std::array<std::uint8_t, 4>& at, bool whole) {
  std::size_t other = 1;
  while (other < 4 && at[other] == at[0]) ++other;
  if (other == 4) return Goes::No;
  const double step = (v[other] - v[0]) / (static_cast<double>(at[other]) - at[0]);
  if (std::fabs(step) >= Seek::kLeastStep && std::fabs(step) <= Seek::kMostApart) {
    const double slack = whole ? 0.0 : 0.02 * std::fabs(step);
    bool all = true;
    for (std::size_t i = 0; i < 4; ++i) all = all && std::fabs(v[i] - (v[0] + step * (static_cast<double>(at[i]) - at[0]))) <= slack;
    if (all) return Goes::ByLine;
  }
  for (const std::uint8_t line : at) {
    std::optional<double> on, off;
    bool all = true;
    for (std::size_t i = 0; i < 4; ++i) {
      std::optional<double>& of = at[i] == line ? on : off;
      if (!of) of = v[i];
      const double slack = whole ? 0.0 : 0.02 * std::max(std::fabs(*of), 0.05);
      all = all && std::fabs(v[i] - *of) <= slack;
    }
    if (all && on && off && std::fabs(*on - *off) >= (whole ? 1.0 : 0.05 * std::max(std::fabs(*on), std::fabs(*off)))) return Goes::OneApart;
  }
  return Goes::No;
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
    std::uint8_t rank = 0;   // of a marker's: 0 by one a line, 1 a pointer, 2 a place in the picture, 3 one line apart; and
                             // 1 an entry's own number
    float last = kGone;
    std::uint64_t base = 0;  // of a pointer: where it led with the marker on its first line; of an entry's own: key_of's `two`
  };
  // An object on the way to a marker's number, by the same place in `holders`: where it stands now, what its words read
  // last, how often each has changed, and which of `numbers` are its.
  struct Held {
    std::uint32_t parent = kNobody;  // in `held`
    std::uint32_t from = 0, to = 0;
    std::uint64_t at = 0;
    bool seen = false;
    std::vector<std::uint32_t> words;
    std::vector<std::uint8_t> changes;
  };

  Options o;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0, due_us = 0, now_us = 0, look_began = 0;
  std::uint32_t reads = 0, ask_at = 7;  // of this look, and at which of them the clock is asked next
  bool over = false;                    // and it has had its time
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
  std::vector<Late> late, way;
  std::size_t starts = 1;  // of `way`, the last: the objects the walk goes into first
  std::vector<std::uint32_t> table;  // the nodes by address, open addressing: a node's number and one, 0 empty
  int table_shift = 0;
  std::size_t next = 0, room = 0, late_next = 0, tier_from = 0;
  std::uint32_t tier = 0, tier_refused = 0, tier_read = 0;
  std::uint64_t walk_ends_us = 0;
  bool walked = false;
  std::size_t own = 0;  // the nodes met before what the statics point to

  // The shops' rows by number, and what each of their numbers means: a row's own, or its thing's, by number.
  std::vector<Row> rows;
  std::vector<std::pair<std::uint32_t, std::uint32_t>> goods;  // and the place in `rows`
  std::vector<std::uint64_t> may_be;  // a bit for each number's sign: what is not in it is none of them
  bool rows_in = false;
  std::uint64_t rows_by_us = 0;  // the first copy begins then without them
  struct Noted {
    std::uint32_t node = 0;
    std::uint16_t offset = 0;
    std::uint32_t key = 0;  // or the row that a pointer leads to
    std::uint8_t form = kKey;
  };
  std::vector<Noted> noted;
  std::uint32_t noted_more = 0, noted_step = 0, noted_told = 0;
  std::size_t noted_next = 0;
  std::map<std::uint32_t, std::uint32_t> noted_of;  // told of each object

  // The player's own things: as they were told last, by row; the rows in use at any time; and where the list stands.
  std::vector<BagThing> bag;
  std::vector<std::uint8_t> row_used;
  std::uint64_t bag_at = 0, bag_end = 0, bag_due_us = 0;
  std::uint32_t bag_step = 0, bag_count = 0, bag_known = 0;
  bool bag_told = false;

  // A place's search: where the two numbers were met, by address (an object's end is another's beginning, so one may be
  // met more than once), then what holds them; and the first word of each of `holders`, as it was first told.
  struct Hit {
    std::uint64_t at = 0, second = 0;
    std::uint8_t form = 0, unit = 0;
    std::uint32_t node = kNobody;
    friend bool operator==(const Hit& a, const Hit& b) { return a.at == b.at && a.second == b.second && a.form == b.form; }
  };
  static constexpr std::size_t kMaxHits = std::size_t{1} << 16;
  std::vector<Hit> hits;
  std::array<std::uint32_t, 18> quick_from{}, quick_span{};  // by kKinds
  std::vector<std::optional<std::uint64_t>> firsts;
  std::uint32_t told_marks = 0;
  std::uint64_t tell_us = 0;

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
  std::vector<Held> held;  // a marker's
  std::size_t held_next = 0;
  std::vector<std::uint32_t> keys;  // the entries' own numbers, as they were met
  std::set<std::uint32_t> uppers;   // the upper halves of where the objects stand that did read
  std::uint32_t asked = 0;  // a marker's: which of its four presses came last, from 0
  bool second = false;      // the switch's search, over what the view's met; its lines are then the marker's
  std::size_t mend_next = 0;          // of `moved`, before it begins: whose place is looked up anew
  bool mending = false;
  std::uint64_t changes_from = 0;     // of TurnsFound's: those before the search that is followed now
  std::vector<std::uint8_t> near_by;  // by node: the first search told of it
  std::atomic<std::uint32_t> reached{0};

  float heading = -1, still_from = -1;
  std::uint32_t still = 0;
  bool stirs_over = false;  // the words on the way have had their half of the file

  mutable std::mutex mutex;  // `out`, `f`
  Out out;
  TurnsFound f;

  explicit Impl(Options options) : o(std::move(options)) {
    buffer.resize(kSpan);
    o.objects = std::clamp<std::size_t>(o.objects, 16, by_place() || o.tops_n != 0 ? kMaxObjectsPlace : kMaxObjects);
    table.assign(std::bit_ceil(o.objects) * 2, 0);
    table_shift = 64 - std::countr_zero(table.size());
    f.by_depth.assign(kDepth + 1, 0);
    out.raw("ENTRN\0\0\1", 8);
    out.u32(by_marks() ? (o.own ? 7 : o.shops ? 6 : o.keys ? 5 : 2) : by_place() ? 3 : o.after.from != 0 ? 4 : 1);
    out.u32(16);
    f.by_marks = by_marks();
    if (by_place()) make_quick();
  }
  [[nodiscard]] std::uint64_t room_used() const { return f.bytes + out.bytes.size(); }
  [[nodiscard]] bool by_marks() const { return o.marker.from != 0; }
  [[nodiscard]] bool by_place() const { return o.place[0] != 0 && o.place[1] != 0; }

  // Another HUD's object is another world's: what was met behind the first is gone, and so is all that was made of it.
  void begin_anew() {
    if (tier != 0) ++f.again;
    nodes.clear();
    others.clear();
    late.clear();
    statics.clear();
    std::fill(table.begin(), table.end(), 0);
    noted.clear();
    statics_part = next = room = late_next = tier_from = own = 0;
    statics_next = tier = tier_refused = tier_read = 0;
    statics_read = walked = begun = false;
    uppers.clear();
    by.clear();
    store.clear();
    noisy.clear();
    entries.clear();
    kept_entries.clear();
    moved.clear();
    has_moved.clear();
    hits.clear();
    holders.clear();
    firsts.clear();
    holders_next = 0;
    f.places = f.places_more = 0;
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
  [[nodiscard]] bool may_stand(std::uint64_t a) const { return plausible(a) && a >= o.lowest && !in_image(a) && !in_bag(a); }
  [[nodiscard]] bool in_bag(std::uint64_t a) const { return a >= bag_at && a < bag_end; }
  [[nodiscard]] bool in_image(std::uint64_t a) const { return a >= o.image_base && a - o.image_base < o.image_size; }
  // Whether this look has had its share of time: the clock is asked at the seventh read and eight reads later each time,
  // however many a caller makes between two questions. Once it has, it stays so until the next look.
  [[nodiscard]] bool spent(const GuardedReader& reader) {
    if (reader.spent()) return true;
    if (o.clock == nullptr) return reads >= kStepReads;
    if (!over && reads >= ask_at) {
      ask_at = reads + 8;
      over = o.clock(o.clock_self) - look_began >= o.look_us;
    }
    return over;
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
    if (by_marks()) {  // the line that the tester's last press stands for; after the four, the last one's
      const std::uint32_t m = marks.load(std::memory_order_acquire);
      if (m < o.marker.from) return;
      asked = std::min(m - o.marker.from, kLines - 1);
      heading = o.marker.at[asked];
      return;
    }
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
    if (tier != 0 && tier <= kRoots) own = nodes.size();
    if (tier > kRoots || how == kLate) return false;
    tier_from = nodes.size();
    tier_read = tier_refused = 0;
    next = nodes.size();
    ++tier;
    if (tier <= kRoots) {
      // The HUD's own takes three quarters of the room at most, and the menus' what the HUD's has left.
      room = tier == 1 && !has_way() ? o.objects / 4 * 3 : o.objects;
      if (has_way()) {  // (the way's own objects are not gone into, but for the last, or the tops)
        for (std::size_t i = 0; tier == 1 && i < way.size(); ++i) add(way[i].at, way[i].parent, way[i].word, way[i].depth);
        if (tier == 1) next = nodes.size() - starts;
      } else if (const std::uint64_t a = root_at[tier - 1]; a != 0) {
        for (std::uint32_t p = 0; p * kKeep < o.root_spans[tier - 1]; ++p) add(a + p * kKeep, kNobody, tier - 1 + p * kRoots, 0);
      }
    } else {
      room = o.objects;
    }
    return true;
  }

  // The objects from the first root to where the walk begins; false while one of them isn't there.
  bool find_way(const proto::GameThread& gt, GuardedReader& reader) {
    way.clear();
    starts = 1;
    if (o.tops_n != 0) return find_tops(gt, reader);
    const std::uint32_t part = o.way[0] / kKeep;
    way.push_back({root_at[0] + part * kKeep, kNobody, static_cast<std::uint16_t>(part * kRoots), 0});
    for (std::uint32_t i = 0; i < o.way_n; ++i) {
      const std::uint32_t word = (i == 0 ? o.way[0] % kKeep : o.way[i]) / 8;
      const std::uint64_t to = pointer(gt, reader, way.back().at + std::uint64_t{word} * 8);
      if (!may_stand(to) || in_root(to) || std::ranges::any_of(way, [&](const Late& l) { return l.at == to; })) return false;
      way.push_back({to, i, static_cast<std::uint16_t>(word), static_cast<std::uint8_t>(i + 1)});
    }
    return true;
  }

  // The parts of the first root that hold the tops, then what each top leads to; false while none leads anywhere.
  bool find_tops(const proto::GameThread& gt, GuardedReader& reader) {
    const auto tops = std::span(o.tops).first(std::min<std::size_t>(o.tops_n, o.tops.size()));
    const auto part_of = [&](std::uint32_t top) {
      const std::uint64_t at = root_at[0] + top / kKeep * kKeep;
      const auto had = std::ranges::find(way, at, &Late::at);
      if (had != way.end()) return static_cast<std::uint32_t>(had - way.begin());
      way.push_back({at, kNobody, static_cast<std::uint16_t>(top / kKeep * kRoots), 0});
      return static_cast<std::uint32_t>(way.size() - 1);
    };
    for (const std::uint32_t top : tops) (void)part_of(top);
    const std::size_t parts = way.size();
    for (const std::uint32_t top : tops) {
      const std::uint32_t part = part_of(top), word = top % kKeep / 8;
      const std::uint64_t to = pointer(gt, reader, way[part].at + std::uint64_t{word} * 8);
      if (!may_stand(to) || in_root(to) || std::ranges::any_of(way, [&](const Late& l) { return l.at == to; })) continue;
      way.push_back({to, part, static_cast<std::uint16_t>(word), 1});
    }
    starts = way.size() - parts;
    return starts != 0;
  }

  [[nodiscard]] bool has_way() const noexcept { return o.way_n != 0 || o.tops_n != 0; }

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
    uppers.insert(static_cast<std::uint32_t>(nodes[k].at >> 32));  // (of one that did not read: any number's beside another)
    if (by_place()) meet(nodes[k].at, std::span<const std::byte>(buffer).first(got));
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

  struct Kind {
    std::uint8_t form;
    std::uint32_t unit, size;
  };
  // The units: 0 pixels and 1 twentieths, both from the picture's middle; 2 and 3 the same from its top left corner; 4 and
  // 5 from the middle of its upper edge; 6, 7 and 8 those three in pixels of a picture laid out at twice the size.
  static constexpr std::array<Kind, 18> kKinds{{{kF32, 0, 4}, {kF32, 1, 4}, {kF64, 0, 8}, {kF64, 1, 8}, {kI32, 1, 4},
                                                {kF32, 2, 4}, {kF32, 3, 4}, {kF64, 2, 8}, {kF64, 3, 8}, {kI32, 3, 4},
                                                {kF32, 4, 4}, {kF32, 5, 4}, {kF64, 4, 8}, {kF64, 5, 8}, {kI32, 5, 4},
                                                {kF32, 6, 4}, {kF32, 7, 4}, {kF32, 8, 4}}};
  [[nodiscard]] double wanted_number(std::uint32_t unit, std::size_t which) const {
    static constexpr std::array<std::array<std::int32_t, 2>, 3> kFrom{{{0, 0}, {960, 540}, {0, 540}}};
    return static_cast<double>(o.place[which] + kFrom[unit < 6 ? unit / 2 : unit - 6][which]) * scale_of(unit);
  }
  static double scale_of(std::uint32_t unit) { return unit >= 6 ? 2.0 : unit % 2 == 0 ? 1.0 : 20.0; }
  static double slack_of(std::uint32_t unit) { return 0.025 * scale_of(unit); }  // a fortieth of a pixel
  // Of each kind the first number's four bytes, from the least to the most (of a long fraction its upper four): what most
  // objects are told apart by, in one sweep.
  void make_quick() {
    for (std::size_t i = 0; i < kKinds.size(); ++i) {
      const Kind& kind = kKinds[i];
      const double want = wanted_number(kind.unit, 0), by = slack_of(kind.unit);
      const auto bits = [&](double v) {
        if (kind.form == kF64) return static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(v) >> 32);
        if (kind.form == kF32) return std::bit_cast<std::uint32_t>(static_cast<float>(v));
        return static_cast<std::uint32_t>(static_cast<std::int32_t>(want));
      };
      const std::uint32_t one = bits(want - by), other = bits(want + by);
      quick_from[i] = std::min(one, other);
      quick_span[i] = std::max(one, other) - quick_from[i];
    }
  }
  [[nodiscard]] bool may_hold(std::span<const std::byte> bytes) const {
    std::uint32_t any = 0;
    for (std::size_t at = 0; at + 4 <= bytes.size(); at += 4) {
      std::uint32_t x = 0;
      std::memcpy(&x, bytes.data() + at, 4);
      for (std::size_t i = 0; i < kKinds.size(); ++i) any |= x - quick_from[i] <= quick_span[i] ? 1u : 0u;
    }
    return any != 0;
  }

  // Whether the place's two numbers stand in these bytes, near each other.
  void meet(std::uint64_t a, std::span<const std::byte> bytes) {
    if (!may_hold(bytes)) return;
    const auto is = [&](std::size_t at, std::uint8_t form, std::uint32_t unit, std::size_t which) {
      const double want = wanted_number(unit, which);
      double v = 0;
      if (form == kF64) {
        std::memcpy(&v, bytes.data() + at, 8);
      } else if (form == kF32) {
        float one = 0;
        std::memcpy(&one, bytes.data() + at, 4);
        v = one;
      } else {
        std::int32_t one = 0;
        std::memcpy(&one, bytes.data() + at, 4);
        return one == static_cast<std::int32_t>(want);
      }
      return std::fabs(v - want) <= slack_of(unit);  // (false for what is no number)
    };
    for (const Kind& kind : kKinds) {
      for (std::size_t at = 0; at + kind.size <= bytes.size(); at += kind.size) {
        if (!is(at, kind.form, kind.unit, 0)) continue;
        const std::size_t from = at > kPlaceApart ? at - kPlaceApart : 0;
        const std::size_t to = std::min(bytes.size() - kind.size, at + kPlaceApart);
        for (std::size_t b = from; b <= to && hits.size() < kMaxHits; b += kind.size) {
          if (b == at || !is(b, kind.form, kind.unit, 1)) continue;
          hits.push_back({a + at, a + b, kind.form, static_cast<std::uint8_t>(kind.unit)});
        }
      }
    }
  }

  // The walk is over: which objects hold the place, the way to each, and where in it the numbers stand.
  void tell_places() {
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) {
      return std::tuple(a.at, a.second, a.form) < std::tuple(b.at, b.second, b.form);
    });
    hits.erase(std::unique(hits.begin(), hits.end()), hits.end());
    // The object that begins last before both numbers.
    const auto low = [](const Hit& h) { return std::min(h.at, h.second); };
    for (std::uint32_t k = 0; k < nodes.size(); ++k) {
      const std::uint64_t a = nodes[k].at;
      auto it = std::lower_bound(hits.begin(), hits.end(), a, [](const Hit& h, std::uint64_t x) { return h.at < x; });
      for (; it != hits.end() && it->at - a < kSpan; ++it) {
        if (low(*it) >= a && (it->node == kNobody || nodes[it->node].at < a)) it->node = k;
      }
    }
    std::erase_if(hits, [](const Hit& h) { return h.node == kNobody; });
    for (const Hit& h : hits) holders.push_back(h.node);
    std::sort(holders.begin(), holders.end(), [&](std::uint32_t a, std::uint32_t b) {
      return std::tuple(nodes[a].depth, a) < std::tuple(nodes[b].depth, b);
    });
    holders.erase(std::unique(holders.begin(), holders.end()), holders.end());
    f.places = static_cast<std::uint32_t>(holders.size());
    if (holders.size() > kMaxPlaces) {
      f.places_more = static_cast<std::uint32_t>(holders.size() - kMaxPlaces);
      holders.resize(kMaxPlaces);
    }
    (void)tell_ways(holders);
    for (const Hit& h : hits) {
      if (std::find(holders.begin(), holders.end(), h.node) == holders.end()) continue;
      out.u8(11);
      out.u32(h.node);
      out.u16(static_cast<std::uint32_t>(h.at - nodes[h.node].at));
      out.u16(static_cast<std::uint32_t>(h.second - nodes[h.node].at));
      out.u8(h.form);
      out.u8(h.unit);
    }
    // From here on each is found by its way: a window that was closed may be made anew.
    has_moved.assign(nodes.size(), 1);
    firsts.assign(holders.size(), std::nullopt);
    told_marks = marks.load(std::memory_order_acquire);
    std::vector<Hit>().swap(hits);
    std::vector<Other>().swap(others);
    std::vector<Late>().swap(late);
    walked = true;
    reached.store(5, std::memory_order_release);
    f.stage = 5;
  }

  // What stands still in them, once the walk is over and again a while after each press.
  void follow_places(const proto::GameThread& gt, GuardedReader& reader) {
    if (heading < 0) return;
    if (const std::uint32_t m = marks.load(std::memory_order_acquire); m != told_marks) {
      told_marks = m;
      tell_us = now_us + kPlaceAfterUs;
      holders_next = 0;
    }
    if (now_us >= tell_us) (void)tell_holders(gt, reader);
  }

  void walk(const proto::GameThread& gt, GuardedReader& reader) {
    if (tier == 0) {
      if (has_way() && !find_way(gt, reader)) return;
      walk_ends_us = now_us + o.walk_most_us;
      (void)next_tier(kWhole);
    }
    for (;;) {
      if (now_us >= walk_ends_us) {
        (void)next_tier(kLate);
        break;
      }
      const bool full = nodes.size() >= room;
      // A place's search copies nothing it meets: with its room full, it still looks into all it has met by then.
      if ((!full || by_place()) && next < nodes.size()) {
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
    if (by_place()) return tell_places();
    keep_room();
    rows_by_us = now_us + kRowsWaitUs;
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

  static std::uint32_t sign_of(std::uint32_t v) { return v * 0x9E37'79B1u >> 16; }

  // The shops' rows, as they were handed over: what each of their numbers means.
  void know(std::vector<Row> of) {
    rows_in = true;
    rows = std::move(of);
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.row < b.row; });
    goods.clear();
    may_be.assign(rows.empty() ? 0 : 1024, 0);
    for (std::uint32_t i = 0; i < rows.size(); ++i) {
      for (const std::uint32_t key : {rows[i].row, rows[i].thing}) {
        if (key < kLeastKey) continue;
        goods.emplace_back(key, i);
        may_be[sign_of(key) / 64] |= std::uint64_t{1} << (sign_of(key) % 64);
      }
    }
    std::sort(goods.begin(), goods.end());
    goods.erase(std::unique(goods.begin(), goods.end()), goods.end());
  }
  [[nodiscard]] std::span<const std::pair<std::uint32_t, std::uint32_t>> rows_of(std::uint32_t key) const {
    const auto [from, to] = std::equal_range(goods.begin(), goods.end(), std::pair(key, 0u),
                                             [](const auto& a, const auto& b) { return a.first < b.first; });
    return {from, to};
  }

  // What the player carries, as it is now: what changed since it was told last, and the numbers it is known by, with those
  // of a thing that has gone meanwhile.
  void carry(const BagSeen& now) {
    rows_in = true;
    bag_at = now.at;
    bag_step = now.step;
    bag_end = now.at + std::uint64_t{now.rooms} * now.step;
    std::vector<BagThing> changed;
    bool other = !bag_told;  // a number that was not known before
    auto was = bag.begin();
    const auto gone = [&](const BagThing& one) { changed.push_back({one.row, 0, 0, 0, false}); };
    for (const BagThing& one : now.things) {  // (both by row)
      for (; was != bag.end() && was->row < one.row; ++was) gone(*was);
      const bool there = was != bag.end() && was->row == one.row;
      if (!there || *was != one) changed.push_back(one);
      other = other || !there || was->handle != one.handle || was->thing != one.thing;
      if (there) ++was;
    }
    for (; was != bag.end(); ++was) gone(*was);
    const std::uint32_t known = (now.whole ? 1u : 0u) | (now.worn_known ? 2u : 0u);
    if (changed.empty() && bag_told && now.used == bag_count && known == bag_known) return;
    bag = now.things;
    bag_count = now.used;
    bag_known = known;
    bag_told = true;
    out.u8(15);
    out.u32(now.used);
    out.u8(known);
    out.u16(static_cast<std::uint32_t>(changed.size()));
    for (const BagThing& one : changed) {
      out.u16(one.row);
      out.u32(one.handle);
      out.u32(one.thing);
      out.u32(one.many);
      out.u8(one.worn ? 1 : 0);
    }
    if (!other) return;
    row_used.resize(std::max<std::size_t>(row_used.size(), now.rooms), 0);
    std::vector<Row> all = rows;
    for (const BagThing& one : bag) {
      if (one.row < row_used.size()) row_used[one.row] = 1;
      all.push_back({one.handle, one.thing});
    }
    std::sort(all.begin(), all.end(), [](const Row& a, const Row& b) { return std::tuple(a.row, a.thing) < std::tuple(b.row, b.thing); });
    all.erase(std::unique(all.begin(), all.end()), all.end());
    know(std::move(all));
  }
  // The row a pointer to its first byte leads to, whose thing is there or was.
  [[nodiscard]] std::optional<std::uint32_t> row_at(std::uint64_t word) const {
    if (!in_bag(word) || (word - bag_at) % bag_step != 0) return std::nullopt;
    const auto row = static_cast<std::uint32_t>((word - bag_at) / bag_step);
    return row < row_used.size() && row_used[row] != 0 ? std::optional(row) : std::nullopt;
  }
  // key_of, and of the player's own things the handles and the numbers that have the highest bit, which no letter has.
  [[nodiscard]] std::optional<std::uint32_t> entry_of(std::uint32_t v, bool two) const {
    if (o.own && v >> 31 != 0 && v != 0xFFFF'FFFFu) return rows_of(v).empty() ? std::nullopt : std::optional(v);
    return key_of(v, two);
  }
  // marked, with what the player's own things let through beside it.
  [[nodiscard]] std::optional<double> entry(std::uint64_t word, std::uint32_t offset, std::uint8_t form, std::uint64_t base) const {
    const auto v = static_cast<std::uint32_t>(word >> (offset * 8));
    if (form == kRow) return v < row_used.size() && row_used[v] != 0 ? std::optional<double>(v) : std::nullopt;
    if (form == kRowAt) {
      const auto row = row_at(word);
      return word == 0 ? std::optional(-1.0) : row ? std::optional<double>(*row) : std::nullopt;
    }
    if (form != kKey || v >> 31 == 0 || v == 0xFFFF'FFFFu) return marked(word, offset, form, base);
    const auto key = entry_of(v, base == 1);
    return key ? std::optional<double>(*key) : std::nullopt;
  }

  // The places of an object that hold one of those numbers.
  void note(std::uint32_t k, std::span<const std::byte> bytes) {
    const auto keep = [&](std::size_t w, std::uint32_t v, std::uint8_t form) {
      if (noted.size() < kMaxNoted) noted.push_back({k, static_cast<std::uint16_t>(w), v, form});
      else ++noted_more;
    };
    for (std::size_t w = 0; w + 4 <= bytes.size(); w += 4) {
      if (in_bag(nodes[k].at + w)) break;  // (an object just before the list, read past its end)
      std::uint32_t v = 0;
      std::memcpy(&v, bytes.data() + w, 4);
      if (w % 8 == 0 && w + 8 <= bytes.size() && bag_end != 0) {
        if (const auto row = row_at(word64(bytes, w))) {
          keep(w, *row, kRowAt);
          w += 4;
          continue;
        }
      }
      if ((may_be[sign_of(v) / 64] >> (sign_of(v) % 64) & 1) != 0 && !rows_of(v).empty()) keep(w, v, kKey);
    }
  }

  // Of the player's own things every place counts; told is how many of them were met.
  void judge_own() {
    std::erase_if(noted, [&](const Noted& x) { return x.form == kKey && !entry_of(x.key, true); });
    std::set<std::uint32_t> met;
    for (const BagThing& one : bag) {
      if (std::ranges::any_of(noted, [&](const Noted& x) {
            return x.form == kRowAt ? x.key == one.row : x.key == one.handle || x.key == one.thing;
          })) {
        met.insert(one.row);
      }
    }
    out.u8(14);
    out.u32(0);
    out.u32(0);
    out.u16(static_cast<std::uint32_t>(met.size()));
    out.u16(0);
    out.u32(static_cast<std::uint32_t>(bag.size()));
    out.u32(static_cast<std::uint32_t>(noted.size()) + noted_more);
    nearest_first();
  }
  void nearest_first() {
    std::stable_sort(noted.begin(), noted.end(),
                     [&](const Noted& a, const Noted& b) { return nodes[a.node].depth < nodes[b.node].depth; });
  }

  // Which merchant's rows they are, told, with his of the noted places left.
  void judge_noted() {
    std::erase_if(noted, [&](const Noted& x) {
      const std::uint8_t quiet = halves(nodes[x.node], x.offset & ~7u);
      return x.form == kRowAt ? quiet != 3 : (quiet >> (x.offset % 8 / 4) & 1) == 0;
    });
    if (o.own) return judge_own();
    std::vector<std::uint8_t> met(rows.size(), 0);
    for (const Noted& x : noted) {
      for (const auto& [key, i] : rows_of(x.key)) met[i] = 1;
    }
    struct Stretch {
      std::uint32_t n = 0, first = 0, last = 0;  // places in `rows`, both met
    };
    // The fullest stretch of kRunSpan numbers, with no row of `but` in it.
    const auto fullest = [&](const Stretch& but) {
      Stretch best;
      for (std::uint32_t i = 0; i < rows.size(); ++i) {
        if (met[i] == 0) continue;
        Stretch one{0, i, i};
        for (std::uint32_t j = i; j < rows.size() && rows[j].row - rows[i].row < kRunSpan; ++j) {
          if (but.n != 0 && j >= but.first && j <= but.last) break;
          if (met[j] == 0) continue;
          ++one.n;
          one.last = j;
        }
        if (one.n > best.n) best = one;
      }
      return best;
    };
    const Stretch his = fullest({}), other = fullest(his);
    const bool told = his.n >= kLeastRows && his.n >= 2 * other.n;
    out.u8(14);
    out.u32(told ? rows[his.first].row : 0);
    out.u32(told ? rows[his.last].row : 0);
    out.u16(his.n);
    out.u16(other.n);
    out.u32(static_cast<std::uint32_t>(rows.size()));
    out.u32(static_cast<std::uint32_t>(noted.size()) + noted_more);
    std::erase_if(noted, [&](const Noted& x) {
      return !told || !key_of(x.key, true) || std::ranges::none_of(rows_of(x.key), [&](const auto& one) {
               return one.second >= his.first && one.second <= his.last;
             });
    });
    nearest_first();
  }

  // Those places among the numbers, each as an entry that never changed, where it still reads the same and is no half of
  // an address. True when all are done, a look later: what is told next may ask as much of the reader.
  bool take_noted(const proto::GameThread& gt, GuardedReader& reader) {
    if (noted_step == 2) return true;
    if (noted_step == 0) {
      judge_noted();
      noted_step = 1;
      noted_next = noted_told = 0;
      noted_of.clear();
    }
    std::set<std::pair<std::uint32_t, std::uint32_t>> taken, have;
    for (const Number& n : numbers) {
      if (!n.way) taken.emplace(n.node, n.offset);
    }
    for (const Entry& e : kept_entries) {
      if (!e.way) have.emplace(e.node, e.offset);
    }
    std::uint32_t by_way = kNobody;  // whose place `stands` is, in this look
    std::uint64_t stands = 0;
    for (; noted_next < noted.size() && noted_told < kMaxKeys; ++noted_next) {
      if (spent(reader)) return false;
      const Noted& x = noted[noted_next];
      if (noted_of[x.node] == kMaxStillOne || taken.contains({x.node, x.offset})) continue;
      const std::uint32_t at8 = x.offset & ~7u;
      const std::uint64_t was = first(nodes[x.node], at8);
      if (x.node != by_way) {
        stands = by_its_way(gt, reader, x.node);
        by_way = x.node;
      }
      const std::uint64_t to = stands;
      std::array<std::byte, 8> now{};
      const bool same = to != 0 && read(gt, reader, to + at8, now) &&
                        (x.form == kRowAt ? row_at(word64(now, 0)) == x.key
                                          : static_cast<std::uint32_t>(word64(now, 0) >> (x.offset % 8 * 8)) == x.key);
      const bool half = same && x.form == kKey && (leads(gt, reader, was) || leads(gt, reader, word64(now, 0)));
      if (reader.spent()) return false;
      if (!same || half) continue;
      Number n;
      n.node = x.node;
      n.offset = x.offset;
      n.form = x.form;
      n.rank = 2;
      n.base = x.form != kKey || entry_of(x.key, false) ? 0 : 1;
      numbers.push_back(n);
      if (have.emplace(x.node, at8).second) {
        kept_entries.push_back({x.node, static_cast<std::uint16_t>(at8), 3, 3, false, {was, was, was}});
      }
      ++noted_of[x.node];
      ++noted_told;
    }
    noted_step = 2;
    return false;
  }

  // What one pass makes of an object's bytes.
  void take(std::uint32_t k, std::span<const std::byte> bytes, bool way) {
    Node& n = nodes[k];
    if (pass == 0) {
      std::memcpy(store.data() + std::size_t{n.kept} * 8, bytes.data(), bytes.size());
      if (!goods.empty() && k < own) note(k, bytes);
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
          if (!by_marks()) continue;  // a marker's own pointer goes from one entry to the next: it is a number too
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

  // The same by every step from the root, whatever is known to have moved: a page may make its objects anew at a press.
  std::uint64_t by_its_way(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t k) {
    if (nodes[k].parent == kNobody) return nodes[k].at;
    const std::uint64_t holder = by_its_way(gt, reader, nodes[k].parent);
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

  // A marker's: whether a word went with the lines, and in what form.
  void judge_lines(const proto::GameThread& gt, GuardedReader& reader, const Entry& e, std::uint64_t was) {
    const std::array<std::uint64_t, 4> read{was, e.read[0], e.read[1], e.read[2]};
    const auto fits = [&](std::uint32_t offset, std::uint8_t form) -> std::optional<std::uint8_t> {
      const bool whole = form == kI32 || form == kU8 || form == kPointer;
      std::array<double, 4> v{};
      for (std::size_t i = 0; i < 4; ++i) {
        const auto one = marked(read[i], offset, form, was);
        if (!one || (whole && form != kPointer && *one < 0)) return std::nullopt;
        v[i] = *one;
      }
      const Goes how = goes_with(v, o.marker.at, whole);
      if (how == Goes::No) return std::nullopt;
      const double step = std::fabs(v[1] - v[0]) / std::fabs(static_cast<double>(o.marker.at[1]) - o.marker.at[0]);
      if (form == kPointer) return how == Goes::ByLine && std::fmod(step, 8.0) == 0.0 ? std::optional<std::uint8_t>(1) : std::nullopt;
      if (whole) {
        if (how == Goes::ByLine && step == 1.0) return std::uint8_t{0};
        const bool switched = how == Goes::OneApart && std::all_of(v.begin(), v.end(), [](double x) { return x <= 1.0; });
        return switched ? std::optional<std::uint8_t>(3) : std::nullopt;
      }
      if (how == Goes::ByLine) return step <= kMostStep ? std::optional<std::uint8_t>(2) : std::nullopt;
      return std::uint8_t{3};
    };
    const auto found = [&](std::uint32_t offset, std::uint8_t form) {
      const auto rank = fits(offset, form);
      if (!rank) return false;
      Number n;
      n.node = e.node;
      n.offset = static_cast<std::uint16_t>(e.offset + offset);
      n.form = form;
      n.way = e.way;
      n.rank = *rank;
      if (form == kPointer) n.base = was;
      numbers.push_back(n);
      return true;
    };
    const auto own = [&](std::uint32_t offset, std::uint8_t form, bool two) {
      Number n;
      n.node = e.node;
      n.offset = static_cast<std::uint16_t>(e.offset + offset);
      n.form = form;
      n.way = e.way;
      n.rank = 1;
      n.base = two ? 1 : 0;
      numbers.push_back(n);
    };
    if (o.own && e.quiet == 3 && goes_by_entry(read, 0, kRowAt, false)) return own(0, kRowAt, false);
    if (e.quiet == 3 && (found(0, kPointer) || found(0, kF64))) return;
    for (std::uint32_t h = 0; h < 2; ++h) {
      if ((e.halves >> h & 1) == 0 || found(h * 4, kF32) || found(h * 4, kI32)) continue;
      const bool two = o.keys && plain_beside(read, h * 4), row = o.own && goes_by_entry(read, h * 4, kRow, false);
      if (row || (o.keys && goes_by_entry(read, h * 4, kKey, two))) {
        if (std::any_of(read.begin(), read.end(), [&](std::uint64_t word) { return leads(gt, reader, word); })) continue;
        own(h * 4, row ? kRow : kKey, !row && two);
        continue;
      }
      for (std::uint32_t b = 0; b < 4; ++b) (void)found(h * 4 + b, kU8);
    }
  }

  // Whether two letters may be a number here: another line has one below 65,536 that is none.
  [[nodiscard]] static bool plain_beside(const std::array<std::uint64_t, 4>& read, std::uint32_t offset) {
    return std::ranges::any_of(read, [&](std::uint64_t word) {
      const auto v = static_cast<std::uint32_t>(word >> (offset * 8));
      return v < 0x1'0000 && key_of(v).has_value();
    });
  }

  // Whether each line has a number of its own here, and a line that came twice the same one both times.
  [[nodiscard]] bool goes_by_entry(const std::array<std::uint64_t, 4>& read, std::uint32_t offset, std::uint8_t form, bool two) const {
    std::array<double, 4> v{};
    for (std::size_t i = 0; i < 4; ++i) {
      const auto one = entry(read[i], offset, form, two ? 1 : 0);
      if (!one || *one < (form == kKey ? 1 : 0)) return false;
      v[i] = *one;
      for (std::size_t j = 0; j < i; ++j) {
        if ((v[i] == v[j]) != (o.marker.at[i] == o.marker.at[j])) return false;
      }
    }
    return true;
  }

  // Whether the eight bytes around a number lead anywhere, on a boundary of eight or beside one: into memory of the
  // process, or to where its objects stand. No half of an address is told (Engine's K1484). What can't be asked leads too.
  [[nodiscard]] bool leads(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t word) {
    if (word >> 32 == 0 || word < kLowestAddress || word > kAddressEnd) return false;
    // (Of the image its own stretch alone: where it stands low, the upper half of its places is a small number, and one
    // beside a good's would read as the two halves of one of them.)
    if (uppers.contains(static_cast<std::uint32_t>(word >> 32)) || in_image(word)) return true;
    if (word >> 40 == 0x7F) return true;  // (where most of a process stands: one may have led somewhere until just now)
    std::array<std::byte, 8> there{};
    return read(gt, reader, word & ~std::uint64_t{7}, there) || reader.spent();
  }

  // Which of the entries' own numbers stands there, told the first time it is met.
  void meet(const proto::GameThread& gt, GuardedReader& reader, const Number& n, std::uint64_t word) {
    const auto v = n.form == kKey ? entry(word, n.offset % 8, kKey, n.base) : std::nullopt;
    if (!v || *v <= 0 || keys.size() >= kMaxKeysMet) return;
    const auto key = static_cast<std::uint32_t>(*v);
    if (std::find(keys.begin(), keys.end(), key) != keys.end() || leads(gt, reader, word)) return;
    keys.push_back(key);
    out.u8(13);
    out.u16(static_cast<std::uint32_t>(keys.size()));
    out.u32(key);
  }

  // A switch's: whether some byte that went away with it came back.
  [[nodiscard]] static bool came_back(const Entry& e, std::uint64_t was) {
    for (std::uint32_t b = 0; b < 8; ++b) {
      const std::uint64_t mask = std::uint64_t{0xFF} << (b * 8);
      if ((e.quiet >> (b / 4) & 1) != 0 && ((was ^ e.read[0]) & mask) != 0 && ((was ^ e.read[1]) & mask) == 0) return true;
    }
    return false;
  }

  // And what a word is with the thing shown and with it away, each the same both times. Of a flag among others its own
  // bit alone is told; what fits no form is not.
  void judge_switch(const Entry& e, std::uint64_t was) {
    const std::uint64_t away = e.read[0];
    const auto goes = [&](std::uint32_t offset, std::uint32_t size) {
      const std::uint64_t mask = size == 8 ? ~std::uint64_t{0} : ((std::uint64_t{1} << (size * 8)) - 1) << (offset * 8);
      return ((was ^ away) & mask) != 0 && ((was ^ e.read[1]) & mask) == 0 && ((away ^ e.read[2]) & mask) == 0;
    };
    const auto found = [&](std::uint32_t offset, std::uint8_t form, std::uint64_t base) {
      Number n;
      n.node = e.node;
      n.offset = static_cast<std::uint16_t>(e.offset + offset);
      n.form = form;
      n.way = e.way;
      n.rank = near_by[e.node] != 0 ? 0 : 1;
      n.base = base;
      const auto shown = marked(was, offset, form, base), gone = marked(away, offset, form, base);
      if (!shown || !gone || std::fabs(*shown - *gone) < 1e-3) return false;
      numbers.push_back(n);
      return true;
    };
    if (e.quiet == 3 && goes(0, 8)) {
      if ((was == 0 && may_stand(away)) || (away == 0 && may_stand(was))) {
        (void)found(0, kThere, 0);
        return;
      }
      if (may_stand(was) && may_stand(away)) {
        (void)found(0, kPointer, was);
        return;
      }
    }
    for (std::uint32_t h = 0; h < 2; ++h) {
      if ((e.halves >> h & 1) == 0) continue;
      if (goes(h * 4, 4) && (found(h * 4, kF32, 0) || found(h * 4, kI32, 0))) continue;
      for (std::uint32_t b = h * 4; b < h * 4 + 4; ++b) {
        if (!goes(b, 1)) continue;
        const auto bits = static_cast<std::uint32_t>((was ^ away) >> (b * 8) & 0xFF);
        if (std::has_single_bit(bits)) (void)found(b, kBit, static_cast<std::uint64_t>(std::countr_zero(bits)));
        else (void)found(b, kU8, 0);
      }
    }
  }

  // The switch's search begins, over the same objects. Those that have moved are first looked up by their ways.
  void begin_second() {
    second = mending = true;
    mend_next = 0;
    pass = 0;
    begun = false;
    o.marker = o.after;
    out.u8(12);
    numbers.clear();
    holders.clear();
    held.clear();
    heading = -1;
    holders_next = held_next = 0;
    changes_from = f.changes;
    still = 0;
    still_from = -1;
  }
  bool mend_moved(const proto::GameThread& gt, GuardedReader& reader) {
    for (; mend_next < moved.size(); ++mend_next) {
      if (spent(reader)) return false;
      const std::uint32_t k = moved[mend_next].first;
      const std::uint64_t a = now_at(gt, reader, k, true);
      if (reader.spent()) return false;
      if (a != 0) nodes[k].at = a;
      else nodes[k].span = 0;
    }
    std::sort(by.begin(), by.end(), [&](std::uint32_t a, std::uint32_t b) { return nodes[a].at < nodes[b].at; });
    moved.clear();
    moved_next = 0;
    has_moved.assign(nodes.size(), 0);
    std::fill(noisy.begin(), noisy.end(), 0);
    at = 0;
    mending = false;
    return true;
  }

  void begin_pass() {
    at = 0;
    pass_heading = heading;
    pass_reads = pass_refused = pass_more = 0;
    begun = true;
    kept_entries.clear();
    if (pass == 0) {
      noted.clear();
      noted_more = noted_step = 0;
    }
    if (pass == 2) {
      entries.clear();
      moved.clear();
      moved_next = 0;
      has_moved.assign(nodes.size(), 0);
    }
    if (pass == 4) numbers.clear();
  }

  void end_pass(const proto::GameThread& gt, GuardedReader& reader) {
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
      f.stage = pass + (second ? 5 : 0);
      reached.store(f.stage, std::memory_order_release);
    }
    if (pass == 4) tell(gt, reader);
    ++pass;
    at = 0;
  }

  // Whether the view stands where the next pass wants it.
  [[nodiscard]] bool wanted() const {
    if (heading < 0 || still < kStillLooks) return false;
    if (pass == 1) return true;
    if (by_marks()) return asked + 1 == pass;
    if (pass == 4) return apart(heading, headings[1]) <= kBack;
    for (std::uint32_t p = 1; p < pass; ++p) {
      if (apart(heading, headings[p]) < kApart) return false;
    }
    return true;
  }

  void passes(const proto::GameThread& gt, GuardedReader& reader) {
    if (mending && !f.missed && !mend_moved(gt, reader)) return;
    // The next line's press before this line's pass was done: its copy would be of another line.
    if (by_marks() && asked > (pass <= 1 ? 0 : pass - 1)) f.missed = true;
    if (f.missed) return;
    if (begun && (heading < 0 || apart(heading, pass_heading) > kSteady)) {
      begun = false;
      ++f.again;
      if (pass == 1) pass = 0;  // both copies of the first direction
      if (pass == 0) std::fill(noisy.begin(), noisy.end(), 0);
      return;
    }
    if (!begun) {
      if (pass == 0 ? heading < 0 || still < kStillLooks : pass == 1 ? false : !wanted()) return;
      if (pass == 0 && (o.shops || o.own) && !rows_in && now_us < rows_by_us) return;
      begin_pass();
    }
    if (pass == 1 && now_us < wait_us) return;
    bool done = false;
    if (pass <= 2) {
      done = sweep(gt, reader);
    } else if (pass == 3) {
      done = again(gt, reader, [&](Entry& e, std::uint64_t was) {
        if (second) return came_back(e, was);
        if (by_marks()) return true;
        e.halves &= static_cast<std::uint8_t>(differs(e.read[1], was) & differs(e.read[1], e.read[0]));
        return e.halves != 0;
      });
    } else {
      done = again(gt, reader, [&](const Entry& e, std::uint64_t was) {
        if (second) judge_switch(e, was);
        else if (by_marks()) judge_lines(gt, reader, e, was);
        else judge_back(e, was);
        return true;
      });
    }
    if (!done || (pass == 4 && (o.shops || o.own) && !second && !take_noted(gt, reader))) return;
    // The second copy comes a while after, and goes by the first one's heading: the view must not have moved meanwhile.
    const float was = pass_heading;
    end_pass(gt, reader);
    if (pass == 1) {
      begin_pass();
      pass_heading = was;
      wait_us = now_us + kBetweenUs;
    }
  }

  // The way to each of these objects (kNobody: to none), and every other one to an object on it that was met.
  std::vector<std::uint8_t> tell_ways(std::span<const std::uint32_t> of) {
    std::vector<std::uint8_t> wanted_nodes(nodes.size(), 0);
    std::vector<std::uint32_t> open;
    const auto want = [&](std::uint32_t k) {
      for (; k != kNobody && wanted_nodes[k] == 0; k = nodes[k].parent) {
        wanted_nodes[k] = 1;
        open.push_back(k);
      }
    };
    for (const std::uint32_t k : of) want(k);
    std::sort(others.begin(), others.end(), [](const Other& a, const Other& b) { return a.node < b.node; });
    const auto others_of = [&](std::uint32_t k) {
      return std::equal_range(others.begin(), others.end(), Other{k, 0, 0},
                              [](const Other& a, const Other& b) { return a.node < b.node; });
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
    return wanted_nodes;
  }

  // The numbers that turned and came back: the ways to them, and what they read in each direction.
  void tell(const proto::GameThread& gt, GuardedReader& reader) {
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
      return std::array<double, 4>{value(n, first(nodes[n.node], e.offset)).value_or(0), value(n, e.read[0]).value_or(0),
                                   value(n, e.read[1]).value_or(0), value(n, e.read[2]).value_or(0)};
    };
    std::vector<std::pair<std::uint32_t, Number>> ranked;
    ranked.reserve(numbers.size());
    for (const Number& n : numbers) {
      const auto v = values(n);
      const bool unit = std::all_of(v.begin(), v.end(), [](double x) { return std::fabs(x) <= 1.0001; });
      ranked.emplace_back((by_marks() ? n.rank * 256u : unit ? 256u : 0u) + nodes[n.node].depth, n);
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::uint32_t places = 0, more = 0;
    std::map<std::uint32_t, std::uint32_t> by_object;
    std::erase_if(ranked, [&](const auto& one) {
      if (!of_entry(one.second.form)) return false;
      const std::uint32_t of_one = one.second.rank == 2 ? kMaxKeysOne + kMaxStillOne : kMaxKeysOne;
      const bool room = places < kMaxKeys && by_object[one.second.node] < of_one;
      if (room) ++by_object[one.second.node];
      ++(room ? places : more);
      return !room;
    });
    if (more != 0) {
      out.u8(13);
      out.u16(0);
      out.u32(more);
    }
    if (ranked.size() > kMaxFollowed) {
      f.followed_more = static_cast<std::uint32_t>(ranked.size() - kMaxFollowed);
      ranked.resize(kMaxFollowed);
    }
    numbers.clear();
    std::vector<std::uint8_t> on_way(nodes.size(), 0);
    const std::size_t most = by_marks() ? kMaxMarkerHolders : kMaxHolders;
    for (const auto& [rank, n] : ranked) {
      numbers.push_back(n);
      for (std::uint32_t k = n.node; k != kNobody && on_way[k] == 0; k = nodes[k].parent) {
        on_way[k] = 1;
        if (holders.size() < most) holders.push_back(k);
        else ++f.holders_more;
      }
    }
    std::sort(numbers.begin(), numbers.end(), [](const Number& a, const Number& b) {
      return std::tuple(a.node, a.way, a.offset, a.form) < std::tuple(b.node, b.way, b.offset, b.form);
    });
    f.followed = static_cast<std::uint32_t>(numbers.size());
    if (by_marks()) hold();

    // The object that begins next before a number's own, near enough to be the one it belongs to.
    const auto before = [&](std::uint32_t k) {
      if (nodes[k].parent == kNobody) return kNobody;
      const auto it = std::lower_bound(by.begin(), by.end(), nodes[k].at, [&](std::uint32_t b, std::uint64_t a) { return nodes[b].at < a; });
      return it == by.begin() || nodes[k].at - nodes[*(it - 1)].at >= kSpan ? kNobody : *(it - 1);
    };
    std::vector<std::uint32_t> of_numbers;
    for (const Number& n : numbers) {
      of_numbers.push_back(n.node);
      of_numbers.push_back(before(n.node));
    }
    std::vector<std::uint8_t> told = tell_ways(of_numbers);
    if (!second) near_by = std::move(told);
    for (const Number& n : numbers) {
      if (n.form != kKey) continue;
      const Entry& e = *of(n);
      for (const std::uint64_t word : {first(nodes[n.node], e.offset), e.read[0], e.read[1], e.read[2]}) meet(gt, reader, n, word);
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
    if (o.after.from != 0 && !second) return;  // the switch's search has them next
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
      if (by_place() && got != 0) {
        const std::uint64_t word = word64(buffer, 0);
        if (!firsts[holders_next]) firsts[holders_next] = word;
        if (word != *firsts[holders_next]) got = 0;  // another object stands there now
      }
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

  // What a followed number reads now, as the file tells it.
  [[nodiscard]] std::optional<double> value(const Number& n, std::uint64_t word) const {
    if (n.form == kKey) {
      const auto v = entry(word, n.offset % 8, kKey, n.base);
      if (!v || *v <= 0) return v;
      const auto it = std::find(keys.begin(), keys.end(), static_cast<std::uint32_t>(*v));
      return it != keys.end() ? std::optional<double>(it - keys.begin() + 1) : std::nullopt;
    }
    return by_marks() ? entry(word, n.offset % 8, n.form, n.base) : number(word, n.offset % 8, n.form);
  }

  // The objects on the ways to a marker's numbers, those nearest the root first, so that each one's parent has been found
  // before it at every look.
  void hold() {
    std::stable_sort(holders.begin(), holders.end(), [&](std::uint32_t a, std::uint32_t b) { return nodes[a].depth < nodes[b].depth; });
    std::vector<std::uint32_t> place(nodes.size(), kNobody);
    for (std::size_t i = 0; i < holders.size(); ++i) place[holders[i]] = static_cast<std::uint32_t>(i);
    held.assign(holders.size(), {});
    for (std::size_t i = 0; i < holders.size(); ++i) {
      const std::uint32_t k = holders[i];
      held[i].parent = nodes[k].parent == kNobody ? kNobody : place[nodes[k].parent];
      const auto range = std::equal_range(numbers.begin(), numbers.end(), Number{.node = k}, [](const Number& a, const Number& b) { return a.node < b.node; });
      held[i].from = static_cast<std::uint32_t>(range.first - numbers.begin());
      held[i].to = static_cast<std::uint32_t>(range.second - numbers.begin());
    }
  }

  // What of a word on the way may be told.
  static std::pair<std::uint8_t, std::uint32_t> stir_of(std::uint32_t word) {
    std::array<std::byte, 4> bytes{};
    std::memcpy(bytes.data(), &word, 4);
    if (std::all_of(bytes.begin(), bytes.end(), [](std::byte b) { return std::to_integer<unsigned>(b) < kSmall; })) return {kBytes, word};
    const float share = std::bit_cast<float>(word);
    if (share >= 1e-3f && share <= 1.0f && !letters(bytes)) return {kShare, word};
    return {kOther, 0};
  }

  // What stands in an object on the way (at `a`, `got` bytes of it in the buffer) as it is first seen, or as it came back.
  void tell_stands(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t node, std::uint64_t a, std::uint32_t got) {
    std::vector<std::tuple<std::uint16_t, std::uint8_t, std::uint32_t>> stands;
    for (std::uint32_t at = 0; at + 8 <= got && stands.size() + 2 <= kMostStands; at += 8) {
      const std::uint64_t first = word64(buffer, at), last = at + 16 <= got ? word64(buffer, at + 8) : 0;
      const auto small = [](std::uint64_t word) { return word != 0 && stir_of(static_cast<std::uint32_t>(word)).first == kBytes; };
      const bool low = small(first & 0xFFFF'FFFF), high = small(first >> 32);
      const bool pair = last > first && last - first <= kMostBetween && last % 8 == 0 && !short_text(first) && !short_text(last);
      // A word that leads somewhere is a pointer, and so is one that would lead near this object: neither half of it is
      // told. One that only looks like it (a number beside another) is told as what it is.
      std::array<std::byte, 8> there{};
      if ((low || high || pair) && may_stand(first)) {
        const bool leads = read(gt, reader, first, there);
        if (leads && pair) stands.emplace_back(at, kBetween, static_cast<std::uint32_t>(last - first));
        if (leads || first >> 32 == a >> 32) continue;
      }
      if (low) stands.emplace_back(at, kFour, static_cast<std::uint32_t>(first));
      if (high) stands.emplace_back(at + 4, kFour, static_cast<std::uint32_t>(first >> 32));
    }
    if (stands.empty()) return;
    out.u8(10);
    out.u32(node);
    out.u16(static_cast<std::uint32_t>(stands.size()));
    for (const auto& [offset, kind, v] : stands) {
      out.u16(offset);
      out.u8(kind);
      out.u32(v);
    }
  }

  // One look at an object on the way: where it stands now, by its way; the numbers in it; and its words that stir.
  // False: the look's time is up, and it comes first at the next.
  bool follow_one(const proto::GameThread& gt, GuardedReader& reader, std::size_t i, std::vector<std::pair<std::uint16_t, float>>& moves) {
    Held& h = held[i];
    const Node& n = nodes[holders[i]];
    std::uint64_t a = n.at;  // a root's own part
    if (n.parent != kNobody) {
      const std::uint64_t holder = h.parent == kNobody ? 0 : held[h.parent].at;
      a = holder != 0 ? pointer(gt, reader, holder + std::uint64_t{n.word} * 8) : 0;
    }
    std::uint32_t got = 0;
    for (std::uint32_t size = std::max(n.span, 8u); a != 0 && size >= 8 && got == 0; size = size / 2 & ~7u) {
      if (read(gt, reader, a, std::span(buffer).first(size))) got = size;
      if (reader.spent()) return false;
    }
    h.at = got != 0 ? a : 0;
    for (std::uint32_t k = h.from; k < h.to; ++k) {
      Number& one = numbers[k];
      float v = kGone;
      if ((one.offset & ~7u) + 8 <= got) {
        meet(gt, reader, one, word64(buffer, one.offset & ~7u));
        if (const auto is = value(one, word64(buffer, one.offset & ~7u))) v = static_cast<float>(*is);
      }
      if (v == one.last) continue;
      one.last = v;
      moves.emplace_back(static_cast<std::uint16_t>(k), v);
    }
    std::vector<std::tuple<std::uint16_t, std::uint8_t, std::uint32_t>> stirs;
    if (got == 0) {
      if (h.seen) stirs.emplace_back(0, kNone, 0);
      h.seen = false;
    } else {
      const bool again = !h.words.empty() && !h.seen;  // it is back: what differs from what it was is told
      if (h.words.empty() || again) tell_stands(gt, reader, holders[i], a, got);
      h.seen = true;
      if (h.words.empty()) {
        h.words.resize(got / 4);
        std::memcpy(h.words.data(), buffer.data(), h.words.size() * 4);
        h.changes.assign(h.words.size(), 0);
      }
      for (std::uint32_t w = 0; w < h.words.size() && w * 4 + 4 <= got; ++w) {
        std::uint32_t now = 0;
        std::memcpy(&now, buffer.data() + std::size_t{w} * 4, 4);
        const std::uint32_t was = std::exchange(h.words[w], now);
        if (now == was || h.changes[w] >= kMaxStirs) continue;
        const auto before = stir_of(was), after = stir_of(now);
        if (before == after) continue;  // neither may be told
        const auto offset = static_cast<std::uint16_t>(w * 4);
        if (h.changes[w]++ == 0) stirs.emplace_back(offset, before.first, before.second);
        stirs.emplace_back(offset, after.first, after.second);
      }
      if (again && stirs.empty()) stirs.emplace_back(0, stir_of(h.words[0]).first, stir_of(h.words[0]).second);
    }
    if (!stirs.empty() && !stirs_over && room_used() >= o.bytes / 2) {  // (round 74's filled the whole file, and its numbers ended with it)
      stirs_over = true;
      out.u8(9);
      out.u32(kNobody);
      out.u16(0);
    }
    if (!stirs.empty() && !stirs_over) {
      out.u8(9);
      out.u32(holders[i]);
      out.u16(static_cast<std::uint32_t>(stirs.size()));
      for (const auto& [offset, kind, v] : stirs) {
        out.u16(offset);
        out.u8(kind);
        out.u32(v);
      }
      f.stirs += stirs.size();
    }
    return true;
  }

  void follow_marker(const proto::GameThread& gt, GuardedReader& reader) {
    if (heading < 0 || held.empty()) return;
    if (!tell_holders(gt, reader)) return;
    std::vector<std::pair<std::uint16_t, float>> moves;
    const bool first = f.changes == changes_from;
    for (std::size_t done = 0; done < held.size(); ++done) {
      if (spent(reader) || !follow_one(gt, reader, held_next, moves)) {
        ++f.cut;
        break;
      }
      held_next = held_next + 1 == held.size() ? 0 : held_next + 1;
    }
    if (moves.empty()) return;
    out.u8(6);
    out.u16(static_cast<std::uint32_t>(moves.size()));
    for (const auto& [n, v] : moves) {
      out.u16(n);
      out.f32(v);
    }
    f.changes += moves.size();
    const std::uint32_t last = second ? 10 : 5;
    if (!first && f.stage < last) {  // it has moved since
      reached.store(last, std::memory_order_release);
      f.stage = last;
    }
  }

  void follow(const proto::GameThread& gt, GuardedReader& reader) {
    if (heading < 0) return;  // the world is gone, and what stood in it
    if (o.after.from != 0 && f.stage == 5) return;  // enough was told of them: the room left is the switch's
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
  m.ask_at = 7;
  m.over = false;
  m.look_began = m.o.clock != nullptr ? m.o.clock(m.o.clock_self) : 0;
  const std::lock_guard lock(m.mutex);
  if (m.room_used() >= m.o.bytes) {
    m.f.full = true;
    return;
  }
  std::array<std::uint64_t, kRoots> roots{};
  for (std::size_t i = 0; i < kRoots; ++i) roots[i] = slot_of(m.o.image, m.o.roots[i]);
  if (roots[0] != 0 && roots[0] != m.root_at[0] && m.pass <= 4) {
    if (m.second) {
      m.f.missed = true;
    } else {
      if (m.root_at[0] != 0) m.begin_anew();
      m.root_at = roots;
    }
  }
  if (!m.second && m.o.after.from != 0) {
    const std::uint32_t marks = m.marks.load(std::memory_order_acquire);
    if (m.f.stage == 5 && marks == m.o.after.from) m.begin_second();  // (a press later, its first line is gone)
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
    if (m.heading < 0 || m.marks.load(std::memory_order_acquire) == 0) return;  // no world yet, or no press (a marker: its)
    m.save_at = slot_of(m.o.image, m.o.save_slot);
    m.sheet_at = m.save_at != 0 && m.o.sheet_word != kNotRead ? m.pointer(gt, reader, m.save_at + m.o.sheet_word) : 0;
    if (!m.statics_read) {
      m.read_statics();
    } else {
      m.walk(gt, reader);
    }
  } else if (m.by_place()) {
    m.follow_places(gt, reader);
  } else if (m.pass <= 4) {
    m.passes(gt, reader);
  } else if (m.by_marks()) {
    m.follow_marker(gt, reader);
  } else {
    m.follow(gt, reader);
  }
}

bool TurnSeek::wants_rows() const noexcept { return impl_->o.shops && !impl_->rows_in; }

void TurnSeek::rows(std::vector<Row> of) { impl_->know(std::move(of)); }

bool TurnSeek::wants_bag(std::uint64_t now_us) const noexcept { return impl_->o.own && now_us >= impl_->bag_due_us; }

void TurnSeek::carried(const BagSeen* of, std::uint64_t now_us) {
  impl_->bag_due_us = now_us + kBagEveryUs;
  if (of == nullptr || of->step == 0 || of->rooms > BagSeen::kMost) return;
  const std::lock_guard lock(impl_->mutex);
  impl_->carry(*of);
}

std::uint32_t TurnSeek::stage() const noexcept {
  return impl_->o.stage_from + impl_->reached.load(std::memory_order_acquire);
}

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
