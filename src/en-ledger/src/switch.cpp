#include "en/ledger/switch.hpp"

#include <algorithm>

namespace en::ledger {

namespace {

constexpr std::uint64_t kOff = 0, kOn = 1;
constexpr std::uint64_t kMostSpan = 0x10000;  // of the object that holds the switch

std::uint32_t since(std::uint64_t from_us, std::uint64_t now_us, std::uint64_t by) noexcept {
  return static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - from_us) / by, SwitchTold::kNever - 1));
}

}  // namespace

bool Switcher::guarded(const SwitchAsk& ask) noexcept {
  return std::ranges::all_of(ask.guard, [&](const Guard& g) {
    std::uint64_t v = 0;
    return memory_.read(g.address, g.size, v) && v == g.value;
  });
}

std::int32_t Switcher::open(const SwitchAsk& ask, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  const std::uint64_t object = ask.guard[0].value;
  const auto within = [&](std::uint64_t at) { return at > object + 8 && at - object < kMostSpan; };
  if (object == 0 || object % 8 != 0 || ask.guard[1].address != object || !within(ask.address) || !within(ask.cover) ||
      ask.address == ask.cover || ask.hold > 1) {
    return no(No::Unknown);
  }
  for (const Guard& g : ask.guard) {
    if (g.size != 8 || g.address == 0 || g.address % 8 != 0 || g.value == 0) return no(No::Unguarded);
  }
  if (open_now() || taken_ >= std::min<std::uint32_t>(rules_.most, kTimes)) return no(No::Full);
  if (!guarded(ask)) return no(No::Unguarded);
  if (!memory_.plain(ask.address, 1) || !memory_.plain(ask.cover, 1)) return no(No::NotPlain);
  std::uint64_t cover = 0, is = 0;
  if (!memory_.read(ask.cover, 1, cover) || !memory_.read(ask.address, 1, is)) return no(No::NotPlain);
  if (cover != 0 || is != kOn) return no(No::NotAtRest);
  if (!memory_.write(ask.address, 1, kOff)) return no(No::Failed);
  ask_ = ask;
  at_ = &told_[taken_];
  *at_ = {};
  at_->writes = 1;
  since_us_ = heard_us_ = now_us;
  return static_cast<std::int32_t>(taken_++);
}

void Switcher::let_go(SwitchEnd how, std::uint64_t now_us) noexcept {
  if (at_->end == SwitchEnd::Leaving) at_->leaving_ms = since(leaving_us_, now_us, 1000);
  at_->end = how;
  at_->open_ms = since(since_us_, now_us, 1000);
}

void Switcher::look(std::uint64_t now_us) noexcept {
  std::uint64_t cover = 0, is = 0;
  if (!guarded(ask_) || !memory_.plain(ask_.address, 1) || !memory_.plain(ask_.cover, 1) ||
      !memory_.read(ask_.cover, 1, cover) || !memory_.read(ask_.address, 1, is)) {
    return let_go(SwitchEnd::Gone, now_us);
  }
  ++at_->looks;
  if (cover != 0) {
    ++at_->covered;
    return;
  }
  if (is != kOff && is != kOn) return let_go(SwitchEnd::Taken, now_us);
  if (is == kOff) ++at_->held;
  if (is == kOn) {
    ++at_->rested;
    if (at_->first_us == SwitchTold::kNever) at_->first_us = since(since_us_, now_us, 1);
  }
  if (at_->end == SwitchEnd::Leaving) {
    if (is == kOn) return let_go(SwitchEnd::Rest, now_us);
    const bool on = memory_.write(ask_.address, 1, kOn) && memory_.read(ask_.address, 1, is) && is == kOn;
    return let_go(on ? SwitchEnd::Back : SwitchEnd::Gone, now_us);
  }
  if (is == kOff) return;
  if (ask_.hold == 0) return let_go(SwitchEnd::Rest, now_us);
  if (!memory_.write(ask_.address, 1, kOff)) return let_go(SwitchEnd::Gone, now_us);
  ++at_->writes;
}

void Switcher::back(std::uint64_t now_us) noexcept {
  if (!open_now()) return;
  if (at_->end == SwitchEnd::Open) {
    at_->end = SwitchEnd::Leaving;
    leaving_us_ = now_us;
  }
  look(now_us);
}

void Switcher::stop(std::uint64_t now_us) noexcept {
  stopped_ = true;
  back(now_us);
}

void Switcher::tick(std::uint64_t now_us) noexcept {
  if (!open_now()) return;
  const bool silent = now_us > heard_us_ && now_us - heard_us_ > rules_.silent_us;
  if (at_->end == SwitchEnd::Open && (silent || now_us - since_us_ > rules_.most_us)) return back(now_us);
  look(now_us);
}

SwitchTold Switcher::told(std::int32_t id) const noexcept {
  if (id < 0 || static_cast<std::uint32_t>(id) >= taken_) return {};
  return told_[static_cast<std::size_t>(id)];
}

}  // namespace en::ledger
