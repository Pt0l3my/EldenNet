#include "invented_ogg.hpp"

#include <doctest.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisenc.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

// libvorbis 1.3.7's encoder leaks once with six channels: the short blocks and the long ones share a residue there, its
// set-up makes it for each (vorbisenc.c, vorbis_encode_map_n_res_setup), and forgets the first. The tests alone have the
// encoder, so the leak checker passes over that one place and sees all the rest.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() { return "leak:vorbis_encode_residue_setup\n"; }
#endif
#endif

namespace invented {
namespace {

void put(Bytes& out, std::uint64_t value, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xff));
}

// Ogg's sum over a page: the usual 32 bits, the highest first, from 0.
std::uint32_t sum_of(const Bytes& page) {
  std::uint32_t sum = 0;
  for (const std::byte b : page) {
    sum ^= std::to_integer<std::uint32_t>(b) << 24;
    for (int i = 0; i < 8; ++i) sum = (sum << 1) ^ ((sum >> 31) != 0 ? 0x04c1'1db7u : 0u);
  }
  return sum;
}

struct Page {
  Bytes laces, body;
  std::int64_t place = -1;  // no packet ends on it
  bool within = false;      // it begins inside a packet
};

}  // namespace

Bytes ogg_pages(const std::vector<OggPacket>& packets, std::uint32_t serial, std::size_t each) {
  std::vector<Page> pages(1);
  for (std::size_t p = 0; p < packets.size(); ++p) {
    if (p == 1 || pages.back().body.size() >= each) pages.emplace_back();
    const Bytes& whole = packets[p].bytes;
    for (std::size_t at = 0;; at += 255) {
      if (pages.back().laces.size() == 255 || (at != 0 && pages.back().body.size() >= each)) {
        pages.emplace_back().within = at != 0;
      }
      const std::size_t n = std::min<std::size_t>(255, whole.size() - at);
      const auto from = whole.begin() + static_cast<std::ptrdiff_t>(at);
      put(pages.back().laces, n, 1);
      pages.back().body.insert(pages.back().body.end(), from, from + static_cast<std::ptrdiff_t>(n));
      if (n < 255) break;
    }
    pages.back().place = packets[p].place;
  }
  Bytes out;
  for (std::size_t i = 0; i < pages.size(); ++i) {
    const Page& page = pages[i];
    Bytes own;
    for (const char c : {'O', 'g', 'g', 'S'}) put(own, static_cast<unsigned char>(c), 1);
    put(own, 0, 1), put(own, (page.within ? 1u : 0u) | (i == 0 ? 2u : 0u) | (i + 1 == pages.size() ? 4u : 0u), 1);
    put(own, static_cast<std::uint64_t>(page.place), 8), put(own, serial, 4), put(own, i, 4), put(own, 0, 4);
    put(own, page.laces.size(), 1);
    own.insert(own.end(), page.laces.begin(), page.laces.end());
    own.insert(own.end(), page.body.begin(), page.body.end());
    const std::uint32_t sum = sum_of(own);
    for (std::size_t b = 0; b < 4; ++b) own[22 + b] = static_cast<std::byte>(sum >> (8 * b) & 0xff);
    out.insert(out.end(), own.begin(), own.end());
  }
  return out;
}

std::vector<OggPacket> ogg_vorbis(const OggSpec& spec) {
  vorbis_info vi;
  vorbis_comment vc;
  vorbis_dsp_state vd;
  vorbis_block vb;
  vorbis_info_init(&vi);
  REQUIRE(vorbis_encode_init_vbr(&vi, spec.channels, static_cast<long>(spec.rate), 0.4f) == 0);
  vorbis_comment_init(&vc);
  if (spec.words != 0) vorbis_comment_add(&vc, std::string(spec.words, 'x').c_str());
  REQUIRE(vorbis_analysis_init(&vd, &vi) == 0);
  vorbis_block_init(&vd, &vb);
  std::vector<OggPacket> out;
  const auto keep = [&](const ogg_packet& p) {
    Bytes b;
    for (long i = 0; i < p.bytes; ++i) b.push_back(static_cast<std::byte>(p.packet[i]));
    out.push_back({std::move(b), p.granulepos});
  };
  ogg_packet head[3];
  REQUIRE(vorbis_analysis_headerout(&vd, &vc, &head[0], &head[1], &head[2]) == 0);
  for (ogg_packet& p : head) p.granulepos = 0, keep(p);
  const auto many = static_cast<int>(std::lround(spec.seconds * spec.rate));
  for (int at = 0, n = 0; at <= many; at += std::max(n, 1)) {
    n = std::min(1'024, many - at);  // 0 at the end, which tells the encoder so
    float** const into = vorbis_analysis_buffer(&vd, 1'024);
    for (int i = 0; i < n; ++i) {
      const double s = spec.level * std::sin(2 * std::numbers::pi * spec.tone * (at + i) / spec.rate);
      for (int c = 0; c < spec.channels; ++c) into[c][i] = static_cast<float>(s);
    }
    vorbis_analysis_wrote(&vd, n);
    while (vorbis_analysis_blockout(&vd, &vb) == 1) {
      REQUIRE(vorbis_analysis(&vb, nullptr) == 0);
      REQUIRE(vorbis_bitrate_addblock(&vb) == 0);
      for (ogg_packet p; vorbis_bitrate_flushpacket(&vd, &p) == 1;) keep(p);
    }
  }
  vorbis_block_clear(&vb), vorbis_dsp_clear(&vd), vorbis_comment_clear(&vc), vorbis_info_clear(&vi);
  return out;
}

}  // namespace invented
