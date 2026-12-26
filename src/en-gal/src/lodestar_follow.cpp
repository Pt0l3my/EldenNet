// The follow of the twenty-eighth read-only round (lodestar.hpp's FollowFound): looks twice a second through the
// talks, sorted by what the menus' first bytes read at the moment and by the tester's marks.
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstring>
#include <mutex>

namespace en::gal::lodestar {

namespace {

std::uint64_t word64(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  std::memcpy(&v, bytes.data() + at, 8);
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

// The classes a look is folded into: the subtitle shown and not, the talk's sign there and not, a stand, and then
// one for each talk of the round's.
enum : std::uint32_t { kSubOn = 0, kSubOff = 1, kSignOn = 2, kSignOff = 3, kQuiet = 4, kTalk0 = 5 };

}  // namespace

struct FollowSeek::Impl {
  struct Kept {
    Target t;
    std::uint32_t first = 0;   // its first field in a look's fields
    std::uint32_t fields = 0;  // 32-bit fields of it
    std::uint32_t least = 0;   // the least a copy of it held, in bytes (0: none read yet)
    std::uint32_t copies = 0;
  };
  struct Look {
    std::vector<std::uint32_t> fields;  // every target's, one after another
    std::vector<std::uint32_t> got;     // by target: bytes read (0: nothing)
    std::uint64_t at_us = 0;
    std::uint32_t span = 0;
    bool valid = false, subtitle = false, sign = false;
  };
  struct Candidate {
    FollowCandidate told;
    std::uint32_t field = 0;  // in a look's fields
    std::uint32_t on = 0, off = 0;  // the whole field's two values, or the bit's (0 or 1)
  };

  Options o;
  std::vector<Kept> kept;
  std::uint32_t fields = 0, classes = 0;
  std::array<Look, kRing> ring;
  std::size_t ring_next = 0;  // where the next look goes; the oldest once the ring is full
  std::uint64_t taken = 0;    // looks put in the ring, dropped ones among them
  Look before;                // the state of the look folded last (its fields are not kept)
  std::vector<std::uint32_t> always, ever;  // classes x fields
  std::vector<std::uint32_t> seen;          // classes x targets: looks folded
  std::vector<std::uint32_t> class_looks;   // by class: looks folded
  std::array<std::byte, kHead> head{};
  std::array<std::atomic<std::uint64_t>, kSpans> mark_us{};
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t due_us = 0, publish_us = 0, learn_try_us = 0;
  bool done = false;
  std::array<Near, kMaxNear> nears{};
  std::size_t near_n = 0;
  std::vector<Candidate> candidates;  // kMaxCandidates reserved
  bool learned = false;
  std::uint32_t candidates_more = 0;
  mutable std::mutex mutex;
  FollowFound told;

  explicit Impl(Options options) : o(std::move(options)) {
    if (o.targets.size() > kMaxTargets) o.targets.resize(kMaxTargets);
    if (o.talks.size() > kMaxTalks) o.talks.resize(kMaxTalks);
    kept.reserve(o.targets.size());
    for (const Target& t : o.targets) {
      Kept k;
      k.t = t;
      k.t.span = std::clamp<std::uint32_t>(t.span & ~3u, kLeastSpan, kMaxSpan);
      k.t.part = std::min<std::uint32_t>(t.part, kMaxParts - 1);
      k.first = fields;
      k.fields = k.t.span / 4;
      fields += k.fields;
      kept.push_back(k);
    }
    classes = kTalk0 + static_cast<std::uint32_t>(o.talks.size());
    for (Look& l : ring) {
      l.fields.assign(fields, 0);
      l.got.assign(kept.size(), 0);
    }
    always.assign(std::size_t{classes} * fields, 0);
    ever.assign(std::size_t{classes} * fields, 0);
    seen.assign(std::size_t{classes} * kept.size(), 0);
    class_looks.assign(classes, 0);
    candidates.reserve(kMaxCandidates);
    for (auto* by : {&told.looks_by, &told.subtitle_by, &told.sign_by, &told.marked_by, &told.quiet_by}) {
      by->assign(kSpans, 0);
    }
    told.patterns.resize(kPatterns);
    for (std::uint32_t p = 0; p < kPatterns; ++p) told.patterns[p].pattern = p;
  }

  [[nodiscard]] std::uint32_t span_now() const { return std::min(marks.load(std::memory_order_acquire), kSpans - 1); }
  [[nodiscard]] std::uint64_t began(std::uint32_t span) const {  // when the span began (span 1 with the first mark)
    return span == 0 ? 0 : mark_us[span - 1].load(std::memory_order_acquire);
  }

  // Whether a look of that span and time still counts for the subtitle's two sides: up to the end of the stand
  // before the first talk held without subtitles. The tester begins that talk before its mark, so the span of the
  // stand is open only for the stand's own seconds.
  [[nodiscard]] bool sides_open(std::uint32_t span, std::uint64_t at_us) const {
    if (o.learn_span == 0 || span + 1 < o.learn_span) return true;
    return span + 1 == o.learn_span && at_us <= began(span) + kQuietToUs;
  }

  // One read into `out`: whether it was read. `spent`: the reader's share ran out.
  bool read(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t address, std::span<std::byte> out,
            bool& spent) {
    if (!plausible(address)) return false;
    if (reader.copy_into(gt, proto::Group::Session, address, out, 8).has_value()) return true;
    spent = spent || reader.spent();
    return false;
  }

  // The menus' first bytes: whether they were read, and what they say.
  bool state(const proto::GameThread& gt, GuardedReader& reader, bool& subtitle, bool& sign, bool& spent) {
    const std::uint64_t menus = slot_value(o.image, o.menus_slot);
    if (menus == 0 || !read(gt, reader, menus, head, spent) || o.kinds_at + 4 > kHead) return false;
    std::uint32_t kinds = 0;
    std::memcpy(&kinds, head.data() + o.kinds_at, 4);
    sign = (kinds & o.sign_bits) != 0;
    subtitle = false;
    for (const std::uint32_t at : o.subtitle_at) {
      subtitle = subtitle || (at != 0 && at < kHead && std::to_integer<std::uint32_t>(head[at]) == o.subtitle_shown);
    }
    return true;
  }

  // A look into the ring's next place: whether it is whole.
  bool look(const proto::GameThread& gt, GuardedReader& reader, Look& l, bool& absent) {
    bool spent = false, subtitle = false, sign = false;
    if (!state(gt, reader, l.subtitle, l.sign, spent)) return false;
    std::uint64_t player = 0;
    std::array<std::uint64_t, kMaxParts> part{};
    if (const std::uint64_t manager = slot_value(o.image, o.manager_slot); manager != 0) {
      std::array<std::byte, 8> raw{};
      if (read(gt, reader, manager + o.main_player_word, raw, spent) && plausible(word64(raw, 0))) {
        player = word64(raw, 0);
      }
      if (player != 0 && o.parts_at != 0 && read(gt, reader, player + o.parts_at, raw, spent) &&
          plausible(word64(raw, 0))) {
        std::array<std::byte, kMaxParts * 8> holder{};
        if (read(gt, reader, word64(raw, 0), holder, spent)) {
          for (std::size_t i = 0; i < kMaxParts; ++i) {
            const std::uint64_t at = word64(holder, i * 8);
            part[i] = plausible(at) ? at : 0;
          }
        }
      }
    }
    if (spent) return false;
    absent = player == 0;
    for (std::size_t k = 0; k < kept.size(); ++k) {
      Kept& t = kept[k];
      const std::uint64_t at = t.t.kind == kStatic   ? slot_value(o.image, t.t.rva)
                               : t.t.kind == kPlayer ? player
                                                     : part[t.t.part];
      l.got[k] = 0;
      // SAFETY: our own numbers of four bytes seen as bytes, as many as there are.
      const std::span<std::byte> into(reinterpret_cast<std::byte*>(l.fields.data() + t.first), std::size_t{t.fields} * 4);
      for (std::uint32_t n = t.t.span; at != 0 && n >= kLeastSpan; n /= 2) {
        if (read(gt, reader, at, into.first(n), spent)) {
          l.got[k] = n;
          break;
        }
        if (spent) return false;
      }
    }
    if (!state(gt, reader, subtitle, sign, spent)) return false;
    return subtitle == l.subtitle && sign == l.sign;
  }

  void fold_into(std::uint32_t cls, const Look& l) {
    ++class_looks[cls];
    std::uint32_t* a = always.data() + std::size_t{cls} * fields;
    std::uint32_t* e = ever.data() + std::size_t{cls} * fields;
    for (std::size_t k = 0; k < kept.size(); ++k) {
      if (l.got[k] == 0) continue;
      std::uint32_t& n = seen[std::size_t{cls} * kept.size() + k];
      const std::uint32_t from = kept[k].first, to = from + l.got[k] / 4;
      if (n == 0) {
        for (std::uint32_t f = from; f < to; ++f) a[f] = e[f] = l.fields[f];
      } else {
        for (std::uint32_t f = from; f < to; ++f) {
          a[f] &= l.fields[f];
          e[f] |= l.fields[f];
        }
      }
      ++n;
    }
  }

  // The oldest look of the full ring, folded in: `next` the look after it, `newest` the last one taken.
  void fold(const Look& l, const Look& next, const Look& newest) {
    if (!l.valid) return;
    const std::uint32_t span = std::min(l.span, kSpans - 1);
    const bool steady = before.valid && next.valid;
    std::uint32_t into = 0;  // a bit a side, for the counts by span
    // The subtitle's two sides, up to the end of the stand before the first talk held without it; the sign's, in
    // all.
    if (steady && before.subtitle == l.subtitle && next.subtitle == l.subtitle && sides_open(l.span, l.at_us)) {
      fold_into(l.subtitle ? kSubOn : kSubOff, l);
      into |= l.subtitle ? 1u : 0u;
    }
    if (steady && before.sign == l.sign && next.sign == l.sign) {
      fold_into(l.sign ? kSignOn : kSignOff, l);
      into |= l.sign ? 2u : 0u;
    }
    // Inside a marked talk: the mark of its end had not come when the newest look was taken.
    for (std::size_t i = 0; i < o.talks.size(); ++i) {
      if (o.talks[i].span != l.span || !newest.valid || newest.span != l.span) continue;
      fold_into(kTalk0 + static_cast<std::uint32_t>(i), l);
      into |= 4u;
    }
    // A stand: the first seconds of a span the round names, less its first two.
    if (((o.quiet_spans >> span) & 1u) != 0) {
      const std::uint64_t since = l.at_us - began(l.span);
      if (since >= kQuietFromUs && since <= kQuietToUs) {
        fold_into(kQuiet, l);
        into |= 8u;
      }
    }
    const std::lock_guard lock(mutex);
    ++told.folded;
    told.subtitle_by[span] += (into & 1u) != 0 ? 1 : 0;
    told.sign_by[span] += (into & 2u) != 0 ? 1 : 0;
    told.marked_by[span] += (into & 4u) != 0 ? 1 : 0;
    told.quiet_by[span] += (into & 8u) != 0 ? 1 : 0;
  }

  // A pattern's two sides over the classes named, for target k: what every look had set and what any had, on each
  // side. False where a side has no class with looks enough.
  struct Sides {
    std::vector<const std::uint32_t*> on_a, on_e, off_a, off_e;
  };
  [[nodiscard]] bool sides(std::size_t k, std::uint32_t on_mask, std::uint32_t off_mask, Sides& s) const {
    s.on_a.clear();
    s.on_e.clear();
    s.off_a.clear();
    s.off_e.clear();
    for (std::uint32_t c = 0; c < classes; ++c) {
      if (seen[std::size_t{c} * kept.size() + k] < kLeastLooks) continue;
      if (((on_mask >> c) & 1u) != 0) {
        s.on_a.push_back(always.data() + std::size_t{c} * fields);
        s.on_e.push_back(ever.data() + std::size_t{c} * fields);
      }
      if (((off_mask >> c) & 1u) != 0) {
        s.off_a.push_back(always.data() + std::size_t{c} * fields);
        s.off_e.push_back(ever.data() + std::size_t{c} * fields);
      }
    }
    return !s.on_a.empty() && !s.off_a.empty();
  }

  // A level pattern's fits: whole fields first, then single bits, kListed at most; with `values`, each hit's two
  // values beside it (for the learning; they stay here).
  struct Value {
    std::uint32_t field = 0, on = 0, off = 0;
  };
  void level(std::uint32_t on_mask, std::uint32_t off_mask, FollowPatternFound& out, std::vector<Value>* values) const {
    out.wholes = out.bits = 0;
    out.cut = false;
    out.hits.clear();
    if (values != nullptr) values->clear();
    Sides s;
    for (int pass = 0; pass < 2; ++pass) {  // whole fields, then bits
      for (std::size_t k = 0; k < kept.size(); ++k) {
        if (!sides(k, on_mask, off_mask, s)) continue;
        const std::uint32_t from = kept[k].first, to = from + kept[k].least / 4;
        for (std::uint32_t f = from; f < to; ++f) {
          std::uint32_t on_a = ~0u, on_e = 0, off_a = ~0u, off_e = 0;
          for (std::size_t i = 0; i < s.on_a.size(); ++i) {
            on_a &= s.on_a[i][f];
            on_e |= s.on_e[i][f];
          }
          for (std::size_t i = 0; i < s.off_a.size(); ++i) {
            off_a &= s.off_a[i][f];
            off_e |= s.off_e[i][f];
          }
          const bool whole = on_a == on_e && off_a == off_e && on_a != off_a;
          if (pass == 0) {
            if (!whole) continue;
            ++out.wholes;
            if (out.hits.size() >= kListed) {
              out.cut = true;
              continue;
            }
            PhaseHit h;
            h.target = static_cast<std::uint32_t>(k);
            h.offset = (f - from) * 4;
            h.whole = true;
            const std::uint32_t differ = on_a ^ off_a;
            h.one_bit = (differ & (differ - 1)) == 0;
            h.bit = h.one_bit ? static_cast<std::uint32_t>(std::countr_zero(differ)) : 0;
            h.off_zero = off_a == 0;
            h.on_small = on_a >= 1 && on_a <= 255;
            out.hits.push_back(h);
            if (values != nullptr) values->push_back({f, on_a, off_a});
            continue;
          }
          if (whole) continue;
          // The bits that held still on each side and differ between the two.
          std::uint32_t fit = ~(on_a ^ on_e) & ~(off_a ^ off_e) & (on_a ^ off_a);
          for (; fit != 0; fit &= fit - 1) {
            ++out.bits;
            if (out.hits.size() >= kListed) {
              out.cut = true;
              continue;
            }
            PhaseHit h;
            h.target = static_cast<std::uint32_t>(k);
            h.offset = (f - from) * 4;
            h.bit = static_cast<std::uint32_t>(std::countr_zero(fit));
            out.hits.push_back(h);
            if (values != nullptr) values->push_back({f, (on_a >> h.bit) & 1u, (off_a >> h.bit) & 1u});
          }
        }
      }
    }
  }

  // Which kinds of the near characters' ids the two values both are, each of another character.
  [[nodiscard]] std::uint32_t ids_of(std::uint32_t a, std::uint32_t b) const {
    std::uint32_t kinds = 0;
    for (std::size_t i = 0; i < near_n; ++i) {
      for (std::size_t j = 0; j < near_n; ++j) {
        if (i == j) continue;
        const Near& x = nears[i];
        const Near& y = nears[j];
        const auto lo = [](std::uint64_t v) { return static_cast<std::uint32_t>(v); };
        const auto hi = [](std::uint64_t v) { return static_cast<std::uint32_t>(v >> 32); };
        if (x.handle != 0 && y.handle != 0 && ((lo(x.handle) == a && lo(y.handle) == b) ||
                                               (hi(x.handle) == a && hi(y.handle) == b))) {
          kinds |= kAsHandle;
        }
        if (x.entity != 0 && x.entity == a && y.entity != 0 && y.entity == b) kinds |= kAsEntity;
        if (x.param != 0 && x.param == a && y.param != 0 && y.param == b) kinds |= kAsParam;
        if (x.at != 0 && y.at != 0 && lo(x.at) == a && lo(y.at) == b) kinds |= kAsAddress;
      }
    }
    return kinds;
  }

  // The partner's pattern: a whole field that held one value through each of the first three talks, the same in
  // those with the one NPC and another in the one with the other; `on_small`: the later talks agree, all of them
  // seen.
  void partner(FollowPatternFound& out) const {
    out.wholes = out.bits = 0;
    out.cut = false;
    out.hits.clear();
    out.on_looks = out.off_looks = 0;
    if (o.talks.size() < 3) return;
    for (std::size_t i = 0; i < o.talks.size(); ++i) {
      (o.talks[i].who == 0 ? out.on_looks : out.off_looks) += class_looks[kTalk0 + i];
    }
    for (std::size_t k = 0; k < kept.size(); ++k) {
      const auto seen_in = [&](std::size_t talk) {
        return seen[(kTalk0 + talk) * kept.size() + k] >= kLeastLooks;
      };
      if (!seen_in(0) || !seen_in(1) || !seen_in(2)) continue;
      bool both = false;  // the first three hold both NPCs
      for (std::size_t i = 1; i < 3; ++i) both = both || o.talks[i].who != o.talks[0].who;
      if (!both) continue;
      const std::uint32_t from = kept[k].first, to = from + kept[k].least / 4;
      for (std::uint32_t f = from; f < to; ++f) {
        std::array<std::uint32_t, 2> value{};
        std::array<bool, 2> has{};
        bool fits = true, later = true;
        for (std::size_t i = 0; i < o.talks.size() && fits; ++i) {
          const bool first_three = i < 3;
          if (!seen_in(i)) {
            later = false;
            continue;
          }
          const std::uint32_t a = always[(kTalk0 + i) * std::size_t{fields} + f];
          const std::uint32_t e = ever[(kTalk0 + i) * std::size_t{fields} + f];
          const std::uint32_t who = std::min<std::uint32_t>(o.talks[i].who, 1);
          const bool agrees = a == e && (!has[who] || value[who] == a);
          if (first_three) {
            fits = agrees;
            if (agrees) {
              value[who] = a;
              has[who] = true;
            }
          } else if (!agrees) {
            later = false;
          }
        }
        if (!fits || !has[0] || !has[1] || value[0] == value[1]) continue;
        ++out.wholes;
        if (out.hits.size() >= kListed) {
          out.cut = true;
          continue;
        }
        PhaseHit h;
        h.target = static_cast<std::uint32_t>(k);
        h.offset = (f - from) * 4;
        h.whole = true;
        h.bit = ids_of(value[0], value[1]);
        h.on_small = later && o.talks.size() > 3;
        out.hits.push_back(h);
      }
    }
  }

  [[nodiscard]] std::uint32_t talks_mask() const {
    std::uint32_t mask = 0;
    for (std::size_t i = 0; i < o.talks.size(); ++i) mask |= 1u << (kTalk0 + i);
    return mask;
  }

  // The patterns judged on what is folded so far, and told.
  void publish() {
    std::array<FollowPatternFound, kPatterns> now;
    for (std::uint32_t p = 0; p < kPatterns; ++p) now[p].pattern = p;
    level(1u << kSubOn, 1u << kSubOff, now[kSubtitle], nullptr);
    now[kSubtitle].on_looks = class_looks[kSubOn];
    now[kSubtitle].off_looks = class_looks[kSubOff];
    level(1u << kSignOn, 1u << kSignOff, now[kSign], nullptr);
    now[kSign].on_looks = class_looks[kSignOn];
    now[kSign].off_looks = class_looks[kSignOff];
    level(talks_mask(), 1u << kQuiet, now[kMarked], nullptr);
    for (std::size_t i = 0; i < o.talks.size(); ++i) now[kMarked].on_looks += class_looks[kTalk0 + i];
    now[kMarked].off_looks = class_looks[kQuiet];
    partner(now[kPartner]);
    std::vector<PhaseTarget> targets;
    targets.reserve(kept.size());
    for (const Kept& k : kept) {
      PhaseTarget t;
      t.kind = k.t.kind;
      t.id = k.t.id;
      t.rva = k.t.rva;
      t.part = k.t.part;
      t.bytes = k.least;
      t.copies = k.copies;
      targets.push_back(t);
    }
    const std::lock_guard lock(mutex);
    for (std::uint32_t p = 0; p < kPatterns; ++p) told.patterns[p] = std::move(now[p]);
    told.targets = std::move(targets);
    told.near_kept = static_cast<std::uint32_t>(near_n);
  }

  // The subtitle's fits so far become the candidates counted from here on. Not before both its sides have looks.
  void learn() {
    if (class_looks[kSubOn] < 2 * kLeastLooks || class_looks[kSubOff] < 2 * kLeastLooks) return;
    FollowPatternFound fits;
    std::vector<Value> values;
    level(1u << kSubOn, 1u << kSubOff, fits, &values);
    const std::lock_guard lock(mutex);
    for (std::size_t i = 0; i < fits.hits.size(); ++i) {
      if (candidates.size() >= kMaxCandidates) {
        ++candidates_more;
        continue;
      }
      Candidate c;
      c.told.target = fits.hits[i].target;
      c.told.offset = fits.hits[i].offset;
      c.told.bit = fits.hits[i].whole ? 32 : fits.hits[i].bit;
      for (auto* by : {&c.told.on_by, &c.told.off_by, &c.told.other_by}) by->assign(kSpans, 0);
      c.field = values[i].field;
      c.on = values[i].on;
      c.off = values[i].off;
      candidates.push_back(std::move(c));
    }
    candidates_more += (fits.wholes + fits.bits) - static_cast<std::uint32_t>(fits.hits.size());
    learned = true;
  }

  void count_candidates(const Look& l) {
    const std::uint32_t span = std::min(l.span, kSpans - 1);
    const std::lock_guard lock(mutex);
    for (Candidate& c : candidates) {
      if (c.told.offset + 4 > l.got[c.told.target]) continue;
      const std::uint32_t v = l.fields[c.field];
      const std::uint32_t now = c.told.bit == 32 ? v : (v >> c.told.bit) & 1u;
      ++(now == c.on ? c.told.on_by : now == c.off ? c.told.off_by : c.told.other_by)[span];
    }
  }
};

FollowSeek::FollowSeek(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
FollowSeek::~FollowSeek() = default;

void FollowSeek::mark(std::uint64_t now_us) noexcept {
  Impl& m = *impl_;
  const std::uint32_t n = m.marks.load(std::memory_order_acquire);
  if (n < kSpans) m.mark_us[n].store(now_us, std::memory_order_release);
  m.marks.store(n + 1, std::memory_order_release);
}

void FollowSeek::nearby(std::span<const Near> now_near) {
  Impl& m = *impl_;
  // Kept from the round's first talk on: each character once, by its address.
  if (m.o.talks.empty() || m.span_now() < m.o.talks.front().span) return;
  for (const Near& n : now_near) {
    if (n.at == 0) continue;
    std::size_t at = 0;
    while (at < m.near_n && m.nears[at].at != n.at) ++at;
    if (at == m.near_n) {
      if (m.near_n == m.nears.size()) continue;
      ++m.near_n;
    }
    m.nears[at] = n;
  }
}

bool FollowSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return !m.done && now_us >= m.due_us;
}

void FollowSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.done || now_us < m.due_us) return;
  m.due_us = now_us + kEveryUs;
  const std::uint32_t span = m.span_now();
  if (span < m.o.first_span) return;
  if (span > m.o.last_span || (span == m.o.last_span && now_us - m.began(span) > kAfterLastUs)) {
    // Through: the looks still in the ring are left (the last two seconds), and the patterns are told once more.
    m.publish();
    m.done = true;
    return;
  }
  Impl::Look& l = m.ring[m.ring_next];
  bool absent = false;
  l.at_us = now_us;
  l.span = span;
  l.valid = m.look(gt, reader, l, absent);
  {
    const std::lock_guard lock(m.mutex);
    ++m.told.looks;
    ++m.told.looks_by[std::min(span, kSpans - 1)];
    m.told.mixed += l.valid ? 0 : 1;
    m.told.absent += l.valid && absent ? 1 : 0;
  }
  if (l.valid) {
    for (std::size_t k = 0; k < m.kept.size(); ++k) {
      Impl::Kept& t = m.kept[k];
      if (l.got[k] == 0) continue;
      ++t.copies;
      t.least = t.least == 0 ? l.got[k] : std::min(t.least, l.got[k]);
    }
    // The learning: once the subtitle's sides are closed and their last looks folded in.
    if (!m.learned && m.o.learn_span != 0 && now_us >= m.learn_try_us &&
        !m.sides_open(span, now_us > kRing * kEveryUs ? now_us - kRing * kEveryUs : 0)) {
      m.learn_try_us = now_us + kPublishUs;
      m.learn();
    }
    if (m.learned) m.count_candidates(l);
  }
  ++m.taken;
  m.ring_next = (m.ring_next + 1) % kRing;
  if (m.taken >= kRing) {
    // The ring is full: its oldest look is where the next one goes.
    const Impl::Look& oldest = m.ring[m.ring_next];
    m.fold(oldest, m.ring[(m.ring_next + 1) % kRing], l);
    m.before.valid = oldest.valid;
    m.before.subtitle = oldest.subtitle;
    m.before.sign = oldest.sign;
  }
  if (now_us >= m.publish_us) {
    m.publish_us = now_us + kPublishUs;
    m.publish();
  }
}

FollowFound FollowSeek::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  FollowFound out = m.told;
  out.learned = m.learned;
  out.candidates_more = m.candidates_more;
  out.candidates.reserve(m.candidates.size());
  for (const Impl::Candidate& c : m.candidates) out.candidates.push_back(c.told);
  return out;
}

}  // namespace en::gal::lodestar
