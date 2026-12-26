#include "en/core/approach.hpp"

#include <algorithm>

namespace en::core {

void ApproachWatch::hear(const BarkWorld& w) {
  const Mono now = w.now.mono;
  std::erase_if(calls_, [&](const auto& c) { return !c.second.speaking && now >= c.second.ended + kGameAgainMs; });
  // Between two lines of one talk the record names nobody: the talk goes on until it is over, or another speaks.
  // (In any order: none looks at another's.)
  for (auto& [who, c] : calls_) {
    if (c.speaking && (!w.native_talk || (w.native_speaker && w.native_speaker->raw != who))) {
      c.speaking = false;
      c.ended = now;
    }
  }
  if (!w.native_talk || !w.native_speaker) return;
  Calls& c = calls_[w.native_speaker->raw];
  if (!c.speaking) {
    c.speaking = true;
    ++c.n;
  }
}

bool ApproachWatch::calls_again(std::uint64_t who, Mono now) const {
  const auto it = calls_.find(who);
  return it != calls_.end() && it->second.n >= 2 && (it->second.speaking || now < it->second.ended + kGameAgainMs);
}

void ApproachWatch::step(BarkWorld& w, float talk_m) {
  if (!w.active) clear();
  hear(w);
  std::erase_if(visits_, [&](const auto& v) {
    const BarkActor* a = w.find(proto::ChrHandle{v.first});
    return a == nullptr || !a->present || a->dead || a->dist_m > talk_m + kVisitAddM;
  });
  for (BarkActor& a : w.actors) {
    a.game_first = false;
    a.calls_again = calls_again(a.handle.raw, w.now.mono);
    if (!a.is_persona() || a.approach == Approach::None) continue;
    auto it = visits_.find(a.handle.raw);
    if (it == visits_.end() && w.active && a.present && !a.dead && a.dist_m <= talk_m) {
      it = visits_.emplace(a.handle.raw, Visit{a.stage, std::nullopt, false, false, 0}).first;
    }
    if (it != visits_.end()) {
      Visit& v = it->second;
      if (v.stage != a.stage) {  // another stage, another line to wait for
        v = Visit{a.stage, v.ring != 0 ? std::optional(w.now.mono) : std::nullopt, false, false, v.ring};
      }
      const int ring = a.dist_m <= kGameNearM ? 2 : a.dist_m <= kGameWaitM ? 1 : 0;
      if (ring > v.ring) {
        v.ring = ring;
        v.quiet_since = w.now.mono;
      } else if (v.ring != 0 && a.dist_m > kGameNearM + kVisitAddM) {  // gone, if still in sight: they may come anew
        v.ring = 0;
        v.spoken = false;
      }
      if (w.native_talk) {
        v.quiet_since = w.now.mono;
        if (w.native_speaker == a.handle) v.speaking = true;
      } else if (v.speaking) {
        v.speaking = false;
        v.spoken = true;
      }
      a.game_first = !v.spoken && (a.approach == Approach::Native ||
                                   (v.quiet_since && w.now.mono < *v.quiet_since + kGameFirstMs));
    } else {
      // Nobody has come near: a line known to come may come from any distance, and no other is waited for.
      a.game_first = a.approach == Approach::Native;
    }
    if (a.calls_again) a.game_first = true;
  }
}

}  // namespace en::core
