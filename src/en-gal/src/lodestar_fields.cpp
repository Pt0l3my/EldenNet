// The watch of listed fields (lodestar.hpp's FieldsFound; the twenty-fourth read-only round).
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <utility>

namespace en::gal::lodestar {

namespace {

std::uint64_t word_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  std::memcpy(&v, bytes.data() + at, 8);
  return v;
}
std::uint32_t field_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint32_t v = 0;
  std::memcpy(&v, bytes.data() + at, 4);
  return v;
}
bool plausible(std::uint64_t at) { return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd; }

std::uint64_t slot_value(const ByteSource* image, std::uint32_t rva) {
  if (image == nullptr || rva == 0) return 0;
  std::array<std::byte, 8> raw{};
  if (!image->read(rva, raw)) return 0;
  const std::uint64_t at = word_at(raw, 0);
  return plausible(at) ? at : 0;
}

}  // namespace

struct FieldWatch::Impl {
  struct Kept {
    Field f;
    bool has_last = false;
    std::uint32_t last = 0;
    FieldTold told;
    std::array<std::uint32_t, kValues> values{};
  };
  Options o;
  std::vector<Kept> kept;
  std::vector<std::byte> buffer;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0;        // the first look: the clock's start
  std::uint64_t fast_due_us = 0, slow_due_us = 0;
  mutable std::mutex mutex;          // the tellings below, read by another thread
  std::uint32_t fast_passes = 0, slow_passes = 0, absent = 0;
  std::array<std::uint64_t, kSpans> mark_us{};

  explicit Impl(Options options) : o(std::move(options)) {
    if (o.fields.size() > kMaxFields) o.fields.resize(kMaxFields);
    buffer.resize(std::max(kStaticSpan, kPlayerSpan));
    kept.reserve(o.fields.size());
    for (const Field& f : o.fields) {
      const bool behind = f.kind == kStatic && f.via != kNoVia;
      const std::uint32_t span = behind ? kViaSpan : f.kind == kStatic ? kStaticSpan : kPlayerSpan;
      if (f.offset % 4 != 0 || f.offset + 4 > span) continue;
      if (behind && (f.via % 8 != 0 || f.via + 8 > kViaSpan)) continue;
      Kept k;
      k.f = f;
      k.told.kind = f.kind;
      k.told.id = f.id;
      k.told.rva = f.rva;
      k.told.offset = f.offset;
      k.told.bit = std::min<std::uint32_t>(f.bit, 32);
      k.told.fast = f.fast;
      k.told.via = behind ? f.via : kNoVia;
      k.told.looks_by.assign(kSpans, 0);
      k.told.set_by.assign(kSpans, 0);
      k.told.changes_by.assign(kSpans, 0);
      if (f.values) k.told.values.reserve(kValues);
      if (f.times) k.told.change_ms.reserve(kEvents);
      if (f.times && f.values) k.told.change_to.reserve(kEvents);
      kept.push_back(std::move(k));
    }
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }

  // One look at a field in a copy of its object, the copy beginning `from` bytes into the object.
  void look(Kept& k, std::span<const std::byte> bytes, std::uint64_t now_us, std::uint32_t from = 0) {
    if (k.f.offset < from || k.f.offset - from + 4 > bytes.size()) return;
    std::uint32_t v = field_at(bytes, k.f.offset - from);
    if (k.told.bit < 32) v = (v >> k.told.bit) & 1u;
    const std::uint32_t span = span_now();
    ++k.told.looks;
    ++k.told.looks_by[span];
    if (v != 0) {
      ++k.told.set;
      ++k.told.set_by[span];
    }
    if (k.told.values_seen <= kValues) {
      const auto end = k.values.begin() + std::min<std::size_t>(k.told.values_seen, kValues);
      if (std::find(k.values.begin(), end, v) == end) {
        if (k.told.values_seen < kValues) {
          k.values[k.told.values_seen] = v;
          if (k.f.values) k.told.values.push_back(v);
        }
        ++k.told.values_seen;  // kValues + 1: more than the list holds
      }
    }
    if (k.has_last && v != k.last) {
      ++k.told.changes;
      ++k.told.changes_by[span];
      if (v == k.last + 1) ++k.told.rose;
      if (k.f.times && k.told.change_ms.size() < kEvents) {
        k.told.change_ms.push_back(static_cast<std::uint32_t>((now_us - began_us) / 1000));
        if (k.f.values) k.told.change_to.push_back(v);
      }
    }
    k.has_last = true;
    k.last = v;
  }

  bool copy(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t address, std::uint32_t bytes) {
    if (!plausible(address)) return false;
    return reader.copy_into(gt, proto::Group::Session, address, std::span<std::byte>(buffer.data(), bytes), 8)
        .has_value();
  }

  // The fields of one static's object, or of the main player's, that are due: one copy for all of them.
  void pass(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us, bool fast) {
    std::array<std::pair<std::uint32_t, std::uint32_t>, kMaxFields> done{};  // the objects read in this pass
    std::size_t done_count = 0;
    bool player_tried = false, player_there = false;
    for (std::size_t i = 0; i < kept.size(); ++i) {
      if (kept[i].f.fast != fast) continue;
      const Field& f = kept[i].f;
      if (f.kind == kStatic) {
        // One copy for all the due fields of one object: the static's own, or the one behind one pointer of it.
        const auto same = [&](const Kept& k) {
          return k.f.kind == kStatic && k.f.rva == f.rva && k.told.via == kept[i].told.via && k.f.fast == fast;
        };
        const std::pair<std::uint32_t, std::uint32_t> key{f.rva, kept[i].told.via};
        if (std::find(done.begin(), done.begin() + done_count, key) != done.begin() + done_count) continue;
        done[done_count++] = key;
        std::uint32_t low = 0xFFFF'FFFFu, need = 0;
        for (const Kept& k : kept) {
          if (!same(k)) continue;
          low = std::min(low, k.f.offset & ~7u);
          need = std::max(need, k.f.offset + 4);
        }
        need = (need + 7) & ~7u;
        std::uint64_t object = slot_value(o.image, f.rva);
        const std::uint32_t via = kept[i].told.via;
        if (via == kNoVia) {
          low = 0;  // the static's own object from its start, as since the twenty-fourth round
        } else {
          // The one pointer, read once in this look; nothing, or not readable, and these fields have no value now.
          std::uint64_t behind = 0;
          if (object != 0 && copy(gt, reader, object + via, 8)) {
            behind = word_at(std::span<const std::byte>(buffer.data(), 8), 0);
          }
          object = plausible(behind) ? behind + low : 0;
          need -= low;
        }
        if (object == 0 || !copy(gt, reader, object, need)) {
          if (via != kNoVia) {
            const std::lock_guard lock(mutex);
            for (Kept& k : kept) {
              if (same(k)) ++k.told.no_way;
            }
          }
          continue;
        }
        const std::lock_guard lock(mutex);
        for (Kept& k : kept) {
          if (same(k)) look(k, std::span<const std::byte>(buffer.data(), need), now_us, low);
        }
      } else if (!player_tried) {
        player_tried = true;
        std::uint32_t need = 0;
        for (const Kept& k : kept) {
          if (k.f.kind == kPlayer && k.f.fast == fast) need = std::max(need, k.f.offset + 4);
        }
        need = (need + 7) & ~7u;
        const std::uint64_t manager = slot_value(o.image, o.manager_slot);
        std::uint64_t player = 0;
        if (manager != 0 && copy(gt, reader, manager + o.main_player_word, 8)) {
          player = word_at(std::span<const std::byte>(buffer.data(), 8), 0);
        }
        if (!plausible(player) || !copy(gt, reader, player, need)) continue;
        player_there = true;
        const std::lock_guard lock(mutex);
        for (Kept& k : kept) {
          if (k.f.kind == kPlayer && k.f.fast == fast) look(k, std::span<const std::byte>(buffer.data(), need), now_us);
        }
      }
    }
    const std::lock_guard lock(mutex);
    ++(fast ? fast_passes : slow_passes);
    if (player_tried && !player_there) ++absent;
  }
};

FieldWatch::FieldWatch(Options options) : impl_(std::make_unique<Impl>(std::move(options))) {}
FieldWatch::~FieldWatch() = default;

void FieldWatch::mark(std::uint64_t now_us) noexcept {
  Impl& m = *impl_;
  const std::uint32_t n = m.marks.load(std::memory_order_acquire);
  if (n < kSpans) m.mark_us[n] = now_us;
  m.marks.store(n + 1, std::memory_order_release);
}

bool FieldWatch::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return now_us >= m.fast_due_us || now_us >= m.slow_due_us;
}

void FieldWatch::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  // A look's turn comes by the clock, not by the look before: the stepping thread's steps are a third of a
  // tenth of a second apart, and a turn counted from the look would come every fourth step, not every third.
  if (now_us >= m.fast_due_us) {
    m.fast_due_us = std::max(m.fast_due_us + kFastUs, now_us + kFastUs / 2);
    m.pass(gt, reader, now_us, true);
  }
  if (now_us >= m.slow_due_us) {
    m.slow_due_us = std::max(m.slow_due_us + kSlowUs, now_us + kSlowUs / 2);
    m.pass(gt, reader, now_us, false);
  }
}

FieldsFound FieldWatch::found() const {
  const Impl& m = *impl_;
  FieldsFound out;
  const std::uint32_t marks = std::min(m.marks.load(std::memory_order_acquire), kSpans);
  const std::lock_guard lock(m.mutex);
  out.fast_passes = m.fast_passes;
  out.slow_passes = m.slow_passes;
  out.absent = m.absent;
  for (std::uint32_t i = 0; i < marks; ++i) {
    const std::uint64_t at = m.mark_us[i];
    out.mark_ms.push_back(m.began_us != 0 && at >= m.began_us ? static_cast<std::uint32_t>((at - m.began_us) / 1000) : 0);
  }
  out.fields.reserve(m.kept.size());
  for (const Impl::Kept& k : m.kept) out.fields.push_back(k.told);
  return out;
}

}  // namespace en::gal::lodestar
