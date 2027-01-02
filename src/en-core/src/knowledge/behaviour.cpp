// The behaviour settings' bounds (behaviour.hpp; ARCH §11.5; NPC §1.4, §9.1, §9.4).
#include "en/core/behaviour.hpp"

#include <algorithm>
#include <cmath>

namespace en::core {

namespace {

bool slug(std::string_view s) {
  if (s.empty() || s.size() > 32 || !(s[0] >= 'a' && s[0] <= 'z')) return false;
  return std::all_of(s.begin(), s.end(),
                     [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

bool row_number(std::string_view s) {
  return !s.empty() && s.size() <= 10 && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

}  // namespace

std::optional<Reaction> reaction_of(std::string_view id) noexcept {
  for (std::size_t i = 0; i < kReactionCount; ++i) {
    if (kReactionIds[i] == id) return static_cast<Reaction>(i);
  }
  return std::nullopt;
}

std::optional<Allow> allow_of(std::string_view key) noexcept {
  for (std::size_t i = 0; i < kAllowCount; ++i) {
    if (kAllowKeys[i] == key) return static_cast<Allow>(i);
  }
  return std::nullopt;
}

std::optional<NpcKind> npc_kind_of(std::string_view name) noexcept {
  for (std::size_t i = 0; i < kNpcKindCount; ++i) {
    if (kNpcKinds[i] == name) return static_cast<NpcKind>(i);
  }
  return std::nullopt;
}

bool AllowSet::empty() const noexcept {
  return reactions.empty() && std::none_of(keys.begin(), keys.end(), [](const auto& k) { return k.has_value(); });
}

bool allow_key_form(std::string_view key) noexcept {
  if (key == "boss" || key == "invader" || key == "mount") return true;
  const std::size_t colon = key.find(':');
  if (colon == std::string_view::npos) return false;
  const std::string_view head = key.substr(0, colon);
  const std::string_view rest = key.substr(colon + 1);
  if (head == "kind") return rest != "unknown" && npc_kind_of(rest).has_value();
  if (head == "named") return row_number(rest);
  constexpr std::array<std::string_view, 8> kPrefixes = {"persona",  "character", "mine",   "card",
                                                         "creature", "merchant",  "summon", "folk"};
  return std::find(kPrefixes.begin(), kPrefixes.end(), head) != kPrefixes.end() && slug(rest);
}

std::optional<std::string> check_behaviour(const Behaviour& b) {
  const auto out = [](float v, Bounds r) { return !std::isfinite(v) || v < r.lo || v > r.hi; };
  const auto whole_out = [](std::uint32_t v, WholeBounds r) { return v < r.lo || v > r.hi; };
  if (out(b.range.talk_m, Ranges::kTalk)) return std::string("range.talk_m");
  if (out(b.range.hear_m, Ranges::kHear)) return std::string("range.hear_m");
  if (out(b.range.fight_m, Ranges::kFight)) return std::string("range.fight_m");
  if (out(b.pacing.gap_s, Pacing::kGap)) return std::string("pacing.gap_s");
  if (out(b.pacing.group_gap_s, Pacing::kGroupGap)) return std::string("pacing.group_gap_s");
  if (whole_out(b.pacing.fight_max, Pacing::kFightMax)) return std::string("pacing.fight_max");
  if (whole_out(b.pacing.idle_max, Pacing::kIdleMax)) return std::string("pacing.idle_max");
  if (whole_out(b.pacing.talk_max, Pacing::kTalkMax)) return std::string("pacing.talk_max");
  for (std::size_t i = 0; i < kReactionCount; ++i) {
    if (whole_out(b.reactions.by_id[i].cooldown_s, Reactions::cooldown(static_cast<Reaction>(i)))) {
      return "reactions." + std::string(kReactionIds[i]) + ".cooldown_s";
    }
  }
  if (whole_out(b.autonomy.period_s, Autonomy::kPeriod)) return std::string("autonomy.period_s");
  if (whole_out(b.autonomy.with_you_s, Autonomy::kWithYou)) return std::string("autonomy.with_you_s");
  if (whole_out(b.pools.max_jobs_per_session, Pools::kMaxJobs)) return std::string("pools.max_jobs_per_session");
  if (whole_out(b.knowledge.lines, KnowledgeLimits::kLines)) return std::string("knowledge.lines");
  if (whole_out(b.memory.lines, MemoryLimits::kLines)) return std::string("memory.lines");
  if (whole_out(b.replies.words_max, ReplyLimits::kWords)) return std::string("replies.words_max");
  for (const auto& [key, set] : b.allow) {
    if (!allow_key_form(key)) return std::string("allow.(a key of the wrong form)");
    for (const Allow seam : {Allow::Actions, Allow::Gestures}) {
      if (set.keys[static_cast<std::size_t>(seam)].value_or(false))
        return "allow." + key + "." + std::string(to_string(seam));
    }
  }
  return std::nullopt;
}

}  // namespace en::core
