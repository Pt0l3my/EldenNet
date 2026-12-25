// The survey of the two stores of tables (lodestar.hpp's TablesFound; plan 20, the first focused job).
//
// A walker of the probe's own. It shares no code with EldenNet's reader of text and params (readers.cpp), so that
// what it finds is a second, independent reading (WHY§614; Engine's K303): the reader assumes a shape and looks an
// id up; this finds the shape by strict checks of the numbers themselves and assumes none.
//   text: a list of pointers behind a word of the store's object; behind each entry (straight, or one or two
//     pointers further, or through one more list) a block whose groups pass the check: each group holds an index, a
//     first id and a last id; the last is not below the first, each first is above the last before it, and each
//     index is the sum of the sizes of the groups before it. Then the block's list of strings: as many entries as
//     the groups hold ids, each nothing, or a place in the block, or the string's address (the game's own form, as
//     package 51 showed: it turns a table's places into addresses when it loads one). The list of tables may itself
//     stand behind the one entry of a list (the same package).
//   params: pointers in the store's object (or in an object behind one word of it); behind each (straight, or one
//     or two pointers further) a block with row references: ids strictly rising, each with a reference to its
//     row's bytes, the references a constant step apart (the row's size), as offsets from the block or as addresses.
// Of a string only its length is taken (the units before the zero unit), and of a row's bytes nothing: the walk ends
// at the row references. (A job may ask for the names' search besides, lodestar.hpp's TablesNames: that reads rows, and
// keeps counts of their fields and one number of a kind that stood near.) The raw samples (the store's first bytes, a block's header up to where its first string
// or its first row may begin, four groups or row references, the objects on the way) go through the tape's own
// rule against text first (TapeSeek::scrub), so that a label of the developers' in a header is zeroed and only its
// place and length stay.
#include "en/gal/lodestar_trial.hpp"
#include "sheet_columns.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstring>
#include <deque>
#include <mutex>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace en::gal::lodestar {

namespace {

std::uint64_t q_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  if (at + 8 <= bytes.size()) std::memcpy(&v, bytes.data() + at, 8);
  return v;
}
std::uint32_t d_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint32_t v = 0;
  if (at + 4 <= bytes.size()) std::memcpy(&v, bytes.data() + at, 4);
  return v;
}
std::uint16_t w_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint16_t v = 0;
  if (at + 2 <= bytes.size()) std::memcpy(&v, bytes.data() + at, 2);
  return v;
}
bool address_like(std::uint64_t at) { return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd; }

// The six orders in which a group's index, first id and last id may stand: the place of each, in numbers.
constexpr std::array<std::array<std::uint8_t, 3>, 6> kOrders{{{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {2, 0, 1}, {1, 2, 0}, {2, 1, 0}}};

void add_vote(std::vector<std::array<std::uint32_t, 4>>& votes, std::uint32_t what, std::uint32_t at, std::uint32_t width) {
  for (auto& v : votes) {
    if (v[0] == what && v[1] == at && v[2] == width) {
      ++v[3];
      return;
    }
  }
  if (votes.size() < 64) votes.push_back({what, at, width, 1});
}

}  // namespace

struct TablesSeek::Impl {
  enum : std::uint32_t { kText = 0, kParams = 1 };
  enum : std::uint32_t { uStore, uWords, uList, uEntry, uRegion, uSamples, uEnd };
  struct Unit {
    std::uint32_t kind = uEnd, store = 0;
    std::uint64_t at = 0;                 // the address the unit is about
    std::uint32_t list = 0, slot = 0, group = 0;
    bool sub = false;                     // uList: a list behind an entry of a list; uEntry: an entry of such a list
  };
  struct TextShape {
    std::uint32_t count_at = 0, rows_at = 0, stride = 0, order = 0;
    friend bool operator==(const TextShape&, const TextShape&) = default;
  };
  struct ParamShape {
    std::uint32_t rows_at = 0, stride = 0, ref_at = 0, ref_size = 0;
    bool behind = false, absolute = false;
    friend bool operator==(const ParamShape&, const ParamShape&) = default;
  };
  struct Path {
    std::uint32_t steps = 0, a = 0, b = 0;
    friend bool operator==(const Path&, const Path&) = default;
  };
  template <class T>
  struct Voted {
    T what{};
    std::uint32_t votes = 0;
  };
  struct Group3 {
    std::int32_t first = 0, last = 0, index = 0;
  };
  struct TextKept {
    std::uint32_t list = 0, slot = 0, group = 0;
    std::uint64_t at = 0;
    std::uint32_t offsets_at = 0, width = 8;
    bool absolute = false;                // the entries of its strings are addresses, not places in the block
    std::vector<Group3> groups;
    [[nodiscard]] std::uint64_t string_at(std::uint64_t e) const { return absolute ? e : at + e; }
  };
  struct ParamKept {
    std::uint32_t list = 0, slot = 0;
    std::uint64_t at = 0;                 // the first row's bytes; the rows stand `step` bytes apart
    std::uint32_t step = 0;
    std::vector<std::uint32_t> ids;
  };
  // The names' search: a table of names (which of its ids have a string), a field's counts, and a sheet of rows.
  struct NameTable {
    const TextKept* kept = nullptr;       // the pass's own, until the next
    std::vector<std::uint8_t> there;      // an id's place: a string stands there
    std::uint32_t ids = 0, present = 0, done = 0;
  };
  struct FieldCount {
    std::uint32_t nothing = 0, named = 0, empty = 0, missing = 0;
    std::array<std::uint32_t, kMaxNameTables> by{};
    std::array<std::uint64_t, 16> seen{};  // of 1024 bits, one by each different number
  };
  struct Sheet {
    std::size_t kept = 0;                 // its row in param_kept
    std::uint32_t kinds = 0, done = 0;    // the kinds near it holds; the rows read
    bool failed = false;                  // a part of it did not read
    std::vector<FieldCount> fields;
    std::vector<std::uint32_t> best;      // the places of the fields that name, best first; when it is read
  };
  struct SampleOf {
    std::uint32_t list = 0, slot = 0, group = 0;
    std::uint64_t block = 0;              // the block
    std::uint32_t header = 0;             // bytes of its header that hold no string and no row
    std::uint64_t rows = 0;               // its first groups or row references
    std::uint32_t rows_bytes = 0;
    std::array<std::uint64_t, 2> way{};   // the objects on the way to it
    std::array<std::uint32_t, 2> way_bytes{};  // of each, as far as the pointer that was followed
  };
  struct StoreState {
    std::vector<std::byte> object;        // the store's own object, as far as it was copied
    std::uint64_t at = 0;
    TablesStore told;
    std::vector<Voted<TextShape>> text_shapes;
    std::vector<Voted<ParamShape>> param_shapes;
    std::vector<Voted<Path>> paths;
    std::vector<std::array<std::uint32_t, 4>> stored;   // what, at, width, votes
    std::uint32_t searches = 0, shape_searches = 0;     // the whole searches made, of a way and of a shape
    std::vector<SampleOf> samples;
    // A list as it is found: its entries' tables, nulls and failures are counted as its entries are walked.
    struct ListNow {
      std::uint32_t behind = 0xFFFF'FFFFu, first_at = 0, stride = 8, entries = 0, level = 1;
      std::uint32_t tables = 0, nulls = 0, failed = 0, last_table = 0;
      std::vector<std::uint32_t> table_at;              // params: where in the region each table's word stands
    };
    std::vector<ListNow> lists;
  };

  Options o;
  std::array<StoreState, 2> st;
  std::deque<Unit> units;
  std::vector<TextKept> text_kept;
  std::vector<ParamKept> param_kept;
  std::uint64_t ids_kept = 0;
  std::vector<std::uint32_t> text_wanted, param_wanted;   // the stepping thread's
  std::vector<std::array<std::uint32_t, 2>> bar_wanted;   // a bar's number of a name, and its kind
  std::vector<NameTable> name_tables;       // one for each of the job's entries, once looked at
  std::vector<Sheet> sheets;
  std::size_t sheets_by = 0;                // the kinds wanted when the sheets were last chosen
  std::size_t bars_answered = 0, kinds_answered = 0;
  struct Taken {
    std::uint32_t verdict = kNoField, sheet = 0, at = 0;
    friend bool operator==(const Taken&, const Taken&) = default;
  };
  Taken taken;                              // the field the kinds are answered by
  std::vector<std::uint32_t> name_answers;
  SheetColumns columns;                     // the sheets' search
  std::uint32_t flags_asked = 0;            // groups of flags, this step
  std::uint32_t flags_away = 0;             // askings in a row that the game's flags could not answer
  std::size_t text_answered = 0, param_answered = 0, items_answered = 0;
  std::vector<std::array<std::uint32_t, 2>> items_wanted;  // a kind and a name's number each; the stepping thread's
  std::vector<std::uint32_t> item_lookups;
  std::vector<std::uint32_t> text_lookups, param_lookups;
  std::vector<std::uint32_t> rows_before[2];
  std::vector<std::byte> buf, buf2;
  std::array<std::byte, 0x900> head_buf{};  // a param block's first bytes
  TapeSeek::Accounts accounts;              // the samples' rule keeps its own list
  std::atomic<std::uint32_t> again{0};    // passes asked for
  std::uint32_t passes_begun = 0;
  bool pass_running = false;
  std::uint64_t began_us = 0;
  // One step's share, and the counts.
  const proto::GameThread* gt = nullptr;
  GuardedReader* reader = nullptr;
  std::uint32_t step_copies = 0;
  bool cut = false;
  std::uint64_t copies = 0, refused = 0, cuts = 0, dropped = 0, pass_copies = 0;
  mutable std::mutex mutex;               // `found` below, read by another thread
  TablesFound found;

  explicit Impl(Options options) : o(std::move(options)) {
    buf.resize(kChunk);
    buf2.resize(kChunk);
  }

  [[nodiscard]] bool in_image(std::uint64_t at) const {
    return at >= o.image_base && at < o.image_base + o.image_size;
  }
  [[nodiscard]] bool heap_like(std::uint64_t at) const { return address_like(at) && !in_image(at); }

  // One guarded copy. False with `cut`: the step's share ran out, and the unit is made again at the next step.
  bool copy(std::uint64_t at, std::span<std::byte> dst) {
    if (cut) return false;
    if (at < kLowestAddress || at > kAddressEnd || dst.empty()) {
      ++refused;
      return false;
    }
    if (reader->spent() || pass_copies >= kPassCopies) {
      cut = true;
      return false;
    }
    if (reader->copy_into(*gt, proto::Group::Session, at, dst, 1).has_value()) {
      ++step_copies;
      ++copies;
      ++pass_copies;
      return true;
    }
    if (reader->spent()) {
      cut = true;
      return false;
    }
    ++refused;
    return false;
  }
  // A copy of up to `dst.size()` bytes that gives what it can: the whole, or as far as memory goes (in pieces
  // halved down to `least` where a piece is refused, each piece after the ones before it). The bytes copied from
  // `at` on, or nothing (and nothing where the step was cut).
  std::size_t copy_most(std::uint64_t at, std::span<std::byte> dst, std::size_t least) {
    std::size_t done = 0;
    for (std::size_t n = dst.size(); n >= least && n != 0 && done < dst.size();) {
      n = std::min(n, dst.size() - done);
      if (copy(at + done, dst.subspan(done, n))) {
        done += n;
        continue;
      }
      if (cut) return 0;
      n /= 2;
    }
    return done;
  }

  // ---- text ----

  // The groups in `rows` (as many as `n`) by a stride and an order: the strict check, from the sums before them.
  static bool groups_hold(std::span<const std::byte> rows, std::uint32_t n, std::uint32_t stride, std::uint32_t order,
                          std::int64_t& sum, std::int64_t& last_before, bool first_chunk, std::vector<Group3>* out) {
    const auto& ord = kOrders[order];
    for (std::uint32_t i = 0; i < n; ++i) {
      const std::size_t at = std::size_t{i} * stride;
      if (at + 12 > rows.size()) return false;
      const auto index = static_cast<std::int32_t>(d_at(rows, at + ord[0] * 4u));
      const auto first = static_cast<std::int32_t>(d_at(rows, at + ord[1] * 4u));
      const auto last = static_cast<std::int32_t>(d_at(rows, at + ord[2] * 4u));
      if (first < 0 || last < first || index != sum) return false;
      if (!(first_chunk && i == 0) && first <= last_before) return false;
      sum += std::int64_t{last} - first + 1;
      if (sum > 0x0FFF'FFFF) return false;
      last_before = last;
      if (out != nullptr) out->push_back({first, last, index});
    }
    return true;
  }

  // Whether the block at `a`, whose first bytes are `head`, holds groups by this shape: its first groups checked.
  bool text_try(std::uint64_t a, std::span<const std::byte> head, const TextShape& s, bool strong) {
    const std::uint32_t gc = d_at(head, s.count_at);
    if (gc < (strong ? 3u : 1u) || gc > kMaxGroups) return false;
    const std::uint32_t n = std::min<std::uint32_t>(gc, 64);
    const std::size_t need = std::size_t{n} * s.stride;
    std::span<const std::byte> rows;
    if (s.rows_at + need <= head.size()) {
      rows = head.subspan(s.rows_at, need);
    } else {
      // Where the block's first bytes ended before kTextHead, memory ends there: no groups stand beyond it.
      if (head.size() < kTextHead) return false;
      if (!copy(a + s.rows_at, std::span<std::byte>(buf2.data(), need))) return false;
      rows = std::span<const std::byte>(buf2.data(), need);
    }
    std::int64_t sum = 0, last = -1;
    return groups_hold(rows, n, s.stride, s.order, sum, last, true, nullptr);
  }

  // The shapes the block at `a` may have: the ones other blocks had, where they pass; else (while searches are
  // left: `fresh`) every count's place, every place of the groups (near the header, or where a number of the header
  // says), both strides and the six orders, the largest count first: a number of the header that is smaller than
  // the groups' count passes too, as the groups' beginning, and the whole walk then tells them apart.
  std::vector<TextShape> text_shapes(StoreState& s, std::uint64_t a, std::span<const std::byte> head, bool& fresh) {
    fresh = false;
    std::vector<TextShape> out;
    std::vector<Voted<TextShape>> known = s.text_shapes;
    std::sort(known.begin(), known.end(), [](const auto& x, const auto& y) { return x.votes > y.votes; });
    for (const auto& k : known) {
      if (text_try(a, head, k.what, false)) out.push_back(k.what);
      if (cut) return {};
      // The same shape with the groups where a number of the header says (the place that most blocks' numbers
      // named): a header that stores the groups' place.
      for (const auto& v : s.stored) {
        if (v[0] != kStoredGroups || v[3] < 2) continue;
        TextShape moved = k.what;
        moved.rows_at = d_at(head, v[1]);
        if (moved.rows_at < 0x10 || moved.rows_at > 0x10'0000 || moved.rows_at % 4 != 0 || moved == k.what) continue;
        if (text_try(a, head, moved, false)) out.push_back(moved);
        if (cut) return {};
      }
    }
    if (!out.empty() || s.shape_searches >= kShapeSearches) return out;
    fresh = true;
    std::vector<std::uint32_t> places;
    for (std::uint32_t at = 0x10; at <= 0x60; at += 4) places.push_back(at);
    for (std::uint32_t h = 0; h + 4 <= 0x80 && h + 4 <= head.size(); h += 4) {
      const std::uint32_t v = d_at(head, h);
      if (v > 0x60 && v < 0x10000 && v % 4 == 0 && std::find(places.begin(), places.end(), v) == places.end()) {
        places.push_back(v);
      }
    }
    std::vector<std::pair<std::uint32_t, TextShape>> passed;
    for (std::uint32_t count_at = 4; count_at <= 0x20; count_at += 4) {
      const std::uint32_t gc = d_at(head, count_at);
      if (gc < 3 || gc > kMaxGroups) continue;
      for (const std::uint32_t rows_at : places) {
        if (rows_at <= count_at) continue;
        for (const std::uint32_t stride : {12u, 16u}) {
          for (std::uint32_t order = 0; order < kOrders.size(); ++order) {
            const TextShape t{count_at, rows_at, stride, order};
            if (text_try(a, head, t, true)) passed.push_back({gc, t});
            if (cut) return {};
          }
        }
      }
    }
    std::stable_sort(passed.begin(), passed.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    for (std::size_t i = 0; i < passed.size() && i < 8; ++i) out.push_back(passed[i].second);
    return out;
  }

  // A string's length in UTF-16 units before its zero unit (kMaxUnits at most; 0xFFFF: no end found, or not
  // readable). Its bytes are looked at here, for the zero unit alone, and kept nowhere.
  // `marks`: what stands in it besides (kMarkup, kLineEnd, kLowUnit), for the names' search.
  std::uint32_t units_at(std::uint64_t at, std::uint32_t* marks = nullptr) {
    std::array<std::byte, 64> piece{};
    std::uint32_t units = 0;
    while (units < kMaxUnits) {
      const std::size_t to_page = 0x1000 - static_cast<std::size_t>(at & 0xFFF);
      const std::size_t n = std::min<std::size_t>(piece.size(), to_page) & ~std::size_t{1};
      if (n == 0) {
        // A string at an odd address is none of the game's: no length.
        return 0xFFFF;
      }
      // (Where memory ends inside the piece, a shorter one: a string may be the last thing before the end.)
      std::size_t got = n;
      while (got >= 2 && !copy(at, std::span<std::byte>(piece.data(), got))) {
        if (cut) return 0xFFFF;
        got = (got / 2) & ~std::size_t{1};
      }
      if (got < 2) return 0xFFFF;
      const std::size_t n_read = got;
      for (std::size_t i = 0; i < n_read; i += 2) {
        const std::uint16_t unit = w_at(piece, i);
        if (unit == 0) return units;
        if (marks != nullptr) {
          if (unit == u'<') *marks |= kMarkup;
          if (unit == u'\n' || unit == u'\r') *marks |= kLineEnd;
          else if (unit < 0x20) *marks |= kLowUnit;
        }
        ++units;
      }
      at += n_read;
    }
    return 0xFFFF;
  }

  struct TextRow {
    std::uint32_t state = kFailed, groups = 0, strings = 0, present = 0, first_id = 0, last_id = 0, units = 0;
  };

  // The block at `a` as a text table: its groups all walked, its offsets all walked, the lengths of its first and
  // last strings. False: the step was cut. `row.state` says what it was.
  bool text_table(StoreState& s, std::uint64_t a, TextRow& row, TextKept& kept, SampleOf& sample) {
    row = TextRow{};
    std::array<std::byte, kTextHead> head_bytes{};
    const std::size_t got = copy_most(a, head_bytes, 0x80);
    if (cut) return false;
    if (got == 0) {
      row.state = kUnreadable;
      return true;
    }
    const std::span<const std::byte> head(head_bytes.data(), got);
    bool fresh = false;
    const std::vector<TextShape> shapes = text_shapes(s, a, head, fresh);
    if (cut) return false;
    for (const TextShape& shape : shapes) {
      const int is = text_by(s, a, head, &shape, row, kept, sample);
      if (is < 0) return false;
      if (is > 0) return true;
      row = TextRow{};
    }
    // A whole search that found nothing is counted: so many are made, and no more.
    if (fresh) ++s.shape_searches;
    return true;
  }

  // The same by one shape. 1: a table; 0: none by this shape; -1: the step was cut.
  int text_by(StoreState& s, std::uint64_t a, std::span<const std::byte> head, const TextShape* shape, TextRow& row,
              TextKept& kept, SampleOf& sample) {
    const std::uint32_t gc = d_at(head, shape->count_at);
    // Every group, in chunks.
    kept.groups.clear();
    kept.groups.reserve(gc);
    std::int64_t sum = 0, last = -1;
    const std::uint32_t per = static_cast<std::uint32_t>(kChunk / shape->stride);
    for (std::uint32_t done = 0; done < gc;) {
      const std::uint32_t n = std::min(per, gc - done);
      const std::span<std::byte> chunk(buf.data(), std::size_t{n} * shape->stride);
      if (!copy(a + shape->rows_at + std::uint64_t{done} * shape->stride, chunk)) {
        if (cut) return -1;
        return 0;  // the groups end in memory that cannot be read: no table
      }
      if (!groups_hold(chunk, n, shape->stride, shape->order, sum, last, done == 0, &kept.groups)) return 0;
      done += n;
    }
    const auto strings = static_cast<std::uint32_t>(sum);
    // The offsets: where they stand, and how wide one is.
    const std::uint32_t after = shape->rows_at + gc * shape->stride;
    // (`by`: what the header stores of the list, its place in the block or its address.)
    struct Cand {
      std::uint32_t at, width, stored_at, by;
      bool absolute = false;  // the entries' own form, as the look at them tells it
    };
    std::vector<Cand> cands;
    const auto from_address = [&](std::uint32_t h) -> std::optional<std::uint32_t> {
      const std::uint64_t v = q_at(head, h);
      if (!heap_like(v) || v < a + after || v - a >= 0x7FFF'FFFF) return std::nullopt;
      return static_cast<std::uint32_t>(v - a);
    };
    for (const auto& v : s.stored) {
      if (v[0] == kStoredOffsets && v[3] >= 2) {
        if (v[1] == kNoPlace) {
          cands.push_back({v[2] == 8 ? (after + 7) & ~7u : after, v[2], kNoPlace, kStoredOffsets});
        } else {
          cands.push_back(
              {v[2] == 8 ? static_cast<std::uint32_t>(q_at(head, v[1])) : d_at(head, v[1]), v[2], v[1], kStoredOffsets});
        }
      }
      if (v[0] == kStoredListAt && v[3] >= 2) {
        if (const auto at = from_address(v[1])) cands.push_back({*at, 8, v[1], kStoredListAt});
      }
    }
    const bool learned = !cands.empty();
    if (!learned) {
      // An address or a place the header names comes first (a header that stores it says so), then right after the
      // groups.
      for (std::uint32_t h = 0; h + 8 <= 0x80 && h + 8 <= head.size() && h + 8 <= shape->rows_at; h += 8) {
        if (const auto at = from_address(h)) cands.push_back({*at, 8, h, kStoredListAt});
      }
      for (const std::uint32_t width : {8u, 4u}) {
        for (std::uint32_t h = 0; h + 8 <= 0x80 && h + 8 <= head.size(); h += 4) {
          const std::uint64_t v = width == 8 ? q_at(head, h) : d_at(head, h);
          if (v >= after && v < 0x7FFF'FFFF && v % 4 == 0) {
            cands.push_back({static_cast<std::uint32_t>(v), width, h, kStoredOffsets});
          }
        }
        cands.push_back({after, width, kNoPlace, kStoredOffsets});
        if (((after + 7) & ~7u) != after) cands.push_back({(after + 7) & ~7u, width, kNoPlace, kStoredOffsets});
      }
    }
    // An entry as a string's place in the block, or as its address: whether it may be one. A string has an even place.
    const auto a_place = [](std::uint64_t e) { return e >= 0x10 && e < 0x7FFF'FFFF && e % 2 == 0; };
    const auto an_address = [this](std::uint64_t e) { return e % 2 == 0 && heap_like(e & ~std::uint64_t{7}); };
    std::optional<Cand> offsets;
    if (strings == 0) {
      offsets = Cand{after, 8, kNoPlace, kStoredOffsets};
    }
    for (const Cand& c : cands) {
      if (offsets) break;
      const std::uint32_t n = std::min<std::uint32_t>(strings, 64);
      const std::span<std::byte> chunk(buf.data(), std::size_t{n} * c.width);
      if (!copy(a + c.at, chunk)) {
        if (cut) return -1;
        continue;
      }
      std::uint32_t there = 0, rising = 0;
      std::uint64_t before = 0;
      bool places = true, addresses = c.width == 8;
      for (std::uint32_t i = 0; i < n && (places || addresses); ++i) {
        const std::uint64_t e = c.width == 8 ? q_at(chunk, std::size_t{i} * 8) : d_at(chunk, std::size_t{i} * 4);
        if (e == 0) continue;
        places = places && a_place(e);
        addresses = addresses && an_address(e);
        ++there;
        if (e > before) ++rising;
        before = e;
      }
      // Nine in ten of the entries that are there rise: strings lie in the order of their ids. A list with none
      // there says nothing, and is taken only where other blocks have already said where the offsets stand.
      if ((places || addresses) && (there != 0 ? rising * 10 >= there * 9 : learned)) {
        offsets = c;
        offsets->absolute = there != 0 && !places;
      }
    }
    if (!offsets) return 0;
    // Every offset, in chunks: how many are there, the first and the last of them, and the lowest.
    std::uint32_t present = 0;
    std::uint64_t first_e = 0, last_e = 0, lowest = ~std::uint64_t{0}, highest = 0;
    const std::uint32_t per_e = static_cast<std::uint32_t>(kChunk / offsets->width);
    for (std::uint32_t done = 0; done < strings;) {
      const std::uint32_t n = std::min(per_e, strings - done);
      const std::span<std::byte> chunk(buf.data(), std::size_t{n} * offsets->width);
      if (!copy(a + offsets->at + std::uint64_t{done} * offsets->width, chunk)) {
        if (cut) return -1;
        return 0;
      }
      for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint64_t e =
            offsets->width == 8 ? q_at(chunk, std::size_t{i} * 8) : d_at(chunk, std::size_t{i} * 4);
        if (e == 0) continue;
        if (!offsets->absolute ? e >= 0x7FFF'FFFF : !an_address(e)) return 0;
        ++present;
        // (From here on a string's address, whichever form its entry has.)
        const std::uint64_t string = offsets->absolute ? e : a + e;
        if (first_e == 0) first_e = string;
        last_e = string;
        highest = std::max(highest, string);
        if (string > a) lowest = std::min(lowest, string - a);
      }
      done += n;
    }
    std::uint32_t first_units = 0xFFFF, last_units = 0xFFFF;
    if (present != 0) {
      first_units = units_at(first_e);
      if (cut) return -1;
      last_units = units_at(last_e);
      if (cut) return -1;
    }
    // Where the table ends, by its last string: a number of the header's just past it may be the table's own length.
    std::uint64_t past = 0;
    if (highest > a && highest - a < 0x7FFF'0000) {
      const std::uint32_t units = highest == last_e ? last_units : units_at(highest);
      if (cut) return -1;
      if (units != 0xFFFF) past = highest - a + 2 * (std::uint64_t{units} + 1);
    }
    // It is a table. What the header stores, by the places whose numbers say so.
    for (std::uint32_t h = 0; h + 4 <= 0x80 && h + 4 <= head.size(); h += 4) {
      const std::uint32_t v = d_at(head, h);
      if (h != shape->count_at && v == gc && gc > 2) add_vote(s.stored, kStoredGroupCount, h, 4);
      if (v == strings && strings > 2 && strings != gc) add_vote(s.stored, kStoredStrings, h, 4);
      if (v == shape->rows_at) add_vote(s.stored, kStoredGroups, h, 4);
      if (past != 0 && v >= past && v < past + 0x40) add_vote(s.stored, kStoredLength, h, 4);
    }
    add_vote(s.stored, offsets->by, offsets->stored_at, offsets->width);
    if (present != 0) add_vote(s.stored, kStoredEntries, offsets->absolute ? 1 : 0, offsets->width);
    bool voted = false;
    for (auto& k : s.text_shapes) {
      if (k.what == *shape) {
        ++k.votes;
        voted = true;
      }
    }
    if (!voted && s.text_shapes.size() < 16) s.text_shapes.push_back({*shape, 1});
    row.state = kTable;
    row.groups = gc;
    row.strings = strings;
    row.present = present;
    row.first_id = kept.groups.empty() ? 0 : static_cast<std::uint32_t>(kept.groups.front().first);
    row.last_id = kept.groups.empty() ? 0 : static_cast<std::uint32_t>(kept.groups.back().last);
    row.units = (first_units << 16) | (last_units & 0xFFFFu);
    kept.at = a;
    kept.offsets_at = offsets->at;
    kept.width = offsets->width;
    kept.absolute = offsets->absolute;
    // A sample's bounds: the header up to its fourth group, and never as far as its first string.
    sample.block = a;
    sample.rows = a + shape->rows_at;
    sample.rows_bytes = std::min<std::uint32_t>(gc, 4) * shape->stride;
    std::uint64_t end = std::min<std::uint64_t>(0x80, shape->rows_at);
    if (present != 0) end = std::min(end, lowest);
    sample.header = gc >= 4 ? static_cast<std::uint32_t>(end) & ~7u : 0;
    return 1;
  }

  // ---- params ----

  struct ParamWalk {
    std::uint32_t rows = 0, step = 0, first_id = 0, last_id = 0;
    std::uint64_t first_ref = 0, lowest_ref = 0;
    std::vector<std::uint32_t> ids;
  };

  // The row references from `d` on, by a shape: ids strictly rising, references a constant step apart. `most`:
  // the rows to walk where the block itself says how many (0: to where the check ends). At least `least` rows
  // must hold. False: no such rows (or cut).
  bool param_rows(std::uint64_t d, const ParamShape& s, std::uint32_t most, std::uint32_t least, ParamWalk& out,
                  bool keep_ids) {
    out = ParamWalk{};
    const std::uint32_t per = static_cast<std::uint32_t>(kChunk / s.stride);
    const std::uint32_t limit = most != 0 ? most : kMaxRows;
    std::uint64_t before_ref = 0;
    std::uint32_t before_id = 0;
    bool ended = false;
    while (out.rows < limit && !ended) {
      const std::uint32_t want = std::min(per, limit - out.rows);
      const std::size_t bytes = std::size_t{want} * s.stride;
      std::size_t got = copy_most(d + std::uint64_t{out.rows} * s.stride, std::span<std::byte>(buf.data(), bytes),
                                  s.stride);
      if (cut) return false;
      got -= got % s.stride;
      if (got == 0) break;
      const std::span<const std::byte> chunk(buf.data(), got);
      for (std::size_t at = 0; at < got; at += s.stride) {
        const std::uint32_t id = d_at(chunk, at);
        const std::uint64_t ref = s.ref_size == 8 ? q_at(chunk, at + s.ref_at) : d_at(chunk, at + s.ref_at);
        bool ok = out.rows == 0 ? id <= 0x7FFF'FFFFu : id > before_id && id <= 0x7FFF'FFFFu;
        if (ok) ok = s.absolute ? address_like(ref & ~std::uint64_t{7}) && !in_image(ref) : ref >= 0x10 && ref < 0x7FFF'FFFF;
        if (ok && out.rows == 1) {
          ok = ref > before_ref && ref - before_ref <= kMaxRowSize;
          if (ok) out.step = static_cast<std::uint32_t>(ref - before_ref);
        } else if (ok && out.rows > 1) {
          ok = ref == before_ref + out.step;
        }
        if (!ok) {
          ended = true;
          break;
        }
        if (out.rows == 0) {
          out.first_id = id;
          out.first_ref = ref;
          out.lowest_ref = ref;
        }
        out.last_id = id;
        before_id = id;
        before_ref = ref;
        if (keep_ids) out.ids.push_back(id);
        ++out.rows;
        if (out.rows >= limit) break;
      }
      if (got < bytes) break;
    }
    return out.rows >= least && (most == 0 || out.rows == most);
  }

  // The mark of a param table's own name (Engine's K358): FNV-1a in 32 bits, of the 3 to 63 letters, digits and _ that a
  // place of its header leads to, at the end of its rows' data or behind it. The name goes nowhere but into the mark.
  // 0: none there. Of a table of one row the end is not known: only a place that other tables have shown is asked.
  std::uint32_t type_of(StoreState& s, std::uint64_t block, std::span<const std::byte> head, const ParamWalk& walk) {
    const std::uint64_t end = walk.first_ref + std::uint64_t{walk.step} * walk.rows;
    std::uint32_t mark = 0;
    for (const bool exact : {true, false}) {
      for (std::uint32_t h = 0; h < 0x40; h += 4) {
        const std::uint32_t v = d_at(head, h);
        if (v < end || v > 0x7FFF'0000 || (walk.step != 0 && (exact ? v != end : v == end || v >= end + 0x10))) continue;
        if (walk.step == 0 && (!exact || !std::any_of(s.stored.begin(), s.stored.end(), [&](const auto& k) {
              return k[0] == kStoredType && k[1] == h && k[3] >= kLearned;
            }))) {
          continue;
        }
        std::array<std::byte, 64> name{};
        const std::size_t got = copy_most(block + v, name, 1);
        if (cut) return 0;
        std::uint32_t hash = 0x811C'9DC5u;
        std::size_t n = 0;
        for (; n < got; ++n) {
          const auto c = std::to_integer<std::uint8_t>(name[n]);
          if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) break;
          hash = (hash ^ c) * 0x0100'0193u;
        }
        if (n < 3 || n >= got || name[n] != std::byte{0}) continue;
        if (walk.step != 0) add_vote(s.stored, kStoredType, h, 4);
        if (mark == 0) mark = hash;
      }
    }
    return mark;
  }

  struct ParamBlock {
    ParamShape shape;
    std::uint64_t rows_at = 0;            // the address of the row references
    std::uint32_t rows = 0;               // how many, where the block itself says so (0: not said)
  };

  // The first look at row references by one shape, in bytes already copied (`rows`: from the first reference on,
  // as far as they were copied; sixty-four are looked at, at most): ids strictly rising, each reference a constant
  // step after the one before. `least` of them must hold. No copy is made here.
  bool rows_look(std::span<const std::byte> rows, std::uint64_t d, const ParamShape& s, std::uint32_t least,
                 std::uint32_t small, ParamBlock& out) const {
    const std::size_t most = std::min<std::size_t>(rows.size() / s.stride, 64);
    std::uint32_t n = 0, step = 0, before_id = 0;
    std::uint64_t before_ref = 0, first_ref = 0;
    for (std::size_t i = 0; i < most; ++i) {
      const std::size_t at = i * s.stride;
      const std::uint32_t id = d_at(rows, at);
      const std::uint64_t ref = s.ref_size == 8 ? q_at(rows, at + s.ref_at) : d_at(rows, at + s.ref_at);
      bool ok = n == 0 ? id <= 0x7FFF'FFFFu : id > before_id && id <= 0x7FFF'FFFFu;
      if (ok) ok = s.absolute ? address_like(ref & ~std::uint64_t{7}) && !in_image(ref) : ref >= 0x10 && ref < 0x7FFF'FFFF;
      if (ok && n == 1) {
        ok = ref > before_ref && ref - before_ref <= kMaxRowSize;
        if (ok) step = static_cast<std::uint32_t>(ref - before_ref);
      } else if (ok && n > 1) {
        ok = ref == before_ref + step;
      }
      if (!ok) break;
      if (n == 0) first_ref = ref;
      before_id = id;
      before_ref = ref;
      ++n;
    }
    // In an offset's form with the references in the block, the first row cannot begin before the references end;
    // where it begins right after a whole number of references, the block itself says how many rows it has.
    std::uint32_t said = 0;
    if (!s.behind && !s.absolute) {
      if (n != 0 && first_ref < s.rows_at + std::uint64_t{n} * s.stride) return false;
      if (first_ref > s.rows_at && (first_ref - s.rows_at) % s.stride == 0) {
        const std::uint64_t count = (first_ref - s.rows_at) / s.stride;
        if (count >= n && count <= kMaxRows) said = static_cast<std::uint32_t>(count);
      }
    }
    // A block of one or two rows passes only by a shape other blocks have shown, and only where the block itself
    // says how many rows it has: by where its first row begins, or (`small`) by the number its header holds where
    // three other blocks' headers held their rows' count.
    if (n < least || n == 0) return false;
    if (n < 3 && said != n) {
      if (small != n) return false;
      said = n;
    }
    out.shape = s;
    out.rows_at = d;
    out.rows = said;
    return true;
  }

  // Whether the block at `r` holds row references: by the shapes other blocks had first, then (while searches are
  // left, and until three blocks agree on a shape) by every place, step and form of a reference. The block's first
  // bytes are copied once, and what stands behind a word of them once for every shape that asks.
  std::optional<ParamBlock> param_block(StoreState& s, std::uint64_t r) {
    const std::size_t got = copy_most(r, std::span<std::byte>(head_buf.data(), head_buf.size()), 0x80);
    if (got == 0) return std::nullopt;
    const std::span<const std::byte> head(head_buf.data(), got);
    ParamBlock out;
    std::uint32_t behind_at = kNoPlace;
    std::size_t behind_got = 0;
    const auto behind = [&](std::uint32_t at) -> std::span<const std::byte> {
      if (behind_at != at) {
        behind_at = at;
        behind_got = 0;
        const std::uint64_t d = q_at(head, at);
        if (heap_like(d)) behind_got = copy_most(d, std::span<std::byte>(buf2.data(), 0x800), 0x20);
      }
      return {buf2.data(), behind_got};
    };
    std::uint32_t small = 0;
    for (const auto& v : s.stored) {
      if (v[0] != kStoredRows || v[3] < kLearned) continue;
      const std::uint32_t n = v[2] == 2 ? w_at(head, v[1]) : d_at(head, v[1]);
      if (n == 1 || n == 2) small = n;
    }
    const auto look = [&](const ParamShape& t, std::uint32_t least) {
      if (!t.behind) {
        return t.rows_at < got && rows_look(head.subspan(t.rows_at), r + t.rows_at, t, least, small, out);
      }
      if (t.rows_at + 8 > got) return false;
      const std::span<const std::byte> rows = behind(t.rows_at);
      return !rows.empty() && rows_look(rows, q_at(head, t.rows_at), t, least, small, out);
    };
    std::vector<Voted<ParamShape>> known = s.param_shapes;
    std::sort(known.begin(), known.end(), [](const auto& x, const auto& y) { return x.votes > y.votes; });
    for (const auto& k : known) {
      if (look(k.what, 1)) return out;
      if (cut) return std::nullopt;
    }
    if (!known.empty() && known.front().votes >= kLearned) return std::nullopt;
    if (s.shape_searches >= kShapeSearches) return std::nullopt;
    for (const bool is_behind : {false, true}) {
      // (In the block itself from its very start too: a pointer may lead straight to the references.)
      for (std::uint32_t rows_at = 0; rows_at <= (is_behind ? 0x38u : 0x60u); rows_at += 8) {
        for (const std::uint32_t stride : {24u, 16u, 32u, 12u, 8u}) {
          for (const auto& [ref_at, ref_size] : {std::pair{8u, 8u}, std::pair{4u, 4u}, std::pair{8u, 4u}}) {
            if (ref_at + ref_size > stride) continue;
            for (const bool absolute : {false, true}) {
              if (absolute && ref_size != 8) continue;
              const ParamShape t{rows_at, stride, ref_at, ref_size, is_behind, absolute};
              if (look(t, 8)) return out;
              if (cut) return std::nullopt;
            }
          }
        }
      }
    }
    ++s.shape_searches;  // a whole search that found nothing
    return std::nullopt;
  }

  struct Resolved {
    Path path;
    std::uint64_t block = 0;
    std::array<std::uint64_t, 2> way{};
    ParamBlock param;                     // params
    TextRow text;                         // text
    TextKept text_kept;
    SampleOf text_sample;
  };

  // Whether a block of this store's kind stands at `r`.
  bool block_at(std::uint32_t store, std::uint64_t r, Resolved& out) {
    StoreState& s = st[store];
    if (store == kParams) {
      const auto block = param_block(s, r);
      if (!block) return false;
      out.param = *block;
      out.block = r;
      return true;
    }
    if (!text_table(s, r, out.text, out.text_kept, out.text_sample)) return false;  // cut
    if (out.text.state != kTable) return false;
    out.block = r;
    return true;
  }

  // From the pointer `p`: the block straight behind it, or one or two pointers further. The ways other entries
  // took come first; a whole search of the ways only while few have been made.
  bool resolve(std::uint32_t store, std::uint64_t p, Resolved& out) {
    StoreState& s = st[store];
    std::vector<Voted<Path>> known = s.paths;
    std::sort(known.begin(), known.end(), [](const auto& x, const auto& y) { return x.votes > y.votes; });
    const auto follow = [&](const Path& path) -> bool {
      std::uint64_t at = p;
      out.way = {};
      for (std::uint32_t i = 0; i < path.steps; ++i) {
        std::array<std::byte, 8> raw{};
        if (!copy(at + (i == 0 ? path.a : path.b), raw)) return false;
        out.way[i] = at;
        at = q_at(raw, 0);
        if (!heap_like(at)) return false;
      }
      if (!block_at(store, at, out)) return false;
      out.path = path;
      return true;
    };
    // Straight behind the pointer first, whatever other entries took: a block that is one is no way to another
    // (a pointer to an object whose first word leads to row references could be read as a way to them, with the
    // references taken for a block of their own, where the object itself is the block).
    if (follow(Path{})) return true;
    if (cut) return false;
    for (const auto& k : known) {
      if (k.what == Path{}) continue;
      if (follow(k.what)) return true;
      if (cut) return false;
    }
    if (!known.empty() && known.front().votes >= kLearned) return false;
    if (s.searches >= kSearches) return false;
    ++s.searches;
    std::array<std::byte, kWayBytes> one{};
    if (!copy(p, one)) return false;
    // (Text: its first four pointers alone, at each of the two steps: a table costs a whole search of its shape.)
    const std::size_t most = store == kText ? 4 : kWayPointers;
    std::array<std::uint32_t, kWayPointers> firsts{};
    std::size_t first_n = 0;
    for (std::uint32_t a = 0; a + 8 <= kWayBytes && first_n < most; a += 8) {
      if (heap_like(q_at(one, a))) firsts[first_n++] = a;
    }
    for (std::size_t i = 0; i < first_n; ++i) {
      out.way = {p, 0};
      if (block_at(store, q_at(one, firsts[i]), out)) {
        out.path = Path{1, firsts[i], 0};
        return true;
      }
      if (cut) return false;
    }
    for (std::size_t i = 0; i < first_n; ++i) {
      const std::uint64_t q = q_at(one, firsts[i]);
      std::array<std::byte, kWayBytes> two{};
      if (!copy(q, two)) {
        if (cut) return false;
        continue;
      }
      std::size_t tried = 0;
      for (std::uint32_t b = 0; b + 8 <= kWayBytes && tried < most; b += 8) {
        const std::uint64_t r = q_at(two, b);
        if (!heap_like(r)) continue;
        ++tried;
        out.way = {p, q};
        if (block_at(store, r, out)) {
          out.path = Path{2, firsts[i], b};
          return true;
        }
        if (cut) return false;
      }
    }
    return false;
  }

  // How much of each object on the way is sampled: to the pointer that was followed, and no further.
  static std::array<std::uint32_t, 2> way_bytes(const Path& path) {
    const auto to = [](std::uint32_t at) { return std::min<std::uint32_t>(kWayBytes, (at + 8 + 7) & ~7u); };
    return {path.steps >= 1 ? to(path.a) : 0u, path.steps >= 2 ? to(path.b) : 0u};
  }

  void vote_path(StoreState& s, const Path& path) {
    for (auto& k : s.paths) {
      if (k.what == path) {
        ++k.votes;
        return;
      }
    }
    if (s.paths.size() < 16) s.paths.push_back({path, 1});
  }

  void add_row(StoreState& s, std::uint32_t list, std::uint32_t slot, std::uint32_t group, std::uint32_t state,
               std::uint32_t n, std::uint32_t m, std::uint32_t present, std::uint32_t first_id,
               std::uint32_t last_id, std::uint32_t units) {
    if (s.told.rows.size() / kRowColumns >= kMaxTableRows) {
      ++s.told.rows_more;
      return;
    }
    for (const std::uint32_t v : {list, slot, group, state, n, m, present, first_id, last_id, units}) {
      s.told.rows.push_back(v);
    }
  }

  // ---- the units ----

  // The store's own object: its first bytes, as far as they can be copied.
  bool unit_store(const Unit& u) {
    StoreState& s = st[u.store];
    const std::uint32_t rva = u.store == kText ? o.text_rva : o.params_rva;
    s.at = 0;
    if (o.image != nullptr && rva != 0) {
      std::array<std::byte, 8> raw{};
      if (o.image->read(rva, raw) && heap_like(q_at(raw, 0))) s.at = q_at(raw, 0);
    }
    s.told.there = false;
    if (s.at == 0) return true;
    const std::size_t most = u.store == kText ? kTextStore : kParamStore;
    std::vector<std::byte> object(most);
    std::size_t got = 0;
    while (got < most) {
      const std::size_t n = copy_most(s.at + got, std::span<std::byte>(object.data() + got, 0x400), 0x40);
      if (cut) return false;
      got += n;
      if (n < 0x400) break;
    }
    object.resize(got);
    s.object = std::move(object);
    s.told.there = got != 0;
    s.told.span = static_cast<std::uint32_t>(got);
    if (got != 0) units.push_back({uWords, u.store, s.at});
    return true;
  }

  // The store's words. Text: each pointer may lead to the list of tables. Params: each pointer may lead to a
  // table (looked at across the object first, so that the way and the shape are learned from wherever the tables
  // stand), or to an object that holds the tables' pointers.
  bool unit_words(const Unit& u) {
    StoreState& s = st[u.store];
    const std::size_t words = s.object.size() / 8;
    if (u.store == kText) {
      std::uint32_t n = 0;
      for (std::size_t i = 0; i < words && n < kMaxLists; ++i) {
        const std::uint64_t p = q_at(s.object, i * 8);
        if (!heap_like(p) || p == s.at) continue;
        Unit list{uList, kText, p};
        list.slot = static_cast<std::uint32_t>(i * 8);
        units.push_back(list);
        ++n;
      }
      return true;
    }
    StoreState::ListNow own;
    s.lists.push_back(own);
    std::vector<std::uint32_t> order;
    for (std::size_t i = 0; i < words; ++i) {
      const std::uint64_t p = q_at(s.object, i * 8);
      if (heap_like(p) && p != s.at) order.push_back(static_cast<std::uint32_t>(i * 8));
    }
    // An even walk over the object first (every thirty-seventh pointer, round and round), then all in order: the
    // first walk's entries are met again and skipped.
    std::vector<std::uint32_t> spread;
    for (std::size_t k = 0, at = 0; k < order.size() && k < kSpread; ++k, at = (at + 37) % order.size()) {
      spread.push_back(order[at]);
    }
    for (const std::uint32_t at : spread) {
      Unit e{uEntry, kParams, q_at(s.object, at)};
      e.list = 0;
      e.slot = at;
      e.sub = true;  // the first walk: it learns, and writes no row
      units.push_back(e);
    }
    for (const std::uint32_t at : order) {
      Unit e{uEntry, kParams, q_at(s.object, at)};
      e.list = 0;
      e.slot = at;
      units.push_back(e);
    }
    Unit region{uRegion, kParams, 0};
    units.push_back(region);
    return true;
  }

  // Text: whether a list of pointers stands at `u.at`; its entries then.
  bool unit_list(const Unit& u) {
    StoreState& s = st[u.store];
    std::vector<std::uint64_t> entries;
    bool ended = false;
    while (!ended && entries.size() < kMaxEntries) {
      const std::size_t got = copy_most(u.at + entries.size() * 8, std::span<std::byte>(buf.data(), 0x800), 0x40);
      if (cut) return false;
      if (got == 0) break;
      for (std::size_t at = 0; at + 8 <= got; at += 8) {
        const std::uint64_t e = q_at(std::span<const std::byte>(buf.data(), got), at);
        if (e != 0 && !heap_like(e)) {
          ended = true;
          break;
        }
        entries.push_back(e);
        if (entries.size() >= kMaxEntries) break;
      }
      if (got < 0x800) break;
    }
    const auto there = static_cast<std::uint32_t>(std::count_if(entries.begin(), entries.end(), [](auto e) { return e != 0; }));
    if (entries.size() < 4 || there < 4) return u.sub ? true : short_list(u, entries);
    // Trailing nothings are no entries of the list: memory that happens to read nothing after it.
    while (!entries.empty() && entries.back() == 0) entries.pop_back();
    std::uint32_t list = u.list;
    if (!u.sub) {
      if (s.lists.size() >= kMaxLists) return true;
      StoreState::ListNow now;
      now.behind = u.slot;
      now.entries = static_cast<std::uint32_t>(entries.size());
      s.lists.push_back(now);
      list = static_cast<std::uint32_t>(s.lists.size() - 1);
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
      if (entries[i] == 0) {
        if (!u.sub) {
          ++s.lists[list].nulls;
          add_row(s, list, static_cast<std::uint32_t>(i), 0, kNull, 0, 0, 0, 0, 0, 0);
        }
        continue;
      }
      Unit e{uEntry, u.store, entries[i]};
      e.list = list;
      e.slot = u.sub ? u.slot : static_cast<std::uint32_t>(i);
      e.group = u.sub ? static_cast<std::uint32_t>(i) + 1 : 0;
      e.sub = u.sub;
      units.push_back(e);
    }
    return true;
  }

  // Whether a list of tables may stand at `at`: of its first entries (as far as memory goes, 64 at most) every one
  // nothing or an address, and four or more of them addresses. The game's own begins with a nothing and has three
  // tables among its first eight entries (package 51). Nothing: the step was cut.
  std::optional<bool> list_at(std::uint64_t at) {
    std::array<std::byte, 0x200> first{};
    const std::size_t got = copy_most(at, first, 0x40);
    if (cut) return std::nullopt;
    std::uint32_t there = 0;
    for (std::size_t i = 0; i + 8 <= got; i += 8) {
      const std::uint64_t e = q_at(first, i);
      if (e != 0 && !heap_like(e)) return false;
      if (e != 0) ++there;
    }
    return there >= 4;
  }

  // Text: a word of the store's that leads to fewer than four pointers. The list of tables may stand behind one of
  // them: the game's does, behind the one entry of a list whose count the store holds beside it.
  bool short_list(const Unit& u, std::span<const std::uint64_t> entries) {
    StoreState& s = st[u.store];
    std::vector<std::uint32_t> lead;
    for (std::size_t i = 0; i < entries.size() && i < 4; ++i) {
      if (entries[i] == 0 || entries[i] == s.at || entries[i] == u.at) continue;
      const auto is = list_at(entries[i]);
      if (!is) return false;
      if (*is) lead.push_back(static_cast<std::uint32_t>(i));
    }
    if (lead.empty() || s.lists.size() >= kMaxLists) return true;
    StoreState::ListNow now;
    now.behind = u.slot;
    now.entries = static_cast<std::uint32_t>(entries.size());
    now.level = 2;
    s.lists.push_back(now);
    const auto list = static_cast<std::uint32_t>(s.lists.size() - 1);
    for (const std::uint32_t i : lead) {
      add_row(s, list, i, 0, kListRow, 0, 0, 0, 0, 0, 0);
      Unit sub{uList, kText, entries[i]};
      sub.list = list;
      sub.slot = i;
      sub.sub = true;
      units.push_back(sub);
    }
    return true;
  }

  // One entry: the table behind it, or (text, in a list of the store's own) one more list.
  bool unit_entry(const Unit& u) {
    StoreState& s = st[u.store];
    if (u.store == kParams) {
      // A word the first walk has already made a table of is not walked twice.
      auto& list = s.lists[u.list];
      if (std::find(list.table_at.begin(), list.table_at.end(), u.slot) != list.table_at.end()) return true;
      const auto most_votes = [](const auto& list) {
        std::uint32_t most = 0;
        for (const auto& v : list) most = std::max(most, v.votes);
        return most;
      };
      if (u.sub && most_votes(s.paths) >= kLearned && most_votes(s.param_shapes) >= kLearned) return true;
      Resolved r;
      if (!resolve(kParams, u.at, r)) {
        if (cut) return false;
        return true;  // no table behind this word: most of the store's pointers are none
      }
      // The whole table: every row reference.
      ParamWalk walk;
      const bool keep = ids_kept < kMaxIdsKept;
      const bool whole = param_rows(r.param.rows_at, r.param.shape, r.param.rows, 1, walk, keep);
      if (cut) return false;
      if (!whole && r.param.rows != 0) {
        // The block said how many rows it has, and the check ended sooner: no table by this shape.
        ++list.failed;
        add_row(s, u.list, u.slot, 0, kFailed, walk.rows, walk.step, r.param.rows, walk.first_id, walk.last_id, 0);
        return true;
      }
      if (walk.rows == 0) return true;
      // What the header stores: a number of two or four bytes equal to the rows.
      std::array<std::byte, 0x80> head{};
      std::uint32_t type = 0;
      if (!copy(r.block, head)) {
        if (cut) return false;
      } else {
        if (!r.param.shape.absolute) type = type_of(s, r.block, head, walk);
        if (cut) return false;
        for (std::uint32_t h = 0; h + 2 <= 0x80; h += 2) {
          if (walk.rows > 2 && walk.rows <= 0xFFFF && w_at(head, h) == walk.rows) add_vote(s.stored, kStoredRows, h, 2);
          if (h % 4 == 0 && walk.rows > 2 && d_at(head, h) == walk.rows) add_vote(s.stored, kStoredRows, h, 4);
          if (h % 4 == 0 && !r.param.shape.absolute && walk.first_ref > 0x10 && d_at(head, h) == walk.first_ref) {
            add_vote(s.stored, kStoredData, h, 4);
          }
        }
      }
      if (!r.param.shape.absolute && !r.param.shape.behind &&
          walk.first_ref == r.param.shape.rows_at + std::uint64_t{walk.rows} * r.param.shape.stride) {
        add_vote(s.stored, kStoredData, kNoPlace, 0);
      }
      bool voted = false;
      for (auto& k : s.param_shapes) {
        if (k.what == r.param.shape) {
          ++k.votes;
          voted = true;
        }
      }
      if (!voted && s.param_shapes.size() < 16) s.param_shapes.push_back({r.param.shape, 1});
      vote_path(s, r.path);
      ++list.tables;
      list.table_at.push_back(u.slot);
      add_row(s, u.list, u.slot, r.path.steps, kTable, walk.rows, walk.step,
              r.param.rows != 0 ? 1u : 0u, walk.first_id, walk.last_id, type);
      if (keep) {
        ids_kept += walk.ids.size();
        const std::uint64_t rows_from = r.param.shape.absolute ? walk.first_ref : r.block + walk.first_ref;
        param_kept.push_back({u.list, u.slot, rows_from, walk.step, std::move(walk.ids)});
      }
      if (s.samples.size() < kMaxSamples && walk.rows >= 64) {
        SampleOf sample;
        sample.list = u.list;
        sample.slot = u.slot;
        sample.block = r.block;
        // The header as far as the row references (in the block), or the first row, begin; behind a pointer the
        // header is short.
        std::uint64_t end = r.param.shape.behind ? 0x30 : std::min<std::uint64_t>(0x80, r.param.shape.rows_at);
        if (r.param.shape.absolute) {
          if (walk.lowest_ref > r.block && walk.lowest_ref - r.block < end) end = walk.lowest_ref - r.block;
        } else {
          end = std::min(end, walk.first_ref);
        }
        sample.header = static_cast<std::uint32_t>(end) & ~7u;
        sample.rows = r.param.rows_at;
        sample.rows_bytes = 4 * r.param.shape.stride;
        sample.way = r.way;
        sample.way_bytes = way_bytes(r.path);
        s.samples.push_back(sample);
      }
      return true;
    }
    // Text.
    auto& list = s.lists[u.list];
    Resolved r;
    if (resolve(kText, u.at, r)) {
      vote_path(s, r.path);
      ++list.tables;
      list.last_table = std::max(list.last_table, u.sub ? u.group - 1 : u.slot);
      add_row(s, u.list, u.slot, u.group, kTable, r.text.groups, r.text.strings, r.text.present, r.text.first_id,
              r.text.last_id, r.text.units);
      if (s.samples.size() < kMaxSamples && r.text_sample.header != 0) {
        SampleOf sample = r.text_sample;
        sample.list = u.list;
        sample.slot = u.slot;
        sample.group = u.group;
        sample.way = r.way;
        sample.way_bytes = way_bytes(r.path);
        s.samples.push_back(sample);
      }
      r.text_kept.list = u.list;
      r.text_kept.slot = u.slot;
      r.text_kept.group = u.group;
      if (text_kept.size() < kMaxTextKept) text_kept.push_back(std::move(r.text_kept));
      return true;
    }
    if (cut) return false;
    if (!u.sub) {
      // One more list behind this entry: the tables by groups. Looked at only where the entry is no table.
      const auto is = list_at(u.at);
      if (!is) return false;
      if (*is) {
        list.level = 2;
        add_row(s, u.list, u.slot, 0, kListRow, 0, 0, 0, 0, 0, 0);
        Unit sub{uList, kText, u.at};
        sub.list = u.list;
        sub.slot = u.slot;
        sub.sub = true;
        units.push_back(sub);
        return true;
      }
    }
    ++list.failed;
    add_row(s, u.list, u.slot, u.group, r.text.state == kUnreadable ? kUnreadable : kFailed, 0, 0, 0, 0, 0, 0);
    return true;
  }

  // Params, where the store's own object holds few tables: the objects behind its words, each looked at as the
  // store was.
  bool unit_region(const Unit& u) {
    StoreState& s = st[kParams];
    if (u.at == 0) {
      if (s.lists.empty() || s.lists[0].tables >= 4) return true;
      std::uint32_t n = 0;
      for (std::size_t at = 0; at + 8 <= s.object.size() && n < kMaxRegions; at += 8) {
        const std::uint64_t p = q_at(s.object, at);
        if (!heap_like(p) || p == s.at) continue;
        Unit region{uRegion, kParams, p};
        region.slot = static_cast<std::uint32_t>(at);
        units.push_back(region);
        ++n;
      }
      return true;
    }
    if (s.lists.size() >= kMaxLists) return true;
    std::vector<std::byte> object(kRegionSpan);
    std::size_t got = 0;
    while (got < kRegionSpan) {
      const std::size_t n = copy_most(u.at + got, std::span<std::byte>(object.data() + got, 0x400), 0x40);
      if (cut) return false;
      got += n;
      if (n < 0x400) break;
    }
    if (got == 0) return true;
    StoreState::ListNow now;
    now.behind = u.slot;
    s.lists.push_back(now);
    const auto list = static_cast<std::uint32_t>(s.lists.size() - 1);
    for (std::size_t at = 0; at + 8 <= got; at += 8) {
      const std::uint64_t p = q_at(std::span<const std::byte>(object.data(), got), at);
      if (!heap_like(p) || p == s.at || p == u.at) continue;
      Unit e{uEntry, kParams, p};
      e.list = list;
      e.slot = static_cast<std::uint32_t>(at);
      units.push_back(e);
    }
    return true;
  }

  // One sample: bytes copied, the tape's rule against text applied, then told as numbers of four bytes with the
  // runs the rule took out (each a place, a length and a kind).
  bool sample(StoreState& s, std::uint32_t what, std::uint32_t list, std::uint32_t slot, std::uint64_t at,
              std::uint32_t bytes) {
    bytes &= ~7u;
    if (bytes == 0 || s.told.samples.size() >= kMaxSampleRows) return true;
    std::vector<std::byte> raw(bytes);
    if (!copy(at, raw)) return !cut;
    return sample_of(s, what, list, slot, raw);
  }
  bool sample_of(StoreState& s, std::uint32_t what, std::uint32_t list, std::uint32_t slot, std::vector<std::byte>& raw) {
    std::vector<TapeSeek::Run> runs;
    (void)TapeSeek::scrub(raw, {}, runs, &accounts);
    TablesSample told;
    told.what = what;
    told.list = list;
    told.slot = slot;
    for (std::size_t i = 0; i + 4 <= raw.size(); i += 4) told.words.push_back(d_at(raw, i));
    for (const TapeSeek::Run& r : runs) {
      told.runs.push_back(r.offset);
      told.runs.push_back(r.length);
      told.runs.push_back(r.kind);
    }
    s.told.samples.push_back(std::move(told));
    return true;
  }

  // What an object's words are, with no value of them: 0 nothing, 1 a pointer into the game's image, 2 another
  // address, 3 a number below 65,536, 4 anything else.
  void classes_of(StoreState& s, std::uint32_t depth, std::uint32_t slot, std::span<const std::byte> bytes) {
    if (s.told.samples.size() >= kMaxSampleRows) return;
    TablesSample told;
    told.what = kSampleClasses;
    told.list = depth;
    told.slot = slot;
    for (std::size_t at = 0; at + 8 <= bytes.size(); at += 8) {
      const std::uint64_t v = q_at(bytes, at);
      told.words.push_back(v == 0 ? 0u : in_image(v) ? 1u : address_like(v) ? 2u : v < 0x10000 ? 3u : 4u);
    }
    s.told.samples.push_back(std::move(told));
  }

  // Where no table was found in a store: what stands behind its first pointers, three steps deep, by values of the
  // first bytes alone (0x30: before any row or string could begin) and by the words' classes.
  bool describe(StoreState& s, std::uint64_t at, std::uint32_t depth, std::uint32_t slot) {
    std::array<std::byte, 0x100> raw{};
    const std::size_t got = copy_most(at, raw, 0x40);
    if (cut) return false;
    if (got == 0) return true;
    const std::span<const std::byte> bytes(raw.data(), got);
    classes_of(s, depth, slot, bytes);
    if (got >= 0x30) {
      std::vector<std::byte> first(raw.begin(), raw.begin() + 0x30);
      (void)sample_of(s, kSampleValues, depth, slot, first);
    }
    if (depth >= 3) return true;
    std::uint32_t n = 0;
    for (std::size_t w = 0; w + 8 <= got && n < (depth == 1 ? 4u : 2u); w += 8) {
      const std::uint64_t p = q_at(bytes, w);
      if (!heap_like(p) || p == at) continue;
      ++n;
      if (!describe(s, p, depth + 1, static_cast<std::uint32_t>(w))) return false;
    }
    return true;
  }

  // The samples, when everything else of the pass is done.
  bool unit_samples(const Unit& u) {
    StoreState& s = st[u.store];
    s.told.samples.clear();
    if (!s.told.there) return true;
    {
      std::vector<std::byte> first(s.object.begin(), s.object.begin() + std::min<std::size_t>(0x80, s.object.size()));
      (void)sample_of(s, kSampleStore, 0, 0, first);
    }
    std::uint32_t tables = 0;
    for (const auto& l : s.lists) tables += l.tables;
    if (tables == 0) {
      std::uint32_t n = 0;
      for (std::size_t at = 0; at + 8 <= s.object.size() && n < 8; at += 8) {
        const std::uint64_t p = q_at(s.object, at);
        if (!heap_like(p) || p == s.at) continue;
        ++n;
        if (!describe(s, p, 1, static_cast<std::uint32_t>(at))) return false;
      }
      return true;
    }
    for (const SampleOf& of : s.samples) {
      if (!sample(s, kSampleHeader, of.list, of.slot, of.block, of.header)) return false;
      if (!sample(s, kSampleRows, of.list, of.slot, of.rows, of.rows_bytes)) return false;
      for (std::size_t i = 0; i < of.way.size(); ++i) {
        if (of.way[i] == 0) continue;
        if (!sample(s, kSampleWay + static_cast<std::uint32_t>(i), of.list, of.slot, of.way[i], of.way_bytes[i])) {
          return false;
        }
      }
    }
    return true;
  }

  void begin_pass() {
    for (StoreState& s : st) {
      rows_before[&s - st.data()] = std::move(s.told.rows);
      s = StoreState{};
    }
    units.clear();
    text_kept.clear();
    param_kept.clear();
    name_tables.clear();
    sheets.clear();
    name_answers.clear();
    sheets_by = bars_answered = kinds_answered = 0;
    taken = Taken{};
    ids_kept = 0;
    pass_copies = 0;
    units.push_back({uStore, kText});
    units.push_back({uStore, kParams});
    pass_running = true;
  }

  // The kept table of the text's entry `slot`. (In a list of lists the entry within is the one meant, of the first list
  // that has it.)
  [[nodiscard]] const TextKept* text_at(std::uint32_t slot) const {
    const auto it = std::find_if(text_kept.begin(), text_kept.end(), [&](const TextKept& t) {
      return (t.group == 0 ? t.slot : t.group - 1) == slot && !t.groups.empty();
    });
    return it == text_kept.end() ? nullptr : &*it;
  }
  void tell_ranges(std::vector<std::uint32_t>& into, std::uint32_t& more) const {
    for (const std::uint32_t slot : o.ranges) {
      const TextKept* const t = text_at(slot);
      if (t == nullptr) continue;
      for (const Group3& g : t->groups) {
        if (into.size() >= 3 * kMaxRangeRows) {
          ++more;
          continue;
        }
        into.insert(into.end(), {slot, static_cast<std::uint32_t>(g.first), static_cast<std::uint32_t>(g.last)});
      }
    }
  }

  // The pass's end: the lists, the shapes and what the headers store are told; the look-ups asked for so far are
  // answered again from this pass's tables.
  void end_pass(std::uint64_t now_us) {
    std::uint32_t differ = 0;
    std::vector<std::uint32_t> ranges;
    std::uint32_t ranges_more = 0;
    tell_ranges(ranges, ranges_more);
    for (std::size_t k = 0; k < st.size(); ++k) {
      StoreState& s = st[k];
      TablesStore& t = s.told;
      t.lists.clear();
      t.counts.clear();
      t.tables = t.nulls = t.failed = 0;
      t.items = t.strings = t.present = 0;
      for (std::size_t i = 0; i < s.lists.size(); ++i) {
        auto& l = s.lists[i];
        if (k == kParams) {
          std::sort(l.table_at.begin(), l.table_at.end());
          l.entries = static_cast<std::uint32_t>(l.table_at.size());
          l.first_at = l.table_at.empty() ? 0 : l.table_at.front();
          std::uint32_t g = 0;
          for (std::size_t j = 1; j < l.table_at.size(); ++j) g = std::gcd(g, l.table_at[j] - l.table_at[j - 1]);
          l.stride = g;
        }
        for (const std::uint32_t v : {l.behind, l.first_at, l.stride, l.entries, l.level, l.tables, l.nulls, l.failed}) {
          t.lists.push_back(v);
        }
        t.tables += l.tables;
        t.nulls += l.nulls;
        t.failed += l.failed;
        if (l.tables == 0) continue;
        // The store's own numbers that may be the list's count: past the last table's place (text: the list's
        // last entries may be nothings, which the walk cannot tell from memory that follows it), or the tables or
        // the slots from the first to the last (params).
        const std::uint32_t slots = k == kParams && l.stride != 0 && !l.table_at.empty()
                                        ? (l.table_at.back() - l.table_at.front()) / l.stride + 1
                                        : 0;
        for (std::size_t at = 0; at + 4 <= s.object.size() && at < 0x400 && t.counts.size() < 3 * 16; at += 4) {
          const std::uint32_t v = d_at(s.object, at);
          if (address_like(q_at(s.object, at & ~std::size_t{7}))) continue;  // a half of an address is no count
          const bool fits = k == kText ? v > l.last_table && v <= kMaxEntries && v >= 4
                                       : v >= 4 && (v == l.tables || v == slots);
          if (fits) {
            t.counts.push_back(static_cast<std::uint32_t>(i));
            t.counts.push_back(static_cast<std::uint32_t>(at));
            t.counts.push_back(v);
          }
        }
      }
      for (std::size_t r = 0; r + kRowColumns <= t.rows.size(); r += kRowColumns) {
        if (t.rows[r + 3] != kTable) continue;
        t.items += t.rows[r + 4];
        if (k == kText) {
          t.strings += t.rows[r + 5];
          t.present += t.rows[r + 6];
        }
      }
      t.shapes.clear();
      if (k == kText) {
        for (const auto& v : s.text_shapes) {
          for (const std::uint32_t n : {v.votes, v.what.count_at, v.what.rows_at, 0u, v.what.stride, v.what.order, 0u, 0u, 0u}) {
            t.shapes.push_back(n);
          }
        }
      } else {
        for (const auto& v : s.param_shapes) {
          for (const std::uint32_t n : {v.votes, kNoPlace, v.what.rows_at, v.what.behind ? 1u : 0u, v.what.stride, 0u,
                                        v.what.ref_at, v.what.ref_size, v.what.absolute ? 1u : 0u}) {
            t.shapes.push_back(n);
          }
        }
      }
      t.paths.clear();
      for (const auto& v : s.paths) {
        for (const std::uint32_t n : {v.votes, v.what.steps, v.what.a, v.what.b}) t.paths.push_back(n);
      }
      t.stored.clear();
      for (const auto& v : s.stored) {
        if (v[3] < 2) continue;  // one block's number alone says nothing
        for (const std::uint32_t n : v) t.stored.push_back(n);
      }
      t.searches = s.searches;
      t.shape_searches = s.shape_searches;
      if (!rows_before[k].empty() || found.passes != 0) {
        const auto& a = rows_before[k];
        const auto& b = t.rows;
        if (a.size() != b.size()) {
          differ += static_cast<std::uint32_t>((std::max(a.size(), b.size()) - std::min(a.size(), b.size())) / kRowColumns) + 1;
        }
        for (std::size_t r = 0; r + kRowColumns <= std::min(a.size(), b.size()); r += kRowColumns) {
          if (!std::equal(a.begin() + static_cast<std::ptrdiff_t>(r), a.begin() + static_cast<std::ptrdiff_t>(r + kRowColumns),
                          b.begin() + static_cast<std::ptrdiff_t>(r))) {
            ++differ;
          }
        }
      }
    }
    // The look-ups again, from this pass's tables.
    text_answered = param_answered = items_answered = 0;
    text_lookups.clear();
    item_lookups.clear();
    param_lookups.clear();
    if (!o.sheets.empty()) begin_columns();
    const std::lock_guard lock(mutex);
    found.text = st[kText].told;
    found.params = st[kParams].told;
    found.text_ranges = std::move(ranges);
    found.text_ranges_more = ranges_more;
    ++found.passes;
    found.pass_ms.push_back(static_cast<std::uint32_t>((now_us - began_us) / 1000));
    found.pass_copies.push_back(static_cast<std::uint32_t>(std::min<std::uint64_t>(pass_copies, 0xFFFF'FFFFu)));
    found.differ = differ;
    found.capped = pass_copies >= kPassCopies;
    found.ids_kept = static_cast<std::uint32_t>(std::min<std::uint64_t>(ids_kept, 0xFFFF'FFFFu));
    pass_running = false;
  }

  // ---- the sheets' search ----

  // The job's sheets and every text table's ids, as this pass found them. A param table's number is its place in the
  // list that holds most of them; a text table's, the entry within where the list is a list of lists.
  void begin_columns() {
    std::vector<SheetColumns::Text> texts;
    for (const TextKept& t : text_kept) {
      const std::uint32_t entry = t.group == 0 ? t.slot : t.group - 1;
      if (t.groups.empty() || text_at(entry) != &t) continue;
      SheetColumns::Text& text = texts.emplace_back();
      text.entry = entry;
      text.spans.reserve(t.groups.size());
      for (const Group3& g : t.groups) text.spans.push_back({g.first, g.last});
    }
    const auto& lists = st[kParams].lists;
    const auto most = std::max_element(lists.begin(), lists.end(), [](const auto& x, const auto& y) { return x.tables < y.tables; });
    std::vector<SheetColumns::Sheet> sheets;
    for (const std::uint32_t number : o.sheets) {
      SheetColumns::Sheet& sheet = sheets.emplace_back();
      sheet.entry = number;
      if (most == lists.end()) continue;
      const std::uint32_t slot = most->first_at + number * most->stride;
      const auto it = std::find_if(param_kept.begin(), param_kept.end(), [&](const ParamKept& p) {
        return p.list == static_cast<std::uint32_t>(most - lists.begin()) && p.slot == slot;
      });
      if (it == param_kept.end()) continue;
      sheet.at = it->at;
      sheet.step = it->step;
      sheet.ids = it->ids;
    }
    columns.begin(std::move(sheets), std::move(texts));
    flags_away = 0;
  }
  // One step's share of it. True: something new to tell.
  bool columns_step() {
    using Read = SheetColumns::Read;
    const auto read = [this](std::uint64_t at, std::span<std::byte> into) {
      return copy(at, into) ? Read::Ok : cut ? Read::Cut : Read::Refused;
    };
    const auto units = [this](std::uint32_t entry, std::int32_t id, std::uint32_t& out) {
      const TextKept* const t = text_at(entry);
      if (t == nullptr) return Read::Refused;
      const auto it = std::partition_point(t->groups.begin(), t->groups.end(), [&](const Group3& g) { return g.last < id; });
      if (it == t->groups.end() || it->first > id) return Read::Refused;
      std::array<std::byte, 8> raw{};
      const std::uint64_t place = static_cast<std::uint64_t>(it->index) + static_cast<std::uint64_t>(id - it->first);
      if (!copy(t->at + t->offsets_at + place * t->width, std::span<std::byte>(raw.data(), t->width))) {
        return cut ? Read::Cut : Read::Refused;
      }
      const std::uint64_t e = t->width == 8 ? q_at(raw, 0) : d_at(raw, 0);
      const std::uint32_t n = e == 0 ? 0xFFFF : units_at(t->string_at(e));
      if (cut) return Read::Cut;
      if (n != 0xFFFF) out = n;
      return Read::Ok;
    };
    SheetColumns::Ways ways{read, units, {}};
    if (o.flags) {
      ways.flags = [this](std::uint32_t group, std::span<std::byte, SheetColumns::kGroupBytes> states) {
        if (flags_asked == kFlagGroups) return Read::Cut;
        ++flags_asked;
        const int got = o.flags(*gt, group, states);
        // At the title there may be no flags to read, and they may never come: the rest of the search waits a while
        // for them, and then goes on as if there were no such group.
        if (got < 0) return ++flags_away > kFlagPatience ? Read::Refused : Read::Cut;
        flags_away = 0;
        return got > 0 ? Read::Ok : Read::Refused;
      };
    }
    flags_asked = 0;
    bool told = false;
    for (std::size_t n = 0; n < kSheetSteps && !cut && columns.step(ways); ++n) told = true;
    return told;
  }

  // One wanted text id: every table whose groups hold it, with the group and the string's length.
  bool answer_text(std::uint32_t id) {
    std::vector<std::uint32_t> rows;
    std::uint32_t hits = 0;
    for (const TextKept& t : text_kept) {
      const auto want = static_cast<std::int32_t>(id);
      const auto it = std::partition_point(t.groups.begin(), t.groups.end(), [&](const Group3& g) { return g.last < want; });
      if (it == t.groups.end() || it->first > want) continue;
      const std::uint64_t index = static_cast<std::uint64_t>(it->index) + static_cast<std::uint64_t>(want - it->first);
      std::array<std::byte, 8> raw{};
      std::uint32_t units = 0xFFFF;
      if (copy(t.at + t.offsets_at + index * t.width, std::span<std::byte>(raw.data(), t.width))) {
        const std::uint64_t e = t.width == 8 ? q_at(raw, 0) : d_at(raw, 0);
        units = e == 0 ? 0xFFFE : units_at(t.string_at(e));  // 0xFFFE: the id is in a group and has no string
      }
      if (cut) return false;
      ++hits;
      if (rows.size() < 6 * 8) {
        for (const std::uint32_t v : {id, t.list, t.slot, t.group, static_cast<std::uint32_t>(it - t.groups.begin()), units}) {
          rows.push_back(v);
        }
      }
    }
    if (hits == 0) rows = {id, kNoPlace, 0, 0, 0, 0};
    text_lookups.insert(text_lookups.end(), rows.begin(), rows.end());
    return true;
  }
  // One item: the first of its kind's tables in the job with a string for its name's number. False: cut.
  bool answer_item(std::uint32_t kind, std::uint32_t id) {
    const auto want = static_cast<std::int32_t>(id);
    std::uint32_t table = kNoPlace, units = 0xFFFF, marks = 0;
    for (const std::uint32_t entry : o.items[kind]) {
      const TextKept* const t = text_at(entry);
      if (t == nullptr) continue;
      const auto it = std::partition_point(t->groups.begin(), t->groups.end(), [&](const Group3& g) { return g.last < want; });
      if (it == t->groups.end() || it->first > want) continue;
      const std::uint64_t place = static_cast<std::uint64_t>(it->index) + static_cast<std::uint64_t>(want - it->first);
      std::array<std::byte, 8> raw{};
      if (!copy(t->at + t->offsets_at + place * t->width, std::span<std::byte>(raw.data(), t->width))) {
        if (cut) return false;
        continue;
      }
      const std::uint64_t e = t->width == 8 ? q_at(raw, 0) : d_at(raw, 0);
      if (e == 0) {
        units = 0xFFFE;
        continue;
      }
      table = entry;
      units = units_at(t->string_at(e), &marks);
      if (cut) return false;
      break;
    }
    item_lookups.insert(item_lookups.end(), {kind, id, table, units, marks});
    return true;
  }
  void answer_param(std::uint32_t id) {
    std::uint32_t hits = 0;
    for (const ParamKept& t : param_kept) {
      if (!std::binary_search(t.ids.begin(), t.ids.end(), id)) continue;
      ++hits;
      if (hits <= 16) {
        for (const std::uint32_t v : {id, t.list, t.slot}) param_lookups.push_back(v);
      }
    }
    if (hits == 0) {
      for (const std::uint32_t v : {id, kNoPlace, 0u}) param_lookups.push_back(v);
    }
  }

  // ---- names ----

  // The next of the job's tables of names: which of its ids have a string, from its offsets. False: cut.
  bool load_names() {
    if (name_tables.empty() || name_tables.back().done == name_tables.back().ids) {
      NameTable next;
      if (const TextKept* const t = text_at(o.names[name_tables.size()])) {
        next.kept = t;
        const Group3& last = t->groups.back();
        next.ids = std::min(static_cast<std::uint32_t>(last.index + (last.last - last.first) + 1), kMaxNameIds);
        next.there.assign(next.ids, 0);
      }
      name_tables.push_back(std::move(next));
    }
    NameTable& t = name_tables.back();
    while (t.done < t.ids) {
      const std::uint32_t width = t.kept->width;
      const std::uint32_t n = std::min(static_cast<std::uint32_t>(kChunk / width), t.ids - t.done);
      const std::span<std::byte> chunk(buf.data(), std::size_t{n} * width);
      if (!copy(t.kept->at + t.kept->offsets_at + std::uint64_t{t.done} * width, chunk)) {
        if (cut) return false;
        t.ids = t.done;  // it no longer reads: what was read of it stands
        break;
      }
      for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint64_t e = width == 8 ? q_at(chunk, std::size_t{i} * 8) : d_at(chunk, std::size_t{i} * 4);
        if (e == 0) continue;
        t.there[t.done + i] = 1;
        ++t.present;
      }
      t.done += n;
    }
    return true;
  }

  enum class Named : std::uint8_t { Yes, Empty, Missing };
  // The first of the job's tables that has a string for `id`: which, and where among its strings.
  Named name_of(std::int32_t id, std::uint32_t& which, std::uint32_t& index) const {
    Named out = Named::Missing;
    for (std::uint32_t k = 0; k < name_tables.size(); ++k) {
      const NameTable& t = name_tables[k];
      if (t.kept == nullptr) continue;
      const auto& groups = t.kept->groups;
      if (id < groups.front().first || id > groups.back().last) continue;
      const auto it = std::partition_point(groups.begin(), groups.end(), [&](const Group3& g) { return g.last < id; });
      if (it == groups.end() || it->first > id) continue;
      const std::uint32_t place = static_cast<std::uint32_t>(it->index + (id - it->first));
      if (place >= t.ids) continue;
      if (t.there[place] == 0) {
        out = Named::Empty;
        continue;
      }
      which = k;
      index = place;
      return Named::Yes;
    }
    return out;
  }

  // The sheets that hold the kinds near: looked for again whenever another kind has come. The one with the most of
  // them is among the first; a tie goes to the longer, as the sheet of all kinds is a long one.
  void choose_sheets() {
    sheets_by = param_wanted.size();
    std::vector<std::array<std::size_t, 3>> held;  // the kinds held, the rows, the row in param_kept
    std::size_t most = 0;
    for (std::size_t i = 0; i < param_kept.size(); ++i) {
      const ParamKept& t = param_kept[i];
      if (t.step < 4 || t.ids.size() < 3) continue;
      const bool twice = std::any_of(held.begin(), held.end(), [&](const auto& h) { return param_kept[h[2]].at == t.at; });
      if (twice) continue;  // the same rows by another list's word
      std::size_t n = 0;
      for (const std::uint32_t id : param_wanted) n += std::binary_search(t.ids.begin(), t.ids.end(), id) ? 1 : 0;
      for (Sheet& s : sheets) {
        if (param_kept[s.kept].at == t.at) s.kinds = static_cast<std::uint32_t>(n);
      }
      if (n == 0) continue;
      most = std::max(most, n);
      held.push_back({n, t.ids.size(), i});
    }
    std::sort(held.begin(), held.end(), [](const auto& x, const auto& y) {
      return x[0] != y[0] ? x[0] > y[0] : x[1] != y[1] ? x[1] > y[1] : x[2] < y[2];
    });
    for (std::size_t i = 0; i < held.size() && i < kSheetsAtOnce && sheets.size() < kMaxSheets; ++i) {
      if (held[i][0] * 4 < most * 3) break;
      const ParamKept& t = param_kept[held[i][2]];
      if (std::any_of(sheets.begin(), sheets.end(), [&](const Sheet& s) { return param_kept[s.kept].at == t.at; })) continue;
      Sheet s;
      s.kept = held[i][2];
      s.kinds = static_cast<std::uint32_t>(held[i][0]);
      s.fields.resize(std::min(t.step, kRowBytes) / 4);
      sheets.push_back(std::move(s));
    }
  }

  // One chunk of a sheet's rows, every field of each counted. False: cut.
  bool count_rows(Sheet& s) {
    const ParamKept& t = param_kept[s.kept];
    const std::uint32_t rows = static_cast<std::uint32_t>(t.ids.size());
    const std::uint32_t n = std::min(std::max(static_cast<std::uint32_t>(kChunk / t.step), 1u), rows - s.done);
    const std::span<std::byte> chunk(buf.data(), std::min<std::size_t>(std::size_t{n} * t.step, buf.size()));
    if (!copy(t.at + std::uint64_t{s.done} * t.step, chunk)) {
      if (cut) return false;
      s.failed = true;
      return true;
    }
    for (std::uint32_t r = 0; r < n; ++r) {
      for (std::size_t f = 0; f < s.fields.size(); ++f) {
        const auto v = static_cast<std::int32_t>(d_at(chunk, std::size_t{r} * t.step + f * 4));
        FieldCount& c = s.fields[f];
        if (v <= 0) {
          ++c.nothing;
          continue;
        }
        const std::uint32_t bit = (static_cast<std::uint32_t>(v) * 0x9E37'79B1u) >> 22;
        c.seen[bit / 64] |= std::uint64_t{1} << (bit % 64);
        std::uint32_t which = 0, index = 0;
        switch (name_of(v, which, index)) {
          case Named::Yes: ++c.named; ++c.by[which]; break;
          case Named::Empty: ++c.empty; break;
          case Named::Missing: ++c.missing; break;
        }
      }
    }
    s.done += n;
    return true;
  }
  static std::uint32_t different(const FieldCount& c) {
    std::uint32_t n = 0;
    for (const std::uint64_t w : c.seen) n += static_cast<std::uint32_t>(std::popcount(w));
    return n;
  }
  [[nodiscard]] bool read_whole(const Sheet& s) const { return s.failed || s.done >= param_kept[s.kept].ids.size(); }
  // The fields that name, best first: most different numbers, then most rows.
  void rank_fields(Sheet& s) const {
    s.best.clear();
    for (std::uint32_t f = 0; f < s.fields.size(); ++f) {
      const FieldCount& c = s.fields[f];
      if (c.named >= kLeastNamed && c.named >= c.empty + c.missing) s.best.push_back(f * 4);
    }
    std::stable_sort(s.best.begin(), s.best.end(), [&](std::uint32_t x, std::uint32_t y) {
      const FieldCount &a = s.fields[x / 4], &b = s.fields[y / 4];
      const std::uint32_t da = different(a), db = different(b);
      return da != db ? da > db : a.named > b.named;
    });
    if (s.best.size() > kMaxFieldsTold) s.best.resize(kMaxFieldsTold);
  }

  // The field that stands out among all the sheets read, if one does.
  [[nodiscard]] Taken take_field() const {
    std::uint32_t first = 0, first_named = 0, second = 0;
    Taken out;
    bool good = false;
    for (std::uint32_t k = 0; k < sheets.size(); ++k) {
      for (const std::uint32_t at : sheets[k].best) {
        const FieldCount& c = sheets[k].fields[at / 4];
        const std::uint32_t n = different(c);
        if (n > first || (n == first && c.named > first_named)) {
          second = first;
          first = n;
          first_named = c.named;
          out.sheet = k;
          out.at = at;
          good = n >= kLeastDifferent && c.named >= 3 * (c.empty + c.missing);
        } else {
          second = std::max(second, n);
        }
      }
    }
    if (!good) return Taken{};
    if (second * 2 > first) return Taken{kTooClose, 0, 0};
    out.verdict = kOneField;
    return out;
  }

  // One answer: the string `id` names, in the first of the job's tables that has one. False: cut.
  bool answer_name(std::uint32_t what, std::uint32_t kind, std::uint32_t sheet, std::uint32_t field, std::uint32_t id) {
    std::uint32_t which = kNoPlace, index = 0, units = 0xFFFF, marks = 0;
    if (static_cast<std::int32_t>(id) > 0 && name_of(static_cast<std::int32_t>(id), which, index) == Named::Yes) {
      const TextKept& t = *name_tables[which].kept;
      std::array<std::byte, 8> raw{};
      if (copy(t.at + t.offsets_at + std::uint64_t{index} * t.width, std::span<std::byte>(raw.data(), t.width))) {
        const std::uint64_t e = t.width == 8 ? q_at(raw, 0) : d_at(raw, 0);
        if (e != 0) units = units_at(t.string_at(e), &marks);
      }
      if (cut) return false;
    }
    if (name_answers.size() < kMaxNameAnswers * 8) {
      for (const std::uint32_t v : {what, kind, sheet, field, id, which, units, marks}) name_answers.push_back(v);
    }
    return true;
  }
  // A kind near, by its row's number in the field taken. False: cut.
  bool answer_kind(std::uint32_t kind) {
    const ParamKept& t = param_kept[sheets[taken.sheet].kept];
    const auto it = std::lower_bound(t.ids.begin(), t.ids.end(), kind);
    if (it == t.ids.end() || *it != kind) return true;
    std::array<std::byte, 4> raw{};
    if (!copy(t.at + static_cast<std::uint64_t>(it - t.ids.begin()) * t.step + taken.at, raw)) return !cut;
    return answer_name(kAKind, kind, taken.sheet, taken.at, d_at(raw, 0));
  }
  // The field taken, once no sheet is left to read; where it is another than before, the kinds are answered anew.
  void settle_field() {
    if (std::any_of(sheets.begin(), sheets.end(), [&](const Sheet& s) { return !read_whole(s); })) return;
    const Taken now = take_field();
    if (now == taken) return;
    taken = now;
    kinds_answered = 0;
    std::vector<std::uint32_t> bars;
    for (std::size_t i = 0; i + 8 <= name_answers.size(); i += 8) {
      if (name_answers[i] != kAKind) bars.insert(bars.end(), &name_answers[i], &name_answers[i] + 8);
    }
    name_answers = std::move(bars);
  }

  // One step's share of the names' search, once a pass has told its tables. True: something new to tell.
  bool names_step() {
    if (name_tables.size() < o.names.size() || name_tables.back().done < name_tables.back().ids) return load_names();
    if (sheets_by != param_wanted.size()) choose_sheets();
    bool told = false;
    for (std::size_t n = 0; n < kNameChunks; ++n) {
      const auto s = std::find_if(sheets.begin(), sheets.end(), [&](const Sheet& x) { return !read_whole(x); });
      if (s == sheets.end()) break;
      if (!count_rows(*s)) return told;
      told = true;
      if (read_whole(*s)) rank_fields(*s);
    }
    if (told) settle_field();
    std::size_t made = 0;
    while (taken.verdict == kOneField && kinds_answered < param_wanted.size() && made < 8) {
      if (!answer_kind(param_wanted[kinds_answered])) return told;
      ++kinds_answered;
      ++made;
      told = true;
    }
    while (bars_answered < bar_wanted.size() && made < 8) {
      const auto& [id, kind] = bar_wanted[bars_answered];
      if (!answer_name(kABar, kind, kNoPlace, kNoPlace, id)) return told;
      ++bars_answered;
      ++made;
      told = true;
    }
    return told;
  }
  [[nodiscard]] TablesNames names_told() const {
    TablesNames t;
    for (std::size_t k = 0; k < name_tables.size(); ++k) {
      const NameTable& n = name_tables[k];
      const bool is = n.kept != nullptr;
      for (const std::uint32_t v : {o.names[k], is ? 1u : 0u, n.ids, n.present,
                                    is ? static_cast<std::uint32_t>(n.kept->groups.front().first) : 0u,
                                    is ? static_cast<std::uint32_t>(n.kept->groups.back().last) : 0u}) {
        t.tables.push_back(v);
      }
    }
    for (std::uint32_t k = 0; k < sheets.size(); ++k) {
      const Sheet& s = sheets[k];
      const ParamKept& p = param_kept[s.kept];
      for (const std::uint32_t v : {p.list, p.slot, static_cast<std::uint32_t>(p.ids.size()), p.step, s.done, s.kinds}) {
        t.sheets.push_back(v);
      }
      if (!read_whole(s)) ++t.left;
      for (const std::uint32_t at : s.best) {
        const FieldCount& c = s.fields[at / 4];
        std::uint32_t first = kNoPlace, last = kNoPlace;
        for (std::uint32_t b = 0; b < c.by.size(); ++b) {
          if (c.by[b] == 0) continue;
          if (first == kNoPlace) first = b;
          last = b;
          for (const std::uint32_t v : {k, at, b, c.by[b]}) t.by.push_back(v);
        }
        for (const std::uint32_t v : {k, at, c.nothing, c.named, c.empty, c.missing, different(c), first, last}) {
          t.fields.push_back(v);
        }
      }
    }
    t.answers = name_answers;
    t.verdict = taken.verdict;
    t.sheet = taken.sheet;
    t.at = taken.at;
    if (taken.verdict == kOneField) t.left += static_cast<std::uint32_t>(param_wanted.size() - kinds_answered);
    t.bars_wanted = static_cast<std::uint32_t>(bar_wanted.size());
    t.left += static_cast<std::uint32_t>(bar_wanted.size() - bars_answered);
    return t;
  }
};

TablesSeek::TablesSeek(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {
  if (impl_->o.names.size() > kMaxNameTables) impl_->o.names.resize(kMaxNameTables);
  if (impl_->o.ranges.size() > kMaxNameTables) impl_->o.ranges.resize(kMaxNameTables);
  if (impl_->o.sheets.size() > kMaxNameTables) impl_->o.sheets.resize(kMaxNameTables);
  if (!impl_->o.names.empty()) impl_->found.names.emplace();
  if (!impl_->o.sheets.empty()) impl_->found.sheets.emplace();
}
TablesSeek::~TablesSeek() = default;

void TablesSeek::again() noexcept { impl_->again.fetch_add(1, std::memory_order_acq_rel); }

void TablesSeek::want_text(std::uint32_t id) {
  Impl& m = *impl_;
  if (id == 0 || id == 0xFFFF'FFFFu || m.text_wanted.size() >= kMaxWanted) return;
  if (std::find(m.text_wanted.begin(), m.text_wanted.end(), id) == m.text_wanted.end()) m.text_wanted.push_back(id);
}
void TablesSeek::want_param(std::uint32_t id) {
  Impl& m = *impl_;
  if (id == 0 || id == 0xFFFF'FFFFu || m.param_wanted.size() >= kMaxWanted) return;
  if (std::find(m.param_wanted.begin(), m.param_wanted.end(), id) == m.param_wanted.end()) m.param_wanted.push_back(id);
}
void TablesSeek::want_bar(std::uint32_t id, std::uint32_t kind) {
  Impl& m = *impl_;
  const std::array<std::uint32_t, 2> bar{id, kind};
  if (static_cast<std::int32_t>(id) <= 0 || m.bar_wanted.size() >= kMaxWanted) return;
  if (std::find(m.bar_wanted.begin(), m.bar_wanted.end(), bar) != m.bar_wanted.end()) return;
  m.bar_wanted.push_back(bar);
  want_text(id);  // and in every table of the store: great foes' names may lie in tables of their own
}

void TablesSeek::want_item(proto::ItemKind kind, std::uint32_t name_id) {
  Impl& m = *impl_;
  const std::array<std::uint32_t, 2> item{static_cast<std::uint32_t>(kind), name_id};
  if (static_cast<std::int32_t>(name_id) <= 0 || m.o.items[item[0]].empty() || m.items_wanted.size() >= kMaxItems) return;
  if (std::find(m.items_wanted.begin(), m.items_wanted.end(), item) == m.items_wanted.end()) m.items_wanted.push_back(item);
}

void TablesSeek::want_line(std::uint32_t id) {
  if (!impl_->o.sheets.empty()) impl_->columns.line(id);
}
void TablesSeek::want_place(std::uint32_t press, std::uint32_t map, std::array<float, 3> pos) {
  if (!impl_->o.sheets.empty()) impl_->columns.arrive(press, map, pos);
}

bool TablesSeek::busy() const noexcept {
  const Impl& m = *impl_;
  return m.pass_running || m.passes_begun < m.again.load(std::memory_order_acquire);
}

void TablesSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  m.gt = &gt;
  m.reader = &reader;
  m.step_copies = 0;
  m.cut = false;
  if (!m.pass_running && m.passes_begun < m.again.load(std::memory_order_acquire)) {
    ++m.passes_begun;
    m.begin_pass();
  }
  while (m.pass_running && m.step_copies < kStepCopies) {
    if (m.units.empty()) {
      m.end_pass(now_us);
      break;
    }
    const Impl::Unit u = m.units.front();
    bool done = true;
    const std::size_t queued = m.units.size();
    const bool first_of_step = m.step_copies == 0 && !reader.spent();
    switch (u.kind) {
      case Impl::uStore: done = m.unit_store(u); break;
      case Impl::uWords: done = m.unit_words(u); break;
      case Impl::uList: done = m.unit_list(u); break;
      case Impl::uEntry: done = m.unit_entry(u); break;
      case Impl::uRegion: done = m.unit_region(u); break;
      case Impl::uSamples: done = m.unit_samples(u); break;
      default: break;
    }
    if (!done) {
      // Cut: what the unit queued is taken back, and it is made again at the next step. Past the pass's own cap
      // the pass ends with what it has. A unit that was the step's first, with the whole of the step's share
      // before it, and was cut all the same will not fit a step: it is dropped and counted, and the walk goes on.
      m.units.resize(queued);
      ++m.cuts;
      if (first_of_step && m.pass_copies < kPassCopies) {
        ++m.dropped;
        m.units.pop_front();
        if (m.units.empty() && u.kind != Impl::uSamples) {
          m.units.push_back({Impl::uSamples, Impl::kText});
          m.units.push_back({Impl::uSamples, Impl::kParams});
        }
        break;
      }
      if (m.pass_copies >= kPassCopies) {
        m.units.clear();
        m.cut = false;
        m.end_pass(now_us);
      }
      break;
    }
    m.units.pop_front();
    // The samples last of all: once the walk has nothing left, one unit for each store.
    if (m.units.empty() && u.kind != Impl::uSamples) {
      m.units.push_back({Impl::uSamples, Impl::kText});
      m.units.push_back({Impl::uSamples, Impl::kParams});
    }
  }
  // The look-ups, a few a step, once a pass has told its tables.
  if (!m.pass_running && m.passes_begun != 0 && !m.cut) {
    bool told = false;
    for (std::uint32_t n = 0; n < 8 && m.text_answered < m.text_wanted.size(); ++n) {
      if (!m.answer_text(m.text_wanted[m.text_answered])) break;
      ++m.text_answered;
      told = true;
    }
    for (std::uint32_t n = 0; n < 64 && m.param_answered < m.param_wanted.size(); ++n) {
      m.answer_param(m.param_wanted[m.param_answered++]);
      told = true;
    }
    for (std::uint32_t n = 0; n < 8 && !m.cut && m.items_answered < m.items_wanted.size(); ++n) {
      const auto& [kind, id] = m.items_wanted[m.items_answered];
      if (!m.answer_item(kind, id)) break;
      ++m.items_answered;
      told = true;
    }
    if (told) {
      const std::lock_guard lock(m.mutex);
      m.found.item_lookups = m.item_lookups;
      m.found.text_lookups = m.text_lookups;
      m.found.param_lookups = m.param_lookups;
    }
    // The names' search, a share of it a step.
    if (!m.o.names.empty() && !m.cut && m.names_step()) {
      TablesNames names = m.names_told();
      const std::lock_guard lock(m.mutex);
      m.found.names = std::move(names);
    }
    // The sheets' search, likewise.
    if (!m.o.sheets.empty() && !m.cut && m.columns_step()) {
      TablesSheets sheets = m.columns.told();
      const std::lock_guard lock(m.mutex);
      m.found.sheets = std::move(sheets);
    }
  }
  const std::lock_guard lock(m.mutex);
  m.found.copies = m.copies;
  m.found.refused = m.refused;
  m.found.cuts = m.cuts;
  m.found.dropped = m.dropped;
  m.found.asked = m.again.load(std::memory_order_acquire);
  m.found.text_wanted = static_cast<std::uint32_t>(m.text_wanted.size());
  m.found.items_wanted = static_cast<std::uint32_t>(m.items_wanted.size());
  m.found.param_wanted = static_cast<std::uint32_t>(m.param_wanted.size());
}

TablesFound TablesSeek::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  return m.found;
}

}  // namespace en::gal::lodestar
