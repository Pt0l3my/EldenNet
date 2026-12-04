// The pacing core (schedule.hpp; NPC §9.4, DESIGN §9.4; O31).
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

#include "en/core/schedule.hpp"

namespace en::core {

namespace {

PlayMs ms_of(float seconds) noexcept { return static_cast<PlayMs>(std::lround(double{seconds} * 1000.0)); }

std::size_t class_index(LineClass c) noexcept { return static_cast<std::size_t>(c); }

}  // namespace

const char* to_string(LineClass c) noexcept {
  switch (c) {
    case LineClass::Combat:
      return "combat";
    case LineClass::Ambient:
      return "ambient";
    case LineClass::Autonomous:
      return "autonomous";
  }
  return "combat";
}

bool pace_before(const PaceRequest& a, const PaceRequest& b) noexcept {
  return std::make_tuple(a.cls, a.priority, b.event_mono, a.order, a.id) <
         std::make_tuple(b.cls, b.priority, a.event_mono, b.order, b.id);
}

std::uint32_t Pacer::cap(LineClass c) const noexcept {
  switch (c) {
    case LineClass::Combat:
      return pacing_.fight_max;
    case LineClass::Ambient:
      return pacing_.idle_max;
    case LineClass::Autonomous:
      return pacing_.talk_max;
  }
  return 0;
}

void Pacer::add(PaceRequest r) {
  if (waiting_.size() >= kMaxWaiting) {
    // The worst waiting request makes room (impl): a flood of fires never grows the queue.
    const auto worst = std::max_element(waiting_.begin(), waiting_.end(), pace_before);
    if (pace_before(r, *worst)) {
      *worst = std::move(r);
    }
    return;
  }
  waiting_.push_back(std::move(r));
}

void Pacer::prune(PlayMs now) const {
  for (auto& entries : window_) {
    std::erase_if(entries, [&](const Entry& e) { return e.reservation == 0 && now - e.t >= window_ms(); });
    // A reservation's slot ages from its send time too, but stays while it is held (its line may still show).
  }
}

std::size_t Pacer::in_window(LineClass c, PlayMs now) const noexcept {
  prune(now);
  const auto& entries = window_[class_index(c)];
  return static_cast<std::size_t>(std::count_if(
      entries.begin(), entries.end(), [&](const Entry& e) { return e.reservation != 0 || now - e.t < window_ms(); }));
}

bool Pacer::cooling(std::string_view key, PlayMs now) const noexcept {
  const auto it = cooling_.find(key);
  return it != cooling_.end() && it->second.until > now;
}

bool Pacer::key_free(std::string_view key, PlayMs now) const noexcept {
  if (key.empty()) return true;
  if (cooling(key, now)) return false;
  return std::none_of(reservations_.begin(), reservations_.end(),
                      [&](const auto& r) { return r.second.request.key == key; });
}

bool Pacer::group_ready(std::uint64_t group, PlayMs now) const noexcept {
  if (group == 0) return true;
  const auto it = groups_.find(group);
  return it == groups_.end() || now - it->second >= ms_of(pacing_.group_gap_s);
}

bool Pacer::gaps_met(const PaceRequest& r, PlayMs now) const noexcept {
  if (r.exempt) return true;
  if (last_line_ && now - *last_line_ < ms_of(pacing_.gap_s)) return false;
  if (r.cls == LineClass::Combat && r.group != 0) {
    if (const auto it = groups_.find(r.group); it != groups_.end() && now - it->second < ms_of(pacing_.group_gap_s)) {
      return false;
    }
  }
  return true;
}

bool Pacer::admissible(const PaceRequest& r, const PaceClock& now) const {
  if (!key_free(r.key, now.play)) return false;
  if (!gaps_met(r, now.play)) return false;
  if (!r.exempt && in_window(r.cls, now.play) >= cap(r.cls)) return false;
  return true;
}

void Pacer::record(const PaceRequest& r, PlayMs at) {
  last_line_ = at;
  if (r.cls == LineClass::Combat && r.group != 0) groups_[r.group] = at;
  window_[class_index(r.cls)].push_back(Entry{at, 0});
  if (!r.key.empty() && r.cooldown_ms > 0) {
    if (cooling_.size() >= kMaxKeys && cooling_.find(r.key) == cooling_.end()) {
      // The key that frees soonest makes room (impl).
      const auto soonest = std::min_element(cooling_.begin(), cooling_.end(), [](const auto& a, const auto& b) {
        return a.second.until < b.second.until;
      });
      cooling_.erase(soonest);
    }
    cooling_[r.key] = Cool{at + r.cooldown_ms, r.generic_key};
  }
}

std::optional<PaceRequest> Pacer::step(const PaceClock& now, const Holds& holds) {
  // 1. Expired, of an older epoch, or held by a gate.
  std::erase_if(waiting_, [&](const PaceRequest& r) {
    return now.mono >= r.deadline || r.epoch != epoch_ || (holds && !holds(r));
  });
  if (waiting_.empty()) return std::nullopt;
  // 2. The merge, best first.
  std::sort(waiting_.begin(), waiting_.end(), pace_before);
  std::set<std::tuple<LineClass, char, std::uint64_t>> taken;
  std::vector<PaceRequest> kept;
  for (PaceRequest& r : waiting_) {
    const auto speaker = std::make_tuple(r.cls, 's', r.speaker);
    const auto group = std::make_tuple(r.cls, 'g', r.group);
    const bool by_group = r.group != 0 && r.cls != LineClass::Ambient;
    if (taken.count(speaker) != 0 || (by_group && taken.count(group) != 0)) continue;
    taken.insert(speaker);
    if (by_group) taken.insert(group);
    kept.push_back(std::move(r));
  }
  waiting_.clear();
  // 3 and 4. The first admissible in step 4's order (kept is in it already).
  std::optional<PaceRequest> admitted;
  for (auto it = kept.begin(); it != kept.end(); ++it) {
    if (admissible(*it, now)) {
      admitted = std::move(*it);
      kept.erase(it);
      break;
    }
  }
  // 5. One waits per class: the best of what is left.
  std::array<bool, kLineClassCount> has{};
  for (PaceRequest& r : kept) {
    if (has[class_index(r.cls)]) continue;
    has[class_index(r.cls)] = true;
    waiting_.push_back(std::move(r));
  }
  // 6. The clocks.
  if (admitted) record(*admitted, now.play);
  return admitted;
}

std::optional<std::uint64_t> Pacer::reserve(const PaceRequest& r, const PaceClock& now, bool cooldown_at_send) {
  if (r.id == 0 || reservations_.count(r.id) != 0 || !admissible(r, now)) return std::nullopt;
  window_[class_index(r.cls)].push_back(Entry{now.play, r.id});
  if (cooldown_at_send && !r.key.empty() && r.cooldown_ms > 0) {
    cooling_[r.key] = Cool{now.play + r.cooldown_ms, r.generic_key};
  }
  reservations_.emplace(r.id, Reservation{r, cooldown_at_send});
  return r.id;
}

bool Pacer::shown(std::uint64_t reservation, const PaceClock& now) {
  const auto it = reservations_.find(reservation);
  if (it == reservations_.end()) return false;
  const PaceRequest r = it->second.request;
  const bool at_send = it->second.cooldown_at_send;
  if (!gaps_met(r, now.play)) {
    ended(reservation);
    return false;
  }
  auto& entries = window_[class_index(r.cls)];
  for (Entry& e : entries) {
    if (e.reservation == reservation) {
      e.t = now.play;
      e.reservation = 0;
    }
  }
  reservations_.erase(it);
  last_line_ = now.play;
  if (r.cls == LineClass::Combat && r.group != 0) groups_[r.group] = now.play;
  if (!at_send && !r.key.empty() && r.cooldown_ms > 0) cooling_[r.key] = Cool{now.play + r.cooldown_ms, r.generic_key};
  return true;
}

void Pacer::ended(std::uint64_t reservation) {
  const auto it = reservations_.find(reservation);
  if (it == reservations_.end()) return;
  for (Entry& e : window_[class_index(it->second.request.cls)]) {
    if (e.reservation == reservation) e.reservation = 0;  // the slot stays, aging from the send time
  }
  reservations_.erase(it);
}

bool Pacer::reserved(std::uint64_t reservation) const noexcept { return reservations_.count(reservation) != 0; }

void Pacer::set_epoch(std::uint64_t epoch) {
  if (epoch == epoch_) return;
  epoch_ = epoch;
  std::erase_if(waiting_, [&](const PaceRequest& r) { return r.epoch != epoch_; });
}

void Pacer::clear_generic() {
  std::erase_if(cooling_, [](const auto& c) { return c.second.generic; });
  waiting_.clear();
}

void Pacer::clear_persona() { std::erase_if(cooling_, [](const auto& c) { return !c.second.generic; }); }

}  // namespace en::core
