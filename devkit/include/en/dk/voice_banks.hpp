#pragma once
// The banks that hold people's voices, read once, and the way from a voice's number to its recordings (0013 §21.2):
//
//   auto banks = en::dk::VoiceBanks::open(install);
//   const auto plays = banks->played(voice);
//   for (const std::uint32_t r : *plays) {
//     auto place = banks->place(install, banks->recordings()[r]);  // where its bytes lie
//   }
//
// The numbers of rows, voices and recordings stay in the process that reads them: whoever counts gives counts.
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/recording.hpp"
#include "en/dk/sound_bank.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct VoicedRow {  // of the talk sheet
  std::int32_t row = 0;
  std::array<std::int32_t, 2> voices{};  // as the sheet has them: 0 and below for none
};

class VoiceBanks {
 public:
  struct Bank {
    std::uint16_t number = 0;  // voice_bank_path's, and its folder
    std::uint8_t folder = 0;
    unsigned archive = 0;
    std::optional<Fault> why = {};  // why it could not be read; the rest is 0 then
    std::uint32_t version = 0, entries = 0, events = 0, sounds = 0, odd = 0, elsewhere = 0;  // SoundBank's
    std::uint32_t made = 0;  // sounds that no recording holds
    bool cut_short = false;
  };
  struct Recording {
    std::uint32_t number = 0;
    // As its sound has it. One that a sound anywhere has whole in a bank counts as that, and the first part of another
    // says no more than its file.
    SoundBank::Lies lies = SoundBank::Lies::InFile;
    std::optional<std::uint32_t> bank = {};  // the first that does hold all of it
    std::uint64_t at = 0;                    // within that bank
    std::uint32_t bytes = 0;
  };
  struct Made {  // a sound that no recording holds
    std::uint32_t maker = 0;  // SoundBank::Sound's
    SoundBank::Settings settings;
  };
  struct Place {
    Entry entry;
    std::uint64_t at = 0, bytes = 0;
    std::optional<std::uint8_t> own = {};  // recording_path's place, for one in a file of its own
  };

  // Faults: NotFound, when there is no bank at all; TooLarge, for more events than all banks may have together; those of
  // a look-up in an archive. A bank that can't be read is among banks() with its fault.
  [[nodiscard]] static proto::Expected<VoiceBanks, Fault> open(const Install& game);

  [[nodiscard]] std::span<const Bank> banks() const noexcept { return banks_; }
  [[nodiscard]] std::span<const Recording> recordings() const noexcept { return recordings_; }  // lowest number first
  // The expansion's voices have events as well, but not under voice_event_name. Their numbers are longer than nine digits,
  // and what stands before these in the name isn't known; it shows itself (en/dk/voice_names.hpp) once many such numbers are
  // held against the events. From then on played() finds them too. `numbers` are those of the talk texts that have words, in
  // any order: the tables have many times as many without. The answer is how many of the longer ones have an event now: 0
  // when nothing shows itself, when another beginning does nearly as well, or for less than half of them.
  std::uint32_t learn(std::span<const std::int32_t> numbers);
  // Which of recordings() a voice plays, the lowest first. None when no bank has an event of its name.
  [[nodiscard]] std::optional<std::span<const std::uint32_t>> played(std::int32_t voice) const;
  // Every sound that is made as it plays, as the banks have them, and what a voice's event plays: numbers of recordings()
  // and of made(), the lowest first.
  [[nodiscard]] std::span<const Made> made() const noexcept { return made_; }
  struct Plays {
    std::vector<std::uint32_t> recordings, made;
    std::uint32_t bank = 0;  // which of banks(): the first that has the event
    std::vector<std::uint32_t> others = {};  // and those after it that have it as well
    bool more = false;                       // it plays something else too, SoundBank::Event's
    [[nodiscard]] bool in(std::uint32_t b) const noexcept {
      return bank == b || std::find(others.begin(), others.end(), b) != others.end();
    }
  };
  [[nodiscard]] const Plays* plays(std::int32_t voice) const;
  [[nodiscard]] const std::map<std::uint32_t, Plays>& every() const noexcept { return *events_; }  // by its name's hash
  // The number of a voice whose event has a name with this hash: one of nine digits, or a longer one behind the beginning
  // that learn() found. The sound engine goes by the hash alone, so a number that has it by chance does as well. Of several
  // the first that is one of `known`, such as the texts' own numbers, and else the lowest.
  [[nodiscard]] std::optional<std::int32_t> number_of(std::uint32_t event, std::span<const std::int32_t> known = {}) const;
  struct Event {
    std::uint32_t name = 0;  // its hash
    std::uint32_t bank = 0;  // which of banks(): the first that has it
  };
  // The events that play a recording, by rising hash.
  [[nodiscard]] std::vector<Event> events() const;
  // Faults: NotFound, for one that is neither in a bank nor in a file; those of a look-up.
  [[nodiscard]] proto::Expected<Place, Fault> place(const Install& game, const Recording& r) const;
  // A recording's head, by its first kilobyte: none when that can't be read.
  [[nodiscard]] static std::optional<dk::Recording> head(const Install& game, const Place& place);

 private:
  using Events = std::map<std::uint32_t, Plays>;  // by the hash of the name
  [[nodiscard]] const Plays* named_after(std::uint32_t voice) const;
  VoiceBanks() : events_(std::make_unique<Events>()) {}

  std::vector<Bank> banks_;
  std::vector<Recording> recordings_;
  std::vector<Made> made_;
  std::unique_ptr<Events> events_;  // never none; a map may throw as it moves, in the standard library of Windows
  std::optional<std::uint32_t> beginning_;  // of the longer numbers' names, as its hash
};

}  // namespace en::dk
