// What became of each line somebody had a mind to say (fates.hpp).
#include "en/core/fates.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "en/core/seen.hpp"

namespace en::core {

namespace {

using proto::LineFate;

// A refusal met again within this is the same one still standing (a line that waits its turn is asked about at every
// step): one time, not one a step.
constexpr Mono kStandsMs = 500;

// The refusals that are no rule's (the header says why).
bool told(std::string_view why) noexcept {
  constexpr std::array<std::string_view, 4> kLeftOut{"gate:inactive", "gate:epoch", "gate:speaker", "gate:voice"};
  return std::find(kLeftOut.begin(), kLeftOut.end(), why) == kLeftOut.end();
}

std::uint64_t play_of(const FateAt& at) noexcept { return static_cast<std::uint64_t>(std::max<PlayMs>(at.play, 0)); }

LineFate::Source source_of(bool seed, bool own) noexcept {
  if (seed) return LineFate::Source::Written;
  return own ? LineFate::Source::Live : LineFate::Source::Prepared;
}

}  // namespace

void FateLog::push(Row r) {
  kept_.push_back(std::move(r));
  while (kept_.size() > kFatesKept) kept_.pop_front();
}

void FateLog::note(const BarkNote& n, bool own, const FateAt& at) {
  if (n.what == BarkNote::What::Admitted) {
    Row r;
    r.fate.trigger = n.trigger;
    if (at.cast != nullptr) r.fate.who = seen_actor(n.who, *at.cast, at.cards);
    r.fate.own = own;
    r.fate.journey = at.journey;
    r.fate.t_play_ms = play_of(at);
    r.id = n.id;
    r.speaker = n.speaker;
    r.last = n.at;
    r.told = n.on_screen;
    push(std::move(r));
    return;
  }
  // A reaction's line by its id; an own line, which has none until it is ready, as the one still waiting (own lines go
  // one at a time).
  const auto it = std::find_if(kept_.rbegin(), kept_.rend(), [&](const Row& r) {
    return r.fate.own == own && r.fate.result == LineFate::Result::Waiting && r.speaker == n.speaker &&
           (own || r.id == n.id);
  });
  if (it == kept_.rend()) return;  // shown already, and ended or interrupted since; or older than the log
  if (n.what == BarkNote::What::Shown) {
    it->fate.result = LineFate::Result::Played;
    it->fate.source = source_of(n.seed, own || n.live);
    it->told = true;
  } else {
    it->fate.result = LineFate::Result::Dropped;
    it->fate.why = n.why;
  }
  it->fate.t_play_ms = play_of(at);
}

void FateLog::refused(const Refused& r, bool own, const FateAt& at) {
  if (!r.on_screen || !told(r.why)) return;
  const auto it = std::find_if(kept_.rbegin(), kept_.rend(), [&](const Row& k) {
    return k.fate.result == LineFate::Result::Refused && k.fate.own == own && k.speaker == r.speaker &&
           k.fate.trigger == r.trigger && k.fate.why == r.why;
  });
  if (it != kept_.rend() && r.at - it->last < kFateAgainMs) {
    if (r.at - it->last > kStandsMs) ++it->fate.times;
    it->fate.t_play_ms = play_of(at);
    it->fate.until_play_ms = static_cast<std::uint64_t>(std::max<PlayMs>(r.until, 0));
    it->last = r.at;
    return;
  }
  Row k;
  k.fate.trigger = r.trigger;
  if (at.cast != nullptr) k.fate.who = seen_actor(r.who, *at.cast, at.cards);
  k.fate.own = own;
  k.fate.result = LineFate::Result::Refused;
  k.fate.why = r.why;
  k.fate.until_play_ms = static_cast<std::uint64_t>(std::max<PlayMs>(r.until, 0));
  k.fate.journey = at.journey;
  k.fate.t_play_ms = play_of(at);
  k.speaker = r.speaker;
  k.last = r.at;
  push(std::move(k));
}

std::vector<LineFate> FateLog::view() const {
  std::vector<LineFate> out;
  out.reserve(kept_.size());
  for (auto it = kept_.rbegin(); it != kept_.rend(); ++it) {
    if (it->told) out.push_back(it->fate);
  }
  return out;
}

}  // namespace en::core
