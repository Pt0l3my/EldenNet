// en-core: whom the Tarnished struck first (struck_first.hpp).
#include "en/core/struck_first.hpp"

#include <algorithm>

namespace en::core {

void StruckFirst::step(std::span<const BarkActor> actors, Mono now) {
  for (const BarkActor& a : actors) {
    if (!a.present) continue;
    if (a.dead) {
      met_.erase(a.handle.raw);
      continue;
    }
    if (met_.size() >= kMost && !met_.contains(a.handle.raw)) {
      met_.erase(std::min_element(met_.begin(), met_.end(),
                                  [](const auto& x, const auto& y) { return x.second.seen < y.second.seen; }));
    }
    Met& m = met_[a.handle.raw];
    m.seen = now;
    if (a.hp && m.hp && *a.hp < *m.hp) m.hurt = now;
    if (a.hp) m.hp = a.hp;
    if (!a.hostile) {
      if (a.sideless && !a.is_persona()) continue;  // neither at peace nor a foe: what was seen before holds
      m.calm = true;
      m.turned.reset();
      m.struck = false;
      continue;
    }
    if (!m.calm) continue;  // a foe from the first look on
    if (!m.turned) m.turned = now;
    if (m.hurt && *m.hurt + kBlowMs >= *m.turned && *m.hurt <= *m.turned + kAfterMs) m.struck = true;
  }
  std::erase_if(met_, [&](const auto& m) { return now - m.second.seen > kGoneMs; });
}

StruckFirst::When StruckFirst::of(proto::ChrHandle who, Mono now) const {
  const auto it = met_.find(who.raw);
  if (it == met_.end() || !it->second.struck || !it->second.turned) return When::No;
  return now - *it->second.turned <= kNowMs ? When::Now : When::Earlier;
}

}  // namespace en::core
