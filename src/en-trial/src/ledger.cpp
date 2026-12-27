#include "en/trial/trial.hpp"

namespace en::trial {

namespace {

std::uint32_t ms(std::uint64_t us) noexcept { return static_cast<std::uint32_t>(us / 1000); }

bool aligned(std::uint64_t address, std::uint32_t size) noexcept { return address != 0 && address % size == 0; }

}  // namespace

bool Ledger::guarded(const Ask& ask) noexcept {
  if (ask.guards == 0 || ask.guards > 3) return false;
  for (std::uint32_t i = 0; i < ask.guards; ++i) {
    const Guard& g = ask.guard[i];
    std::uint64_t v = 0;
    if ((g.size != 4 && g.size != 8) || !aligned(g.address, g.size) || !memory_.read(g.address, g.size, v) ||
        v != g.value) {
      return false;
    }
  }
  return true;
}

bool Ledger::give(const Mutes& mutes) noexcept {
  if (stopped_ || used_ != 0 || mutes_.longest != 0) return false;
  if (mutes.longest == 0 || mutes.longest > kMostSound || mutes.shorter > kMostSound) return false;
  mutes_ = mutes;
  return true;
}

std::int32_t Ledger::open(const Ask& ask, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  const std::uint32_t size = size_of(ask.place);
  if (size == 0 || !aligned(ask.address, size) || ask.ours == ask.rest) return no(No::Unknown);
  if (size == 4 && ((ask.rest | ask.ours) >> 32) != 0) return no(No::Unknown);
  if (!may_stand(ask.place, ask.ours, mutes_)) return no(No::Unknown);
  if (used_ == slots_.size() || open_count() >= kPlaces) return no(No::Full);
  for (std::uint32_t i = 0; i < used_; ++i) {
    if (!open_still(slots_[i])) continue;
    if (slots_[i].ask.address == ask.address) return no(No::Full);
    if (ask.place == Place::Look && slots_[i].ask.place == Place::Look) return no(No::Full);
  }
  if (!guarded(ask)) return no(No::Unguarded);
  if (!memory_.plain(ask.address, size)) return no(No::NotPlain);
  std::uint64_t v = 0;
  if (!memory_.read(ask.address, size, v)) return no(No::NotPlain);
  if (v != ask.rest) return no(No::NotAtRest);
  Slot& s = slots_[used_];
  s = {};
  s.ask = ask;
  s.told.place = ask.place;
  s.since_us = s.seen_us = now_us;
  if (!memory_.write(ask.address, size, ask.ours)) return no(No::Failed);
  s.told.writes = 1;
  heard_us_ = now_us;
  return static_cast<std::int32_t>(used_++);
}

void Ledger::end(Slot& s, End how, std::uint64_t now_us) noexcept {
  if (s.told.end == End::Leaving) s.told.leaving_ms = ms(now_us - s.leaving_us);
  s.told.end = how;
  s.told.open_ms = ms(now_us - s.since_us);
}

// What stood there goes back, if ours still stands there and it is still the same place.
void Ledger::put_back(Slot& s, std::uint64_t now_us) noexcept {
  const std::uint32_t size = size_of(s.ask.place);
  std::uint64_t v = 0;
  if (!guarded(s.ask) || !memory_.plain(s.ask.address, size) || !memory_.read(s.ask.address, size, v)) {
    return end(s, End::Gone, now_us);
  }
  if (v == s.ask.rest) return end(s, End::Rest, now_us);
  if (v != s.ask.ours) return end(s, End::Taken, now_us);
  if (!memory_.write(s.ask.address, size, s.ask.rest) || !memory_.read(s.ask.address, size, v)) {
    return end(s, End::Gone, now_us);
  }
  end(s, v == s.ask.rest ? End::Back : End::Taken, now_us);
}

// A look is first left alone for a while, to see whether the game empties it; a row goes back at once, and so does a
// look when there is no time (`now`).
void Ledger::let_go(Slot& s, std::uint64_t now_us, bool now) noexcept {
  if (!open_still(s)) return;
  if (now || s.ask.place != Place::Look) return put_back(s, now_us);
  if (s.told.end == End::Open) {
    s.told.end = End::Leaving;
    s.leaving_us = now_us;
  }
}

void Ledger::look_at(Slot& s, std::uint64_t now_us) noexcept {
  const std::uint32_t size = size_of(s.ask.place);
  const bool look = s.ask.place == Place::Look;
  if (!look && now_us - s.seen_us < kRowEveryUs) return;
  s.seen_us = now_us;
  std::uint64_t v = 0;
  if (!guarded(s.ask) || !memory_.plain(s.ask.address, size) || !memory_.read(s.ask.address, size, v)) {
    return end(s, End::Gone, now_us);
  }
  ++s.told.looks;
  if (v == s.ask.ours) {
    if (s.told.end == End::Open) ++s.told.held;
    return;
  }
  if (v != s.ask.rest) return end(s, End::Taken, now_us);
  ++s.told.emptied;
  // Only a look is named again: the game empties it by itself. A row that is as it was has been put back by the game.
  if (!look || s.told.end == End::Leaving) return end(s, End::Rest, now_us);
  if (!memory_.write(s.ask.address, size, s.ask.ours)) return end(s, End::Gone, now_us);
  ++s.told.writes;
}

void Ledger::tick(std::uint64_t now_us) noexcept {
  const bool silent = now_us > heard_us_ && now_us - heard_us_ > kSilentUs;
  for (std::uint32_t i = 0; i < used_; ++i) {
    Slot& s = slots_[i];
    if (!open_still(s)) continue;
    const std::uint64_t most = s.ask.place == Place::Look ? kLookUs : kRowUs;
    if (silent) {
      let_go(s, now_us, true);
    } else if (s.told.end == End::Leaving && now_us - s.leaving_us > kLeaveUs) {
      put_back(s, now_us);
    } else if (s.told.end == End::Open && now_us - s.since_us > most) {
      let_go(s, now_us, false);
    } else {
      look_at(s, now_us);
    }
  }
}

void Ledger::close(std::int32_t id, std::uint64_t now_us) noexcept {
  if (id >= 0 && static_cast<std::uint32_t>(id) < used_) let_go(slots_[static_cast<std::uint32_t>(id)], now_us, false);
}

void Ledger::close_all(std::uint64_t now_us) noexcept {
  for (std::uint32_t i = 0; i < used_; ++i) let_go(slots_[i], now_us, false);
}

void Ledger::stop(std::uint64_t now_us) noexcept {
  stopped_ = true;
  for (std::uint32_t i = 0; i < used_; ++i) let_go(slots_[i], now_us, true);
}

bool Ledger::look_open() const noexcept {
  for (std::uint32_t i = 0; i < used_; ++i) {
    if (open_still(slots_[i]) && slots_[i].ask.place == Place::Look) return true;
  }
  return false;
}

std::uint32_t Ledger::open_count() const noexcept {
  std::uint32_t n = 0;
  for (std::uint32_t i = 0; i < used_; ++i) n += open_still(slots_[i]) ? 1u : 0u;
  return n;
}

Told Ledger::told(std::int32_t id) const noexcept {
  if (id < 0 || static_cast<std::uint32_t>(id) >= used_) return {};
  return slots_[static_cast<std::uint32_t>(id)].told;
}

}  // namespace en::trial
