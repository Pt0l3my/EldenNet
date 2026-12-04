#pragma once
// Speaking up: the motive (MEM §12.14; O32; DESIGN §8.9; v0.4 slice 4). `beckons(P, now)` is a pure function over
// what was recorded: whether a persona's active stage waits on the Tarnished talking with it, and the stage's `beckon`
// for the own-initiative task (unasked.hpp). The core gathers its input (core.cpp's own host): the knowledge view's
// active stage (the stage machine as it is, Unlock mode), the stage's `talked` evaluated in three values, and the
// persona's recorded times: its StageChanged and NativeTalkEnded, folded into the store's facts (`stage_pt`,
// `talk_ended_pt`; facts.hpp) while the file is open, else this session's own record of them.
//
//   beckons(P, now):
//     require have_frame; S = P's active stage; require S.beckon; require conscious(P) = awake
//     t_S = pt of the latest StageChanged{P, to: S} (the base stage: the journey's first flag frame)
//     trusted = fold_trusted(P, S, t_S)
//     talked = (S.talked set and ≠ F) or (trusted and a NativeTalkEnded{P} with pt ≥ t_S − 10 s)
//              or (S.talked unset and not trusted)
//     require not talked
//
// fold_trusted: S became active through a StageChanged recorded live, after the journey's first flag frame, or S is
// the base stage and that first frame came at the journey's start (play time under 60 s at that frame, or the NG+
// transition); and P has no `forgotten` row since t_S − 10 s. Otherwise only a verified `S.talked` arms the motive.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "en/core/content.hpp"    // Conscious
#include "en/core/knowledge.hpp"  // Tri

namespace en::core {

inline constexpr std::int64_t kTalkSettleMs = 10000;   // the 10 s settle window (MEM §12.14)
inline constexpr std::int64_t kJourneyStartMs = 60000;  // a first frame under 60 s of play is the journey's start

struct BeckonInput {
  bool have_frame = false;            // the playthrough's first flag frame has come
  bool base = false;                  // S is the base stage
  std::string_view stage;             // S's id
  std::string_view beckon;            // S.beckon; empty: unset
  std::optional<Tri> talked;          // S.talked, evaluated; none: unset
  Conscious conscious = Conscious::Unknown;
  std::optional<std::int64_t> stage_pt;     // the latest StageChanged{P, to: S} recorded
  std::optional<std::int64_t> frame_pt;     // the journey's first flag frame, as recorded
  bool frame_at_start = false;              // that frame came at the journey's start
  std::optional<std::int64_t> talk_end_pt;  // P's latest NativeTalkEnded recorded
  std::optional<std::int64_t> forgot_pt;    // P's latest "Forget this NPC"
};

struct Beckon {
  std::string stage;
  std::string text;

  friend bool operator==(const Beckon&, const Beckon&) = default;
};

// t_S when the record covers it: the time S began, as the fold may trust it; none when it may not.
[[nodiscard]] std::optional<std::int64_t> fold_trusted(const BeckonInput& in) noexcept;
[[nodiscard]] std::optional<Beckon> beckons(const BeckonInput& in);

}  // namespace en::core
