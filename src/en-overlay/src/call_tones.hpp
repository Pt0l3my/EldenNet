// The colours of a model call's cells (GraceUI 0.2.149's tones), the same on every page that shows one: AI › Payloads and
// Requests, Home's card and System › Traces. Each stands beside a word or a figure that says the same (never colour
// alone), and "" is no colour.
#pragma once

#include <optional>
#include <string_view>

#include <nlohmann/json.hpp>

#include "en/proto/calls.hpp"
#include "en/proto/traces.hpp"

namespace en::overlay {

// A job's colour on its chip, one of GraceUI's six kinds; none for the self-test, which no NPC's words come from.
[[nodiscard]] inline const char* job_tone(std::string_view slot) noexcept {
  if (slot == proto::kDialogue) return "kind1";
  if (slot == proto::kBarkLive) return "kind2";
  if (slot == proto::kBarkPool || slot == proto::kBarkFight) return "kind3";
  if (slot == proto::kMemory) return "kind4";
  if (slot == proto::kDecisions) return "kind5";
  if (slot == proto::kDraft) return "kind6";
  return "";
}

// How a call ended: what it was for came of it, another model had to answer, or it failed. None while it waits, nor for
// an answer that never reached the screen, which is no fault.
[[nodiscard]] inline const char* outcome_tone(proto::CallOutcome o) noexcept {
  switch (o) {
    case proto::CallOutcome::Shown:
    case proto::CallOutcome::Answered:
    case proto::CallOutcome::PoolFilled: return "moss";
    case proto::CallOutcome::FallbackModel: return "ember";
    case proto::CallOutcome::TimedOut:
    case proto::CallOutcome::Refused:
    case proto::CallOutcome::Failed: return "rot";
    case proto::CallOutcome::Waiting:
    case proto::CallOutcome::NotShown: break;
  }
  return "";
}

// System › Traces' word for a line's speed (traces.hpp).
[[nodiscard]] inline const char* verdict_tone(proto::LineVerdict v) noexcept {
  switch (v) {
    case proto::LineVerdict::Quick: return "moss";
    case proto::LineVerdict::Acceptable: return "ember";
    case proto::LineVerdict::Slow: return "rot";
    case proto::LineVerdict::None: break;
  }
  return "";
}

// How soon a line's first words were on the screen, by its verdict there; none before they are, nor for a call that has
// no aim to be held to. Only that time is ever coloured: a model's first token is not what the aim is of.
[[nodiscard]] inline const char* speed_tone(const proto::CallRow& r) noexcept {
  const std::optional<proto::LineKind> kind = proto::line_of(r.purpose);
  return kind ? verdict_tone(proto::verdict_of(*kind, r.first_page_ms)) : "";
}

// `value` as the row's `member`, left out for no colour (GraceUI D400).
inline void tone(nlohmann::json& row, const char* member, const char* value) {
  if (*value != '\0') row[member] = value;
}

}  // namespace en::overlay
