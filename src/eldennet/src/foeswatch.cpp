#include "en/shell/foeswatch.hpp"

#include <algorithm>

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
  // What this look did not find has ended.
  for (std::size_t i = 0; i < open_n_;) {
    if (open_[i].seen) {
      ++i;
      continue;
    }
    close(open_[i], l, self, ms, out);
    open_[i] = open_[--open_n_];
  }
}

void FoesWatch::close(const Open& o, const FoesLook& l, const Self& self, std::uint64_t ms, WorldFoes& out) {
  if (o.episode == kNotKept) return;
  WorldFoes::Episode& e = out.episodes[o.episode];
  e.gone_ms = ms;
  if (self.clock) {
    e.hour_gone = self.hour;
    e.minute_gone = self.minute;
  }
  e.self_hp_read = self.hp_read;
  e.self_hp_gone = self.hp_read ? self.hp : 0;
  self_into(e, self);
  const std::size_t watched = std::min<std::size_t>(l.watched_n, FoesLook::kWatched);
  for (std::size_t i = 0; i < watched; ++i) {
    const FoesLook::Watched& w = l.watched[i];
    if (w.handle != o.handle || !w.nearby) continue;
    if (w.dead) e.dead_seen = true;
    e.hp_gone_read = w.hp_read;
    e.hp_gone = w.hp_read ? w.hp : 0;
    break;
  }
  const bool felled = e.dead_seen || (e.hp_read && e.hp_last == 0) || (e.hp_gone_read && e.hp_gone == 0);
  e.outcome = felled ? WorldFoes::kFelled : e.self_zero_seen ? WorldFoes::kDied : WorldFoes::kLeft;
}

void FoesWatch::flags(std::span<const std::uint8_t> states, const Self& self, std::uint64_t ms, WorldFoes& out) {
  const std::size_t n = std::min(states.size(), WorldFoes::kFlags);
  out.flags_asked = static_cast<std::uint32_t>(n);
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

}  // namespace en::shell
