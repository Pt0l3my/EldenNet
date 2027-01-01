#include "en/ledger/turn.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace en::ledger {

namespace {

constexpr float kRound = 2.0f * std::numbers::pi_v<float>;
constexpr float kDegree = std::numbers::pi_v<float> / 180.0f;
constexpr float kSame = 0.1f * kDegree;   // a heading is the one we mean, whatever the game's own reckoning did to it
constexpr float kStray = 5.0f * kDegree;  // farther from ours than this, the first place is the game's again
constexpr float kAlike = 1.0f * kDegree;  // the copies of somebody at rest
constexpr std::uint64_t kStepUs = 20'000;  // the longest time that one step stands for
constexpr std::uint64_t kPart = 0x1000;    // a place lies so near the start of its part

std::uint32_t ms(std::uint64_t us) noexcept { return static_cast<std::uint32_t>(us / 1000); }

using Bits = std::array<std::uint32_t, 4>;
bool same_bits(const Heading& a, const Heading& b) noexcept { return std::bit_cast<Bits>(a) == std::bit_cast<Bits>(b); }

bool near_to(const Heading& h, float way, float most) noexcept {
  return upright(h) && std::abs(round_to(way_of(h), way)) <= most;
}

}  // namespace

float way_of(const Heading& h) noexcept { return 2.0f * std::atan2(h.y, h.w); }
Heading heading_of(float way) noexcept { return {0.0f, std::sin(way / 2.0f), 0.0f, std::cos(way / 2.0f)}; }

bool upright(const Heading& h) noexcept {
  constexpr float kLean = 1e-3f;
  return std::abs(h.x) <= kLean && std::abs(h.z) <= kLean && std::abs(h.y * h.y + h.w * h.w - 1.0f) <= kLean;
}

float round_to(float from, float to) noexcept {
  const float d = std::remainder(to - from, kRound);
  return d <= -kRound / 2.0f ? d + kRound : d;
}

bool Turner::guarded(const TurnAsk& ask) noexcept {
  for (std::uint32_t i = 0; i < ask.guards; ++i) {
    std::uint64_t v = 0;
    const Guard& g = ask.guard[i];
    if (g.size != 8 || g.address == 0 || g.address % 8 != 0 || !memory_.read(g.address, 8, v) || v != g.value) return false;
  }
  return true;
}

bool Turner::read_all(const TurnAsk& ask, Found& found, std::uint64_t now_us, bool anew) noexcept {
  const bool asks = anew || rules_.plain_us == 0 || now_us - std::min(now_us, plain_at_us_) >= rules_.plain_us;
  for (std::uint32_t i = 0; i < ask.copies; ++i) {
    if (asks && !memory_.plain(ask.address[i], sizeof(Heading))) return false;
    if (!memory_.read_heading(ask.address[i], found[i])) return false;
  }
  if (asks) plain_at_us_ = now_us;
  return true;
}

std::int32_t Turner::open(const TurnAsk& ask, std::uint64_t now_us) noexcept {
  const auto no = [](No why) { return static_cast<std::int32_t>(why); };
  if (stopped_) return no(No::Stopped);
  if (ask.guards < 2 || ask.guards > TurnAsk::kGuards || ask.copies == 0 || ask.copies > TurnAsk::kCopies ||
      !std::isfinite(ask.to)) {
    return no(No::Unknown);
  }
  for (std::uint32_t i = 0; i < ask.copies; ++i) {
    const std::uint64_t at = ask.address[i];
    const bool in_part = std::any_of(ask.guard.begin() + 1, ask.guard.begin() + ask.guards, [&](const Guard& g) {
      return g.value != 0 && at >= g.value && at - g.value < kPart;
    });
    const bool twice = std::find(ask.address.begin(), ask.address.begin() + i, at) != ask.address.begin() + i;
    if (at % sizeof(Heading) != 0 || !in_part || twice || !upright(ask.rest[i])) return no(No::Unknown);
  }
  if (open_now() || (rules_.most != 0 && taken_ >= rules_.most)) return no(No::Full);
  if (!guarded(ask)) return no(No::Unguarded);
  Found found;
  if (!read_all(ask, found, now_us, true)) return no(No::NotPlain);
  const float way = way_of(ask.rest[0]);
  for (std::uint32_t i = 0; i < ask.copies; ++i) {
    if (!same_bits(found[i], ask.rest[i]) || !near_to(found[i], way, kAlike)) return no(No::NotAtRest);
  }
  ask_ = ask;
  at_ = &told_[taken_ % kTurns];
  *at_ = {};
  at_->copies = ask.copies;
  way_ = rest_way_ = way;
  goal_ = way;
  speed_ = 0;
  since_us_ = last_us_ = heard_us_ = now_us;
  aim(ask.to);
  return static_cast<std::int32_t>(taken_++);
}

void Turner::aim(float to) noexcept {
  if (at_ == nullptr || at_->end != TurnEnd::Open || !std::isfinite(to)) return;
  goal_ = way_ + round_to(way_, to);
  ++at_->aims;
}

// The speed that still comes to rest at the goal, gained and lost no faster than the rules have it.
void Turner::step(std::uint64_t dt_us) noexcept {
  const float dt = static_cast<float>(std::min(dt_us, kStepUs)) / 1e6f;
  const float left = goal_ - way_;
  const float want = std::copysign(std::min(rules_.most_speed, std::sqrt(2.0f * rules_.gain * std::abs(left))), left);
  speed_ += std::clamp(want - speed_, -rules_.gain * dt, rules_.gain * dt);
  const float by = speed_ * dt;
  if (std::abs(by) >= std::abs(left) && by * left >= 0.0f) {
    way_ = goal_;
    speed_ = 0;
  } else {
    way_ += by;
  }
  const float far = std::abs(round_to(rest_way_, way_)) / kDegree * 10.0f;
  at_->farthest = std::max(at_->farthest, static_cast<std::uint32_t>(std::lround(far)));
}

// What stood there goes back, wherever ours still stands and it is still theirs.
void Turner::let_go(TurnEnd how, std::uint64_t now_us) noexcept {
  Found found;
  if (!guarded(ask_) || !read_all(ask_, found, now_us)) {
    how = TurnEnd::Gone;
  } else {
    for (std::uint32_t i = 0; i < ask_.copies; ++i) {
      if (same_bits(found[i], ask_.rest[i]) || !near_to(found[i], way_, kStray)) continue;
      if (!memory_.write_heading(ask_.address[i], ask_.rest[i])) how = TurnEnd::Gone;
    }
    if (how == TurnEnd::Back && (!memory_.read_heading(ask_.address[0], found[0]) || !same_bits(found[0], ask_.rest[0]))) {
      how = TurnEnd::Taken;
    }
  }
  if (at_->end == TurnEnd::Leaving) at_->leaving_ms = ms(now_us - leaving_us_);
  at_->end = how;
  at_->open_ms = ms(now_us - since_us_);
}

void Turner::back(bool now, std::uint64_t now_us) noexcept {
  if (!open_now()) return;
  if (now) return let_go(TurnEnd::Back, now_us);
  if (at_->end == TurnEnd::Leaving) return;
  at_->end = TurnEnd::Leaving;
  leaving_us_ = now_us;
  goal_ = way_ + round_to(way_, rest_way_);
}

void Turner::stop(std::uint64_t now_us) noexcept {
  stopped_ = true;
  back(true, now_us);
}

void Turner::tick(std::uint64_t now_us) noexcept {
  if (!open_now()) return;
  if (now_us > heard_us_ && now_us - heard_us_ > rules_.silent_us) return let_go(TurnEnd::Back, now_us);
  const bool over = rules_.most_us != 0 && now_us - since_us_ > rules_.most_us;
  if (at_->end == TurnEnd::Open && over) back(false, now_us);
  if (at_->end == TurnEnd::Leaving && now_us - leaving_us_ > rules_.leave_us) return let_go(TurnEnd::Back, now_us);
  Found found;
  if (!guarded(ask_) || !read_all(ask_, found, now_us)) return let_go(TurnEnd::Gone, now_us);
  ++at_->looks;
  for (std::uint32_t i = 0; i < ask_.copies; ++i) {
    if (!upright(found[i])) return let_go(TurnEnd::Gone, now_us);
    if (near_to(found[i], way_, kSame)) {
      ++at_->held[i];
    } else if (near_to(found[i], rest_way_, kSame)) {
      ++at_->at_rest[i];
    } else {
      ++at_->other[i];
      if (i == 0 && !near_to(found[i], way_, kStray)) return let_go(TurnEnd::Taken, now_us);
    }
  }
  step(now_us - std::min(now_us, last_us_));
  last_us_ = now_us;
  if (at_->end == TurnEnd::Leaving && way_ == goal_) return let_go(TurnEnd::Back, now_us);
  const Heading ours = heading_of(way_);
  bool wrote = false;
  for (std::uint32_t i = 0; i < ask_.copies; ++i) {
    if (same_bits(found[i], ours)) continue;
    if (!memory_.write_heading(ask_.address[i], ours)) return let_go(TurnEnd::Gone, now_us);
    wrote = true;
  }
  if (wrote) ++at_->writes;
}

TurnTold Turner::told(std::int32_t id) const noexcept {
  const auto n = static_cast<std::uint32_t>(id);
  return id >= 0 && n < taken_ && taken_ - n <= kTurns ? told_[n % kTurns] : TurnTold{};
}

}  // namespace en::ledger
