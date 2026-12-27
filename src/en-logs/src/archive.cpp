#include "en/logs/archive.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <numeric>
#include <string_view>
#include <utility>

namespace en::logs {

namespace {

// ---- LZMA, by its specification ----

constexpr std::uint32_t kDict = 1u << 22;  // 4 MB: what a match may reach back
constexpr std::uint32_t kLenMin = 2, kLenMax = 273;
constexpr std::uint32_t kHashBits = 18;
constexpr std::uint32_t kChain = 24;       // candidates looked at for one place
constexpr std::uint32_t kNice = 128;       // a match this long is taken at once
constexpr std::uint32_t kStates = 12;
constexpr std::uint32_t kLc = 3;           // the literal's context: the last byte's high bits
constexpr std::uint32_t kSlotModelEnd = 14, kFullDistances = 128, kAlignBits = 4;
constexpr std::uint16_t kProbInit = 1024;

using Prob = std::uint16_t;

struct RangeCoder {
  std::uint64_t low = 0;
  std::uint32_t range = 0xFFFFFFFFu;
  std::uint8_t cache = 0;
  std::uint64_t held = 1;
  std::uint64_t given = 0;  // handed on
  std::vector<std::uint8_t> bytes;
  LzmaEncoder::Out out;
  bool ok = true;

  void put(std::uint8_t b) {
    bytes.push_back(b);
    if (bytes.size() >= (1u << 16)) flush();
  }
  void flush() {
    if (!bytes.empty() && ok) {
      ok = out(bytes);
      given += bytes.size();
    }
    bytes.clear();
  }
  void shift_low() {
    if (low < 0xFF000000u || low > 0xFFFFFFFFu) {
      const auto carry = static_cast<std::uint8_t>(low >> 32);
      std::uint8_t b = cache;
      do {
        put(static_cast<std::uint8_t>(b + carry));
        b = 0xFF;
      } while (--held != 0);
      cache = static_cast<std::uint8_t>(low >> 24);
    }
    ++held;
    low = (low & 0x00FFFFFFu) << 8;
  }
  void bit(Prob& p, std::uint32_t b) {
    const std::uint32_t bound = (range >> 11) * p;
    if (b == 0) {
      range = bound;
      p = static_cast<Prob>(p + ((2048u - p) >> 5));
    } else {
      low += bound;
      range -= bound;
      p = static_cast<Prob>(p - (p >> 5));
    }
    while (range < (1u << 24)) {
      range <<= 8;
      shift_low();
    }
  }
  void direct(std::uint32_t value, std::uint32_t bits) {
    while (bits-- != 0) {
      range >>= 1;
      if (((value >> bits) & 1u) != 0) low += range;
      while (range < (1u << 24)) {
        range <<= 8;
        shift_low();
      }
    }
  }
  void tree(Prob* probs, std::uint32_t value, std::uint32_t bits) {
    std::uint32_t m = 1;
    while (bits-- != 0) {
      const std::uint32_t b = (value >> bits) & 1u;
      bit(probs[m], b);
      m = m << 1 | b;
    }
  }
  void reverse_tree(Prob* probs, std::uint32_t value, std::uint32_t bits) {
    std::uint32_t m = 1;
    for (std::uint32_t i = 0; i < bits; ++i) {
      const std::uint32_t b = (value >> i) & 1u;
      bit(probs[m], b);
      m = m << 1 | b;
    }
  }
};

struct LengthCoder {
  Prob choice = kProbInit, choice2 = kProbInit;
  std::array<Prob, 8> low, mid;
  std::array<Prob, 256> high;
  LengthCoder() {
    low.fill(kProbInit);
    mid.fill(kProbInit);
    high.fill(kProbInit);
  }
  void code(RangeCoder& rc, std::uint32_t len) {
    len -= kLenMin;
    if (len < 8) {
      rc.bit(choice, 0);
      rc.tree(low.data(), len, 3);
    } else if (len < 16) {
      rc.bit(choice, 1);
      rc.bit(choice2, 0);
      rc.tree(mid.data(), len - 8, 3);
    } else {
      rc.bit(choice, 1);
      rc.bit(choice2, 1);
      rc.tree(high.data(), len - 16, 8);
    }
  }
};

struct Match {
  std::uint32_t len = 0;
  std::uint32_t back = 0;  // the distance less one
};

}  // namespace

struct LzmaEncoder::Impl {
  RangeCoder rc;
  // The bytes at hand: those a match may reach back to, and those not yet packed. `base` is the place of the first.
  std::vector<std::uint8_t> buffer;
  std::uint32_t base = 0, pos = 0, end = 0;  // places counted from the stream's start
  std::vector<std::uint32_t> head, chain;    // a place and one: 0 for none
  std::uint32_t hashed = 0;                  // the places before it are in the chains
  // The model.
  std::uint32_t state = 0;
  std::array<std::uint32_t, 4> reps = {};
  std::array<Prob, kStates> is_match, is_rep, is_rep0, is_rep1, is_rep2, is_rep0_long;
  std::array<Prob, std::size_t{0x300} << kLc> literal;
  std::array<std::array<Prob, 64>, 4> slot;
  std::array<Prob, 1 + kFullDistances - kSlotModelEnd> special;
  std::array<Prob, 1u << kAlignBits> align;
  LengthCoder match_len, rep_len;
  bool full = false;

  explicit Impl(Out o) : buffer(std::size_t{kDict} * 2), head(std::size_t{1} << kHashBits), chain(kDict) {
    rc.out = std::move(o);
    for (auto* a : {&is_match, &is_rep, &is_rep0, &is_rep1, &is_rep2, &is_rep0_long}) a->fill(kProbInit);
    literal.fill(kProbInit);
    for (auto& s : slot) s.fill(kProbInit);
    special.fill(kProbInit);
    align.fill(kProbInit);
  }

  [[nodiscard]] const std::uint8_t* at(std::uint32_t place) const noexcept { return buffer.data() + (place - base); }

  [[nodiscard]] std::uint32_t hash(std::uint32_t place) const noexcept {
    std::uint32_t v = 0;
    std::memcpy(&v, at(place), 4);
    return (v * 2654435761u) >> (32 - kHashBits);
  }

  // Every place before `until` goes into the chains, so that a match may start there.
  void insert(std::uint32_t until) {
    for (; hashed < until && end - hashed >= 4; ++hashed) {
      std::uint32_t& h = head[hash(hashed)];
      chain[hashed & (kDict - 1)] = h;
      h = hashed + 1;
    }
  }

  [[nodiscard]] static std::uint32_t common(const std::uint8_t* a, const std::uint8_t* b,
                                            std::uint32_t limit) noexcept {
    std::uint32_t n = 0;
    while (n + 8 <= limit) {
      std::uint64_t x = 0, y = 0;
      std::memcpy(&x, a + n, 8);
      std::memcpy(&y, b + n, 8);
      if (x != y) {
        if constexpr (std::endian::native == std::endian::little) {
          return n + static_cast<std::uint32_t>(std::countr_zero(x ^ y)) / 8;
        }
        break;
      }
      n += 8;
    }
    while (n < limit && a[n] == b[n]) ++n;
    return n;
  }

  // The longest match at a place, whose own hash is not yet in the chains.
  [[nodiscard]] Match longest(std::uint32_t place) const noexcept {
    Match best;
    const std::uint32_t limit = std::min(end - place, kLenMax);
    if (limit < 4) return best;
    const std::uint8_t* here = at(place);
    std::uint32_t next = head[hash(place)];
    for (std::uint32_t tries = kChain; next != 0 && tries != 0; --tries) {
      const std::uint32_t there = next - 1;
      if (there < base || place - there > kDict) break;
      const std::uint8_t* p = at(there);
      if (best.len == 0 || p[best.len] == here[best.len]) {
        const std::uint32_t n = common(here, p, limit);
        if (n > best.len && n >= 4) {
          best = {n, place - there - 1};
          if (n >= kNice || n == limit) break;
        }
      }
      const std::uint32_t older = chain[there & (kDict - 1)];
      if (older >= next) break;  // the ring has come round: what stands there is newer
      next = older;
    }
    return best;
  }

  // The longest of the last four distances' matches at a place; `back` is which.
  [[nodiscard]] Match repeated(std::uint32_t place) const noexcept {
    Match best;
    const std::uint32_t limit = std::min(end - place, kLenMax);
    if (limit < kLenMin) return best;
    for (std::uint32_t i = 0; i < 4; ++i) {
      if (reps[i] >= place - base) continue;
      const std::uint32_t n = common(at(place), at(place) - reps[i] - 1, limit);
      if (n >= kLenMin && n > best.len) best = {n, i};
    }
    return best;
  }

  void code_literal() {
    const std::uint8_t b = *at(pos);
    const std::uint32_t before = pos == 0 ? 0 : at(pos)[-1];
    Prob* probs = literal.data() + std::size_t{0x300} * (before >> (8 - kLc));
    rc.bit(is_match[state], 0);
    std::uint32_t m = 1;
    if (state >= 7) {  // after a match: the byte that would have gone on with it says what this one likely isn't
      std::uint32_t was = at(pos)[-static_cast<std::ptrdiff_t>(reps[0]) - 1];
      std::uint32_t same = 0x100;
      for (int i = 7; i >= 0; --i) {
        was <<= 1;
        const std::uint32_t b1 = (static_cast<std::uint32_t>(b) >> i) & 1u;
        const std::uint32_t was1 = was & 0x100u;
        rc.bit(probs[same + (same != 0 ? was1 : 0) + m], b1);
        m = m << 1 | b1;
        if (same != 0 && (was1 != 0) != (b1 != 0)) same = 0;
      }
    } else {
      for (int i = 7; i >= 0; --i) {
        const std::uint32_t b1 = (static_cast<std::uint32_t>(b) >> i) & 1u;
        rc.bit(probs[m], b1);
        m = m << 1 | b1;
      }
    }
    state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
    ++pos;
  }

  void code_repeated(Match m) {
    rc.bit(is_match[state], 1);
    rc.bit(is_rep[state], 1);
    if (m.back == 0) {
      rc.bit(is_rep0[state], 0);
      rc.bit(is_rep0_long[state], 1);
    } else {
      rc.bit(is_rep0[state], 1);
      if (m.back == 1) {
        rc.bit(is_rep1[state], 0);
      } else {
        rc.bit(is_rep1[state], 1);
        rc.bit(is_rep2[state], m.back == 2 ? 0 : 1);
      }
      const std::uint32_t distance = reps[m.back];
      for (std::uint32_t i = m.back; i > 0; --i) reps[i] = reps[i - 1];
      reps[0] = distance;
    }
    rep_len.code(rc, m.len);
    state = state < 7 ? 8 : 11;
    pos += m.len;
  }

  void code_match(Match m) {
    rc.bit(is_match[state], 1);
    rc.bit(is_rep[state], 0);
    match_len.code(rc, m.len);
    const std::uint32_t back = m.back;
    std::uint32_t s = back;
    std::uint32_t low_bits = 0;
    if (back >= 4) {
      const auto top = static_cast<std::uint32_t>(std::bit_width(back)) - 1;
      low_bits = top - 1;
      s = top * 2 + ((back >> low_bits) & 1u);
    }
    rc.tree(slot[std::min(m.len - kLenMin, 3u)].data(), s, 6);
    if (s >= 4) {
      const std::uint32_t from = (2 | (s & 1u)) << low_bits;
      const std::uint32_t rest = back - from;
      if (s < kSlotModelEnd) {
        rc.reverse_tree(special.data() + (from - s), rest, low_bits);
      } else {
        rc.direct(rest >> kAlignBits, low_bits - kAlignBits);
        rc.reverse_tree(align.data(), rest & ((1u << kAlignBits) - 1), kAlignBits);
      }
    }
    reps = {back, reps[0], reps[1], reps[2]};
    state = state < 7 ? 7 : 10;
    pos += m.len;
  }

  // Packs until fewer than `keep` bytes are left.
  void pack(std::uint32_t keep) {
    Match ahead;  // the match at `pos`, when the look ahead has it already
    bool known = false;
    while (end - pos > keep && rc.ok) {
      insert(pos);
      const Match m = known ? ahead : longest(pos);
      known = false;
      const Match r = repeated(pos);
      // An old distance costs a few bits where a new one costs twenty.
      if (r.len >= kLenMin && (r.len + 1 >= m.len || (r.len + 2 >= m.len && m.back >= 512) ||
                               (r.len + 3 >= m.len && m.back >= 32768))) {
        code_repeated(r);
        continue;
      }
      if (m.len < 4 || (m.len == 4 && m.back >= (1u << 19))) {
        code_literal();
        continue;
      }
      if (m.len < kNice && end - pos > 1) {  // a longer one from the next byte on is worth a literal
        insert(pos + 1);
        ahead = longest(pos + 1);
        const Match r1 = repeated(pos + 1);
        if (ahead.len > m.len + 1 || (ahead.len > m.len && ahead.back / 128 <= m.back) ||
            (r1.len >= 3 && r1.len + 1 >= m.len)) {
          code_literal();
          known = true;
          continue;
        }
      }
      code_match(m);
    }
  }

  bool write(std::span<const std::uint8_t> bytes) {
    if (std::uint64_t{end} + bytes.size() > kLzmaMost) full = true;
    if (full) return false;
    while (!bytes.empty() && rc.ok) {
      if (end - base == buffer.size()) {  // full: the last kDict bytes before `pos` stay, and what is not yet packed
        const std::uint32_t from = pos - base > kDict ? pos - kDict : base;
        std::memmove(buffer.data(), at(from), end - from);
        base = from;
      }
      const std::size_t n = std::min(bytes.size(), buffer.size() - (end - base));
      std::memcpy(buffer.data() + (end - base), bytes.data(), n);
      end += static_cast<std::uint32_t>(n);
      bytes = bytes.subspan(n);
      pack(kLenMax + 1);
    }
    return rc.ok;
  }

  bool finish() {
    if (full) return false;
    pack(0);
    for (int i = 0; i < 5; ++i) rc.shift_low();
    rc.flush();
    return rc.ok;
  }
};

LzmaEncoder::LzmaEncoder(Out out) : impl_(std::make_unique<Impl>(std::move(out))) {}
LzmaEncoder::~LzmaEncoder() = default;
bool LzmaEncoder::write(std::span<const std::uint8_t> bytes) { return impl_->write(bytes); }
bool LzmaEncoder::finish() { return impl_->finish(); }
std::uint64_t LzmaEncoder::packed() const noexcept { return impl_->rc.given; }
std::array<std::uint8_t, 5> LzmaEncoder::properties() noexcept {
  std::array<std::uint8_t, 5> p{static_cast<std::uint8_t>(kLc)};  // (pb * 5 + lp) * 9 + lc
  for (std::size_t i = 0; i < 4; ++i) p[i + 1] = static_cast<std::uint8_t>(kDict >> (8 * i));
  return p;
}

// ---- The container, by 7zFormat.txt ----

namespace {

std::array<std::uint32_t, 256> crc_table() {
  std::array<std::uint32_t, 256> t{};
  for (std::uint32_t i = 0; i < 256; ++i) {
    std::uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    t[i] = c;
  }
  return t;
}

struct Crc {
  std::array<std::uint32_t, 256> table = crc_table();
  std::uint32_t c = 0xFFFFFFFFu;
  void add(std::span<const std::uint8_t> bytes) {
    for (const std::uint8_t b : bytes) c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
  }
  [[nodiscard]] std::uint32_t take() { return ~std::exchange(c, 0xFFFFFFFFu); }
};

struct Bytes : std::vector<std::uint8_t> {
  void le(std::uint64_t v, int n) {
    for (int i = 0; i < n; ++i) push_back(static_cast<std::uint8_t>(v >> (8 * i)));
  }
  // The format's own number: the first byte's high ones say how many follow, its rest are the highest bits.
  void number(std::uint64_t v) {
    std::uint8_t first = 0, mask = 0x80;
    int n = 0;
    for (; n < 8; ++n, mask >>= 1) {
      if (v < std::uint64_t{1} << (7 * (n + 1))) {
        first = static_cast<std::uint8_t>(first | v >> (8 * n));
        break;
      }
      first = static_cast<std::uint8_t>(first | mask);
    }
    push_back(first);
    le(v, n);
  }
  void bits(const std::vector<bool>& set) {
    std::uint8_t b = 0, mask = 0x80;
    for (const bool on : set) {
      if (on) b = static_cast<std::uint8_t>(b | mask);
      if ((mask >>= 1) == 0) {
        push_back(b);
        b = 0;
        mask = 0x80;
      }
    }
    if (mask != 0x80) push_back(b);
  }
  void property(std::uint8_t id, const Bytes& body) {
    push_back(id);
    number(body.size());
    insert(end(), body.begin(), body.end());
  }
};

// UTF-8 as UTF-16LE; a byte that is none becomes U+FFFD.
void utf16(Bytes& out, std::string_view s) {
  for (std::size_t i = 0; i < s.size();) {
    const auto b = static_cast<std::uint8_t>(s[i]);
    const std::size_t n = b < 0x80                ? 1
                          : b >= 0xC2 && b < 0xE0 ? 2
                          : b >= 0xE0 && b < 0xF0 ? 3
                          : b >= 0xF0 && b < 0xF5 ? 4
                                                  : 0;
    std::uint32_t c = n == 1 ? b : n == 2 ? b & 0x1Fu : n == 3 ? b & 0x0Fu : b & 0x07u;
    bool whole = n != 0 && i + n <= s.size();
    for (std::size_t k = 1; whole && k < n; ++k) {
      const auto x = static_cast<std::uint8_t>(s[i + k]);
      whole = (x & 0xC0u) == 0x80u;
      c = c << 6 | (x & 0x3Fu);
    }
    i += whole ? n : 1;
    if (!whole || c > 0x10FFFFu || (c >= 0xD800u && c < 0xE000u)) c = 0xFFFDu;
    if (c >= 0x10000u) {
      c -= 0x10000u;
      out.le(0xD800u + (c >> 10), 2);
      c = 0xDC00u + (c & 0x3FFu);
    }
    out.le(c, 2);
  }
}

enum Id : std::uint8_t {
  kEnd = 0x00, kHeader = 0x01, kMainStreams = 0x04, kFiles = 0x05, kPack = 0x06, kUnpack = 0x07, kSubStreams = 0x08,
  kSize = 0x09, kCrc = 0x0A, kFolder = 0x0B, kUnpackSize = 0x0C, kCount = 0x0D, kEmptyStream = 0x0E, kEmptyFile = 0x0F,
  kNames = 0x11, kWritten = 0x14
};

}  // namespace

std::optional<ArchiveMade> write_7z(
    std::span<const ArchiveFile> given,
    const std::function<bool(std::uint64_t at, std::span<const std::uint8_t>)>& put,
    const std::function<bool()>& stop) {
  constexpr std::uint64_t kFirst = 32;  // the signature's header, written last
  std::vector<const ArchiveFile*> files;  // as they stand in the archive: the packed ones, then the stored
  for (const bool stored : {false, true}) {
    for (const ArchiveFile& f : given) {
      if (f.stored == stored) files.push_back(&f);
    }
  }
  Crc crc;
  std::vector<std::uint64_t> sizes(files.size());
  std::vector<std::uint32_t> crcs(files.size());
  // The two streams, the packed one and the stored: their bytes in the archive, and out of it.
  std::array<std::uint64_t, 2> packed{}, unpacked{};
  std::uint64_t to = kFirst;
  {
    const auto on = [&](std::span<const std::uint8_t> b) {
      const bool ok = put(to, b);
      to += b.size();
      return ok;
    };
    LzmaEncoder lzma(on);
    bool open = true;  // the packed stream isn't at its end yet
    const auto close = [&] {
      open = false;
      if (unpacked[0] == 0) return true;
      if (!lzma.finish()) return false;
      packed[0] = lzma.packed();
      return true;
    };
    std::vector<std::uint8_t> piece(std::size_t{1} << 18);
    for (std::size_t i = 0; i < files.size(); ++i) {
      const bool stored = files[i]->stored;
      if (stored && open && !close()) return std::nullopt;
      while (true) {
        if (stop && stop()) return std::nullopt;
        const std::optional<std::size_t> n = files[i]->read(piece);
        if (!n || *n == 0) break;
        const std::span<const std::uint8_t> got(piece.data(), std::min(*n, piece.size()));
        if (!(stored ? on(got) : lzma.write(got))) return std::nullopt;
        crc.add(got);
        sizes[i] += got.size();
      }
      crcs[i] = crc.take();
      unpacked[stored ? 1 : 0] += sizes[i];
    }
    if (open && !close()) return std::nullopt;
    packed[1] = unpacked[1];
  }
  const std::uint64_t streams = packed[0] + packed[1];
  Bytes h;
  if (!files.empty()) {
    h.push_back(kHeader);
    // The files with bytes, which alone are streams, by the stream they lie in.
    std::array<std::vector<std::size_t>, 2> held;
    std::vector<bool> empty(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
      sizes[i] != 0 ? held[files[i]->stored ? 1 : 0].push_back(i) : void(empty[i] = true);
    }
    const std::size_t filled = held[0].size() + held[1].size();
    if (filled != 0) {
      const std::uint64_t folders = (held[0].empty() ? 0u : 1u) + (held[1].empty() ? 0u : 1u);
      h.push_back(kMainStreams);
      h.push_back(kPack);
      h.number(0);  // from the first byte after the signature's header
      h.number(folders);  // a stream each
      h.push_back(kSize);
      for (std::size_t k = 0; k < 2; ++k) {
        if (!held[k].empty()) h.number(packed[k]);
      }
      h.push_back(kEnd);
      h.push_back(kUnpack);
      h.push_back(kFolder);
      h.number(folders);
      h.push_back(0);  // here, not elsewhere
      if (!held[0].empty()) {
        h.number(1);  // one coder: LZMA, whose name has three bytes, with properties
        h.le(0x01010323u, 4);
        const auto props = LzmaEncoder::properties();
        h.number(props.size());
        h.insert(h.end(), props.begin(), props.end());
      }
      if (!held[1].empty()) {
        h.number(1);  // one coder: Copy, whose name has one byte, with none
        h.le(0x0001u, 2);
      }
      h.push_back(kUnpackSize);
      for (std::size_t k = 0; k < 2; ++k) {
        if (!held[k].empty()) h.number(unpacked[k]);
      }
      h.push_back(kEnd);
      h.push_back(kSubStreams);
      h.push_back(kCount);
      for (const auto& of : held) {
        if (!of.empty()) h.number(of.size());
      }
      if (filled > folders) {  // the last one's of each is the rest
        h.push_back(kSize);
        for (const auto& of : held) {
          for (std::size_t k = 0; k + 1 < of.size(); ++k) h.number(sizes[of[k]]);
        }
      }
      h.push_back(kCrc);
      h.push_back(1);  // each one's
      for (const auto& of : held) {
        for (const std::size_t i : of) h.le(crcs[i], 4);
      }
      h.push_back(kEnd);
      h.push_back(kEnd);
    }
    h.push_back(kFiles);
    h.number(files.size());
    if (filled != files.size()) {
      Bytes b;
      b.bits(empty);
      h.property(kEmptyStream, b);
      Bytes f;  // each of them a file, no folder
      f.bits(std::vector<bool>(files.size() - filled, true));
      h.property(kEmptyFile, f);
    }
    Bytes names;
    names.push_back(0);
    for (const ArchiveFile* f : files) {
      utf16(names, f->name);
      names.le(0, 2);
    }
    h.property(kNames, names);
    std::vector<bool> timed;
    for (const ArchiveFile* f : files) timed.push_back(f->written != 0);
    if (std::find(timed.begin(), timed.end(), true) != timed.end()) {
      Bytes t;
      const bool all = std::find(timed.begin(), timed.end(), false) == timed.end();
      t.push_back(all ? 1 : 0);
      if (!all) t.bits(timed);
      t.push_back(0);
      for (const ArchiveFile* f : files) {
        if (f->written != 0) t.le(f->written, 8);
      }
      h.property(kWritten, t);
    }
    h.push_back(kEnd);
    h.push_back(kEnd);
    if (!put(kFirst + streams, h)) return std::nullopt;
  }
  Bytes start;
  start.le(streams, 8);
  start.le(h.size(), 8);
  crc.add(h);
  start.le(h.empty() ? 0 : crc.take(), 4);
  Bytes first;
  first.le(0x04001C27AFBC7A37u, 8);  // "7z", its four bytes, and the format's version, 0.4
  crc.c = 0xFFFFFFFFu;
  crc.add(start);
  first.le(crc.take(), 4);
  first.insert(first.end(), start.begin(), start.end());
  if (!put(0, first)) return std::nullopt;
  return ArchiveMade{kFirst + streams + h.size(), unpacked[0] + unpacked[1]};
}

std::vector<bool> newest_within(std::span<const Weighed> files, std::uint64_t most, std::size_t count) {
  std::vector<std::size_t> order(files.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::stable_sort(order.begin(), order.end(),
                   [&](std::size_t a, std::size_t b) { return files[a].written > files[b].written; });
  std::vector<bool> taken(files.size());
  for (const std::size_t i : order) {
    if (count == 0) break;
    if (files[i].bytes > most) continue;
    most -= files[i].bytes;
    --count;
    taken[i] = true;
  }
  return taken;
}

namespace {

constexpr char low(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

}  // namespace

bool kept_back(std::string_view name) {
  std::string n(name);
  std::transform(n.begin(), n.end(), n.begin(), low);
  // Elden Ring's save and a co-op mod's, with whatever a copy's name has behind it.
  for (const std::string_view in : {".sl2", ".co2"}) {
    if (n.find(in) != std::string::npos) return true;
  }
  for (const std::string_view end : {".dmp", ".mdmp", ".hdmp", ".7z", ".zip", ".part"}) {
    if (n.ends_with(end)) return true;
  }
  return n.starts_with("secrets.");
}

std::string file_stem(std::string_view words) {
  constexpr std::size_t kMost = 100;
  std::string out;
  for (const char c : words) {
    const bool plain = (low(c) >= 'a' && low(c) <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
    if (plain) {
      out += c;
    } else if (!out.empty() && out.back() != '-') {
      out += '-';
    }
    if (out.size() == kMost) break;
  }
  const std::size_t from = out.find_first_not_of("-.");
  if (from == std::string::npos) return {};
  return out.substr(from, out.find_last_not_of("-.") + 1 - from);
}

}  // namespace en::logs
