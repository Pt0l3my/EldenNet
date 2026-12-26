#pragma once
// Why some of the talk texts' numbers have no voice (0013 §21.8; DataPiler DP62): which numbers those are by their digits, in
// which archive the events lie that no number leads to, and whether another way of making the name leads to them
// (voice_names.hpp). Counts alone: no number of a text, a line or a recording and no letter of a name leaves here.
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/voice_banks.hpp"

namespace en::dk {

struct VoiceNameAsk {
  struct Texts {
    std::int32_t table = 0;              // above 0
    std::vector<std::int32_t> numbers;   // that have a text, rising
  };
  std::span<const Texts> texts = {};
  std::span<const VoicedRow> rows = {};  // the talk sheet
};

struct VoiceNameCount {
  static constexpr std::int32_t kSheet = 0;  // stands for the talk sheet's voices where a table of texts is told
  struct Numbers {
    std::int32_t set = 0;                  // a table, or kSheet
    std::uint32_t digits = 0, first = 0;   // how many a number has, and the first of them
    std::uint32_t with = 0, without = 0;   // an event that plays a recording
  };
  struct Archive {
    unsigned archive = 0;
    std::uint32_t banks = 0, events = 0, reached = 0;  // events that play a recording; those that some number leads to
    // Banks whose own number is the first three digits of a number with an event, and of one without.
    std::uint32_t of_reached = 0, of_missing = 0;
  };
  // How a row's number stands to its voice's: the first of these that holds.
  enum class Row : std::uint8_t { Same, TenTimes, AllButTheLast, AllButTheLastTwo, SameBeginning, None };
  struct Rows {
    Row row = Row::None;
    std::uint32_t with = 0, without = 0;
  };
  // A beginning found from the events and the numbers without one (name_beginning).
  struct Beginning {
    std::int32_t set = 0;
    std::uint32_t rest = 0;     // what was taken off: kNameRests
    std::uint32_t tried = 0, most = 0, second = 0;
    std::uint32_t guessed = 0;  // 1 to 26: "Play_" and that letter; above: kBeginnings; 0 for a beginning that nobody guessed
  };
  // An ending behind "Play_", a letter and nine digits (name_ending).
  struct Ending {
    std::int32_t set = 0;
    std::uint32_t letter = 0, tried = 0, most = 0, second = 0, length = 0;
  };
  // Every number of so many digits with a beginning of theirs, behind "Play_v" (named_numbers).
  struct Every {
    std::uint32_t digits = 0, beginnings = 0, hits = 0, chance = 0;
    std::uint32_t dense = 0, inside = 0;  // beginnings with far more hits than chance has, and their hits
    // Of those hits: a number without an event has all digits but the last, but the last two, but the last three; or the last six.
    std::array<std::uint32_t, 4> near{};
  };
  std::vector<Numbers> numbers;
  std::vector<Archive> archives;
  std::vector<Rows> rows;
  std::vector<Beginning> beginnings;
  std::vector<Ending> endings;
  std::vector<Every> every;
};

inline constexpr std::uint32_t kNameRests = 28;  // ways of making the rest of a name: see voice_name_count.cpp

[[nodiscard]] VoiceNameCount count_voice_names(const VoiceBanks& banks, const VoiceNameAsk& ask);

}  // namespace en::dk
