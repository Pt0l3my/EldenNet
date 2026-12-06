// The tape of the twenty-ninth read-only round (lodestar.hpp's TapeFound;
// lodestar_trial.hpp's TapeSeek and its format): looks about ten times a
// second, each target's text taken out, and the fields that changed written
// with their values. It sorts nothing and judges nothing: what it wrote is
// compared afterwards.
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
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

TapeSeek::Scrubbed TapeSeek::scrub(std::span<std::byte> bytes, std::span<const char16_t> name, std::vector<Run>& runs,
                                   Accounts* accounts) {
  Scrubbed done;
  runs.clear();
  const std::size_t size = bytes.size();
  // The passes below are made again until one whole round takes nothing out:
  // zeroing a stretch can leave a byte beside it that reads as text, or as the
  // account's prefix, with its new neighbours. So what is left holds no run by
  // any of these rules, which is what the tape's checker tests.
  for (int round = 0; round < 8; ++round) {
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
        runs.push_back({static_cast<std::uint16_t>(offset),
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
  std::sort(runs.begin(), runs.end(),
            [](const Run& a, const Run& b) { return a.offset != b.offset ? a.offset < b.offset : a.kind < b.kind; });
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
    std::vector<std::byte> prev;      // its bytes as last written, text taken out
    std::vector<std::uint8_t> count;  // by field: changes written (past kNoise: it is noise, and told)
    std::vector<std::uint8_t> heat;   // by field: up at a change, down at a look without
    std::vector<std::uint8_t> quiet;  // by field, once it is noise: looks on end without a change (kAtRest: told)
    std::vector<std::uint8_t> turns;  // by field: its stops and starts told
    std::vector<std::uint8_t> bad;    // by word: reads refused behind it
    std::vector<Run> runs;            // as last written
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
  std::vector<std::byte> cur;
  std::vector<Run> runs;
  std::array<char16_t, kMaxName> name{};
  std::size_t name_n = 0;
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
    cur.assign(kMaxSpan, std::byte{0});
    runs.reserve(kMaxRuns);
    for (std::uint32_t r = 0; r < o.roots.size(); ++r) {
      Root& root = o.roots[r];
      has_player = has_player || root.kind == kPlayer;
      root.span = std::clamp<std::uint32_t>(root.span & ~7u, kLeastSpan, kMaxSpan);
      root.part = std::min<std::uint32_t>(root.part, kMaxParts - 1);
      add(r, root.depth, root.span, kNone, 0);
    }
    f.looks_by.assign(kSpans, 0);
    f.roots = static_cast<std::uint32_t>(o.roots.size());
    f.targets = static_cast<std::uint32_t>(targets.size());
    // The head.
    Out h;
    const char magic[8] = {'E', 'N', 'T', 'A', 'P', 'E', 0, 1};
    h.raw(magic, 8);
    h.u32(kSchema);
    h.u32(static_cast<std::uint32_t>(8 + 4 + 4 + 8 + 8 + 4 + o.roots.size() * 32));
    h.u64(o.image_base);
    h.u64(o.image_size);
    h.u32(static_cast<std::uint32_t>(o.roots.size()));
    for (const Root& root : o.roots) {
      for (const std::uint32_t v :
           {root.kind, root.id, root.rva, root.part, root.offset, root.span, root.depth, root.share}) {
        h.u32(v);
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
    t.prev.assign(span, std::byte{0});
    t.count.assign(span / 4, 0);
    t.heat.assign(span / 4, 0);
    t.quiet.assign(span / 4, 0);
    t.turns.assign(span / 4, 0);
    if (depth != 0) t.bad.assign(span / 8, 0);
    if (!(parent == kNone && core(o.roots[root]))) ++members[ring(t)];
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
    if (reader.copy_into(gt, proto::Group::Session, address, into, 8).has_value()) {
      f.bytes_read += into.size();
      return true;
    }
    ++f.refused;
    return false;
  }

  // The name, read for this look: whether there is one to take out.
  bool read_name(const proto::GameThread& gt, GuardedReader& reader) {
    name_n = 0;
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

  void at_record(std::uint16_t k, std::uint64_t address, std::uint32_t got, std::uint16_t alias) {
    Target& t = targets[k];
    if (t.at == address && t.got == got && t.alias == alias) return;
    t.at = address;
    t.got = got;
    t.alias = alias;
    if (t.restless && t.moves > kNoise) return;  // even its address is noise by now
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
  }

  void visit(const proto::GameThread& gt, GuardedReader& reader, std::uint16_t k, std::uint64_t address) {
    targets[k].seen_look = tick;
    if (address == 0) {
      gone(k);
      return;
    }
    if (const auto other = read_at.find(address);
        other != read_at.end() && other->second != k && targets[other->second].at == address &&
        targets[other->second].got != 0) {
      if (targets[k].at != address) {
        std::fill(targets[k].prev.begin(), targets[k].prev.end(), std::byte{0});
        targets[k].runs.clear();
      }
      at_record(k, address, 0, other->second);
      return;
    }
    if (targets[k].off_until > tick) return;
    // Whether it is read at this look: always, or in its turn while the look's time lasts.
    if (Target& t = targets[k]; !always(t)) {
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
      if (read(gt, reader, address, std::span<std::byte>(cur).first(n))) {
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
      }
      at_record(k, address, 0, kNone);
      return;
    }
    if (read_at.size() >= kMaxTargets * 4) read_at.clear();
    read_at[address] = k;
    const std::span<std::byte> bytes = std::span<std::byte>(cur).first(got);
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
    const Scrubbed s = scrub(bytes, std::span<const char16_t>(name.data(), name_n), runs, &accounts);
    f.wide_runs += s.wide;
    f.narrow_runs += s.narrow;
    f.name_hits += s.name;
    f.account_hits += s.account;
    f.account_low_hits += s.account_low;
    if (accounts.n != 0 && f.account_look == 0) f.account_look = f.looks;
    f.accounts = static_cast<std::uint32_t>(accounts.n);
    {
      Target& t = targets[k];
      t.fails = 0;
      if (t.at != address) {
        ++t.moves;
        t.move_heat += kMoveUp;
        std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
        t.runs.clear();
        if (!t.restless && (t.moves > kRestless || t.move_heat >= kMoveHot)) {
          t.restless = true;
          ++f.restless;
          out.u8(kRestlessNow);
          out.u16(k);
        }
      } else if (t.move_heat != 0) {
        --t.move_heat;
      }
      at_record(k, address, got, kNone);
      t.raw_hash = hash;
      t.raw_epoch = epoch;
      ++t.wholes;
      if (t.restless) return;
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
      for (std::uint32_t field = 0; field < got / 4; ++field) {
        if (std::memcmp(bytes.data() + field * 4, t.prev.data() + field * 4, 4) == 0) {
          rests(t, field);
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
          continue;
        }
        if (n == 0) {
          out.u8(kChanges);
          out.u16(k);
          out.u16(0);
        }
        out.u16(field);
        out.raw(bytes.data() + field * 4, 4);
        ++n;
        ++f.changes;
        t.heat[field] = static_cast<std::uint8_t>(std::min<std::uint32_t>(t.heat[field] + kHeatUp, 255));
        if (++t.count[field] >= kNoise || t.heat[field] >= kHot) {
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
  void rests(Target& t, std::uint32_t field) {
    if (t.heat[field] != 0) --t.heat[field];
    if (t.count[field] > kNoise && t.quiet[field] != kAtRest && ++t.quiet[field] >= kStill) {
      t.quiet[field] = kAtRest;
      --t.moving;
      turn(t, field, fresh_still);
    }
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
    for (std::uint32_t field = 0; field < got / 4; ++field) rests(t, field);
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
    for (Target& t : targets) {
      std::fill(t.prev.begin(), t.prev.end(), std::byte{0});
      t.runs.clear();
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
    marks_told = 0;
    if (near_told) tell_near();
    if (summons_told) tell_summons();
    f.looks = 0;
    f.looks_by.assign(kSpans, 0);
    f.account_look = 0;
    f.lean_look = 0;
    lean = false;
    f.first_again = true;
  }

  // The roots that are followed to the tape's end: the menus' and the leads', the stretch, the main player and its
  // first part. The others rest once three quarters of the tape are written (kLean), so that the tape lasts.
  [[nodiscard]] static bool core(const Root& root) { return root.kind == kStretch || root.share >= kCoreShare; }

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
    const std::uint32_t all = std::clamp<std::uint32_t>(kLookUs / std::max<std::uint32_t>(cost_us, 1), kLeastTurn, 0xFFFF);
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
        case kPlayer:
          at = player;
          break;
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
  for (std::size_t i = 0; same && i < n; ++i) {
    same = m.nears[i].handle == now_near[i].handle && m.nears[i].at == now_near[i].at &&
           m.nears[i].entity == now_near[i].entity && m.nears[i].param == now_near[i].param;
  }
  if (same) return;
  std::copy_n(now_near.begin(), n, m.nears.begin());
  m.near_n = n;
  m.near_told = true;
  m.tell_near();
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
  m.due_us = now_us + kEveryUs;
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
