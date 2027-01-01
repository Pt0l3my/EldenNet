#include "en/ledger/ledger.hpp"

#include <algorithm>

namespace en::ledger {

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

bool Ledger::read_plain(const Ask& ask, std::uint64_t& value, std::uint64_t now_us) noexcept {
  const std::uint32_t size = size_of(ask.place);
  const bool known = rules_.plain_us != 0 && ask.address >= plain_from_ && ask.address + size <= plain_to_ &&
                     now_us - std::min(now_us, plain_at_us_) < rules_.plain_us;
  if (!known) {
    std::uint64_t from = 0, to = 0;
    if (!memory_.plain_around(ask.address, size, from, to)) return false;
    plain_from_ = from;
    plain_to_ = to;
    plain_at_us_ = now_us;
  }
  if (memory_.read(ask.address, size, value)) return true;
  plain_to_ = 0;
  return false;
}

bool Ledger::write(const Ask& ask, std::uint64_t value) noexcept {
  if (memory_.write(ask.address, size_of(ask.place), value)) return true;
  plain_to_ = 0;
  return false;
}

bool Ledger::give(const Mutes& mutes) noexcept {
  if (stopped_ || taken_ != 0 || mutes_.longest != 0) return false;
  if (mutes.longest == 0 || mutes.longest > kMostSound || mutes.shorter > kMostSound) return false;
  mutes_ = mutes;
  return true;
}

// A number is the slot's place and how often the slot was taken before: 0, 1, 2 ... where none is free again.
Ledger::Slot* Ledger::slot(std::int32_t id) noexcept {
  if (id < 0) return nullptr;
  Slot& s = slots_[static_cast<std::size_t>(id) % kSlots];
  return s.id == id ? &s : nullptr;
}

Ledger::Slot* Ledger::free_slot() noexcept {
  const std::size_t most = std::min<std::size_t>(rules_.most, kSlots);
  if (!rules_.free_again) return taken_ < most ? &slots_[taken_] : nullptr;
  Slot* oldest = nullptr;  // of the ended ones, so that what is told of a place stands as long as it can
  for (std::size_t i = 0; i < most; ++i) {
    Slot& s = slots_[i];
    if (open_still(s)) continue;
    if (s.id < 0) return &s;
    if (oldest == nullptr || s.since_us < oldest->since_us) oldest = &s;
  }
  return oldest;
}

std::int32_t Ledger::open(const Ask& ask, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  const std::uint32_t size = size_of(ask.place);
  if (size == 0 || (rules_.kinds & bit_of(ask.place)) == 0 || !aligned(ask.address, size) || ask.ours == ask.rest) {
    return no(No::Unknown);
  }
  if (size == 4 && ((ask.rest | ask.ours) >> 32) != 0) return no(No::Unknown);
  if (!may_stand(rules_, ask.place, ask.ours, mutes_)) return no(No::Unknown);
  Slot* const free = free_slot();
  if (free == nullptr || open_count() >= rules_.most_open) return no(No::Full);
  for (const Slot& s : slots_) {
    if (!open_still(s)) continue;
    if (s.ask.address == ask.address) return no(No::Full);
    if (ask.place == Place::Look && s.ask.place == Place::Look) return no(No::Full);
  }
  if (!guarded(ask)) return no(No::Unguarded);
  std::uint64_t v = 0;
  if (!read_plain(ask, v, now_us)) return no(No::NotPlain);
  if (v != ask.rest) return no(No::NotAtRest);
  if (!write(ask, ask.ours)) return no(No::Failed);
  Slot& s = *free;
  const auto at = static_cast<std::int32_t>(&s - slots_.data());
  constexpr auto kAll = static_cast<std::int32_t>(kSlots);
  const std::int32_t id = s.id < 0 || s.id > INT32_MAX - kAll ? at : s.id + kAll;
  s = {};
  s.id = id;
  s.ask = ask;
  s.told.place = ask.place;
  s.since_us = s.seen_us = now_us;
  s.told.writes = 1;
  heard_us_ = now_us;
  ++taken_;
  return s.id;
}

std::int32_t Ledger::open_row(const RowPlace& row, std::uint32_t mute, std::array<std::int32_t, 4>& ids,
                              std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  ids.fill(-1);
  if (stopped_) return no(No::Stopped);
  const auto has = [&](Place place) { return number_of(row, place).is != kNoNumber && number_of(row, place).is != 0; };
  const bool given = mute != 0 && (mute == mutes_.longest || mute == mutes_.shorter);
  if (!given || !has(Place::LineVoice)) return no(No::Unknown);
  // Voices first: were the game to read the row between two of these, a line without its voice is still read.
  constexpr std::array kFour{Place::LineVoice, Place::LineVoiceOther, Place::LineText, Place::LineTextOther};
  const auto ours_in = [&](Place place) { return is_voice(place) ? mute : kNoNumber; };
  const auto wanted = [&](Place place) { return has(place) && number_of(row, place).is != ours_in(place); };
  const auto need = static_cast<std::uint32_t>(std::count_if(kFour.begin(), kFour.end(), wanted));
  if (open_count() + need > rules_.most_open || (!rules_.free_again && taken_ + need > rules_.most)) return no(No::Full);
  for (std::size_t i = 0; i < kFour.size(); ++i) {
    if (!wanted(kFour[i])) continue;
    const std::int32_t got = open(ask_of(row, kFour[i], ours_in(kFour[i])), now_us);
    if (got < 0) {
      for (const std::int32_t id : ids) close(id, now_us);
      ids.fill(-1);
      return got;
    }
    ids[i] = got;
  }
  return 0;
}

std::int32_t Ledger::exchange(std::int32_t id, std::uint64_t ours, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  Slot* const s = slot(id);
  if (s == nullptr || s->told.end != End::Open || s->ask.place == Place::Look || ours == s->ask.rest ||
      !may_stand(rules_, s->ask.place, ours, mutes_)) {
    return no(No::Unknown);
  }
  if (ours == s->ask.ours) return 0;
  std::uint64_t v = 0;
  if (!guarded(s->ask) || !read_plain(s->ask, v, now_us)) {
    end(*s, End::Gone, now_us);
    return no(No::Unguarded);
  }
  if (v != s->ask.ours) {
    end(*s, v == s->ask.rest ? End::Rest : End::Taken, now_us);
    return no(No::NotAtRest);
  }
  if (!write(s->ask, ours)) return no(No::Failed);
  s->ask.ours = ours;
  ++s->told.writes;
  heard_us_ = now_us;
  return 0;
}

void Ledger::end(Slot& s, End how, std::uint64_t now_us) noexcept {
  if (s.told.end == End::Leaving) s.told.leaving_ms = ms(now_us - s.leaving_us);
  s.told.end = how;
  s.told.open_ms = ms(now_us - s.since_us);
  ++ended_[static_cast<std::size_t>(how)];
}

// What stood there goes back, if ours still stands there and it is still the same place.
void Ledger::put_back(Slot& s, std::uint64_t now_us) noexcept {
  const std::uint32_t size = size_of(s.ask.place);
  std::uint64_t v = 0;
  if (!guarded(s.ask) || !read_plain(s.ask, v, now_us)) {
    return end(s, End::Gone, now_us);
  }
  if (v == s.ask.rest) return end(s, End::Rest, now_us);
  if (v != s.ask.ours) return end(s, End::Taken, now_us);
  if (!write(s.ask, s.ask.rest) || !memory_.read(s.ask.address, size, v)) {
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
  const bool look = s.ask.place == Place::Look;
  if (!look && now_us - s.seen_us < rules_.row_every_us) return;
  s.seen_us = now_us;
  std::uint64_t v = 0;
  if (!guarded(s.ask) || !read_plain(s.ask, v, now_us)) {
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
  if (!write(s.ask, s.ask.ours)) return end(s, End::Gone, now_us);
  ++s.told.writes;
}

void Ledger::tick(std::uint64_t now_us) noexcept {
  const bool silent = now_us > heard_us_ && now_us - heard_us_ > rules_.silent_us;
  for (Slot& s : slots_) {
    if (!open_still(s)) continue;
    const std::uint64_t most = s.ask.place == Place::Look ? rules_.look_us : rules_.row_us;
    if (silent) {
      let_go(s, now_us, true);
    } else if (s.told.end == End::Leaving && now_us - s.leaving_us > rules_.leave_us) {
      put_back(s, now_us);
    } else if (s.told.end == End::Open && now_us - s.since_us > most) {
      let_go(s, now_us, false);
    } else {
      look_at(s, now_us);
    }
  }
}

void Ledger::close(std::int32_t id, std::uint64_t now_us) noexcept {
  if (Slot* const s = slot(id)) let_go(*s, now_us, false);
}

void Ledger::close_all(std::uint64_t now_us) noexcept {
  for (Slot& s : slots_) let_go(s, now_us, false);
}

void Ledger::stop(std::uint64_t now_us) noexcept {
  stopped_ = true;
  for (Slot& s : slots_) let_go(s, now_us, true);
}

bool Ledger::look_open() const noexcept {
  return std::any_of(slots_.begin(), slots_.end(),
                     [](const Slot& s) { return open_still(s) && s.ask.place == Place::Look; });
}

std::uint32_t Ledger::open_count() const noexcept {
  return static_cast<std::uint32_t>(std::count_if(slots_.begin(), slots_.end(), open_still));
}

Told Ledger::told(std::int32_t id) const noexcept {
  if (id < 0) return {};
  const Slot& s = slots_[static_cast<std::size_t>(id) % kSlots];
  return s.id == id ? s.told : Told{};
}

}  // namespace en::ledger
