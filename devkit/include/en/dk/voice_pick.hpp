#pragma once
// Which of a person's recordings make a sample of their voice (0013 §21.5; Engine's K887): one alone whose length fits, or
// several of the same person, one after the other with a short pause. Nothing is decoded here.
//
// The same question has the same answer each time. Those that fit alone come first, the one nearest to the best length
// before the others; `nth` asks for another of them, for when the first isn't a good one to the ear.
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/recording.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr double kVoicePause = 0.35;     // seconds between two recordings of one sample
inline constexpr double kShortestPart = 1;      // a shorter recording is a gasp or a call, LIKELY
inline constexpr double kShortestSample = 3;    // what makes a voice needs as much (0013 §21)
inline constexpr std::size_t kMostVoicedRows = 4'096;

struct VoiceWish {
  std::span<const VoicedRow> rows = {};  // those that the person speaks; kMostVoicedRows at most
  double least = 6, most = 10, best = 8;  // seconds
  std::uint32_t nth = 0;                  // past the last choice it begins again
};

struct VoicePick {
  struct Part {
    std::uint32_t row = 0;       // which of the wish's rows
    std::uint8_t which = 0;      // which of its two voices
    bool alone = true;           // the voice has no other recording, so the row's words are LIKELY these
    std::uint32_t recording = 0;  // which of VoiceBanks::recordings()
    VoiceBanks::Place place;
    Recording head;
  };
  std::vector<Part> parts;    // in the order they are to be heard; none: this person has no recording to take
  double seconds = 0;         // of them all, the pauses too
  std::uint32_t choices = 0;  // how many different answers `nth` has
};

// Only recordings of one channel in the packing known here are taken, and of one rate within a sample. One that can't be
// read is passed over. Faults: TooLarge, for too many rows; Malformed, for lengths that can't be; those of a look-up.
[[nodiscard]] proto::Expected<VoicePick, Fault> pick_voice(const Install& game, const VoiceBanks& banks,
                                                           const VoiceWish& wish);

}  // namespace en::dk
