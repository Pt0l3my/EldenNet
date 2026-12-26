#include "spoken_sound.hpp"

#include <doctest.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisenc.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>
#include <string_view>

#include "books.h"

namespace invented {
namespace {

struct BitsIn {
  Bytes bytes;
  std::size_t at = 0;
  [[nodiscard]] std::size_t size() const { return bytes.size() * 8; }
  [[nodiscard]] std::uint32_t peek(std::size_t from, unsigned count) const {
    std::uint32_t out = 0;
    for (unsigned i = 0; i < count && from + i < size(); ++i) {
      out |= (std::to_integer<std::uint32_t>(bytes[(from + i) / 8]) >> ((from + i) % 8) & 1u) << i;
    }
    return out;
  }
  std::uint32_t take(unsigned count) {
    const std::uint32_t n = peek(at, count);
    at += count;
    return n;
  }
};
struct BitsOut {
  Bytes bytes;
  std::size_t at = 0;
  std::uint32_t put(std::uint32_t n, unsigned count) {
    for (unsigned i = 0; i < count; ++i, ++at) {
      if (at % 8 == 0) bytes.push_back(std::byte{0});
      if (n >> i & 1) bytes.back() |= static_cast<std::byte>(1u << (at % 8));
    }
    return n;
  }
};
struct Book {
  BitsIn bits;
  std::size_t length = 0;
};

const std::vector<Book>& all_books() {
  static const std::vector<Book> books = [] {
    std::vector<Book> out;
    for (unsigned n = 0;; ++n) {
      oggpack_buffer b;
      oggpack_writeinit(&b);
      if (en_vorbis_put_book(n, &b) != 0) {
        oggpack_writeclear(&b);
        break;
      }
      const auto bytes = std::as_bytes(std::span(b.buffer, static_cast<std::size_t>(oggpack_bytes(&b))));
      out.push_back({{Bytes(bytes.begin(), bytes.end())}, static_cast<std::size_t>(oggpack_bits(&b))});
      oggpack_writeclear(&b);
    }
    return out;
  }();
  return books;
}

// The number of the book that stands next in a plain head. Every book tells its own length, so there is one alone.
std::uint32_t next_book(BitsIn& in) {
  const std::vector<Book>& books = all_books();
  for (std::uint32_t n = 0; n < books.size(); ++n) {
    const Book& b = books[n];
    std::size_t same = 0;
    while (same < b.length) {
      const auto count = static_cast<unsigned>(std::min<std::size_t>(32, b.length - same));
      if (in.peek(in.at + same, count) != b.bits.peek(same, count)) break;
      same += count;
    }
    if (same < b.length) continue;
    in.at += b.length;
    return n;
  }
  FAIL("a book of the encoder's that is none of the table's");
  return 0;
}

// The plain stream's third head without what is always the same in it.
Bytes packed_head(const Bytes& plain, std::vector<bool>& modes) {
  BitsIn in{plain, 7 * 8};
  BitsOut out;
  const auto same = [&](unsigned count) { return out.put(in.take(count), count); };
  const std::uint32_t books = same(8) + 1;
  for (std::uint32_t b = 0; b < books; ++b) out.put(next_book(in), 10);
  REQUIRE(in.take(6) == 0);
  REQUIRE(in.take(16) == 0);
  const std::uint32_t floors = same(6) + 1;
  for (std::uint32_t f = 0; f < floors; ++f) {
    REQUIRE(in.take(16) == 1);
    std::vector<std::uint32_t> classes(same(5)), wide;
    for (auto& c : classes) c = same(4);
    const std::uint32_t count = classes.empty() ? 0 : *std::max_element(classes.begin(), classes.end()) + 1;
    for (std::uint32_t c = 0; c < count; ++c) {
      wide.push_back(same(3) + 1);
      const std::uint32_t sub = same(2);
      if (sub != 0) same(8);
      for (std::uint32_t k = 0; k < 1u << sub; ++k) same(8);
    }
    same(2);
    const std::uint32_t range = same(4);
    for (const std::uint32_t c : classes) {
      for (std::uint32_t k = 0; k < wide[c]; ++k) same(range);
    }
  }
  const std::uint32_t residues = same(6) + 1;
  for (std::uint32_t r = 0; r < residues; ++r) {
    out.put(in.take(16), 2);
    same(24), same(24), same(24);
    const std::uint32_t classes = same(6) + 1;
    same(8);
    int used = 0;
    for (std::uint32_t c = 0; c < classes; ++c) {
      used += std::popcount(same(3));
      if (same(1) != 0) used += std::popcount(same(5));
    }
    for (int k = 0; k < used; ++k) same(8);
  }
  const std::uint32_t mappings = same(6) + 1;
  for (std::uint32_t m = 0; m < mappings; ++m) {
    REQUIRE(in.take(16) == 0);
    const std::uint32_t submaps = same(1) != 0 ? same(4) + 1 : 1;
    REQUIRE(same(1) == 0);  // one channel has nothing to be coupled with
    same(2);
    if (submaps > 1) same(4);
    for (std::uint32_t s = 0; s < submaps; ++s) same(8), same(8), same(8);
  }
  const std::uint32_t count = same(6) + 1;
  for (std::uint32_t m = 0; m < count; ++m) {
    modes.push_back(same(1) != 0);
    REQUIRE(in.take(32) == 0);
    same(8);
  }
  REQUIRE(in.take(1) == 1);
  return out.bytes;
}

// A packet without its first bit and, for a large block, without the two that tell of its neighbours.
Bytes packed(const Bytes& plain, const std::vector<bool>& modes, Spoken& told) {
  BitsIn in{plain};
  BitsOut out;
  REQUIRE(in.take(1) == 0);
  const auto wide = static_cast<unsigned>(std::bit_width(modes.size() - 1));
  const std::uint32_t mode = out.put(in.take(wide), wide);
  ++(modes.at(mode) ? told.large : told.small);
  if (modes[mode]) in.take(2);
  while (in.at < in.size()) out.put(in.take(1), 1);
  return out.bytes;
}

void put(Bytes& b, std::uint64_t n, std::size_t bytes) {
  for (std::size_t i = 0; i < bytes; ++i, n >>= 8) b.push_back(static_cast<std::byte>(n & 0xff));
}
void part(Bytes& b, std::string_view name, const Bytes& bytes) {
  for (const char c : name) put(b, static_cast<unsigned char>(c), 1);
  put(b, bytes.size(), 4);
  b.insert(b.end(), bytes.begin(), bytes.end());
}

Bytes bytes_of(const ogg_packet& p) {
  const auto b = std::as_bytes(std::span(p.packet, static_cast<std::size_t>(p.bytes)));
  return Bytes(b.begin(), b.end());
}

std::vector<std::int16_t> decoded(const std::vector<Bytes>& heads, const std::vector<Bytes>& packets, std::size_t most) {
  vorbis_info vi;
  vorbis_comment vc;
  vorbis_info_init(&vi), vorbis_comment_init(&vc);
  std::int64_t number = 0;
  const auto as_packet = [&](const Bytes& bytes) {
    ogg_packet p{};
    // SAFETY: libvorbis takes a packet's bytes by a pointer to unsigned char, and reads them alone.
    p.packet = const_cast<unsigned char*>(reinterpret_cast<const unsigned char*>(bytes.data()));
    p.bytes = static_cast<long>(bytes.size()), p.b_o_s = number == 0, p.packetno = number++;
    return p;
  };
  for (const Bytes& h : heads) {
    ogg_packet p = as_packet(h);
    REQUIRE(vorbis_synthesis_headerin(&vi, &vc, &p) == 0);
  }
  vorbis_dsp_state vd;
  vorbis_block vb;
  REQUIRE(vorbis_synthesis_init(&vd, &vi) == 0);
  vorbis_block_init(&vd, &vb);
  std::vector<std::int16_t> out;
  for (const Bytes& b : packets) {
    ogg_packet p = as_packet(b);
    REQUIRE(vorbis_synthesis(&vb, &p) == 0);
    REQUIRE(vorbis_synthesis_blockin(&vd, &vb) == 0);
    float** pcm = nullptr;
    for (int n = 0; (n = vorbis_synthesis_pcmout(&vd, &pcm)) > 0; vorbis_synthesis_read(&vd, n)) {
      for (int i = 0; i < n && out.size() < most; ++i) {
        out.push_back(static_cast<std::int16_t>(std::lrint(std::clamp(pcm[0][i], -1.0f, 1.0f) * 32'767.0f)));
      }
    }
  }
  vorbis_block_clear(&vb), vorbis_dsp_clear(&vd), vorbis_comment_clear(&vc), vorbis_info_clear(&vi);
  return out;
}

}  // namespace

Spoken spoken(std::uint32_t rate, const std::vector<float>& sound, float quality) {
  vorbis_info vi;
  vorbis_comment vc;
  vorbis_dsp_state vd;
  vorbis_block vb;
  vorbis_info_init(&vi);
  REQUIRE(vorbis_encode_init_vbr(&vi, 1, static_cast<long>(rate), quality) == 0);
  vorbis_comment_init(&vc);
  REQUIRE(vorbis_analysis_init(&vd, &vi) == 0);
  vorbis_block_init(&vd, &vb);
  ogg_packet head[3];
  REQUIRE(vorbis_analysis_headerout(&vd, &vc, &head[0], &head[1], &head[2]) == 0);
  const std::vector<Bytes> heads{bytes_of(head[0]), bytes_of(head[1]), bytes_of(head[2])};
  std::vector<Bytes> plain;
  const auto collect = [&] {
    while (vorbis_analysis_blockout(&vd, &vb) == 1) {
      REQUIRE(vorbis_analysis(&vb, nullptr) == 0);
      REQUIRE(vorbis_bitrate_addblock(&vb) == 0);
      for (ogg_packet p; vorbis_bitrate_flushpacket(&vd, &p) == 1;) plain.push_back(bytes_of(p));
    }
  };
  for (std::size_t at = 0; at < sound.size(); at += 1'024) {
    const std::size_t n = std::min<std::size_t>(1'024, sound.size() - at);
    float** const into = vorbis_analysis_buffer(&vd, 1'024);
    std::copy_n(sound.begin() + static_cast<std::ptrdiff_t>(at), n, into[0]);
    vorbis_analysis_wrote(&vd, static_cast<int>(n));
    collect();
  }
  vorbis_analysis_wrote(&vd, 0);
  collect();
  const auto small = static_cast<std::uint8_t>(std::bit_width(static_cast<unsigned>(vorbis_info_blocksize(&vi, 0))) - 1);
  const auto large = static_cast<std::uint8_t>(std::bit_width(static_cast<unsigned>(vorbis_info_blocksize(&vi, 1))) - 1);
  vorbis_block_clear(&vb), vorbis_dsp_clear(&vd), vorbis_comment_clear(&vc), vorbis_info_clear(&vi);

  Spoken out;
  out.plain = decoded(heads, plain, sound.size());
  std::vector<bool> modes;
  Bytes data;
  const Bytes set_up = packed_head(heads[2], modes);
  put(data, set_up.size(), 2);
  data.insert(data.end(), set_up.begin(), set_up.end());
  const std::size_t first = data.size();
  std::size_t largest = 0;
  for (const Bytes& p : plain) {
    const Bytes own = packed(p, modes, out);
    largest = std::max(largest, own.size());
    put(data, own.size(), 2);
    data.insert(data.end(), own.begin(), own.end());
  }
  Bytes format, inner;
  put(format, 0xffff, 2), put(format, 1, 2), put(format, rate, 4), put(format, 9'000, 4), put(format, 0, 4);
  put(format, 0x30, 2), put(format, 0, 2), put(format, 0x4104, 4);
  put(format, sound.size(), 4), put(format, 0, 4), put(format, data.size(), 4), put(format, 0, 8), put(format, first, 4);
  put(format, largest, 2), put(format, 0, 14), put(format, small, 1), put(format, large, 1);
  REQUIRE(format.size() == 0x42);
  for (const char c : std::string_view("WAVE")) put(inner, static_cast<unsigned char>(c), 1);
  part(inner, "fmt ", format), part(inner, "data", data);
  part(out.recording, "RIFF", inner);
  return out;
}

std::vector<float> murmur(std::uint32_t rate, double seconds, double pitch) {
  std::vector<float> out(static_cast<std::size_t>(rate * seconds));
  for (std::size_t i = 0; i < out.size(); ++i) {
    const double t = static_cast<double>(i) / rate, turn = 2 * std::numbers::pi * t;
    const double loud = 0.5 + 0.5 * std::sin(turn * 2.5);
    double s = 0;
    for (int k = 1; k <= 6; ++k) s += std::sin(turn * pitch * k) / k;
    out[i] = static_cast<float>(0.2 * loud * s);
    if (i % (rate / 3) == rate / 7) out[i] = 0.9f;
  }
  return out;
}

}  // namespace invented
