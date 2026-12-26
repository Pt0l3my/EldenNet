#include "en/core/there.hpp"

#include <algorithm>

namespace en::core {

namespace {

// What shows that someone is there without their being drawn at this step.
bool shows(const proto::WorldSnapshot& s, const proto::Chr& c) {
  if (c.on_screen || c.called || c.last_hit_by || s.ui.offer_at_hand == c.handle) return true;
  if (s.player && (s.player->last_hit_by == c.handle || s.player->locked_on == c.handle)) return true;
  return std::any_of(s.boss.bars.begin(), s.boss.bars.end(),
                     [&](const proto::BossBar& b) { return b.handle == c.handle; });
}

}  // namespace

void There::mark(proto::WorldSnapshot& s) {
  const Mono now = s.mono_ms;
  // First, so that whoever comes back after so long is looked at anew.
  std::erase_if(shown_, [&](const auto& kv) { return now - kv.second >= kForgetMs; });
  std::erase_if(on_, [&](const auto& kv) { return now - kv.second >= kOffHoldMs; });
  for (proto::Chr& c : s.chars) {
    if (c.off == false) {
      on_.insert_or_assign(c.handle.raw, now);
    } else if (c.off == true && on_.contains(c.handle.raw)) {
      c.off = false;
    }
    drawn_read_ = drawn_read_ || c.on_screen;
    const auto it = shown_.find(c.handle.raw);
    if (it != shown_.end()) {
      it->second = now;
    } else if (shows(s, c)) {
      shown_.emplace(c.handle.raw, now);
    }
  }
  if (!drawn_read_) return;
  for (proto::Chr& c : s.chars) {
    // The dead are left as they are: a body that lies there is told by its own mark.
    if (!c.off && !c.dead && (!s.player || c.handle != s.player->handle)) c.off = !shown_.contains(c.handle.raw);
  }
}

}  // namespace en::core
