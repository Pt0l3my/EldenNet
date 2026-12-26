#pragma once
// What the game holds of people's voices, counted (0013 §21.4; DataPiler DP59): the banks, the recordings by packing and
// length, how many can be read to the end, how many rows of the talk sheet lead to one, and whether each of the people
// asked after has enough of them for a voice. Counts alone: no number of a recording or of a line leaves here. Nothing is
// decoded, and there is no sound.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct VoicedRow {  // of the talk sheet
  std::int32_t row = 0;
  std::array<std::int32_t, 2> voices{};  // as the sheet has them: 0 and below for none
};

struct VoiceCountAsk {
  std::span<const VoicedRow> rows = {};  // the lowest row first, and each once
  std::span<const std::vector<std::int32_t>> people = {};  // the rows that each speaks
  std::uint32_t checked = 200;  // recordings that are read whole
};

inline constexpr std::size_t kVoiceLengths = 5;  // under 3 s, to 5, to 15, to 30, and longer
inline constexpr std::array<double, kVoiceLengths - 1> kVoiceSteps{3, 5, 15, 30};
inline constexpr std::uint32_t kEnoughRecordings = 5;  // of 5 to 15 s

struct VoiceCount {
  struct Bank {  // banks by their version
    std::uint32_t version = 0, banks = 0, entries = 0, events = 0, sounds = 0, odd = 0, elsewhere = 0;
  };
  struct Form {
    std::uint16_t packing = 0, channels = 0;
    std::uint32_t rate = 0, recordings = 0;
  };
  // Of the rows with a voice: those whose voice has an event, whose event has a sound, whose sound has a recording, and
  // whose recording has a head that could be read.
  struct Way {
    std::uint32_t voiced = 0, event = 0, sound = 0, recording = 0, head = 0;
  };
  enum class Has : std::uint8_t { NoRow, None, Some, Enough };  // of recordings of 5 to 15 s; NoRow: speaks none

  std::array<std::uint32_t, kVoiceFolders> bank_folders{};
  std::vector<std::uint32_t> bank_archives, file_archives;  // by the archive's number
  std::uint32_t banks = 0, unread = 0;                      // of the banks, those that could not be
  std::optional<Fault> why;                                 // the first of these
  std::vector<Bank> versions;
  std::uint32_t cut_short = 0;  // banks

  std::uint32_t recordings = 0;  // different ones that the banks' sounds name
  std::uint32_t made = 0;        // sounds that no recording holds
  std::array<std::uint32_t, 3> lies{};                     // recordings by SoundBank::Lies
  std::array<std::uint32_t, 2 * kVoiceFolders> places{};   // files of their own, by recording_path's place
  std::uint32_t missing = 0;                               // recordings that are neither in the bank nor in a file
  std::uint32_t headless = 0;                              // whose head could not be read
  std::optional<Fault> head_why;
  std::uint32_t unlike = 0;                                // of our packing with a head that isn't the one known
  std::vector<Form> forms;                                 // the most frequent first
  std::array<std::uint32_t, kVoiceLengths> lengths{};
  std::uint32_t no_length = 0;

  std::uint32_t checked = 0, whole = 0, empty = 0;  // read whole; of them, to the very end; without a packet
  std::optional<Fault> broken_why;                  // of the first that isn't whole

  std::array<Way, 2> ways;  // by the row's first voice, and by its second
  std::uint32_t same = 0;   // rows whose two voices are the same
  std::vector<Has> people;  // as they were asked after
};

// Reads the banks one after the other. Faults: NotFound, when there is no bank at all; those of a look-up in an archive.
// A bank or a recording that can't be read is counted.
[[nodiscard]] proto::Expected<VoiceCount, Fault> count_voices(const Install& game, const VoiceCountAsk& ask);

}  // namespace en::dk
