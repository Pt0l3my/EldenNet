// The journey's pictures, EldenNet's side (pictures.hpp; S14.3.e; WHY§1129).
#include "en/overlay/pictures.hpp"

#include <algorithm>

#include "en/overlay/memory.hpp"
#include "graceui.h"

namespace en::overlay {

void Pictures::set_limit(std::uint32_t limit) noexcept { limit_ = std::clamp(limit, kMinLimit, kMaxLimit); }

void Pictures::counted(std::uint16_t journey, std::uint32_t stored) {
  Count& c = counts_[journey];
  c.stored = stored;
  c.taken = 0;
}

std::optional<std::uint32_t> Pictures::held(std::uint16_t journey) const {
  const auto it = counts_.find(journey);
  if (it == counts_.end()) return std::nullopt;
  std::uint64_t n = std::uint64_t{it->second.stored} + it->second.taken;
  for (const auto& [ticket, ask] : waiting_) {
    if (ask.journey == journey) ++n;
  }
  return static_cast<std::uint32_t>(std::min<std::uint64_t>(n, 0xFFFFFFFFu));
}

std::optional<Pictures::Ask> Pictures::want(const proto::StoredEvent& ev, std::uint64_t play_ms,
                                            const StageLines& lines) const {
  if (ev.id <= 0 || ev.journey < 1 || ev.t_play_ms < 0) return std::nullopt;
  const auto pt = static_cast<std::uint64_t>(ev.t_play_ms);
  if (pt + kFreshMs < play_ms) return std::nullopt;  // held while the file opened: a later frame would stand for it
  const std::uint64_t conv = ev.conv_id && *ev.conv_id > 0 ? static_cast<std::uint64_t>(*ev.conv_id) : 0;
  const auto m = moment_of(static_cast<std::uint64_t>(ev.id), pt, ev.kind, ev.subject, ev.payload, ev.seen, conv);
  if (!m || m->kind == MomentFacts::Kind::Native) {
    return std::nullopt;  // nothing the Journey draws (a native talk is never a step of its own)
  }
  std::string once;
  if (m->kind == MomentFacts::Kind::Seen || m->kind == MomentFacts::Kind::Changed) {
    const StageLine::On on = m->kind == MomentFacts::Kind::Seen ? StageLine::On::Seen : StageLine::On::Event;
    if (!lines || m->persona.empty() || m->stage.empty()) return std::nullopt;
    const std::optional<StageLine> l = lines(m->persona, m->stage);
    if (!l || l->base || l->on != on || l->title.empty() || l->line.empty()) return std::nullopt;
    once = std::string(on == StageLine::On::Seen ? "seen/" : "event/") + m->persona + "/" + m->stage;
    if (once_.count({ev.journey, once}) != 0) return std::nullopt;
  }
  const auto n = held(ev.journey);
  if (!n || *n >= limit_) return std::nullopt;  // unread, or at the limit: no more for this journey
  for (const auto& [ticket, ask] : waiting_) {
    if (ask.event == ev.id && ask.journey == ev.journey) return std::nullopt;  // asked already
  }
  return Ask{ev.journey, ev.id, key(ev.journey, ev.id), std::move(once)};
}

void Pictures::tried(const Ask& ask) {
  if (!ask.once.empty()) once_.emplace(ask.journey, ask.once);
}

void Pictures::asked(const Ask& ask, std::uint64_t ticket) { waiting_[ticket] = ask; }

std::optional<Pictures::Taken> Pictures::ended(std::uint64_t ticket, std::uint32_t status, std::uint32_t width,
                                               std::uint32_t height) {
  const auto it = waiting_.find(ticket);
  if (it == waiting_.end()) return std::nullopt;
  const Ask ask = it->second;
  waiting_.erase(it);
  if (status != GRACEUI_CAPTURE_OK || width < 1 || width > 512 || height < 1 || height > 512) return std::nullopt;
  if (auto c = counts_.find(ask.journey); c != counts_.end()) ++c->second.taken;
  return Taken{ask.journey, ask.event, width, height};
}

void Pictures::forgotten(std::uint16_t journey) {
  std::erase_if(waiting_, [&](const auto& kv) { return kv.second.journey == journey; });
  std::erase_if(once_, [&](const auto& o) { return o.first == journey; });
  if (auto c = counts_.find(journey); c != counts_.end()) c->second = Count{};
}

std::string Pictures::key(std::uint16_t journey, proto::EventId event) {
  return "j" + std::to_string(journey) + ".s" + std::to_string(event);
}

std::string Pictures::prefix(std::uint16_t journey) { return "j" + std::to_string(journey) + "."; }

}  // namespace en::overlay
