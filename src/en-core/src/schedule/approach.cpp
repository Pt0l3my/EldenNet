#include "en/core/approach.hpp"

#include <algorithm>

namespace en::core {

void ApproachWatch::step(BarkWorld& w, float talk_m) {
  if (!w.active) visits_.clear();
  std::erase_if(visits_, [&](const auto& v) {
    const BarkActor* a = w.find(proto::ChrHandle{v.first});
    return a == nullptr || !a->present || a->dead || a->dist_m > talk_m + kVisitAddM;
  });
  for (BarkActor& a : w.actors) {
    a.game_first = false;
    if (!a.is_persona() || a.approach == Approach::None) continue;
    auto it = visits_.find(a.handle.raw);
    if (it == visits_.end() && w.active && a.present && !a.dead && a.dist_m <= talk_m) {
      it = visits_.emplace(a.handle.raw, Visit{a.stage, w.now.mono, false, false}).first;
    }
    if (it != visits_.end()) {
      Visit& v = it->second;
      if (v.stage != a.stage) v = Visit{a.stage, w.now.mono, false, false};  // another stage, another line to wait for
      if (w.native_talk) {
        v.quiet_since = w.now.mono;
        if (w.native_speaker == a.handle) v.speaking = true;
      } else if (v.speaking) {
        v.speaking = false;
        v.spoken = true;
      }
      a.game_first = !v.spoken && (a.approach == Approach::Native || w.now.mono < v.quiet_since + kGameFirstMs);
    } else {
      // Nobody has come near: a line known to come may come from any distance, and no other is waited for.
      a.game_first = a.approach == Approach::Native;
    }
  }
}

}  // namespace en::core
