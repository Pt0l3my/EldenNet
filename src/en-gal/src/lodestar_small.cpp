// The watch of small numbers (lodestar.hpp's SmallFound; plan 21, the place's job).
//
// What the menus' object says at the title and while a save loads, where the tape may not look: the tape takes the
// character's name out of every copy and makes none where the name cannot be read (fail closed). This watch needs
// no name: of each 32-bit word it keeps a value only where it reads below kSmall or all ones, and no letter of any
// text is such a number. A word that reads anything else is counted as having done so and never told.
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

namespace en::gal::lodestar {

namespace {

constexpr std::uint32_t kOnes = 0xFFFF'FFFFu;

std::uint64_t slot_of(const ByteSource* image, std::uint32_t rva) {
  if (image == nullptr || rva == 0) return 0;
  std::array<std::byte, 8> raw{};
  if (!image->read(rva, raw)) return 0;
  std::uint64_t at = 0;
  std::memcpy(&at, raw.data(), 8);
  return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd ? at : 0;
}

}  // namespace

struct SmallWatch::Impl {
  struct Word {
    std::uint32_t last = 0, values = 0, changes = 0, other = 0, events = 0;
    bool has_last = false, ones = false;
  };
  Options o;
  std::vector<std::vector<Word>> words;  // by object
  std::vector<std::byte> buffer;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0, due_us = 0;
  mutable std::mutex mutex;              // the tellings below, read by another thread
  std::uint32_t looks = 0, absent = 0, events_more = 0;
  std::array<std::uint32_t, kSpans> looks_by{};
  std::vector<std::uint32_t> events;

  explicit Impl(Options options) : o(std::move(options)) {
    if (o.objects.size() > kMaxObjects) o.objects.resize(kMaxObjects);
    for (Object& object : o.objects) {
      object.span = std::min(object.span & ~7u, kSpan);
      words.emplace_back(object.span / 4);
    }
    buffer.resize(kSpan);
    events.reserve(kMaxEvents * 6);
  }
};

SmallWatch::SmallWatch(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
SmallWatch::~SmallWatch() = default;

void SmallWatch::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

bool SmallWatch::due(std::uint64_t now_us) const noexcept { return now_us >= impl_->due_us; }

void SmallWatch::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  m.due_us = now_us + kEveryUs;
  const std::uint32_t span = std::min(m.marks.load(std::memory_order_acquire), kSpans - 1);
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - m.began_us) / 1000, kOnes));
  const std::lock_guard lock(m.mutex);
  ++m.looks;
  ++m.looks_by[span];
  for (std::size_t i = 0; i < m.o.objects.size(); ++i) {
    const Object& object = m.o.objects[i];
    const std::uint64_t at = slot_of(m.o.image, object.rva);
    const std::span<std::byte> raw(m.buffer.data(), object.span);
    if (at == 0 || object.span == 0 || !reader.copy_into(gt, proto::Group::Session, at, raw, 1).has_value()) {
      ++m.absent;
      continue;
    }
    for (std::uint32_t w = 0; w < object.span / 4; ++w) {
      std::uint32_t v = 0;
      std::memcpy(&v, raw.data() + std::size_t{w} * 4, 4);
      Impl::Word& word = m.words[i][w];
      if (v >= kSmall && v != kOnes) {
        // Anything else: counted, and the word has no last value to change from.
        ++word.other;
        word.has_last = false;
        continue;
      }
      if (v == kOnes) {
        word.ones = true;
      } else {
        word.values |= 1u << v;
      }
      if (word.has_last && word.last != v) {
        ++word.changes;
        if (word.events < kWordEvents && m.events.size() < kMaxEvents * 6) {
          ++word.events;
          m.events.insert(m.events.end(), {ms, span, static_cast<std::uint32_t>(i), w * 4, word.last, v});
        } else {
          ++m.events_more;
        }
      }
      word.has_last = true;
      word.last = v;
    }
  }
}

SmallFound SmallWatch::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  SmallFound f;
  f.looks = m.looks;
  f.absent = m.absent;
  const std::uint32_t spans = std::min(m.marks.load(std::memory_order_acquire), kSpans - 1) + 1;
  f.looks_by.assign(m.looks_by.begin(), m.looks_by.begin() + spans);
  for (std::size_t i = 0; i < m.words.size(); ++i) {
    for (std::size_t w = 0; w < m.words[i].size(); ++w) {
      const Impl::Word& word = m.words[i][w];
      // A word is told where it changed between two small values, or read more than one of them.
      if (word.changes == 0) continue;
      f.words.insert(f.words.end(), {static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(w * 4), word.values,
                                     word.ones ? 1u : 0u, word.changes, word.other});
    }
  }
  f.events = m.events;
  f.events_more = m.events_more;
  return f;
}

}  // namespace en::gal::lodestar
