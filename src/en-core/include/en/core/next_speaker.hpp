#pragma once

// The next speaker (NPC §9.2; ARCH §11.8; O97): the decision call that picks who among two or more profiled NPCs a
// moment leaves free to speak up does so, and to whom, or no one. Code builds the pairs (each speaker every gate and the
// pacing would admit now, with one addressee its motive allows), under one neutral label per NPC, and always offers
// silence; the model picks one pair; the scheduler's own pick is the rule and the fallback.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

inline constexpr std::string_view kNextSpeakerTask = "next_speaker";
inline constexpr std::string_view kNextSpeakerTemplate = "prompts/decisions/10_next_speaker.j2";
inline constexpr std::string_view kNextSpeakerQuestion = "Who here would speak up now, and to whom, if anyone?";
inline constexpr std::string_view kSilenceKey = "none";
inline constexpr std::size_t kNextSpeakerMaxOptions = 12;  // silence and at most 11 pairs

struct NextSpeaker {
  std::string label;                // its neutral label: A, B, …, the same in every pair it is in
  std::string summary;              // who it is at its stage (Persona::summary_at)
  std::vector<std::string> stirs;   // what stirs it, its persona's `stirs`
};

struct NextSpeakerPair {
  std::string key;      // the option's key: the speaker's label while each speaker has one pair
  std::string speaker;  // a speaker's label
  std::string to;       // whom it addresses: "the Tarnished", another's label, or empty for no one
};

struct NextSpeakerInput {
  std::string moment;                     // the motive's line, in our words (NPC §7.8)
  std::vector<NextSpeaker> speakers;      // 1 to 11, in the order of their labels
  // Addressees that are not speakers (an answer's heard speaker, another NPC that heard the line): each its label,
  // after the speakers', and its public summary, or a card's label as a line names it; no stirs.
  std::vector<NextSpeaker> others;
  std::vector<NextSpeakerPair> pairs;     // 1 to 11; silence is added after them
  std::string rule;                       // the scheduler's pick: one pair's key
};

// One option's line as code writes it: "A, to the Tarnished"; "B, to C"; "A, to no one".
[[nodiscard]] std::string pair_text(const NextSpeakerPair& p);

// The call: task "next_speaker", the moment, each speaker's summary and stirs, each other's summary, each pair's line,
// silence under
// "none"; the rule the scheduler's pick; its messages from the pack's template where `files` holds it (else the
// decision client's built-in layout). A template that fails to render leaves the built-in layout too.
[[nodiscard]] proto::DecisionCall next_speaker_call(const NextSpeakerInput& in, std::span<const ContentFile> files);

}  // namespace en::core
