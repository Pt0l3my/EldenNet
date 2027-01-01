// The tape of the twenty-ninth read-only round (lodestar.hpp's TapeFound;
// lodestar_trial.hpp's TapeSeek and its format): looks about ten times a
// second, each target's text taken out, and the fields that changed written
// with their values. It sorts nothing and judges nothing: what it wrote is
// compared afterwards.
#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cstring>
#include <limits>
#include <mutex>
#include <unordered_map>

#include "en/gal/lodestar_trial.hpp"

namespace en::gal::lodestar {

namespace {

std::uint64_t word64(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  std::memcpy(&v, bytes.data() + at, 8);
  return v;
}
std::uint16_t unit16(std::span<const std::byte> bytes, std::size_t at) {
  std::uint16_t v = 0;
  std::memcpy(&v, bytes.data() + at, 2);
  return v;
}
bool plausible(std::uint64_t at) { return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd; }

std::uint64_t slot_value(const ByteSource* image, std::uint32_t rva) {
  if (image == nullptr || rva == 0) return 0;
  std::array<std::byte, 8> raw{};
  if (!image->read(rva, raw)) return 0;
  const std::uint64_t at = word64(raw, 0);
  return plausible(at) ? at : 0;
}

// What counts as text, for taking it out. Wider than the talk's search on
// purpose: a number lost to this rule costs a field, a text kept would break
// the round's word.
bool wide_letter(std::uint16_t u) {
  return (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= 0xC0 && u <= 0x24F) || (u >= 0x370 && u <= 0x52F);
}
bool wide_other(std::uint16_t u) {
  return (u >= 0x20 && u <= 0x7E) || (u >= 0xA0 && u <= 0xBF) || (u >= 0x2010 && u <= 0x2027) ||
         (u >= 0x2030 && u <= 0x203A);
}
// The scripts that start a run of their own, four units or more: the far-eastern ranges, and Hebrew, Arabic,
// Devanagari and Thai with their presentation forms (Engine's addition, K36).
bool far_east(std::uint16_t u) {
  return (u >= 0x3000 && u <= 0x30FF) || (u >= 0x4E00 && u <= 0x9FFF) || (u >= 0xAC00 && u <= 0xD7A3) ||
         (u >= 0xFF00 && u <= 0xFFEF) || (u >= 0x0590 && u <= 0x06FF) || (u >= 0x0750 && u <= 0x077F) ||
         (u >= 0x0900 && u <= 0x097F) || (u >= 0x0E00 && u <= 0x0E7F) || (u >= 0xFB1D && u <= 0xFDFF) ||
         (u >= 0xFE70 && u <= 0xFEFF);
}
// A region's number (address >> 32) that reads as text: a unit the rule counts as text, or two bytes of ASCII
// that print. An address in such a region could be a string's last characters (Engine's K82).
bool text_unit(std::uint32_t u) {
  const auto unit = static_cast<std::uint16_t>(u);
  const std::uint32_t lo = u & 0xFF, hi = (u >> 8) & 0xFF;
  return wide_letter(unit) || wide_other(unit) || far_east(unit) ||
         (lo >= 0x20 && lo <= 0x7E && hi >= 0x20 && hi <= 0x7E);
}
// A run, once found, is taken out whole (fail closed on a script the rule does not know; K36): back to the unit
// after the zero before it and on to the zero that ends it. A path whose folder is named in another script goes
// with the part the rule knew.
void whole_wide(std::span<const std::byte> bytes, std::size_t& from, std::size_t& to) {
  while (from >= 2 && unit16(bytes, from - 2) != 0) from -= 2;
  while (to + 2 <= bytes.size() && unit16(bytes, to) != 0) to += 2;
}
void whole_narrow(std::span<const std::byte> bytes, std::size_t& from, std::size_t& to) {
  while (from > 0 && bytes[from - 1] != std::byte{0}) --from;
  while (to < bytes.size() && bytes[to] != std::byte{0}) ++to;
}
bool narrow_letter(std::uint8_t b) { return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'); }

void zero(std::span<std::byte> bytes, std::size_t from, std::size_t to) {
  std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(from), bytes.begin() + static_cast<std::ptrdiff_t>(to),
            std::byte{0});
}

struct Out {
  std::vector<std::byte> bytes;
  void u8(std::uint32_t v) { bytes.push_back(static_cast<std::byte>(v & 0xFF)); }
  void u16(std::uint32_t v) { raw(&v, 2); }
  void u32(std::uint32_t v) { raw(&v, 4); }
  void u64(std::uint64_t v) { raw(&v, 8); }
  void raw(const void* p, std::size_t n) {
    const auto* b = static_cast<const std::byte*>(p);
    bytes.insert(bytes.end(), b, b + n);
  }
};

constexpr std::uint16_t kNone = 0xFFFF;

}  // namespace

namespace {

// The rule's passes on bytes as they stand, made again until one whole round takes nothing out.
// `first_only`: the account id and the name alone, once.
void take_out(std::span<std::byte> bytes, std::span<const char16_t> name, std::vector<TapeSeek::Run>& runs,
              TapeSeek::Accounts* accounts, TapeSeek::Scrubbed& done, int rounds, bool first_only = false) {
  using Scrubbed = TapeSeek::Scrubbed;
  constexpr std::uint32_t kAccountPrefix = TapeSeek::kAccountPrefix, kLeastAccount = TapeSeek::kLeastAccount;
  constexpr std::size_t kMaxAccounts = TapeSeek::kMaxAccounts, kMaxRuns = TapeSeek::kMaxRuns,
                        kMaxName = TapeSeek::kMaxName;
  const std::size_t size = bytes.size();
  for (int round = 0; round < rounds; ++round) {
    const Scrubbed before = done;
    // The account id before anything else: eight bytes by the prefix of their
    // upper half, at any byte; then the lower halves learned so far, wherever
    // they stand alone.
    {
      const std::uint32_t prefix = kAccountPrefix;
      for (std::size_t i = 0; i + 4 <= size;) {
        if (std::memcmp(bytes.data() + i, &prefix, 4) != 0) {
          ++i;
          continue;
        }
        if (i >= 4 && i % 4 == 0 && accounts != nullptr) {
          std::uint32_t low = 0;
          std::memcpy(&low, bytes.data() + i - 4, 4);
          const auto end = accounts->low.begin() + static_cast<std::ptrdiff_t>(accounts->n);
          if (low >= kLeastAccount && std::find(accounts->low.begin(), end, low) == end && accounts->n < kMaxAccounts) {
            accounts->low[accounts->n++] = low;
          }
        }
        zero(bytes, i >= 4 ? i - 4 : 0, i + 4);
        ++done.account;
        i += 4;
      }
      for (std::size_t a = 0; accounts != nullptr && a < accounts->n; ++a) {
        for (std::size_t i = 0; i + 4 <= size;) {
          if (std::memcmp(bytes.data() + i, &accounts->low[a], 4) == 0) {
            zero(bytes, i, i + 4);
            ++done.account_low;
            i += 4;
          } else {
            ++i;
          }
        }
      }
    }
    const auto note = [&](std::size_t offset, std::size_t length, std::uint8_t kind) {
      if (runs.size() < kMaxRuns) {
        runs.push_back(TapeSeek::Run{static_cast<std::uint16_t>(offset),
                        static_cast<std::uint16_t>(std::min<std::size_t>(length, 0xFFFF)), kind});
      } else {
        ++done.more;
      }
    };
    // The name first, so that no run's length is the name's: as UTF-16 at any
    // byte, and, where it is all ASCII and three units or more, as bytes. A
    // name of one unit is taken out only where it stands alone between zeros.
    const std::size_t n = name.size();
    if (n >= 2) {
      const std::size_t len = n * 2;
      for (std::size_t i = 0; i + len <= size;) {
        if (std::memcmp(bytes.data() + i, name.data(), len) == 0) {
          zero(bytes, i, i + len);
          ++done.name;
          i += len;
        } else {
          ++i;
        }
      }
      if (n >= 3 && std::all_of(name.begin(), name.end(), [](char16_t c) { return c < 0x80; })) {
        std::array<std::byte, kMaxName> narrow{};
        const std::size_t m = std::min(n, narrow.size());
        for (std::size_t k = 0; k < m; ++k) narrow[k] = static_cast<std::byte>(name[k]);
        for (std::size_t i = 0; i + m <= size;) {
          if (std::memcmp(bytes.data() + i, narrow.data(), m) == 0) {
            zero(bytes, i, i + m);
            ++done.name;
            i += m;
          } else {
            ++i;
          }
        }
      }
    } else if (n == 1) {
      for (std::size_t i = 0; i + 2 <= size; i += 2) {
        if (unit16(bytes, i) != name[0]) continue;
        const bool before = i == 0 || unit16(bytes, i - 2) == 0;
        const bool after = i + 4 > size || unit16(bytes, i + 2) == 0;
        if (before && after) {
          zero(bytes, i, i + 2);
          ++done.name;
        }
      }
    }
    if (first_only) return;
    // UTF-16, at even bytes and then at odd ones: three units or more of text
    // with a letter among them.
    for (std::size_t phase = 0; phase < 2; ++phase) {
      for (std::size_t i = phase; i + 2 <= size;) {
        std::size_t j = i, letters = 0, digits = 0, most_digits = 0;
        for (; j + 2 <= size; j += 2) {
          const std::uint16_t u = unit16(bytes, j);
          const bool letter = wide_letter(u);
          if (!letter && !wide_other(u) && !(u == 0x0A && j != i)) break;
          letters += letter ? 1 : 0;
          digits = u >= '0' && u <= '9' ? digits + 1 : 0;
          most_digits = std::max(most_digits, digits);
        }
        if (((j - i) / 2 >= 3 && letters >= 1) || most_digits >= 8) {
          std::size_t from = i;
          whole_wide(bytes, from, j);
          zero(bytes, from, j);
          note(from, (j - from) / 2, 1);
          ++done.wide;
          i = j;
        } else {
          i += 2;
        }
      }
    }
    // ASCII: six bytes or more that print, three letters among them. Before the
    // far-eastern ranges, which two bytes of ASCII often fall in: in a game of
    // a Latin script a run that reads both ways is ASCII.
    for (std::size_t i = 0; i < size;) {
      std::size_t j = i, letters = 0, digits = 0, most_digits = 0;
      for (; j < size; ++j) {
        const auto b = std::to_integer<std::uint8_t>(bytes[j]);
        if (b < 0x20 || b > 0x7E) break;
        letters += narrow_letter(b) ? 1 : 0;
        digits = b >= '0' && b <= '9' ? digits + 1 : 0;
        most_digits = std::max(most_digits, digits);
      }
      if ((j - i >= 6 && letters >= 3) || most_digits >= 8) {
        std::size_t from = i;
        whole_narrow(bytes, from, j);
        zero(bytes, from, j);
        note(from, j - from, 0);
        ++done.narrow;
      }
      i = std::max(j, i + 1);
    }
    // UTF-16 of the far-eastern ranges, four units or more, at even bytes and
    // then at odd ones.
    for (std::size_t phase = 0; phase < 2; ++phase) {
      for (std::size_t i = phase; i + 2 <= size;) {
        std::size_t j = i;
        for (; j + 2 <= size && far_east(unit16(bytes, j)); j += 2) {
        }
        if ((j - i) / 2 >= 4) {
          std::size_t from = i;
          whole_wide(bytes, from, j);
          zero(bytes, from, j);
          note(from, (j - from) / 2, 2);
          ++done.wide;
          i = j;
        } else {
          i += 2;
        }
      }
    }
    if (done.wide == before.wide && done.narrow == before.narrow && done.name == before.name &&
        done.account == before.account && done.account_low == before.account_low) {
      break;
    }
  }
}

}  // namespace

TapeSeek::Scrubbed TapeSeek::scrub(std::span<std::byte> bytes, std::span<const char16_t> name, std::vector<Run>& runs,
                                   Accounts* accounts, Spare* spare) {
  Scrubbed done;
  runs.clear();
  const auto sorted = [&runs] {
    std::sort(runs.begin(), runs.end(),
              [](const Run& a, const Run& b) { return a.offset != b.offset ? a.offset < b.offset : a.kind < b.kind; });
  };
  // The passes are made again until one whole round takes nothing out:
  // zeroing a stretch can leave a byte beside it that reads as text, or as the
  // account's prefix, with its new neighbours. So what is left holds no run by
  // any of these rules, which is what the tape's checker tests.
  if (spare == nullptr) {
    take_out(bytes, name, runs, accounts, done, 8);
    sorted();
    return done;
  }
  // With something to spare (Engine's ruling K81). The name and the account id first, on the copy as read: no
  // field and no pointer is spared from those. Then the rule on a copy in which the named fields and the words
  // spared so far are zeros (so a run going out to its zeros stops at them, and they are no part of one); a word
  // that the rule took out and that is a pointer is spared, and the rule is made again from the same bytes, until a
  // try spares nothing new (kSpareTries at most: what a last try would still spare stays taken out).
  const std::size_t size = bytes.size();
  spare->words.clear();
  spare->waits = false;
  for (int again = 0; again < 4; ++again) {
    const Scrubbed before = done;
    take_out(bytes, name, runs, accounts, done, 1, true);
    if (done.name == before.name && done.account == before.account && done.account_low == before.account_low) break;
  }
  spare->base.assign(bytes.begin(), bytes.end());
  spare->state.assign(size / 8, 0);  // 1: spared; 2: asked, and no pointer; 4: of a named field
  for (const Keep& keep : spare->fields) {
    if (keep.size == 0 || keep.offset >= size) continue;
    const std::size_t to = std::min<std::size_t>(size, std::size_t{keep.offset} + keep.size);
    for (std::size_t w = keep.offset / 8; w * 8 < to && w < spare->state.size(); ++w) spare->state[w] |= 4;
  }
  const Scrubbed after_first = done;
  for (std::uint32_t attempt = 0;; ++attempt) {
    spare->work = spare->base;
    const std::span<std::byte> work(spare->work);
    for (const Keep& keep : spare->fields) {
      if (keep.size == 0 || keep.offset >= size) continue;
      zero(work, keep.offset, std::min<std::size_t>(size, std::size_t{keep.offset} + keep.size));
    }
    for (std::size_t w = 0; w < spare->state.size(); ++w) {
      if ((spare->state[w] & 1) != 0) zero(work, w * 8, w * 8 + 8);
    }
    done = after_first;
    runs.clear();
    take_out(work, name, runs, accounts, done, 8);
    bool more = false;
    for (std::size_t w = 0; attempt + 1 < kSpareTries && spare->pointer != nullptr && w < spare->state.size(); ++w) {
      if (spare->state[w] != 0) continue;
      const std::uint64_t value = word64(spare->base, w * 8);
      if (value == 0 || word64(work, w * 8) == value) continue;  // nothing there, or the rule left it alone
      if ((value >> 48) != 0 || value % 8 != 0) {
        spare->state[w] = 2;
        continue;
      }
      if (spare->pointer(spare->self, value)) {
        spare->state[w] = 1;
        more = true;
      } else {
        spare->state[w] = 2;
      }
    }
    if (!more) break;
  }
  // What is left: the rule's result, with the named fields and the spared words as the first passes left them.
  std::copy(spare->work.begin(), spare->work.end(), bytes.begin());
  for (const Keep& keep : spare->fields) {
    if (keep.size == 0 || keep.offset >= size) continue;
    const std::size_t to = std::min<std::size_t>(size, std::size_t{keep.offset} + keep.size);
    std::copy(spare->base.begin() + keep.offset, spare->base.begin() + static_cast<std::ptrdiff_t>(to),
              bytes.begin() + keep.offset);
  }
  for (std::size_t w = 0; w < spare->state.size(); ++w) {
    if ((spare->state[w] & 1) == 0) continue;
    std::copy(spare->base.begin() + static_cast<std::ptrdiff_t>(w * 8),
              spare->base.begin() + static_cast<std::ptrdiff_t>(w * 8 + 8),
              bytes.begin() + static_cast<std::ptrdiff_t>(w * 8));
    spare->words.push_back(static_cast<std::uint16_t>(w));
  }
  std::fill(spare->base.begin(), spare->base.end(), std::byte{0});
  std::fill(spare->work.begin(), spare->work.end(), std::byte{0});
  sorted();
  return done;
}

struct TapeSeek::Impl {
  struct Target {
    std::uint32_t root = 0;   // the root it stands behind (itself, for a root)
    std::uint32_t depth = 0;  // steps of pointers still followed behind it
    std::uint32_t span = 0;
    std::uint16_t parent = kNone, word = 0;
    std::uint64_t at = 0;  // as last written
    std::uint32_t got = 0;
    std::uint16_t alias = kNone;
    std::uint32_t moves = 0;  // its changes of address
    std::uint32_t move_heat = 0;
    std::uint32_t fails = 0;
    std::uint32_t off_until = 0;   // the look from which it is tried again
    std::uint32_t seen_look = 0;   // the look that visited it last (from 1)
    std::uint32_t asked_look = 0;  // the look in which a pointer led to it last
    std::uint64_t asked_at = 0;    // where that pointer led (0: none did at its parent's last whole visit)
    std::uint64_t raw_hash = 0;    // of its bytes as last read whole, before anything was taken out
    std::uint32_t raw_epoch = 0;   // the rule's state then (kNoEpoch: never read whole at this address)
    std::uint32_t calm = 0;        // looks on end passed over as unchanged, not yet taken from the fields' heat
    std::uint32_t moving = 0;      // its noise fields that are not at rest
    std::uint32_t wholes = 0;      // its whole visits
    std::uint32_t visits = 0;      // its readings
    std::uint32_t last_pass = kNoPass;  // the pass in which it was read last
    bool retry = false;            // a word of it holds an address that has no target yet
    bool restless = false;
    // Its own buffers, one after the other in `slab`, a guard word before each and after the last (Engine's K81).
    std::vector<std::byte> slab;
    std::span<std::byte> prev;      // its bytes as last written, text taken out
    std::span<std::uint8_t> count;  // by field: changes written (past kNoise: it is noise, and told)
    std::span<std::uint8_t> heat;   // by field: up at a change, down at a look without
    std::span<std::uint8_t> quiet;  // by field, once it is noise: looks on end without a change (kAtRest: told)
    std::span<std::uint8_t> turns;  // by field: its stops and starts told
    std::span<std::uint8_t> bad;    // by word: reads refused behind it
    std::vector<Run> runs;            // as last written
    std::vector<std::uint16_t> spared;  // the words spared as pointers, as last written
    std::uint64_t told_at = 0;          // its address and length as the tape's last record of them said: the pages
    std::uint32_t told_got = 0;         //   it holds, for the rule and for the checker alike
    std::vector<std::uint16_t> kids;
    bool late = false;  // made from the later share: what stands behind it is later too
  };

  Options o;
  std::vector<Target> targets;                                // the roots first
  std::vector<std::uint32_t> made;                            // by root: targets made behind it
  std::vector<std::uint32_t> made_late;                       // by root: those made from the later share
  std::uint32_t epoch = 1;                                    // steps when the name or the accounts change
  // The pace. A reading costs what the caller's clock says the last looks cost (`took`); a look reads the targets
  // that are read at every look, and of the others, in turn, as many as kLookUs pays for. A pass is over when
  // every target whose turn it was has been read; then the next begins.
  // Two turns: what stands behind a core root (ring 0), and the other roots with what stands behind them (ring 1).
  std::array<std::uint32_t, 2> pass_no{};   // the pass each ring is in
  std::array<std::uint32_t, 2> allowed{};   // this look: the readings in turn each ring may make
  std::array<std::uint32_t, 2> used{};      //   and has made
  std::array<std::uint32_t, 2> waiting{};   //   and its targets whose turn it was and that were not read
  std::array<std::uint32_t, 2> members{};   // the targets of each ring that are read in turn
  std::uint32_t cost_us = kReadUs;          // a reading, by the last looks
  std::uint32_t tick = 0;                   // looks made, never begun again
  std::uint64_t made_us = 0;                // the first step: the tape's clock begins there
  std::uint64_t copies_at = 0;         // f.copies when this look began
  std::vector<std::uint16_t> read_list;  // this look: the targets read
  bool held_back = true;               // the first pass is not handed over before it is whole
  bool has_player = false;             // a root that is the main player's object, and whether it was read
  bool player_read = false;
  std::uint64_t name_hash = 0;
  bool lean = false;
  std::unordered_map<std::uint32_t, std::uint16_t> child_of;  // parent << 16 | word
  std::unordered_map<std::uint64_t, std::uint16_t> read_at;   // this look: address to target
  std::vector<std::pair<std::uint16_t, std::uint64_t>> queue;
  std::vector<std::byte> cur;  // a guard word, kMaxSpan bytes, a guard word
  std::vector<Run> runs;
  // The thirtieth round's.
  Spare spare;
  std::vector<std::vector<Keep>> keeps_of;                    // by root
  std::bitset<0x10000> arena;                                 // the regions (address >> 32) a target was read in
  std::vector<std::uint16_t> arenas;                          //   in the order they were learned
  struct Page {
    std::uint32_t tick = 0;
    bool reads = false;
  };
  std::unordered_map<std::uint64_t, Page> pages;              // by address >> 12: whether a reading there went well
  std::unordered_map<std::uint64_t, std::uint32_t> held;      // by address >> 12: the targets the tape's records hold there
  std::uint32_t probes_now = 0;                               // this look: readings made to ask about a word
  const proto::GameThread* now_gt = nullptr;                  // while a look is made
  GuardedReader* now_reader = nullptr;
  std::uint32_t always_now = 0, always_last = 0;              // readings made at every look: this look, the last
  struct Slot {
    std::uint64_t handle = 0, at = 0;
    std::array<std::uint64_t, kMaxParts> part{};
    std::uint64_t parts_of = 0;    // the character whose parts these are (0: none read)
    std::uint32_t parts_tick = 0;  //   and the look that read them
  };
  std::array<Slot, kSlots> slots{};                           // the near slots, then the character at hand's
  std::array<bool, kSlots> slot_parts{};                  // a root asks for a part of this slot's character
  std::array<char16_t, kMaxName> name{};
  std::size_t name_n = 0;
  std::uint64_t name_place = 0;  // where the name's field stands, for this look
  Accounts accounts;
  std::vector<std::uint16_t> fresh_noise, fresh_still, fresh_stirs;
  std::array<std::atomic<std::uint64_t>, kSpans> mark_us{};
  std::atomic<std::uint32_t> marks{0};
  std::uint32_t marks_told = 0;
  std::uint64_t due_us = 0;
  bool done = false;
  std::array<Near, kMaxNear> nears{};
  std::size_t near_n = 0;
  bool near_told = false;
  Summons summons_last;
  bool summons_told = false;
  // A compared root: what it read at the beginning of this span, and at the beginning of the one before.
  struct Base {
    std::vector<std::byte> bytes;
    std::uint64_t at = 0;
    bool set = false;
  };
  struct Compared {
    std::uint32_t root = 0;
    std::uint32_t span = kNoPass;
    Base now, before;
  };
  std::vector<Compared> compared;
  Out out;      // the stepping thread's: records since its last hand-over
  TapeFound f;  // the stepping thread's
  mutable std::mutex mutex;
  std::vector<std::byte> pending;  // for the writer
  TapeFound told;

  explicit Impl(Options options) : o(std::move(options)) {
    if (o.roots.size() > kMaxRoots) o.roots.resize(kMaxRoots);
    o.name_units = std::min<std::uint32_t>(o.name_units, kMaxName - 1);
    targets.reserve(kMaxTargets);
    made.assign(o.roots.size(), 0);
    made_late.assign(o.roots.size(), 0);
    child_of.reserve(kMaxTargets * 2);
    read_at.reserve(kMaxTargets * 2);
    queue.reserve(kMaxTargets);
    read_list.reserve(kMaxTargets);
    cur.assign(kMaxSpan + 16, std::byte{0});
    std::memcpy(cur.data(), &kGuard, 8);
    std::memcpy(cur.data() + 8 + kMaxSpan, &kGuard, 8);
    runs.reserve(kMaxRuns);
    keeps_of.assign(o.roots.size(), {});
    for (std::uint32_t r = 0; r < o.roots.size(); ++r) {
      Root& root = o.roots[r];
      has_player = has_player || root.kind == kPlayer;
      root.span = std::clamp<std::uint32_t>(root.span & ~7u, kLeastSpan, kMaxSpan);
      if (root.kind == kNearOne || root.kind == kNearPart) {
        root.part = std::min<std::uint32_t>(root.part, kSlots - 1);
        root.offset = std::min<std::uint32_t>(root.offset, kMaxParts - 1);
        slot_parts[root.part] = slot_parts[root.part] || root.kind == kNearPart;
      } else {
        root.part = std::min<std::uint32_t>(root.part, kMaxParts - 1);
      }
      add(r, root.depth, root.span, kNone, 0);
    }
    for (const Keep& keep : o.keep) {
      if (keep.root >= o.roots.size() || keep.size == 0 || keep.offset >= o.roots[keep.root].span) continue;
      keeps_of[keep.root].push_back(keep);
      ++f.kept_fields;
    }
    for (const std::uint32_t r : o.compare) {
      Compared one;
      one.root = std::min<std::uint32_t>(r, static_cast<std::uint32_t>(std::max<std::size_t>(o.roots.size(), 1) - 1));
      const std::size_t room = o.roots.empty() ? 0 : o.roots[one.root].span;
      one.now.bytes.assign(room, std::byte{0});
      one.before.bytes.assign(room, std::byte{0});
      compared.push_back(std::move(one));
    }
    if (o.roots.empty()) compared.clear();
    f.moved.assign(compared.size(), 0);
    pages.reserve(1u << 12);
    f.looks_by.assign(kSpans, 0);
    f.roots = static_cast<std::uint32_t>(o.roots.size());
    f.targets = static_cast<std::uint32_t>(targets.size());
    // The head.
    Out h;
    const char magic[8] = {'E', 'N', 'T', 'A', 'P', 'E', 0, 1};
    h.raw(magic, 8);
    h.u32(kSchema);
    h.u32(static_cast<std::uint32_t>(8 + 4 + 4 + 8 + 8 + 4 + o.roots.size() * 36));
    h.u64(o.image_base);
    h.u64(o.image_size);
    h.u32(static_cast<std::uint32_t>(o.roots.size()));
    for (const Root& root : o.roots) {
      for (const std::uint32_t v :
           {root.kind, root.id, root.rva, root.part, root.offset, root.span, root.depth, root.share, root.hot}) {
        h.u32(v);
      }
    }
    // The named fields, straight after the head: they hold for the whole tape, whatever begins again.
    for (const std::vector<Keep>& keeps : keeps_of) {
      for (const Keep& keep : keeps) {
        h.u8(kKeep);
        h.u16(keep.root);
        h.u16(keep.offset);
        h.u16(keep.size);
      }
    }
    pending = std::move(h.bytes);
    f.tape_bytes = pending.size();
    told = f;
  }

  std::uint16_t add(std::uint32_t root, std::uint32_t depth, std::uint32_t span, std::uint16_t parent,
                    std::uint16_t word) {
    Target t;
    t.root = root;
    t.depth = depth;
    t.span = span;
    t.parent = parent;
    t.word = word;
    // One piece of memory for its buffers, a guard word before each and after the last.
    const std::size_t fields = (std::size_t{span} / 4 + 7) & ~std::size_t{7};
    const std::size_t words = depth != 0 ? (std::size_t{span} / 8 + 7) & ~std::size_t{7} : 0;
    t.slab.assign(8 + span + 8 + 4 * (fields + 8) + (words != 0 ? words + 8 : 0), std::byte{0});
    std::size_t at = 0;
    const auto guard = [&] {
      std::memcpy(t.slab.data() + at, &kGuard, 8);
      at += 8;
    };
    const auto bytes8 = [&](std::size_t room, std::size_t used) {
      // SAFETY: a piece of our own slab seen as bytes; the slab was made as large as its pieces.
      const std::span<std::uint8_t> part(reinterpret_cast<std::uint8_t*>(t.slab.data() + at), used);
      at += room;
      guard();
      return part;
    };
    guard();
    t.prev = std::span<std::byte>(t.slab.data() + at, span);
    at += span;
    guard();
    t.count = bytes8(fields, span / 4);
    t.heat = bytes8(fields, span / 4);
    t.quiet = bytes8(fields, span / 4);
    t.turns = bytes8(fields, span / 4);
    if (words != 0) t.bad = bytes8(words, span / 8);
    if (!(parent == kNone && core(o.roots[root])) && o.roots[root].hot != kHotAlways) ++members[ring(t)];
    targets.push_back(std::move(t));
    return static_cast<std::uint16_t>(targets.size() - 1);
  }

  [[nodiscard]] std::uint32_t span_now() const { return std::min(marks.load(std::memory_order_acquire), kSpans - 1); }
  [[nodiscard]] std::uint32_t ms(std::uint64_t at_us) const {
    return at_us > made_us ? static_cast<std::uint32_t>((at_us - made_us) / 1000) : 0;
  }
  [[nodiscard]] bool active() const { return !done && span_now() >= o.first_span; }

  bool read(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t address, std::span<std::byte> into) {
    if (!plausible(address)) return false;
    ++f.copies;
    const std::uint64_t began = clock();
    const bool copied = reader.copy_into(gt, proto::Group::Session, address, into, 8).has_value();
    f.copy_us += clock() - began;
    if (copied) {
      f.bytes_read += into.size();
      return true;
    }
    ++f.refused;
    return false;
  }
  [[nodiscard]] std::uint64_t clock() const { return o.clock != nullptr ? o.clock(o.clock_self) : 0; }
  [[nodiscard]] std::span<std::byte> buf() { return std::span<std::byte>(cur).subspan(8, kMaxSpan); }

  // The pages a target holds by the tape's records (its last address record): what the checker knows too.
  void hold(Target& t, std::uint64_t address, std::uint32_t got) {
    const auto each = [&](std::uint64_t at, std::uint32_t n, bool add) {
      if (at == 0 || n == 0) return;
      for (std::uint64_t page = at >> 12; page <= (at + n - 1) >> 12; ++page) {
        if (add) {
          ++held[page];
        } else if (const auto it = held.find(page); it != held.end() && --it->second == 0) {
          held.erase(it);
        }
      }
    };
    each(t.told_at, t.told_got, false);
    t.told_at = address;
    t.told_got = got;
    each(address, got, true);
  }
  // A region the tape has read a target in, and the pages that reading went through.
  void learn(std::uint64_t address, std::uint32_t got) {
    const std::uint64_t region = address >> 32;
    if (region < arena.size() && !arena.test(region)) {
      arena.set(region);
      arenas.push_back(static_cast<std::uint16_t>(region));
      ++f.arenas;
      out.u8(kArena);
      out.u16(static_cast<std::uint32_t>(region));
      ++epoch;  // the rule's state: what was taken out before may be spared now
    }
    if (pages.size() >= (1u << 16)) pages.clear();
    for (std::uint64_t page = address >> 12; page <= (address + got - 1) >> 12; ++page) pages[page] = {tick, true};
  }
  // Whether a word that the rule would take out is a pointer (Engine's ruling K81; the caller has seen to its
  // upper 16 bits and its alignment): in the image, where the tape's reading of the image reads there; or in a
  // region the tape knows, where a reading of 8 bytes there goes well (remembered by page for kPageLooks looks).
  [[nodiscard]] bool pointer(std::uint64_t value) {
    if (value >= o.image_base && value - o.image_base < o.image_size) {
      std::array<std::byte, 8> raw{};
      return o.image != nullptr && value - o.image_base + 8 <= o.image_size &&
             o.image->read(static_cast<std::uint32_t>(value - o.image_base), raw);
    }
    if ((value >> 32) >= arena.size() || !arena.test(value >> 32) || !plausible(value)) return false;
    // A region whose number reads as text (Engine's K82): only where the tape holds a target on that page.
    if (text_unit(static_cast<std::uint32_t>(value >> 32))) {
      const bool on_held = held.contains(value >> 12);
      f.spared_by_page += on_held ? 1 : 0;
      if (!on_held) spare.waits = true;  // the tape may hold a target there by the copy's next reading
      return on_held;
    }
    if (const auto known = pages.find(value >> 12); known != pages.end() && tick - known->second.tick < kPageLooks) {
      return known->second.reads;
    }
    if (now_gt == nullptr || now_reader == nullptr || now_reader->spent() || probes_now >= kSpareProbes) {
      spare.waits = true;
      return false;
    }
    ++probes_now;
    ++f.spare_probes;
    std::array<std::byte, 8> raw{};
    const bool reads = read(*now_gt, *now_reader, value, raw);
    if (!reads && now_reader->spent()) {
      spare.waits = true;
      return false;
    }
    pages[value >> 12] = {tick, reads};
    return reads;
  }
  static bool pointer_of(void* self, std::uint64_t value) { return static_cast<Impl*>(self)->pointer(value); }

  // The guard words round the tape's own buffers (the copy's, and each target's): how many there are and how many
  // do not hold their value. The lists that grow (the records, the queue) have no end to guard.
  void test_guards() {
    std::uint64_t words = 0;
    std::uint32_t broken = 0;
    const auto test = [&](const std::byte* at) {
      std::uint64_t v = 0;
      std::memcpy(&v, at, 8);
      ++words;
      broken += v != kGuard ? 1 : 0;
    };
    test(cur.data());
    test(cur.data() + 8 + kMaxSpan);
    for (const Target& t : targets) {
      std::size_t at = 0;
      const std::size_t fields = (std::size_t{t.span} / 4 + 7) & ~std::size_t{7};
      const std::size_t words_room = t.bad.empty() ? 0 : (std::size_t{t.span} / 8 + 7) & ~std::size_t{7};
      test(t.slab.data());
      at = 8 + t.span;
      test(t.slab.data() + at);
      at += 8;
      for (int i = 0; i < 4; ++i) {
        at += fields;
        test(t.slab.data() + at);
        at += 8;
      }
      if (words_room != 0) test(t.slab.data() + at + words_room);
    }
    f.guard_words = words;
    f.guards_broken = std::max(f.guards_broken, broken);
    ++f.guard_tests;
  }

  // The name, read for this look: whether there is one to take out.
  bool read_name(const proto::GameThread& gt, GuardedReader& reader) {
    name_n = 0;
    name_place = 0;
    const std::uint64_t save = slot_value(o.image, o.save_slot);
    if (save == 0 || o.name_units == 0) return false;
    std::array<std::byte, 8> raw{};
    if (!read(gt, reader, save + o.sheet_word, raw)) return false;
    const std::uint64_t sheet = word64(raw, 0);
    if (!plausible(sheet)) return false;
    // The name's field may stand at any even byte: read from the word before
    // it.
    const std::uint64_t at = sheet + o.name_at;
    const std::uint64_t from = at & ~std::uint64_t{7};
    std::array<std::byte, (kMaxName + 8) * 2> bytes{};
    const std::size_t lead = static_cast<std::size_t>(at - from);
    const std::size_t want = ((lead + (std::size_t{o.name_units} + 1) * 2) + 7) & ~std::size_t{7};
    if (want > bytes.size() || !read(gt, reader, from, std::span<std::byte>(bytes).first(want))) return false;
    for (std::size_t i = 0; i <= o.name_units; ++i) {
      const std::uint16_t u = unit16(bytes, lead + i * 2);
      if (u == 0) {
        name_n = i;
        name_place = at;
        std::fill(bytes.begin(), bytes.end(), std::byte{0});
        return i >= 1;
      }
      if (i == o.name_units || u < 0x20 || u == 0x7F || (u >= 0xD800 && u <= 0xDFFF)) break;
      name[i] = static_cast<char16_t>(u);
    }
    std::fill(bytes.begin(), bytes.end(), std::byte{0});
    name.fill(0);
    return false;
  }

  // The name's field cut out of a copy by its place, whichever way led to the copy (Engine's K315, b): the whole
  // field and not the name's length alone, so that nothing of an earlier, longer name stands behind its end. What
  // reads after the field is left. The rule against the name by its value works on the rest, as before.
  void cut_name(std::uint64_t address, std::span<std::byte> bytes) {
    const std::uint64_t end = name_place + std::uint64_t{o.name_units} * 2;
    if (name_place == 0 || end <= address || name_place >= address + bytes.size()) return;
    const std::size_t from = name_place <= address ? 0 : static_cast<std::size_t>(name_place - address);
    const std::size_t to = static_cast<std::size_t>(std::min<std::uint64_t>(end - address, bytes.size()));
    const auto field = bytes.subspan(from, to - from);
    if (std::any_of(field.begin(), field.end(), [](std::byte b) { return b != std::byte{0}; })) ++f.name_hits;
    std::fill(field.begin(), field.end(), std::byte{0});
    ++f.name_cuts;
  }

  void at_record(std::uint16_t k, std::uint64_t address, std::uint32_t got, std::uint16_t alias) {
    Target& t = targets[k];
    if (t.at == address && t.got == got && t.alias == alias) return;
    t.at = address;
    t.got = got;
    t.alias = alias;
    if (t.restless && t.moves > kNoise) return;  // even its address is noise by now
    hold(t, address, got);
    out.u8(kAt);
    out.u16(k);
    out.u64(address);
    out.u32(got);
    out.u16(alias);
  }

  void gone(std::uint16_t k) {
    Target& t = targets[k];
    if (t.at == 0 && t.got == 0) return;
    at_record(k, 0, 0, kNone);
    std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
    t.runs.clear();
    t.spared.clear();
  }

  // Whether one target's reading may stand for another's at the same address: only where it reads as much, follows
  // as far, and is read as often. (The thirty-first round: an older root of 0x800 read the character at hand first,
  // and the slot's own root of 8 KiB was its alias for as long as the prompt showed.)
  [[nodiscard]] bool stands_for(const Target& other, const Target& t) const {
    return other.span >= t.span && other.depth >= t.depth && (always(other) || !always(t));
  }

  void visit(const proto::GameThread& gt, GuardedReader& reader, std::uint16_t k, std::uint64_t address) {
    targets[k].seen_look = tick;
    if (address == 0) {
      gone(k);
      return;
    }
    if (const auto other = read_at.find(address);
        other != read_at.end() && other->second != k && targets[other->second].at == address &&
        targets[other->second].got != 0 && stands_for(targets[other->second], targets[k])) {
      if (targets[k].at != address) {
        std::fill(targets[k].prev.begin(), targets[k].prev.end(), std::byte{0});
        targets[k].runs.clear();
        targets[k].spared.clear();
      }
      at_record(k, address, 0, other->second);
      return;
    }
    if (targets[k].off_until > tick) return;
    // Whether it is read at this look: always, or in its turn while the look's time lasts.
    if (Target& t = targets[k]; always(t)) {
      ++always_now;
      ++f.always_readings;
    } else {
      const std::uint32_t r = ring(t);
      const bool due = t.last_pass != pass_no[r];
      if (!due || used[r] >= allowed[r]) {
        if (due) ++waiting[r];
        // What its pointers led to at its last reading is still asked for.
        for (const std::uint16_t kid : t.kids) {
          if (targets[kid].asked_at != 0) targets[kid].asked_look = tick;
          queue.emplace_back(kid, targets[kid].asked_at);
        }
        return;
      }
      ++used[r];
    }
    targets[k].last_pass = pass_no[ring(targets[k])];
    ++targets[k].visits;
    read_list.push_back(k);
    std::uint32_t got = 0;
    for (std::uint32_t n = targets[k].span; n >= kLeastSpan; n /= 2) {
      if (read(gt, reader, address, buf().first(n))) {
        got = n;
        break;
      }
      if (reader.spent()) return;  // the reader's share ran out: the look is cut here, and says so
    }
    if (got == 0) {
      Target& t = targets[k];
      if (++t.fails >= kPutOffAfter) {
        t.fails = 0;
        t.off_until = tick + kPutOffLooks;
      }
      if (t.at != address) {
        std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
        t.runs.clear();
        t.spared.clear();
      }
      at_record(k, address, 0, kNone);
      return;
    }
    if (read_at.size() >= kMaxTargets * 4) read_at.clear();
    read_at[address] = k;
    const std::span<std::byte> bytes = buf().first(got);
    if (o.spare_pointers) learn(address, got);
    // Bytes that are what they were at the last whole visit, under the same rule: nothing changed, so nothing is
    // taken out, compared or written. Only the hash of the copy is kept from look to look, never the copy.
    const std::uint64_t hash = hash_of(bytes);
    if (Target& t = targets[k]; t.at == address && t.got == got && t.alias == kNone && t.raw_hash == hash &&
                                t.raw_epoch == epoch && !(t.retry && t.visits % 4 == 0)) {
      ++f.skipped;
      t.fails = 0;
      if (t.move_heat != 0) --t.move_heat;
      if (t.restless) return;
      if (t.moving == 0) {
        ++t.calm;
      } else {
        unchanged(k, got);
      }
      for (const std::uint16_t kid : t.kids) {
        if (targets[kid].asked_at != 0) targets[kid].asked_look = tick;
        queue.emplace_back(kid, targets[kid].asked_at);
      }
      return;
    }
    // Where the target is, told before the rule runs (the thirty-first round; Engine's K115, 1b). The rule spares a
    // word that points into a page the tape's records hold a target on, and the checker reads the records in
    // order: the address record first, the spared words after. So the hold moves first here too: a word that
    // points into the page the target held BEFORE it moved is not spared on a hold the records have dropped.
    {
      Target& t = targets[k];
      t.fails = 0;
      if (t.at != address) {
        ++t.moves;
        t.move_heat += kMoveUp;
        std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
        t.runs.clear();
        t.spared.clear();
        // A near slot's character is another whenever the nearest change: that is no restlessness.
        const bool wanders = o.roots[t.root].kind == kNearOne || o.roots[t.root].kind == kNearPart;
        if (!t.restless && !wanders && (t.moves > kRestless || t.move_heat >= kMoveHot)) {
          t.restless = true;
          ++f.restless;
          out.u8(kRestlessNow);
          out.u16(k);
        }
      } else if (t.move_heat != 0) {
        --t.move_heat;
      }
      at_record(k, address, got, kNone);
    }
    const bool sparing = o.spare_pointers || (targets[k].parent == kNone && !keeps_of[targets[k].root].empty());
    if (sparing) {
      spare.fields = targets[k].parent == kNone ? std::span<const Keep>(keeps_of[targets[k].root])
                                                : std::span<const Keep>();
      spare.pointer = o.spare_pointers ? &Impl::pointer_of : nullptr;
      spare.self = this;
    }
    const std::uint64_t scrub_began = clock();
    cut_name(address, bytes);
    const Scrubbed s = scrub(bytes, std::span<const char16_t>(name.data(), name_n), runs, &accounts,
                             sparing ? &spare : nullptr);
    f.scrub_us += clock() - scrub_began;
    if (sparing) {
      f.spared_words += spare.words.size();
      f.spare_waits += spare.waits ? 1 : 0;
    }
    f.wide_runs += s.wide;
    f.narrow_runs += s.narrow;
    f.name_hits += s.name;
    f.account_hits += s.account;
    f.account_low_hits += s.account_low;
    if (accounts.n != 0 && f.account_look == 0) f.account_look = f.looks;
    f.accounts = static_cast<std::uint32_t>(accounts.n);
    {
      Target& t = targets[k];
      t.raw_hash = hash;
      // A word that could not be asked about in this look: the copy is taken up again at its next reading.
      t.raw_epoch = sparing && spare.waits ? kNoEpoch : epoch;
      ++t.wholes;
      if (t.restless) return;
      // The words spared as pointers are told after the fields' values, whenever the set or a spared word's
      // value changed: the checker tests each value as it stands then.
      bool spared_now = sparing && spare.words != t.spared;
      for (std::size_t i = 0; sparing && !spared_now && i < spare.words.size(); ++i) {
        const std::size_t at = std::size_t{spare.words[i]} * 8;
        spared_now = std::memcmp(bytes.data() + at, t.prev.data() + at, 8) != 0;
      }
      // The looks passed over as unchanged cool every field at once.
      if (t.calm != 0) {
        for (std::uint8_t& heat : t.heat) heat = heat > t.calm ? static_cast<std::uint8_t>(heat - t.calm) : 0;
        t.calm = 0;
      }
      // The fields that changed, with their values.
      const std::size_t count_at = out.bytes.size();
      std::uint32_t n = 0;
      fresh_noise.clear();
      fresh_still.clear();
      fresh_stirs.clear();
      // A field that is noise: where it stops changing (kStill looks on end without a change) and where it starts
      // again, by the look alone (Engine, 2026-12-06: a field that ticks only while a talk is open still shows when
      // the talk began and ended). kMaxTurns of them a field; the rest counted.
      // A target read at every look keeps its noise in sight (the thirtieth round: the camera's matrix and a
      // character's position change at nearly every look, and their values are what the round is for): a field
      // the layout names is never noise; any other is noise by its heat alone, and from then on its value is
      // written at every kSampleEvery-th look in which it changed, and once more when it comes to rest.
      const bool sampled = always(t);
      const auto put = [&](std::uint32_t field) {
        if (n == 0) {
          out.u8(kChanges);
          out.u16(k);
          out.u16(0);
        }
        out.u16(field);
        out.raw(bytes.data() + field * 4, 4);
        ++n;
      };
      for (std::uint32_t field = 0; field < got / 4; ++field) {
        if (std::memcmp(bytes.data() + field * 4, t.prev.data() + field * 4, 4) == 0) {
          if (rests(t, field) && sampled) {
            put(field);
            ++f.noise_rested;
          }
          continue;
        }
        std::memcpy(t.prev.data() + field * 4, bytes.data() + field * 4, 4);
        if (t.count[field] > kNoise) {
          ++f.changes_noise;
          if (t.quiet[field] == kAtRest) {
            ++t.moving;
            turn(t, field, fresh_stirs);
          }
          t.quiet[field] = 0;
          if (sampled && (tick + field) % kSampleEvery == 0) {
            put(field);
            ++f.noise_sampled;
          }
          continue;
        }
        put(field);
        ++f.changes;
        if (named(t, field)) continue;
        t.heat[field] = static_cast<std::uint8_t>(std::min<std::uint32_t>(t.heat[field] + kHeatUp, 255));
        if ((!sampled && ++t.count[field] >= kNoise) || t.heat[field] >= kHot) {
          t.count[field] = kNoise + 1;
          t.quiet[field] = 0;
          ++t.moving;
          ++f.noisy_fields;
          fresh_noise.push_back(static_cast<std::uint16_t>(field));
        }
      }
      if (n != 0) {
        const auto n16 = static_cast<std::uint16_t>(n);
        std::memcpy(out.bytes.data() + count_at + 3, &n16, 2);
        // The fields that are noise from here on: told once.
        for (const std::uint16_t field : fresh_noise) {
          out.u8(kNoisy);
          out.u16(k);
          out.u16(field);
        }
      }
      tell_turns(k);
      if (runs != t.runs) {
        t.runs = runs;
        out.u8(kRuns);
        out.u16(k);
        out.u16(static_cast<std::uint32_t>(runs.size()));
        for (const Run& r : runs) {
          out.u16(r.offset);
          out.u16(r.length);
          out.u8(r.kind);
        }
      }
      if (spared_now) {
        t.spared = spare.words;
        out.u8(kSpared);
        out.u16(k);
        out.u16(static_cast<std::uint32_t>(t.spared.size()));
        for (const std::uint16_t w : t.spared) out.u16(w);
      }
    }
    // What its pointers lead to. `cur` is done with before the first of them is
    // read: the queue holds addresses.
    if (targets[k].depth == 0) return;
    const std::uint32_t root = targets[k].root;
    const std::uint32_t depth = targets[k].depth - 1;
    const std::uint32_t wholes = targets[k].wholes;
    const std::uint32_t r = ring(targets[k]);
    // What a target's pointers lead to at its first whole reading shares the root's share; what a pointer leads to
    // later (an object made when a talk begins), and all that stands behind such a target, has a share of the same
    // size of its own, and kLateReserve targets that the first cannot take.
    const bool first = wholes == 1;
    const bool behind_late = targets[k].late;
    bool retry = false;
    for (std::uint32_t w = 0; w < got / 8; ++w) {
      const std::uint64_t to = word64(bytes, std::size_t{w} * 8);
      if (to == 0 || !plausible(to)) continue;
      if (to >= o.image_base && to < o.image_base + o.image_size) continue;  // the image's own: a table, a static
      if (to >= address && to < address + got) continue;                     // into itself
      const std::uint32_t key = (std::uint32_t{k} << 16) | w;
      std::uint16_t child = kNone;
      if (const auto known = child_of.find(key); known != child_of.end()) {
        child = known->second;
      } else {
        std::uint8_t& bad = targets[k].bad[w];
        if (bad == kNever) continue;
        if (first) bad |= kEarly;
        const bool late = behind_late || (bad & kEarly) == 0;
        const std::uint32_t refusals = bad & 0x7Fu;
        if (refusals >= kGivenUp) continue;
        if (refusals >= kPutOffAfter) {
          retry = true;
          if ((wholes + w) % 16 != 0) continue;
        }
        std::uint32_t& count = late ? made_late[root] : made[root];
        if (targets.size() >= (late ? kMaxTargets : kMaxTargets - kLateReserve) || count >= o.roots[root].share) {
          ++f.targets_more;
          // What the first share could not take does not wait for the later share: that is kept for what was not
          // there at first.
          if (!late) bad = kNever;
          continue;
        }
        // Made only once something reads there: a number that looks like an
        // address makes no target. The try is a reading, and waits for its turn like one.
        if (used[r] >= allowed[r]) {
          retry = true;
          ++waiting[r];
          continue;
        }
        ++used[r];
        std::array<std::byte, 8> probe{};
        if (!read(gt, reader, to, probe)) {
          if (reader.spent()) return;
          bad = static_cast<std::uint8_t>((bad & kEarly) | std::min<std::uint32_t>(refusals + 1u, kGivenUp));
          retry = retry || refusals + 1 < kGivenUp;
          continue;
        }
        bad &= kEarly;
        child = add(root, depth, kChildSpan, k, static_cast<std::uint16_t>(w));
        targets[child].late = late;
        targets[k].kids.push_back(child);
        child_of.emplace(key, child);
        ++count;
        if (late) ++f.targets_late;
        out.u8(kTarget);
        out.u16(child);
        out.u16(k);
        out.u16(w);
      }
      targets[child].asked_look = tick;
      targets[child].asked_at = to;
      queue.emplace_back(child, to);
    }
    targets[k].retry = retry;
    // Its targets that no pointer of it led to in this look are gone for now.
    for (const std::uint16_t kid : targets[k].kids) {
      if (targets[kid].asked_look != tick) {
        targets[kid].asked_at = 0;
        queue.emplace_back(kid, 0);
      }
    }
  }

  // A field that is noise: where it stops changing (kStill looks on end without a change) and where it starts
  // again, by the look alone (Engine, 2026-12-06: a field that ticks only while a talk is open still shows when
  // the talk began and ended). kMaxTurns of them a field; the rest counted.
  void turn(Target& t, std::uint32_t field, std::vector<std::uint16_t>& list) {
    if (t.turns[field] >= kMaxTurns) {
      ++f.noise_turns_more;
      return;
    }
    ++t.turns[field];
    ++f.noise_turns;
    list.push_back(static_cast<std::uint16_t>(field));
  }
  // A field that did not change at this look.
  // (True where a field that is noise came to rest with this look.)
  bool rests(Target& t, std::uint32_t field) {
    if (t.heat[field] != 0) --t.heat[field];
    if (t.count[field] > kNoise && t.quiet[field] != kAtRest && ++t.quiet[field] >= kStill) {
      t.quiet[field] = kAtRest;
      --t.moving;
      turn(t, field, fresh_still);
      return true;
    }
    return false;
  }
  // A field of a root that the layout names: never noise.
  [[nodiscard]] bool named(const Target& t, std::uint32_t field) const {
    if (t.parent != kNone) return false;
    for (const Keep& keep : keeps_of[t.root]) {
      if (field * 4 + 4 > keep.offset && field * 4 < keep.offset + keep.size) return true;
    }
    return false;
  }
  void tell_turns(std::uint16_t k) {
    for (const std::uint16_t field : fresh_still) {
      out.u8(kStillNow);
      out.u16(k);
      out.u16(field);
    }
    for (const std::uint16_t field : fresh_stirs) {
      out.u8(kStirs);
      out.u16(k);
      out.u16(field);
    }
    fresh_still.clear();
    fresh_stirs.clear();
  }
  // A target passed over as unchanged that still has noise fields in motion: each of its fields rests.
  void unchanged(std::uint16_t k, std::uint32_t got) {
    Target& t = targets[k];
    // A noise field of a target read at every look that comes to rest here: its value, as it has stood since its
    // last change (the copy is what it was, so `prev` holds it).
    const bool sampled = always(t);
    const std::size_t count_at = out.bytes.size();
    std::uint32_t n = 0;
    for (std::uint32_t field = 0; field < got / 4; ++field) {
      if (!rests(t, field) || !sampled) continue;
      if (n == 0) {
        out.u8(kChanges);
        out.u16(k);
        out.u16(0);
      }
      out.u16(field);
      out.raw(t.prev.data() + field * 4, 4);
      ++n;
      ++f.noise_rested;
    }
    if (n != 0) {
      const auto n16 = static_cast<std::uint16_t>(n);
      std::memcpy(out.bytes.data() + count_at + 3, &n16, 2);
    }
    tell_turns(k);
  }

  [[nodiscard]] static std::uint64_t hash_of(std::span<const std::byte> bytes) {
    std::uint64_t h = 0x9E37'79B9'7F4A'7C15ull ^ bytes.size();
    for (std::size_t i = 0; i + 8 <= bytes.size(); i += 8) {
      std::uint64_t w = 0;
      std::memcpy(&w, bytes.data() + i, 8);
      h = (h ^ w) * 0xFF51'AFD7'ED55'8CCDull;
      h ^= h >> 32;
    }
    return h;
  }

  void tell_near() {
    out.u8(kNear);
    out.u8(static_cast<std::uint32_t>(near_n));
    for (std::size_t i = 0; i < near_n; ++i) {
      out.u64(nears[i].handle);
      out.u64(nears[i].at);
      out.u32(nears[i].entity);
      out.u32(nears[i].param);
      out.raw(&nears[i].distance, 4);
      out.u8(nears[i].flags);
    }
  }
  // The near slots: the nearest characters by the list's distance. A distance the list does not give (negative) is
  // the nearest of all: the game leaves it out for the character at hand (the thirtieth round, where the NPC spoken
  // to had none and so no slot; WHY§1160), and the list's own order has those first. One that has a slot keeps it
  // while it is still told and among the kNearSlots + kNearFirst nearest; the kNearFirst nearest always have one; a
  // free slot takes the nearest that has none.
  static bool first(const Near& n) noexcept {
    return (n.flags & 4u) != 0 || ((n.flags & 16u) != 0 && far_of(n) < kNamedWithin);
  }
  // (One that the near list leaves out has no distance of the list's: a negative one of it is not told, never nearest.)
  static float far_of(const Near& n) noexcept {
    return (n.flags & 8u) != 0 && n.distance < 0.0f ? std::numeric_limits<float>::max() : n.distance;
  }
  void seat() {
    std::array<std::uint16_t, kMaxNear> order{};
    std::size_t n = 0;
    for (std::size_t i = 0; i < near_n; ++i) {
      if (nears[i].at != 0 && nears[i].handle != 0) order[n++] = static_cast<std::uint16_t>(i);
    }
    std::stable_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(n),
                     [&](std::uint16_t a, std::uint16_t b) {
                       const bool one = first(nears[a]), other = first(nears[b]);
                       return one != other ? one : far_of(nears[a]) < far_of(nears[b]);
                     });
    const std::size_t keep = std::min<std::size_t>(n, kNearSlots + kNearFirst);
    std::array<bool, kMaxNear> seated{};
    std::array<std::size_t, kNearSlots> rank{};  // by slot: its character's place among the nearest
    const auto take = [&](std::size_t s, std::size_t r) {
      slots[s] = {};
      slots[s].handle = nears[order[r]].handle;
      slots[s].at = nears[order[r]].at;
      rank[s] = r;
      seated[order[r]] = true;
      ++f.slot_changes;
    };
    for (std::size_t s = 0; s < kNearSlots; ++s) {
      Slot& slot = slots[s];
      bool stays = false;
      for (std::size_t r = 0; slot.handle != 0 && r < keep; ++r) {
        const Near& one = nears[order[r]];
        if (one.handle != slot.handle || seated[order[r]]) continue;
        slot.at = one.at;
        seated[order[r]] = true;
        rank[s] = r;
        stays = true;
        break;
      }
      if (!stays) slot = {};
    }
    // The kNearFirst nearest always have a slot (the one the tester talks to, the summoned beside the player):
    // where none is free, the slot whose character stands furthest gives way.
    for (std::size_t r = 0; r < std::min<std::size_t>(n, kNearFirst); ++r) {
      if (seated[order[r]]) continue;
      std::size_t to = kNearSlots;
      for (std::size_t s = 0; s < kNearSlots && to == kNearSlots; ++s) {
        if (slots[s].handle == 0) to = s;
      }
      if (to == kNearSlots) {
        to = 0;
        for (std::size_t s = 1; s < kNearSlots; ++s) {
          if (rank[s] > rank[to]) to = s;
        }
        seated[order[rank[to]]] = false;
      }
      take(to, r);
    }
    for (std::size_t s = 0; s < kNearSlots; ++s) {
      if (slots[s].handle != 0) continue;
      for (std::size_t r = 0; r < n; ++r) {
        if (seated[order[r]]) continue;
        take(s, r);
        break;
      }
    }
  }
  void tell_summons() {
    const Summons& now = summons_last;
    out.u8(kSummons);
    out.u8((now.list ? 1u : 0u) | (now.head ? 2u : 0u));
    out.u32(now.groups);
    out.u32(now.count);
    const std::uint32_t n = std::min<std::uint32_t>(now.listed, kMaxListed);
    out.u8(n);
    for (std::uint32_t i = 0; i < n; ++i) out.u64(now.handles[i]);
  }

  void tell_marks() {
    const std::uint32_t now = std::min(marks.load(std::memory_order_acquire), kSpans);
    for (; marks_told < now; ++marks_told) {
      out.u8(kMark);
      out.u32(ms(mark_us[marks_told].load(std::memory_order_acquire)));
      out.u8(marks_told + 1);
    }
  }

  void hand_over() {
    f.targets = static_cast<std::uint32_t>(targets.size());
    f.done = done;
    const std::lock_guard lock(mutex);
    if (!out.bytes.empty() && (!held_back || done)) {
      f.tape_bytes += out.bytes.size();
      pending.insert(pending.end(), out.bytes.begin(), out.bytes.end());
      out.bytes.clear();
    }
    told = f;
  }

  void end(std::uint64_t now_us, std::uint32_t why) {
    test_guards();
    tell_marks();
    out.u8(kEnd);
    out.u32(ms(now_us));
    out.u8(why);
    done = true;
    f.full = why == 1;
    hand_over();
  }

  // Read at every look: the core roots and the stretch themselves; and, from the span the round names, all that
  // stands behind the stretch (the summoned, while the tester is at the spirit's spot).
  [[nodiscard]] bool always(const Target& t) const {
    const Root& root = o.roots[t.root];
    if (((root.hot >> span_now()) & 1u) != 0) return true;
    if (t.parent == kNone) return core(root);
    return root.kind == kStretch && span_now() >= o.hot_span;
  }
  // The others in turn, in one of two rings: what stands behind a core root, and the rest.
  [[nodiscard]] std::uint32_t ring(const Target& t) const { return core(o.roots[t.root]) ? 0 : 1; }

  // The first passes met an account id. Nothing of them has left memory: what was written before the id's lower
  // half was known is dropped, and every target is told again from nothing as its turn comes, under the rule as it
  // now stands. The targets themselves, their shares and their turns stay.
  void restart() {
    out.bytes.clear();
    for (std::size_t k = o.roots.size(); k < targets.size(); ++k) {
      out.u8(kTarget);
      out.u16(static_cast<std::uint32_t>(k));
      out.u16(targets[k].parent);
      out.u16(targets[k].word);
    }
    for (const std::uint16_t region : arenas) {
      out.u8(kArena);
      out.u16(region);
    }
    for (Target& t : targets) {
      std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
      t.runs.clear();
      t.spared.clear();
      t.told_at = 0;
      t.told_got = 0;
      t.at = 0;
      t.got = 0;
      t.alias = kNone;
      t.raw_epoch = kNoEpoch;
      t.last_pass = kNoPass;  // every target's turn comes again, in the order it came
    }
    // What the dropped records had said of noise: the fields given up, those at rest, the restless targets.
    for (std::size_t k = 0; k < targets.size(); ++k) {
      const Target& t = targets[k];
      for (std::size_t field = 0; field < t.count.size(); ++field) {
        if (t.count[field] <= kNoise) continue;
        out.u8(kNoisy);
        out.u16(static_cast<std::uint32_t>(k));
        out.u16(static_cast<std::uint32_t>(field));
        if (t.quiet[field] == kAtRest) {
          out.u8(kStillNow);
          out.u16(static_cast<std::uint32_t>(k));
          out.u16(static_cast<std::uint32_t>(field));
        }
      }
      if (t.restless) {
        out.u8(kRestlessNow);
        out.u16(static_cast<std::uint32_t>(k));
      }
    }
    read_at.clear();
    held.clear();
    marks_told = 0;
    if (near_told) tell_near();
    if (summons_told) tell_summons();
    f.looks = 0;
    f.looks_by.assign(kSpans, 0);
    f.account_look = 0;
    f.lean_look = 0;
    lean = false;
    f.first_again = true;
    for (Compared& one : compared) one.span = kNoPass;
    f.moved.assign(compared.size(), 0);
  }

  // The compared roots after a look: each against what it read at its span's first look, and for a while against
  // the span before's. What is compared is what the tape holds of it: the text and the names are out already, and a
  // field that is noise by now says nothing of a step.
  [[nodiscard]] static bool differs(const Base& base, const Target& t) {
    if (!base.set) return false;
    if (base.at != t.at) return true;
    if (std::memcmp(base.bytes.data(), t.prev.data(), std::min(base.bytes.size(), t.prev.size())) == 0) return false;
    for (std::size_t field = 0; field * 4 + 4 <= std::min(base.bytes.size(), t.prev.size()); ++field) {
      if (t.count[field] <= kNoise && std::memcmp(base.bytes.data() + field * 4, t.prev.data() + field * 4, 4) != 0) {
        return true;
      }
    }
    return false;
  }
  void compare(std::uint64_t now_us) {
    const std::uint32_t span = span_now();
    for (std::size_t c = 0; c < compared.size(); ++c) {
      Compared& one = compared[c];
      const Target& t = targets[one.root];
      if (one.span != span) {
        std::swap(one.now, one.before);
        one.before.set = one.before.set && one.span != kNoPass && one.span + 1 == span;
        std::copy_n(t.prev.begin(), std::min(one.now.bytes.size(), t.prev.size()), one.now.bytes.begin());
        one.now.at = t.at;
        one.now.set = true;
        one.span = span;
        f.moved[c] &= ~(1u << span);
      } else if (differs(one.now, t)) {
        f.moved[c] |= 1u << span;
      } else {
        f.moved[c] &= ~(1u << span);
      }
      if (!one.before.set || span == 0) continue;
      const std::uint64_t mark = mark_us[span - 1].load(std::memory_order_acquire);
      if (now_us > mark && now_us - mark > std::uint64_t{o.late_ms[span - 1]} * 1000) {
        one.before.set = false;
      } else if (differs(one.before, t)) {
        f.moved[c] |= 1u << (span - 1);
      }
    }
  }

  // The roots that are followed to the tape's end: the menus' and the leads', the stretch, the main player and its
  // first part. The others rest once three quarters of the tape are written (kLean), so that the tape lasts.
  [[nodiscard]] static bool core(const Root& root) {
    return root.kind == kStretch || root.share >= kCoreShare || root.hot != 0;
  }

  void look(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
    tell_marks();
    if (!read_name(gt, reader)) {
      ++f.held;
      hand_over();
      return;
    }
    if (const std::uint64_t h = hash_of(std::as_bytes(std::span<const char16_t>(name))); h != name_hash) {
      name_hash = h;
      ++epoch;
    }
    pass(gt, reader, now_us);
    name.fill(0);
    name_n = 0;
    hand_over();
  }

  void pass(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
    const std::uint32_t span = span_now();
    ++f.looks;
    ++f.looks_by[span];
    out.u8(kLook);
    out.u32(ms(now_us));
    out.u8(span);
    if (!lean && f.tape_bytes + out.bytes.size() >= o.max_bytes / 4 * 3) {
      lean = true;
      f.lean_look = f.looks;
      out.u8(kLean);
    }
    const std::size_t accounts_at = accounts.n;
    copies_at = f.copies;
    ++tick;
    used = {};
    waiting = {};
    // The look's readings in turn, by what a reading cost: three quarters for the core ring and a quarter for the
    // rest, and what one ring cannot use (it has fewer targets, with some to spare for new ones) goes to the other.
    std::uint32_t all = std::clamp<std::uint32_t>(o.look_us / std::max<std::uint32_t>(cost_us, 1), kLeastTurn, 0xFFFF);
    // Where the round says so, the readings made at every look are paid from the look's time as well: what the
    // last look made of them is taken off, and the readings in turn keep kLeastRing.
    if (o.pay_always) all = std::max<std::uint32_t>(all > always_last ? all - always_last : 0, kLeastRing);
    always_now = 0;
    probes_now = 0;
    now_gt = &gt;
    now_reader = &reader;
    allowed = {all - all / 4, all / 4};
    for (const std::size_t r : {std::size_t{0}, std::size_t{1}}) {
      const std::uint32_t needs = members[r] + kLeastTurn;
      if (needs < allowed[r]) {
        allowed[1 - r] += allowed[r] - needs;
        allowed[r] = needs;
        break;
      }
    }
    read_list.clear();
    std::uint64_t player = 0;
    std::array<std::uint64_t, kMaxParts> part{};
    if (const std::uint64_t manager = slot_value(o.image, o.manager_slot); manager != 0) {
      std::array<std::byte, 8> raw{};
      if (read(gt, reader, manager + o.main_player_word, raw) && plausible(word64(raw, 0))) player = word64(raw, 0);
      if (player != 0 && o.parts_at != 0 && read(gt, reader, player + o.parts_at, raw) && plausible(word64(raw, 0))) {
        std::array<std::byte, kMaxParts * 8> holder{};
        if (read(gt, reader, word64(raw, 0), holder)) {
          for (std::size_t i = 0; i < kMaxParts; ++i) {
            const std::uint64_t at = word64(holder, i * 8);
            part[i] = plausible(at) ? at : 0;
          }
        }
      }
    }
    // The character at hand: where the static's pointer leads now; while it reads zero, the one it led to last.
    if (o.hand_rva != 0) {
      Slot& hand = slots[kHandSlot];
      std::array<std::byte, 8> raw{};
      const std::uint64_t holder = slot_value(o.image, o.hand_rva);
      if (holder != 0 && read(gt, reader, holder + (o.hand_offset & ~7u), raw)) {
        const std::uint64_t at = word64(raw, 0);
        if (plausible(at) && at != hand.at) {
          hand = {};
          hand.at = at;
          ++f.hand_changes;
        } else if (at == 0 && hand.at != 0) {
          ++f.hand_held;
        }
      }
    }
    // The near slots' characters' parts, where a root asks for one: the holder's words, as for the main player.
    // A character's parts stay where they are: the holder is read when the slot's character is another, and
    // again every kPartsEvery looks.
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
      Slot& one = slots[slot];
      if (!slot_parts[slot] || one.at == 0 || o.parts_at == 0) {
        one.part.fill(0);
        one.parts_of = 0;
        continue;
      }
      if (one.parts_of == one.at && tick - one.parts_tick < kPartsEvery) continue;
      one.part.fill(0);
      one.parts_of = 0;
      std::array<std::byte, 8> raw{};
      if (!read(gt, reader, one.at + o.parts_at, raw) || !plausible(word64(raw, 0))) {
        // The character at hand is kept on the word of a pointer read earlier: when its own memory is refused, it
        // is let go (the game has unmade it), and the slot waits for the pointer's next character.
        if (slot == kHandSlot) {
          one = {};
          ++f.hand_drops;
        }
        continue;
      }
      std::array<std::byte, kMaxParts * 8> holder{};
      if (!read(gt, reader, word64(raw, 0), holder)) continue;
      for (std::size_t i = 0; i < kMaxParts; ++i) {
        const std::uint64_t at = word64(holder, i * 8);
        one.part[i] = plausible(at) ? at : 0;
      }
      one.parts_of = one.at;
      one.parts_tick = tick;
    }
    read_at.clear();
    queue.clear();
    for (std::uint32_t r = 0; r < o.roots.size(); ++r) {
      const Root& root = o.roots[r];
      if (lean && !core(root)) continue;
      std::uint64_t at = 0;
      switch (root.kind) {
        case kStatic:
          at = slot_value(o.image, root.rva);
          break;
        case kStretch:
          at = slot_value(o.image, root.rva);
          at = at != 0 ? at + (root.offset & ~7u) : 0;
          break;
        case kBehind: {
          std::array<std::byte, 8> raw{};
          const std::uint64_t holder = slot_value(o.image, root.rva);
          if (holder != 0 && read(gt, reader, holder + (root.offset & ~7u), raw) && plausible(word64(raw, 0))) {
            at = word64(raw, 0);
          }
          break;
        }
        case kPlayer:
          at = player;
          break;
        case kNearOne:
          at = slots[root.part].at;
          break;
        case kNearPart:
          at = slots[root.part].part[root.offset];
          break;
        case kPartBehind: {
          std::array<std::byte, 8> raw{};
          const std::uint64_t holder = part[root.part];
          if (holder != 0 && read(gt, reader, holder + (root.offset & ~7u), raw) && plausible(word64(raw, 0))) {
            at = word64(raw, 0);
          }
          break;
        }
        default:
          at = part[root.part];
          break;
      }
      queue.emplace_back(static_cast<std::uint16_t>(r), at);
    }
    std::size_t i = 0;
    for (; i < queue.size() && !reader.spent(); ++i) {
      const auto [k, at] = queue[i];
      visit(gt, reader, k, at);
    }
    if (i < queue.size() || reader.spent()) ++f.cut;  // the reader's share ran out before the look's end
    always_last = always_now;
    now_gt = nullptr;
    now_reader = nullptr;
    if (tick % kGuardEvery == 0) test_guards();
    for (std::size_t r = 0; !player_read && r < o.roots.size(); ++r) {
      player_read = o.roots[r].kind == kPlayer && targets[r].got != 0;
    }
    // A new lower half of an account id: every copy is taken up again under the rule as it now stands; in the
    // first pass, of which nothing has been handed over yet, the tape begins again.
    if (accounts.n != accounts_at) {
      ++epoch;
      if (held_back) {
        restart();
        return;
      }
      ++f.accounts_late;
    }
    compare(now_us);
    // The targets read at this look, so that a reader of the tape knows when each was seen unchanged.
    out.u8(kRead);
    out.u16(static_cast<std::uint32_t>(read_list.size()));
    for (const std::uint16_t k : read_list) out.u16(k);
    f.readings += read_list.size();
    if (i >= queue.size()) {
      for (const std::size_t r : {std::size_t{0}, std::size_t{1}}) {
        if (waiting[r] == 0) ++pass_no[r];
      }
    }
    // The first pass of both rings is held in memory until it is whole: an account id met in it begins the tape
    // again. Where the round names a time (hold_us), the tape is held that long as well, and until the main
    // player's object has been read (an account id may stand in an object that the game makes a little after the
    // save is loaded); four times as long at most, and never more than kHeldBytes.
    if (pass_no[0] != 0 && pass_no[1] != 0) {
      const std::uint64_t held = now_us > made_us ? now_us - made_us : 0;
      if (o.hold_us == 0 || (held >= o.hold_us && (player_read || !has_player)) || held >= 4 * o.hold_us ||
          out.bytes.size() >= kHeldBytes) {
        held_back = false;
      }
    }
    f.passes = pass_no[0];
    f.passes_rest = pass_no[1];
  }
};

TapeSeek::TapeSeek(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
TapeSeek::~TapeSeek() = default;

void TapeSeek::mark(std::uint64_t now_us) noexcept {
  const std::uint32_t n = impl_->marks.load(std::memory_order_relaxed);
  if (n < kSpans) impl_->mark_us[n].store(now_us, std::memory_order_release);
  impl_->marks.store(n + 1, std::memory_order_release);
}

void TapeSeek::nearby(std::span<const Near> now_near) {
  Impl& m = *impl_;
  if (!m.active()) return;
  const std::size_t n = std::min(now_near.size(), m.nears.size());
  bool same = m.near_told && n == m.near_n;
  for (std::size_t i = 0; same && i < n; ++i) same = m.nears[i] == now_near[i];
  if (same) return;
  std::copy_n(now_near.begin(), n, m.nears.begin());
  m.near_n = n;
  m.near_told = true;
  m.tell_near();
  m.seat();
}

void TapeSeek::summons(const Summons& now) {
  Impl& m = *impl_;
  if (!m.active()) return;
  const Summons& last = m.summons_last;
  if (m.summons_told && last.list == now.list && last.head == now.head && last.groups == now.groups &&
      last.count == now.count && last.listed == now.listed && last.handles == now.handles) {
    return;
  }
  m.summons_last = now;
  m.summons_told = true;
  m.tell_summons();
}

bool TapeSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return m.active() && now_us >= m.due_us;
}

void TapeSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (!m.active()) return;
  m.due_us = now_us + m.o.every_us;
  const std::uint32_t marks = m.marks.load(std::memory_order_acquire);
  // The tape's clock begins at the first mark, or at its first step where that comes before any mark.
  if (m.made_us == 0) m.made_us = marks != 0 ? m.mark_us[0].load(std::memory_order_acquire) : now_us;
  if (marks >= m.o.last_span &&
      now_us > m.mark_us[std::min(m.o.last_span, kSpans) - 1].load(std::memory_order_acquire) + kAfterLastUs) {
    m.end(now_us, 0);
    return;
  }
  if (m.f.tape_bytes + m.out.bytes.size() >= m.o.max_bytes) {
    m.end(now_us, 1);
    return;
  }
  m.look(gt, reader, now_us);
}

void TapeSeek::took(std::uint64_t us) noexcept {
  Impl& m = *impl_;
  const auto us32 = static_cast<std::uint32_t>(std::min<std::uint64_t>(us, 0xFFFF'FFFF));
  m.f.look_us_total += us;
  m.f.look_us_most = std::max(m.f.look_us_most, us32);
  // What a reading cost in that look, the look's own work included: the next looks' pace.
  if (const std::uint64_t readings = m.f.copies - m.copies_at; readings >= 8) {
    const auto each = static_cast<std::uint32_t>(std::min<std::uint64_t>(us / readings, 1'000'000));
    m.cost_us = std::max<std::uint32_t>((m.cost_us * 3 + each) / 4, 1);
    m.f.read_us = m.cost_us;
  }
  if (!m.done) {
    m.out.u8(kTook);
    m.out.u32(us32);
  }
  m.hand_over();
}

TapeFound TapeSeek::found() const {
  const std::lock_guard lock(impl_->mutex);
  return impl_->told;
}

std::vector<std::byte> TapeSeek::drain() {
  const std::lock_guard lock(impl_->mutex);
  std::vector<std::byte> out;
  out.swap(impl_->pending);
  return out;
}

}  // namespace en::gal::lodestar
