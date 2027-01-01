#include "en/ledger/shift.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>

namespace en::ledger {

namespace {

std::uint32_t since(std::uint64_t from_us, std::uint64_t now_us, std::uint64_t by) noexcept {
  return static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - from_us) / by, ShiftTold::kNever - 1));
}

// The number that four bytes hold; nothing where it is none that a picture's place could be.
std::optional<double> number(std::uint32_t bits, Form form) noexcept {
  const double v = form == Form::F32 ? static_cast<double>(std::bit_cast<float>(bits))
                                     : static_cast<double>(std::bit_cast<std::int32_t>(bits));
  return std::isfinite(v) && std::fabs(v) <= Shifter::kMost ? std::optional(v) : std::nullopt;
}

std::uint32_t bits_of(double v, Form form) noexcept {
  return form == Form::F32 ? std::bit_cast<std::uint32_t>(static_cast<float>(v))
                           : std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(v)));
}

}  // namespace

bool Shifter::guarded(const ShiftAsk& ask) noexcept {
  return std::ranges::all_of(ask.guard.begin(), ask.guard.begin() + ask.guards, [&](const Guard& g) {
    std::uint64_t v = 0;
    return memory_.read(g.address, g.size, v) && v == g.value;
  });
}

bool Shifter::read(std::size_t k, std::uint32_t& bits) noexcept {
  std::uint64_t v = 0;
  if (!memory_.plain(ask_.address[k], 4) || !memory_.read(ask_.address[k], 4, v)) return false;
  bits = static_cast<std::uint32_t>(v);
  return true;
}

std::int32_t Shifter::open(const ShiftAsk& ask, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  const auto within = [&](std::uint64_t at) {
    return at % 4 == 0 && at >= ask.object + 8 && at - ask.object < kMostSpan;
  };
  if (ask.object == 0 || ask.object % 8 != 0 || ask.form > Form::I32 || !within(ask.address[0]) ||
      (ask.address[1] != 0 && (!within(ask.address[1]) || ask.address[1] == ask.address[0]))) {
    return no(No::Unknown);
  }
  for (std::size_t k = 0; k < ask.by.size(); ++k) {
    if (ask.address[k] == 0) continue;
    const float by = ask.by[k];
    if (!std::isfinite(by) || std::fabs(by) < kLeastStep || std::fabs(by) > kMost) return no(No::Unknown);
    if (ask.form == Form::I32 && by != std::trunc(by)) return no(No::Unknown);
  }
  if (ask.guards < 2 || ask.guards > ask.guard.size()) return no(No::Unguarded);
  bool leads = false;
  for (std::size_t k = 0; k < ask.guards; ++k) {
    const Guard& g = ask.guard[k];
    if (g.size != 8 || g.address == 0 || g.address % 8 != 0 || g.value == 0) return no(No::Unguarded);
    leads = leads || g.value == ask.object;
  }
  if (!leads) return no(No::Unguarded);
  if (open_now() || taken_ >= std::min<std::uint32_t>(rules_.most, kTimes)) return no(No::Full);
  if (!guarded(ask)) return no(No::Unguarded);
  ask_ = ask;
  for (std::size_t k = 0; k < ask.by.size(); ++k) {
    if (ask.address[k] == 0) continue;
    if (!read(k, rest_[k])) return no(No::NotPlain);
    const auto v = number(rest_[k], ask.form);
    if (!v) return no(No::NotAtRest);
    ours_[k] = bits_of(*v + static_cast<double>(ask.by[k]), ask.form);
  }
  std::uint32_t writes = 0;
  for (std::size_t k = 0; k < ask.by.size(); ++k) {
    if (ask.address[k] == 0) continue;
    if (memory_.write(ask.address[k], 4, ours_[k])) {
      ++writes;
      continue;
    }
    if (k == 1) (void)memory_.write(ask.address[0], 4, rest_[0]);  // one alone is not what was asked for
    return no(No::Failed);
  }
  at_ = &told_[taken_];
  *at_ = {};
  at_->writes = writes;
  since_us_ = heard_us_ = now_us;
  return static_cast<std::int32_t>(taken_++);
}

void Shifter::let_go(ShiftEnd how, std::uint64_t now_us) noexcept {
  at_->end = how;
  at_->open_ms = since(since_us_, now_us, 1000);
}

// `leaves`: the last look, which puts the game's own numbers back where ours stand.
void Shifter::look(std::uint64_t now_us, bool leaves) noexcept {
  if (!guarded(ask_)) return let_go(ShiftEnd::Gone, now_us);
  ++at_->looks;
  bool wrote = false, taken = false;
  for (std::size_t k = 0; k < ask_.by.size(); ++k) {
    if (ask_.address[k] == 0) continue;
    std::uint32_t is = 0;
    if (!read(k, is)) return let_go(ShiftEnd::Gone, now_us);
    ShiftTold::Number& n = at_->number[k];
    bool theirs = false;
    if (is == ours_[k]) {
      ++n.held;
    } else if (is == rest_[k]) {
      ++n.rested;
      theirs = true;
    } else {
      const auto v = number(is, ask_.form), ours = number(ours_[k], ask_.form), rest = number(rest_[k], ask_.form);
      if (!v || !ours || !rest) {
        taken = true;  // the other one still goes back
        continue;
      }
      const double by = static_cast<double>(ask_.by[k]);
      theirs = std::fabs(*v - *ours) >= std::fabs(*v - *rest);
      ++(theirs ? n.moved : n.carried);
      rest_[k] = theirs ? is : bits_of(*v - by, ask_.form);
      ours_[k] = theirs ? bits_of(*v + by, ask_.form) : is;
    }
    if (theirs && at_->first_us == ShiftTold::kNever) at_->first_us = since(since_us_, now_us, 1);
    if (theirs == leaves) continue;  // it stands as it is to stand
    if (!memory_.write(ask_.address[k], 4, leaves ? rest_[k] : ours_[k])) return let_go(ShiftEnd::Gone, now_us);
    wrote = true;
    if (!leaves) ++at_->writes;
  }
  if (taken && !leaves) return look(now_us, true);
  if (taken) return let_go(ShiftEnd::Taken, now_us);
  if (leaves) let_go(wrote ? ShiftEnd::Back : ShiftEnd::Rest, now_us);
}

void Shifter::back(std::uint64_t now_us) noexcept {
  if (open_now()) look(now_us, true);
}

void Shifter::stop(std::uint64_t now_us) noexcept {
  stopped_ = true;
  back(now_us);
}

void Shifter::tick(std::uint64_t now_us) noexcept {
  if (!open_now()) return;
  const bool silent = now_us > heard_us_ && now_us - heard_us_ > rules_.silent_us;
  look(now_us, silent || (rules_.most_us != 0 && now_us - since_us_ > rules_.most_us));
}

ShiftTold Shifter::told(std::int32_t id) const noexcept {
  if (id < 0 || static_cast<std::uint32_t>(id) >= taken_) return {};
  return told_[static_cast<std::size_t>(id)];
}

}  // namespace en::ledger
