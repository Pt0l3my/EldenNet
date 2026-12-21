#pragma once
// Tools › Event monitor (PAGES §4.6.8; roadmap S13.3.a): what the Tarnished perceived this session, and what became of
// each line somebody had a mind to say, in the page's words. Pure: the facts are the core's (proto/seen.hpp,
// proto/fates.hpp), served as the memory pages' are.
//
// What a row never tells (SP5, SP7):
//   - a person not met on this journey reads "Someone", as a stranger does, and their own lines (only a person with a
//     profile has any) are left out, uncounted;
//   - that somebody has business with the Tarnished and is waiting: a refused `stage_talk` is left out; one played is
//     told, since it was seen;
//   - that a person with a profile is near: the two rules that keep a line back for it share their words with the one
//     for the game's own scripted lines;
//   - that somebody off screen is near: the core leaves those rows out itself (core/fates.hpp).
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "en/overlay/memory.hpp"
#include "en/proto/fates.hpp"

namespace en::overlay {

inline constexpr std::string_view kDecisionsTopic = "monitor.decisions";
inline constexpr std::string_view kEventsTopic = "monitor.events";

// The moment a line was for, in words ("Struck hard"); the id itself for one this build has no words for.
[[nodiscard]] std::string moment_words(std::string_view trigger);
// Why a line was held back or not shown; `left_ms`, how long the rule had still to run then (0: not known).
[[nodiscard]] std::string reason_words(std::string_view why, std::uint64_t left_ms);

[[nodiscard]] nlohmann::json decisions_body(const MemoryFacts* f);
[[nodiscard]] nlohmann::json events_body(const MemoryFacts* f);

}  // namespace en::overlay
