#include "en/shell/hushed.hpp"

#include <algorithm>
#include <utility>

namespace en::shell {

core::HushNow now_of(const HushTold& told) {
  core::HushNow out;
  if (told.stopped) return out;
  for (const std::uint32_t ms : told.lengths_ms) {
    if (ms != 0) out.lengths_ms.push_back(ms);
  }
  out.held.assign(told.held.begin(), told.held.begin() + std::min<std::size_t>(told.rows, told.held.size()));
  return out;
}

void Hushed::order(const HushOrder& order, std::uint64_t now_ms) noexcept {
  sounds(order.sounds);
  if (order.on) {
    want(std::span(order.rows).first(std::min<std::size_t>(order.count, order.rows.size())), now_ms);
  } else {
    leave();
  }
}

void Hushed::sounds(std::span<const SilentSound> found) noexcept {
  if (sounds_[0].number != 0) return;
  std::size_t n = 0;
  for (const SilentSound& s : found) {
    if (s.number == 0 || s.ms == 0 || n == sounds_.size() || (n != 0 && sounds_[0].ms == s.ms)) continue;
    sounds_[n++] = s;
  }
}

std::uint32_t Hushed::sound_of(std::uint32_t ms) const noexcept {
  const auto at = std::ranges::find_if(sounds_, [&](const SilentSound& s) { return s.number != 0 && s.ms == ms; });
  return at == sounds_.end() ? 0 : at->number;
}

void Hushed::want(std::span<const core::Hush> list, std::uint64_t now_ms, std::uint32_t lease_ms) noexcept {
  until_ms_ = now_ms + lease_ms;
  for (Row& r : rows()) r.wanted = false;
  for (const core::Hush& h : list.first(std::min(list.size(), kMostRows))) {
    const auto at = std::ranges::find_if(rows(), [&](const Row& r) { return r.line == h.line; });
    if (at != rows().end()) {
      at->wanted = true;
      at->ms = h.ms;
    } else if (h.line != 0 && used_ < rows_.size()) {  // no room: with the next list, once the old ones are back
      Row& r = rows_[used_++];
      r = Row{};
      r.line = h.line;
      r.ms = h.ms;
      r.wanted = true;
    }
  }
}

bool Hushed::step(std::uint32_t said, std::uint64_t now_ms) noexcept {
  HushTold is = told_;
  hand_.heard();
  is.stopped = hand_.stopped();
  if (now_ms >= until_ms_ || is.stopped) {
    for (Row& r : rows()) r.wanted = false;
  }
  for (Row& r : rows()) {
    if (r.id >= 0 && !hand_.stands(r.id)) {
      // Taken back by the game, or by the hand: what stands there now isn't ours to touch.
      r.id = -1;
      r.again_ms = now_ms + kAgainMs;
      ++is.count.lost;
    }
    if (!r.wanted && r.id >= 0) hand_.let_go(std::exchange(r.id, -1));
  }
  used_ = static_cast<std::size_t>(std::ranges::remove_if(rows(), [](const Row& r) { return !r.wanted; }).begin() -
                                   rows().begin());
  std::size_t held = static_cast<std::size_t>(std::ranges::count_if(rows(), [](const Row& r) { return r.id >= 0; }));
  for (Row& r : rows()) {
    const std::uint32_t sound = sound_of(r.ms);
    if (r.line == said) {
      if (r.id < 0 && !std::exchange(r.late, true)) ++is.count.late;
      continue;
    }
    if (sound == 0) continue;
    if (r.id >= 0) {
      if (r.has_ms != r.ms && hand_.change(r.id, sound)) {
        r.has_ms = r.ms;
        ++is.count.changed;
      }
      continue;
    }
    if (held >= kMostRows || now_ms < r.again_ms) continue;
    r.id = hand_.hold(r.line, sound);
    if (r.id < 0) {
      r.again_ms = now_ms + kAgainMs;
      ++is.count.refused;
      continue;
    }
    r.has_ms = r.ms;
    ++held;
    ++is.count.held;
  }
  is.count.most = std::max(is.count.most, static_cast<std::uint32_t>(held));
  is.lengths_ms = {sounds_[0].ms, sounds_[1].ms};
  is.held = {};
  is.rows = 0;
  for (const Row& r : rows()) {
    if (r.id >= 0) is.held[is.rows++] = r.line;  // never more than kMostRows are held
  }
  if (is == told_) return false;
  told_ = is;
  return true;
}

void Hushed::leave() noexcept {
  for (Row& r : rows()) {
    if (r.id >= 0) hand_.let_go(r.id);
  }
  used_ = 0;
  until_ms_ = 0;
}

}  // namespace en::shell
