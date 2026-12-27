#pragma once
// Between whoever decides that something is said and whoever makes it heard (SN09 V3; O260). The core orders, sentence
// by sentence; the shell's voice obeys and tells on every step how each stands. The words are a character's: never for
// a log, a recording or a report.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/snapshot.hpp"

namespace en::proto {

using SpeechId = std::uint64_t;

// The Tarnished among the voices (O277): in `voiced` once the player has chosen a voice for themself.
inline constexpr std::string_view kPlayerVoice = "you";

struct SpeechOrder {
  enum class What : std::uint8_t {
    Make,    // have the sentence made; it isn't heard before its Play
    Play,    // it may sound now, after what of its voice still sounds
    Drop,    // the sentence isn't wanted any more
    Stop,    // the voice falls silent at once; what was made stays, for another Play
    Forget,  // the voice falls silent at once and nothing of it is wanted any more
  };
  What what = What::Make;
  SpeechId id = 0;      // Make, Play, Drop: the sentence
  SpeechId voice = 0;   // what one speaker says in one breath, a reply for the most part
  std::string persona;  // Make: whose voice
  ChrHandle body;       // Make: where it comes from; none for one with no body
  std::string text;     // Make
  bool unasked = false;  // Make: a line of their own accord, for whose voice nobody waits

  friend bool operator==(const SpeechOrder&, const SpeechOrder&) = default;
};

// How a sentence stands that was ordered and not forgotten.
struct SpeechState {
  enum class At : std::uint8_t { Making, Ready, Playing, Done, Failed };
  SpeechId id = 0;
  At at = At::Making;
  std::uint32_t length_ms = 0;  // from Ready on
  std::uint32_t heard_ms = 0;   // from Playing on

  friend bool operator==(const SpeechState&, const SpeechState&) = default;
};

// The voice as it stands: the newest counts. Nobody in `voiced` when voices are off or can't be had.
struct SpeechNow {
  std::vector<std::string> voiced;  // the personas who have a voice
  std::vector<SpeechState> lines;

  friend bool operator==(const SpeechNow&, const SpeechNow&) = default;
};

}  // namespace en::proto
