#include "en/shell/foeswatch.hpp"

#include <algorithm>

#include "en/proto/watch.hpp"

namespace en::shell {
namespace {

using gal::FoesLook;
using gal::WorldFoes;

// The place of a hit in the round's list, added when it is new and there is room; kPlaces: no room.
std::size_t place_of(const FoesLook::Hit& h, WorldFoes& out) {
  for (std::size_t i = 0; i < out.place_n; ++i) {
    const WorldFoes::Place& p = out.places[i];
    if (p.behind == h.behind && p.at == h.at && p.kind == h.kind) return i;
  }
  if (out.place_n >= WorldFoes::kPlaces) return WorldFoes::kPlaces;
  WorldFoes::Place& p = out.places[out.place_n];
  p = WorldFoes::Place{};
  p.behind = h.behind;
  p.at = h.at;
  p.kind = h.kind;
  return out.place_n++;
}

// One more of what a look or a reading brought, once each, while there is room.
void note(std::array<std::uint16_t, FoesWatch::Happened::kMost>& list, std::uint8_t& n, std::size_t what,
          std::uint32_t& more) {
  const auto end = list.begin() + n;
  if (std::find(list.begin(), end, static_cast<std::uint16_t>(what)) != end) return;
  if (n >= list.size()) {
    ++more;
    return;
  }
  list[n++] = static_cast<std::uint16_t>(what);
}

// One look's character whose dead bit and health don't agree, into the round's row for it.
void odd_into(const FoesLook::Odd& odd, std::uint64_t ms, WorldFoes& out) {
  const auto end = out.odd_dead.begin() + out.odd_dead_n;
  auto row = std::find_if(out.odd_dead.begin(), end, [&](const WorldFoes::OddDead& r) {
    return r.handle == odd.handle && r.dead == odd.dead && r.param == odd.param;
  });
  if (row == end) {
    if (out.odd_dead_n >= out.odd_dead.size()) {
      ++out.odd_dead_more;
      return;
    }
    ++out.odd_dead_n;
    row->handle = odd.handle;
    row->entity = odd.entity;
    row->param = odd.param;
    row->dead = odd.dead;
    row->first_ms = ms;
    row->hp_first = odd.hp;
  }
  ++row->looks;
  row->last_ms = ms;
  row->hp_last = odd.hp;
  row->hp_max = odd.hp_max;
  row->dist_dm = std::min(row->dist_dm, odd.dist_dm);
}

void self_into(WorldFoes::Episode& e, const FoesWatch::Self& self) {
  if (self.hp_read && self.hp == 0) e.self_zero_seen = true;
}

void hit_into(WorldFoes::Episode& e, const FoesLook::Hit& h, const FoesWatch::Self& self, std::uint64_t ms) {
  e.last_ms = ms;
  ++e.looks;
  if (h.dead) e.dead_seen = true;
  if (h.hp_read) {
    if (!e.hp_read) {
      e.hp_read = true;
      e.hp_first = h.hp;
      e.hp_least = h.hp;
    }
    e.hp_last = h.hp;
    e.hp_least = std::min(e.hp_least, h.hp);
    e.hp_max = std::max(e.hp_max, h.hp_max);
  }
  self_into(e, self);
}

}  // namespace

void FoesWatch::blows(const FoesLook& l, std::uint64_t ms, WorldFoes& out) {
  struck_ = false;
  // Those not read for more than a second are let go: whoever comes back after that begins anew.
  const auto stale = [&](const Vital& v) { return ms < v.ms || ms - v.ms > kVitalMs; };
  vital_n_ = static_cast<std::size_t>(
      std::remove_if(vitals_.begin(), vitals_.begin() + static_cast<std::ptrdiff_t>(vital_n_), stale) - vitals_.begin());
  for (std::size_t i = 0; i < l.vital_n && i < l.vitals.size(); ++i) {
    const FoesLook::Vital& now = l.vitals[i];
    const auto end = vitals_.begin() + static_cast<std::ptrdiff_t>(vital_n_);
    const auto was = std::find_if(vitals_.begin(), end, [&](const Vital& v) {
      return v.handle == now.handle && v.param == now.param;  // (the game may give a handle again)
    });
    if (was == end) {
      if (vital_n_ < vitals_.size()) vitals_[vital_n_++] = {now.handle, now.param, now.hp, ms};
      continue;
    }
    if (now.hp < was->hp) {
      struck_ = struck_ || now.hp != 0;
      if (out.blow_n < out.blows.size()) {
        out.blows[out.blow_n++] = {ms, now.entity, now.param, was->hp, now.hp};
      } else {
        ++out.blows_more;
      }
    }
    was->hp = now.hp;
    was->ms = ms;
  }
}

void FoesWatch::look(const FoesLook& l, const Self& self, std::uint64_t ms, WorldFoes& out) {
  out.on = true;
  if (out.looks != 0 && ms >= out.last_ms) {
    const std::uint64_t gap = ms - out.last_ms;
    if (gap > WorldFoes::kAwayMs) {
      ++out.gaps_away;
    } else {
      out.gap_most_ms = std::max(out.gap_most_ms, gap);
      if (gap > 500) ++out.gaps_half_s;
      if (gap > 1000) ++out.gaps_one_s;
    }
  }
  ++out.looks;
  out.last_ms = ms;
  happened_.opened_n = happened_.closed_n = happened_.falling_n = 0;
  happened_.more = 0;
  for (std::size_t i = 0; i < l.dead_health.size(); ++i) out.dead_health[i] += l.dead_health[i];
  for (std::size_t i = 0; i < l.odd_n && i < l.odd.size(); ++i) odd_into(l.odd[i], ms, out);
  blows(l, ms, out);
  for (std::size_t i = 0; i < open_n_; ++i) open_[i].seen = false;
  if (l.read) {
    ++out.looks_read;
    out.head_most = std::max(out.head_most, l.head_bytes);
    out.children_most = std::max(out.children_most, l.children);
    out.children_more_most = std::max(out.children_more_most, l.children_more);
    out.self_hits += l.self_hits;
    out.hits_more += l.more;
    if (!l.words_guarded && l.hit_n != 0) ++out.words_unguarded;
    out.words_text += l.words_text;
    out.words_name += l.words_name;
    out.words_account += l.words_account;
    const std::size_t hits = std::min<std::size_t>(l.hit_n, FoesLook::kHits);
    for (std::size_t i = 0; i < hits; ++i) {
      const FoesLook::Hit& h = l.hits[i];
      const std::size_t place = place_of(h, out);
      if (place >= WorldFoes::kPlaces) {
        ++out.places_dropped;
        continue;
      }
      Open* open = nullptr;
      for (std::size_t k = 0; k < open_n_; ++k) {
        if (open_[k].place == place && open_[k].handle == h.handle) {
          open = &open_[k];
          break;
        }
      }
      if (open != nullptr) {
        open->seen = true;
        if (open->missed != 0) ++out.held_over;
        open->missed = 0;
        if (open->episode == kNotKept) continue;
        WorldFoes::Episode& e = out.episodes[open->episode];
        hit_into(e, h, self, ms);
        std::uint32_t same = 0;
        for (std::size_t w = 0; w < FoesLook::kWords; ++w) {
          if (e.words[w] == h.words[w]) same |= std::uint32_t{1} << w;
        }
        e.words_have &= h.words_have;
        e.words_out |= h.words_out;
        e.words_still &= same & h.words_have;
        continue;
      }
      // A new one. With no room among the open ones it is counted at every look that finds it; with room there
      // and none in the round's rows, or the place's, it is held open without a row and counted once.
      WorldFoes::Place& p = out.places[place];
      if (open_n_ >= kOpen) {
        ++p.dropped;
        ++out.episodes_dropped;
        continue;
      }
      Open& o = open_[open_n_++];
      o = Open{};
      o.place = static_cast<std::uint32_t>(place);
      o.handle = h.handle;
      o.seen = true;
      const bool reserve = out.episode_n + WorldFoes::kReserve >= WorldFoes::kEpisodes;
      if (out.episode_n >= WorldFoes::kEpisodes || p.episodes >= WorldFoes::kPerPlace ||
          (reserve && p.episodes >= WorldFoes::kFirst)) {
        ++p.dropped;
        ++out.episodes_dropped;
        continue;
      }
      o.episode = out.episode_n++;
      ++p.episodes;
      note(happened_.opened, happened_.opened_n, place, happened_.more);
      WorldFoes::Episode& e = out.episodes[o.episode];
      e = WorldFoes::Episode{};
      e.place = static_cast<std::uint16_t>(place);
      e.entity = h.entity;
      e.param = h.param;
      e.first_ms = ms;
      e.block = self.block;
      if (self.clock) {
        e.hour = self.hour;
        e.minute = self.minute;
      }
      e.words = h.words;
      e.words_have = h.words_have;
      e.words_out = h.words_out;
      e.words_still = h.words_have;
      hit_into(e, h, self, ms);
    }
  }
  // What two looks running did not find has ended (K300, 4a): one look that misses it holds it open.
  for (std::size_t i = 0; i < open_n_;) {
    if (open_[i].seen) {
      ++i;
      continue;
    }
    if (++open_[i].missed < kMissedToClose) {
      miss(open_[i], l, self, ms);
      ++i;
      continue;
    }
    close(open_[i], l, self, out);
    if (open_[i].episode != kNotKept) note(happened_.closed, happened_.closed_n, open_[i].place, happened_.more);
    open_[i] = open_[--open_n_];
  }
  for (std::size_t i = 0; i < open_n_; ++i) {
    if (open_[i].episode == kNotKept) continue;
    const WorldFoes::Episode& e = out.episodes[open_[i].episode];
    if (e.hp_read && e.hp_last < e.hp_first) note(happened_.falling, happened_.falling_n, open_[i].place, happened_.more);
  }
  // Whom the places name now (K300, 4b), for the moments' rows.
  happened_.named_n = 0;
  for (std::size_t i = 0; i < open_n_ && happened_.named_n < happened_.named.size(); ++i) {
    if (open_[i].episode == kNotKept) continue;
    happened_.named[happened_.named_n++] = {static_cast<std::uint16_t>(open_[i].place), out.episodes[open_[i].episode].entity};
  }
}

namespace {

// What a look that did not find a character in its place still read of it near by.
const FoesLook::Watched* near_of(const FoesLook& l, std::uint64_t handle) {
  const std::size_t watched = std::min<std::size_t>(l.watched_n, FoesLook::kWatched);
  for (std::size_t i = 0; i < watched; ++i) {
    if (l.watched[i].handle == handle && l.watched[i].nearby) return &l.watched[i];
  }
  return nullptr;
}

}  // namespace

void FoesWatch::miss(Open& o, const FoesLook& l, const Self& self, std::uint64_t ms) {
  o.missed_ms = ms;
  o.missed_self = self;
  o.missed_near = FoesLook::Watched{};
  if (const FoesLook::Watched* w = near_of(l, o.handle)) o.missed_near = *w;
}

void FoesWatch::close(const Open& o, const FoesLook& l, const Self& self, WorldFoes& out) {
  if (o.episode == kNotKept) return;
  WorldFoes::Episode& e = out.episodes[o.episode];
  // The end is the first look that missed it; this one, the second, adds what it read.
  const Self& then = o.missed_self;
  e.gone_ms = o.missed_ms;
  if (then.clock) {
    e.hour_gone = then.hour;
    e.minute_gone = then.minute;
  }
  e.self_hp_read = then.hp_read;
  e.self_hp_gone = then.hp_read ? then.hp : 0;
  self_into(e, then);
  self_into(e, self);
  const FoesLook::Watched* const now = near_of(l, o.handle);
  for (const FoesLook::Watched* w : {o.missed_near.nearby ? &o.missed_near : nullptr, now}) {
    if (w == nullptr) continue;
    if (w->dead) e.dead_seen = true;
    if (w->hp_read || !e.hp_gone_read) {
      e.hp_gone_read = w->hp_read;
      e.hp_gone = w->hp_read ? w->hp : 0;
    }
  }
  // Felled: no health was left at the last look of it that read any. The dead bit alone tells it only where none did: it
  // stands at times on a foe that fights on (round 41).
  const bool any = e.hp_read || e.hp_gone_read;
  const bool felled = any ? (e.hp_gone_read ? e.hp_gone : e.hp_last) == 0 : e.dead_seen;
  e.outcome = felled ? WorldFoes::kFelled : e.self_zero_seen ? WorldFoes::kDied : WorldFoes::kLeft;
}

void FoesWatch::flags(std::span<const std::uint8_t> states, const Self& self, std::uint64_t ms, WorldFoes& out) {
  const std::size_t n = std::min(states.size(), WorldFoes::kFlags);
  out.flags_asked = static_cast<std::uint32_t>(n);
  happened_.flags_n = 0;
  bool any = false;
  for (std::size_t i = 0; i < n; ++i) {
    if ((states[i] & 1u) == 0) continue;
    any = true;
    const bool set = (states[i] & 2u) != 0;
    const bool first_answer = !out.flag_valid[i];
    if (first_answer) {
      out.flag_valid[i] = true;
      out.flag_first[i] = set;
      out.flag_now[i] = set;
      // Set at its first answer, when other flags had answered before: told as a change, and marked.
      if (!set || out.flag_reads == 0) continue;
    } else {
      if (out.flag_now[i] == set) continue;
      out.flag_now[i] = set;
    }
    ++out.flag_changes[i];
    note(happened_.flags, happened_.flags_n, i, happened_.more);
    if (out.flag_changes[i] > WorldFoes::kChangesAFlag || out.change_n >= WorldFoes::kChanges) {
      ++out.changes_dropped;
      continue;
    }
    WorldFoes::Change& c = out.changes[out.change_n++];
    c = WorldFoes::Change{};
    c.flag = static_cast<std::uint16_t>(i);
    c.set = set;
    c.first_answer = first_answer;
    c.ms = ms;
    if (self.clock) {
      c.hour = self.hour;
      c.minute = self.minute;
    }
  }
  if (any) ++out.flag_reads;
}

std::size_t FoesWatch::open_handles(std::span<std::uint64_t> into) const noexcept {
  std::size_t n = 0;
  for (std::size_t i = 0; i < open_n_ && n < into.size(); ++i) {
    const std::uint64_t h = open_[i].handle;
    const auto end = into.begin() + static_cast<std::ptrdiff_t>(n);
    if (std::find(into.begin(), end, h) == end) into[n++] = h;
  }
  return n;
}

// ---- The round's moments, and the menus beside the foes ----

namespace {
namespace pw = proto::watch;
static_assert(WorldFoes::kMomentKinds == pw::kMomentKinds);
}  // namespace

std::uint16_t FoesMoments::add(std::uint32_t kind, std::uint32_t what, std::uint64_t ms, WorldFoes& out) {
  static_assert(WorldFoes::kMoments < WorldFoes::kNoRow);
  // No picture while no save is loaded (the last look read no health of the main player's): the title's pages
  // and a loading screen say nothing of the world, and the list of saves is the Tarnished's own (K279's rule for
  // any page that names them). The row is kept, untold, and reads no self_hp.
  const bool told = tell_ == pw::kMomentNone && self_.hp_read;
  if (told) tell_ = kind;
  ++out.moments_by[kind];
  if (told) ++out.moments_told[kind];
  if (out.moment_n >= out.moments.size()) {
    ++out.moments_more;
    return WorldFoes::kNoRow;
  }
  const auto row = static_cast<std::uint16_t>(out.moment_n);
  WorldFoes::Moment& m = out.moments[out.moment_n++];
  m.ms = ms;
  m.kind = static_cast<std::uint8_t>(kind);
  m.told = told;
  m.what = static_cast<std::uint16_t>(what);
  // The reference: where, when and who is near, as the last look's frame read them.
  m.block = self_.block;
  if (self_.clock) {
    m.hour = self_.hour;
    m.minute = self_.minute;
  }
  m.hp_read = self_.hp_read;
  m.hp = self_.hp_read ? self_.hp : 0;
  m.near_n = std::min<std::uint8_t>(scene_.near_n, static_cast<std::uint8_t>(m.nearest.size()));
  for (std::size_t i = 0; i < m.near_n; ++i) m.nearest[i] = scene_.nearest[i];
  m.named_n = std::min<std::uint8_t>(named_n_, static_cast<std::uint8_t>(m.named.size()));
  for (std::size_t i = 0; i < m.named_n; ++i) m.named[i] = named_[i];
  return row;
}

void FoesMoments::follow(std::uint16_t row, std::uint64_t ms) {
  if (!after_due_) {
    after_due_ = true;
    after_at_ = ms + kAfterMs;
    after_of_ = row;
    again_due_ = false;
  } else if (ms + kAfterMs >= after_at_ + kAfterApartMs) {
    // A later moment of the same run: one more, two seconds on from the last of them.
    again_due_ = true;
    again_at_ = ms + kAfterMs;
    again_of_ = row;
  }
}

void FoesMoments::picture(const Picture& p, WorldFoes& out) {
  pictures_on_ = p.on;
  if (p.count == pictures_seen_) return;
  pictures_seen_ = p.count;
  pictured_ = true;
  for (std::uint32_t i = std::min<std::uint32_t>(out.moment_n, static_cast<std::uint32_t>(out.moments.size()));
       i-- > 0;) {
    WorldFoes::Moment& m = out.moments[i];
    if (m.ms < p.moment_ms) break;  // rows are in time's order
    if (m.ms != p.moment_ms || m.kind != p.kind || !m.told || m.pictured) continue;
    m.pictured = true;
    m.copy_us = p.copy_us;
    m.encode_us = p.encode_us;
    break;
  }
}

FoesMoments::Scene FoesMoments::scene_of(std::span<const Near> list) {
  Scene scene;
  const auto tenths = [](const Near& n) -> std::uint16_t {
    if (!(n.distance >= 0.0f) || n.distance >= 6500.0f) return WorldFoes::kNoDistance;
    return static_cast<std::uint16_t>(n.distance * 10.0f + 0.5f);
  };
  // The list is short (the walk's most): a pick of the nearest, one at a time.
  std::array<bool, 256> taken{};
  const std::size_t n = std::min(list.size(), taken.size());
  while (scene.near_n < scene.nearest.size()) {
    std::size_t best = n;
    for (std::size_t i = 0; i < n; ++i) {
      if (taken[i]) continue;
      if (best == n || tenths(list[i]) < tenths(list[best])) best = i;
    }
    if (best == n) break;
    taken[best] = true;
    const Near& one = list[best];
    WorldFoes::MomentNear& to = scene.nearest[scene.near_n++];
    to.entity = one.entity;
    to.param = one.param;
    to.dist_dm = tenths(one);
    to.on_screen = one.on_screen;
    to.dead = one.dead;
  }
  return scene;
}

std::uint32_t FoesMoments::flags(const FoesWatch::Happened& h, std::uint64_t ms, WorldFoes& out) {
  tell_ = pw::kMomentNone;
  for (std::size_t i = 0; i < h.flags_n; ++i) {
    const std::uint16_t flag = h.flags[i];
    if (flag >= flag_times_.size()) continue;
    if (flag_times_[flag] >= kChangesAFlag) {
      ++out.moments_held[pw::kMomentFlag];
      continue;
    }
    ++flag_times_[flag];
    follow(add(pw::kMomentFlag, flag, ms, out), ms);
  }
  return tell_;
}

std::uint32_t FoesMoments::look(const FoesWatch::Happened& h, const FoesWatch::Self& self, const Scene& scene,
                                const Menus& menus, std::uint64_t ms, WorldFoes& out) {
  tell_ = pw::kMomentNone;
  self_ = self;
  scene_ = scene;
  named_ = h.named;
  named_n_ = h.named_n;
  // A press, first of all, so that it is the one this look tells: only by a look that reads the main player's
  // health, and given up after kPressWaitMs with none.
  if (presses_ > presses_told_) {
    if (!press_waits_) {
      press_waits_ = true;
      press_since_ = ms;
    }
    if (self.hp_read) {
      while (presses_told_ < presses_) follow(add(pw::kMomentPress, ++presses_told_, ms, out), ms);
      press_waits_ = false;
    } else if (ms - press_since_ >= kPressWaitMs) {
      out.moments_held[pw::kMomentPress] += presses_ - presses_told_;
      presses_told_ = presses_;
      press_waits_ = false;
    }
  }
  // The main player's health at nothing: once each time it comes there from more.
  if (self.hp_read) {
    const bool zero = self.hp == 0;
    if (zero && !was_zero_ && alive_seen_) add(pw::kMomentHealthZero, 0, ms, out);
    was_zero_ = zero;
    if (!zero) alive_seen_ = true;
  }
  const auto each = [&](const std::array<std::uint16_t, FoesWatch::Happened::kMost>& places, std::size_t n,
                        std::array<std::uint8_t, WorldFoes::kPlaces>& used, std::uint32_t most, std::uint32_t kind) {
    bool any = false;
    for (std::size_t i = 0; i < n; ++i) {
      const std::uint16_t place = places[i];
      if (place >= used.size()) continue;
      if (used[place] >= most) {
        ++out.moments_held[kind];
        continue;
      }
      ++used[place];
      const std::uint16_t row = add(kind, place, ms, out);
      if (kind == pw::kMomentEpisodeClose) follow(row, ms);
      any = true;
    }
    return any;
  };
  const bool closed = each(h.closed, h.closed_n, closes_, kClosesAPlace, pw::kMomentEpisodeClose);
  const bool opened = each(h.opened, h.opened_n, opens_, kOpensAPlace, pw::kMomentEpisodeOpen);
  this->menus(menus, ms, out);
  // Ten seconds on inside an open episode of falling health: from the stretch's start, or from the last start or
  // end of an episode that was a moment.
  if (h.falling_n == 0) {
    falling_ = false;
  } else {
    if (!falling_ || closed || opened) every_from_ = ms;
    falling_ = true;
    if (ms - every_from_ >= kEveryMs) {
      every_from_ = ms;
      bool any = false;
      for (std::size_t i = 0; i < h.falling_n && !any; ++i) {
        const std::uint16_t place = h.falling[i];
        if (place >= every_.size() || every_[place] >= kEveryAPlace) continue;
        ++every_[place];
        add(pw::kMomentEpisode, place, ms, out);
        any = true;
      }
      if (!any) ++out.moments_held[pw::kMomentEpisode];
    }
  }
  // The system page, by the menus' number as this look read it, and for a second after its bit went (the page
  // may still be drawn, going); a look that did not read the number keeps the last answer.
  if (menus.open_kinds) {
    if (menus.system_bit != 0 && (*menus.open_kinds & menus.system_bit) != 0) {
      system_ = true;
      system_until_ = ms + kSystemGoneMs;
    } else if (system_ && ms >= system_until_) {
      system_ = false;
    }
  }
  // Two seconds on from a flag's change or an episode's end: told by a look that tells nothing else, so that the
  // launcher's picture is this moment's own; a look that tells another leaves it to the next.
  if (after_due_ && ms >= after_at_ && tell_ == pw::kMomentNone) {
    if (afters_ >= kAftersARun) {
      ++out.moments_held[pw::kMomentAfter];
    } else {
      ++afters_;
      add(pw::kMomentAfter, after_of_, ms, out);
    }
    after_due_ = again_due_;
    after_at_ = again_at_;
    after_of_ = again_of_;
    again_due_ = false;
  }
  // Half a minute with no picture, where the launcher takes pictures, with a save loaded and no system page:
  // counted from the last picture the launcher took, from the last steady moment told (the launcher may have had
  // its reasons to take none), and from the last look that read no health of the main player.
  if (!steady_started_ || pictured_ || !self.hp_read || !pictures_on_) {
    steady_started_ = true;
    pictured_ = false;
    steady_from_ = ms;
  } else if (tell_ == pw::kMomentNone && !system_ && ms - steady_from_ >= kSteadyMs) {
    steady_from_ = ms;
    if (steadies_ >= kSteadiesARun) {
      ++out.moments_held[pw::kMomentSteady];
    } else {
      ++steadies_;
      add(pw::kMomentSteady, 0, ms, out);
    }
  }
  return tell_;
}

void FoesMoments::menus(const Menus& menus, std::uint64_t ms, WorldFoes& out) {
  if (!menus.asked) return;
  out.menus_on = true;
  ++out.menus_asked;
  out.menus_failed += menus.failed ? 1 : 0;
  const auto tally = [&](std::size_t which, std::uint64_t value) {
    ++out.menus_read[which];
    WorldFoes::MenuRow* row = nullptr;
    for (std::uint32_t i = 0; i < out.menu_row_n; ++i) {
      WorldFoes::MenuRow& r = out.menu_rows[i];
      if (r.which == which && r.value == value) {
        row = &r;
        break;
      }
    }
    if (row == nullptr) {
      if (out.menu_row_n >= out.menu_rows.size()) {
        ++out.menu_rows_more;
        return;
      }
      row = &out.menu_rows[out.menu_row_n++];
      row->which = static_cast<std::uint8_t>(which);
      row->value = value;
      row->first_ms = ms;
    }
    ++row->looks;
    row->last_ms = ms;
  };
  static_assert(WorldFoes::kMenuValues == 4 && WorldFoes::kMenuOpenKinds == 3);
  for (std::size_t i = 0; i < menus.leads.size(); ++i) {
    if (menus.leads[i]) tally(i, *menus.leads[i]);
  }
  if (menus.open_kinds) tally(WorldFoes::kMenuOpenKinds, *menus.open_kinds);
  // The four together, where every one was read: a look that lacks one has no state, and the next begins anew.
  if (!menus.open_kinds || !menus.leads[0] || !menus.leads[1] || !menus.leads[2]) {
    cur_valid_ = false;
    return;
  }
  State now;
  now.kinds = *menus.open_kinds & ~menus.subtitle_bit;
  now.menu_up = static_cast<std::uint32_t>((*menus.leads[0] >> 24) & 0xFF);
  now.npc_menu = static_cast<std::uint32_t>(*menus.leads[1] & 0xFFFF'FFFFu);
  now.hud_state = static_cast<std::uint32_t>(*menus.leads[2] & 3);
  WorldFoes::MenuState* row = nullptr;
  for (std::uint32_t i = 0; i < out.menu_state_n; ++i) {
    WorldFoes::MenuState& r = out.menu_states[i];
    if (r.kinds == now.kinds && r.menu_up == now.menu_up && r.npc_menu == now.npc_menu &&
        r.hud_state == now.hud_state) {
      row = &r;
      break;
    }
  }
  if (row == nullptr && out.menu_state_n < out.menu_states.size()) {
    row = &out.menu_states[out.menu_state_n++];
    *row = WorldFoes::MenuState{};
    row->kinds = now.kinds;
    row->menu_up = now.menu_up;
    row->npc_menu = now.npc_menu;
    row->hud_state = now.hud_state;
    row->first_ms = ms;
  }
  if (row == nullptr) {
    ++out.menu_states_more;
  } else {
    ++row->looks;
    row->last_ms = ms;
  }
  if (!cur_valid_ || !(now == cur_)) {
    cur_ = now;
    cur_valid_ = true;
    cur_done_ = false;
    cur_since_ = ms;
    return;
  }
  if (cur_done_ || ms - cur_since_ < kStoodMs) return;
  cur_done_ = true;
  const bool changed = settled_valid_ && !(now == settled_);
  const std::uint32_t kind = changed && now.kinds != settled_.kinds ? pw::kMomentMenu : pw::kMomentLead;
  settled_ = now;
  settled_valid_ = true;
  if (row == nullptr) return;
  ++row->stood;
  if (!changed) return;
  if (row->told >= kTimesAState) {
    ++out.moments_held[kind];
    return;
  }
  ++row->told;
  add(kind, static_cast<std::uint32_t>(row - out.menu_states.data()), ms, out);
}

}  // namespace en::shell
