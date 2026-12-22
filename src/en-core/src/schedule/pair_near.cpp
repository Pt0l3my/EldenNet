// Two NPCs come near each other (pair_near.hpp; DESIGN §6.5, NPC §9.8).
#include "en/core/pair_near.hpp"

#include <algorithm>

namespace en::core {

void PairNear::clear() noexcept {
  pairs_.clear();
  seen_.clear();
}

std::vector<augur::Event> PairNear::step(const BarkWorld& w, float talk_m, const Admits& admits) {
  std::vector<augur::Event> out;
  if (!w.active) {
    clear();
    return out;
  }
  const float rearm = talk_m + kPairRearmAddM;
  const Mono now = w.now.mono;
  std::vector<const BarkActor*> live;
  std::set<std::uint64_t> seen;
  for (const BarkActor& a : w.actors) {
    if (!a.present || a.dead) continue;
    seen.insert(a.handle.raw);
    live.push_back(&a);
  }
  std::map<std::pair<std::uint64_t, std::uint64_t>, State> kept;
  for (std::size_t i = 0; i < live.size(); ++i) {
    for (std::size_t j = i + 1; j < live.size(); ++j) {
      const BarkActor* x = live[i];
      const BarkActor* y = live[j];
      if (x->handle.raw > y->handle.raw) std::swap(x, y);
      if (!admits(*x, *y)) continue;
      const float d = dist3(x->pos, y->pos);
      if (d > rearm) continue;  // apart: dropped, and armed again on its next approach
      const std::pair<std::uint64_t, std::uint64_t> key{x->handle.raw, y->handle.raw};
      State st;
      if (const auto it = pairs_.find(key); it != pairs_.end()) {
        st = it->second;
      } else {
        // A pair new within the re-arm distance: armed only if both were seen on the last step (then they were apart);
        // one just seen (a load, a spawn) never came near.
        st.armed = seen_.count(key.first) != 0 && seen_.count(key.second) != 0;
        st.inside = false;
      }
      const bool in = d <= talk_m;
      if (in && !st.inside) st.inside_since = now;
      st.inside = in;
      if (st.armed && st.inside && now - st.inside_since >= kPairDwellMs) {
        st.armed = false;
        // X the one nearer the Tarnished, ties by handle.
        const BarkActor* sx = x;
        const BarkActor* sy = y;
        if (y->dist_m < x->dist_m) std::swap(sx, sy);
        augur::Event ev;
        ev.kind = augur::CameNear{sx->ref, sy->ref};
        ev.event_class = augur::Class::T;
        ev.t_mono_ms = now;
        ev.t_play_ms = static_cast<Mono>(std::max<PlayMs>(w.now.play, 0));
        ev.journey = w.journey;
        ev.subject = sx->ref;
        ev.object = sy->ref;
        ev.distance_m = sx->dist_m;
        ev.order_handle = sx->handle.raw;
        ev.priority = 40;  // as Augur's came_near rule
        out.push_back(std::move(ev));
      }
      kept.emplace(key, st);
    }
  }
  pairs_ = std::move(kept);
  seen_ = std::move(seen);
  return out;
}

}  // namespace en::core
