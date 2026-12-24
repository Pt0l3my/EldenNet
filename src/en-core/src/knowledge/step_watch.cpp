// The steps' numbers borne out in play (step_watch.hpp).
#include "en/core/step_watch.hpp"

#include <algorithm>

namespace en::core {

std::string_view to_string(StepSeen::What w) noexcept { return w == StepSeen::What::Met ? "met" : "rose"; }

std::string_view to_string(StepSeen::Reading r) noexcept {
  switch (r) {
    case StepSeen::Reading::Right: return "right";
    case StepSeen::Reading::Wrong: return "wrong";
    case StepSeen::Reading::Mixed: return "mixed";
    case StepSeen::Reading::Unsure: return "unsure";
  }
  return "";
}

std::optional<StepSeen> judge(const StepBodies& row, std::uint32_t body, const ReadNumber& read) {
  const std::optional<bool> number = read(row.number);
  if (!number) return std::nullopt;
  StepSeen s;
  s.number = row.number;
  s.body = body;
  s.likely = row.likely;
  const auto beside = [&](const std::vector<std::uint32_t>& numbers, bool wanted) {
    for (const std::uint32_t n : numbers) {
      const std::optional<bool> is = read(n);
      if (is && *is == wanted) continue;
      std::vector<std::uint32_t>& list = is ? s.against : s.unread;
      if (list.size() < StepSeen::kMost) list.push_back(n);
    }
  };
  beside(row.other, false);
  if (!*number) {
    if (!s.against.empty()) return std::nullopt;  // another step's number put the body there: its row is the one met
    s.reading = s.unread.empty() ? StepSeen::Reading::Wrong : StepSeen::Reading::Unsure;
    return s;
  }
  beside(row.set, true);
  beside(row.clear, false);
  s.reading = s.against.empty() ? StepSeen::Reading::Right : StepSeen::Reading::Mixed;
  return s;
}

void StepWatch::stands(const std::vector<StepBodies>& rows, proto::ChrHandle handle, std::uint32_t body,
                       std::uint16_t journey, Mono now, const ReadNumber& read, std::vector<StepSeen>& out) {
  const auto puts = [&](const StepBodies& r) {
    return std::find(r.bodies.begin(), r.bodies.end(), body) != r.bodies.end();
  };
  if (body == 0 || std::none_of(rows.begin(), rows.end(), puts) || !stay_.stayed(handle, now)) return;
  for (const StepBodies& row : rows) {
    if (!puts(row)) continue;
    std::optional<StepSeen> s = judge(row, body, read);
    if (!s) continue;
    s->moved = std::find(moved_.begin(), moved_.end(), row.who) != moved_.end();
    const auto told = [&](const Said& b) {
      return b.number == row.number && b.journey == journey && (s->moved || (!b.moved && b.reading == s->reading));
    };
    if (std::any_of(said_.begin(), said_.end(), told)) continue;
    said_.push_back({row.number, journey, s->reading, s->moved});
    s->journey = journey;
    s->at = now;
    out.push_back(std::move(*s));
  }
}

void StepWatch::moved(std::string_view who) {
  if (std::find(moved_.begin(), moved_.end(), who) == moved_.end()) moved_.emplace_back(who);
}

void StepWatch::clear() noexcept {
  stay_.clear();
  said_.clear();
  moved_.clear();
}

}  // namespace en::core
