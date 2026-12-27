#pragma once
// Silent voices of the game's own, to stand in a row of the talk sheet for the voice of one person's line (0013 §21.12). A
// line of the game lives exactly as long as its sound (Lodestar's package 67), so one that is to stay up unheard needs a
// voice that is there, is silent and is long enough:
//
//   for (const auto& s : en::dk::silent_voices(banks, voice, 8)) ...   // the longest first
//
// Which banks the game has loaded isn't known here. LIKELY it has the one that this person's voices play from, and the
// one that goes by no number. The numbers stay on the player's PC: in no log, no report and no file of ours.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/voice_banks.hpp"

namespace en::dk {

inline constexpr std::uint32_t kLongestSilence = 60'000;  // milliseconds: a line is never to hang for longer

struct SilentVoice {
  std::int32_t voice = 0;    // as the sheet's column of voices has it, a man's and a woman's alike
  std::uint32_t millis = 0;  // how long it lasts, from 1 to kLongestSilence; of several sounds, the shortest
  bool own = false;          // it lies in a bank that `of` plays from; else in the one that goes by no number
};
// By falling length, those of an own bank before the others of the same length, and each length once of either. A voice counts
// when all that it plays is LIKELY silence (kSilenceMaker) of a known length. `of` is any voice of the person's, and `known`
// number_of's.
[[nodiscard]] std::vector<SilentVoice> silent_voices(const VoiceBanks& banks, std::int32_t of, std::size_t most,
                                                     std::span<const std::int32_t> known = {});

}  // namespace en::dk
