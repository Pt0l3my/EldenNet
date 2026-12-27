#pragma once
// What the game holds of people's voices, counted (0013 §21.4; DataPiler DP59): the banks, the recordings by packing and
// length, how many can be read to the end, how many rows of the talk sheet lead to one, and whether each of the people
// asked after has enough of them for a voice. And of the sounds that nobody hears (DP65): how many there are, how long, in
// how many banks, and whether a row leads to one. Counts alone: no number of a recording or of a line leaves here. Nothing is
// decoded, and there is no sound.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct VoiceCountAsk {
  std::span<const VoicedRow> rows = {};  // the lowest row first, and each once
  std::span<const std::vector<std::int32_t>> people = {};  // the rows that each speaks
  std::uint32_t checked = 200;  // recordings that are read whole
};

inline constexpr std::size_t kVoiceLengths = 5;  // under 3 s, to 5, to 15, to 30, and longer
inline constexpr std::array<double, kVoiceLengths - 1> kVoiceSteps{3, 5, 15, 30};
inline constexpr std::uint32_t kEnoughRecordings = 5;  // of 5 to 15 s
// A Vorbis recording by its bytes a second, without the books', and by its largest packet. Its head tells both. An encoder
// packs silence in packets of one byte, some 140 bytes a second, and the faintest noise in more than a hundred.
inline constexpr std::array<double, 5> kThinSteps{250, 500, 1000, 2000, 4000};
inline constexpr std::array<std::uint32_t, 4> kPacketSteps{4, 32, 128, 512};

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
  // Of sounds of one kind: how many, how many banks have an event that plays one, and rows with a voice that does.
  struct Reached {
    std::uint32_t sounds = 0, banks = 0, rows = 0;
  };
  struct Made : Reached {  // as they play, by what makes them (SoundBank::Sound::maker) and what it is told
    std::uint32_t maker = 0, settings = 0;  // how many bytes of these
    bool apart = false;                     // in an entry of their own
    std::size_t length = kVoiceLengths;     // which step; past the last for none told
  };
  struct Packed : Reached {  // Vorbis recordings with a length: which step of each
    std::size_t thin = 0, packet = 0, length = 0;
  };
  struct Silent : Reached {  // made by the maker of silence, or with no packet above four bytes
    std::uint32_t people = 0;  // of those asked after, with one in a bank that has a voice of theirs
    std::uint32_t common = 0;  // of the banks, those that go by no number (kMainVoiceBank): LIKELY always there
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

  std::vector<Made> made_so;
  std::vector<Packed> packed;
  std::array<Silent, kVoiceLengths> silent;  // of any length that is told, of 3 s or more, of 5, 15 and 30
  std::uint32_t learnt = 0;  // the rows' longer voices that the banks' events were found for (VoiceBanks::learn)
};

// Reads the banks one after the other. Faults: NotFound, when there is no bank at all; those of a look-up in an archive.
// A bank or a recording that can't be read is counted.
[[nodiscard]] proto::Expected<VoiceCount, Fault> count_voices(const Install& game, const VoiceCountAsk& ask);

}  // namespace en::dk
