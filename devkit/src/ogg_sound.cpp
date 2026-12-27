#include "ogg_sound.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <new>

#include "books.h"
#include "vorbis_decoder.hpp"

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;

constexpr std::size_t kAtOnce = std::size_t{64} << 10;    // bytes of the file
constexpr std::size_t kMostElse = std::size_t{1} << 20;   // bytes that belong to no page
constexpr std::size_t kValues = 4096;                     // of all channels together
// The largest of libvorbis's own books has 6,561 entries, and a stream some forty books.
constexpr long kMostEntries = 1L << 14, kMostNumbers = 1L << 22;

Fault fault_of(FaultKind kind) { return Fault{.kind = kind}; }

// libogg's way from a file to one stream's packets.
class Pages {
 public:
  explicit Pages(Bytes file) : left_(file) { ogg_sync_init(&sync_); }
  Pages(const Pages&) = delete;
  Pages& operator=(const Pages&) = delete;
  ~Pages() {
    if (followed_) ogg_stream_clear(&stream_);
    ogg_sync_clear(&sync_);
  }

  // The next page, until the file ends or too much in it is no page.
  bool next() {
    if (sync_.data == nullptr && !feed()) return false;
    for (;;) {
      const long n = ogg_sync_pageseek(&sync_, &page_);
      if (n > 0) return true;
      other_ += static_cast<std::size_t>(-n);
      if (other_ > kMostElse || (n == 0 && !feed())) return false;
    }
  }
  [[nodiscard]] bool begins_one() const { return ogg_page_bos(&page_) != 0; }
  // From here on the packets are those of the page's own stream.
  void follow() {
    if (followed_) ogg_stream_clear(&stream_);
    followed_ = false;
    if (ogg_stream_init(&stream_, ogg_page_serialno(&page_)) != 0) throw std::bad_alloc();
    followed_ = true;
    (void)ogg_stream_pagein(&stream_, &page_);
  }
  // The next packet of that stream, over as many pages as it takes; what a lost page tore is left out.
  bool packet(ogg_packet& p) {
    for (;;) {
      const int got = ogg_stream_packetout(&stream_, &p);
      if (got > 0) return true;
      if (got < 0) continue;
      if (ended_ || !next()) return false;
      if (ogg_page_serialno(&page_) != stream_.serialno) continue;
      ended_ = ogg_page_eos(&page_) != 0;
      (void)ogg_stream_pagein(&stream_, &page_);
    }
  }

 private:
  bool feed() {
    const Bytes some = left_.first(std::min(kAtOnce, left_.size()));
    if (some.empty()) return false;
    char* const into = ogg_sync_buffer(&sync_, static_cast<long>(some.size()));
    if (into == nullptr) throw std::bad_alloc();
    std::memcpy(into, some.data(), some.size());
    (void)ogg_sync_wrote(&sync_, static_cast<long>(some.size()));
    left_ = left_.subspan(some.size());
    return true;
  }

  Bytes left_;
  ogg_sync_state sync_{};
  ogg_stream_state stream_{};
  ogg_page page_{};
  std::size_t other_ = 0;
  bool followed_ = false, ended_ = false;
};

// Whether the file has a Vorbis stream: `p` is its first head then. The first pages of all streams stand first.
bool find(Pages& pages, ogg_packet& p) {
  while (pages.next() && pages.begins_one()) {
    pages.follow();
    if (pages.packet(p) && vorbis_synthesis_idheader(&p) != 0) return true;
  }
  return false;
}

// The second head, of words alone, as libvorbis wants one: by nobody, with no word.
bool no_words(VorbisDecoder& decoder) {
  std::array<unsigned char, 16> bytes = {3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1};
  ogg_packet p{};
  p.packet = bytes.data(), p.bytes = static_cast<long>(bytes.size()), p.packetno = 1;
  return decoder.head(p);
}

}  // namespace

std::optional<Fault> read_ogg(std::span<const std::byte> file,
                              const std::function<bool(std::uint32_t, std::uint32_t)>& begins,
                              const std::function<bool(std::span<const float>)>& take) {
  Pages pages(file);
  VorbisDecoder decoder;
  ogg_packet p{};
  if (!find(pages, p)) return fault_of(FaultKind::Unsupported);
  if (!decoder.head(p) || decoder.rate() <= 0) return fault_of(FaultKind::Malformed);
  const auto channels = static_cast<std::size_t>(decoder.channels());
  if (!begins(static_cast<std::uint32_t>(decoder.rate()), static_cast<std::uint32_t>(channels))) {
    return fault_of(FaultKind::Unsupported);
  }
  if (!pages.packet(p) || !no_words(decoder) || !pages.packet(p)) return fault_of(FaultKind::Malformed);
  const int fit = en_vorbis_books_fit(&p, kMostEntries, kMostNumbers);
  if (fit <= 0) return fault_of(fit == 0 ? FaultKind::TooLarge : FaultKind::Malformed);
  if (!decoder.head(p) || !decoder.begin()) return fault_of(FaultKind::Malformed);

  std::array<float, kValues> some{};
  const std::size_t step = kValues / channels;
  for (bool more = true; more && pages.packet(p);) {
    // One that is broken, or is no sound, is left out.
    (void)decoder.sound(p, [&](const float* const* each, std::size_t n) {
      for (std::size_t at = 0; more && at < n; at += step) {
        const std::size_t now = std::min(step, n - at);
        for (std::size_t c = 0; c < channels; ++c) {
          for (std::size_t i = 0; i < now; ++i) some[i * channels + c] = each[c][at + i];
        }
        more = take(std::span(some).first(now * channels));
      }
    });
  }
  return std::nullopt;
}

}  // namespace en::dk
