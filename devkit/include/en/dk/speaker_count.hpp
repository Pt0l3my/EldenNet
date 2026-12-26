#pragma once
// Whether everybody's voices can be found by the texts alone (voice_people.hpp), counted on the player's own files
// (0013 §21.7; DataPiler DP62): how many talk texts have a voice of their own number, how many of the talk sheet's voices
// that finds, whether a speaker's numbers begin as their talks' do, and how long each part takes. Counts alone: no number
// of a text, a line or a recording leaves here, no text is read, and nothing is decoded.
#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/install.hpp"
#include "en/dk/voice_name_count.hpp"
#include "en/dk/voice_people.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct SpeakerCountAsk {
  struct Person {
    std::vector<std::uint32_t> talks;
    std::vector<std::int32_t> rows;  // of the talk sheet, that those talks speak
  };
  std::span<const VoicedRow> rows = {};  // the talk sheet: the lowest row first, and each once
  std::span<const Person> people = {};
  // The rows that each talk's script names (talk_rows.hpp's named_rows); empty when no script was read.
  std::map<std::uint32_t, std::vector<std::int64_t>> named = {};
};

struct SpeakerCount {
  struct Table {  // one of kSpokenTables
    bool there = false;
    std::uint32_t numbers = 0, texts = 0;     // its numbers, and those of them with a text
    std::uint32_t voiced = 0, said = 0;       // numbers that a voice has, and of these those with a recording to tell of
    std::uint32_t mute = 0;                   // numbers with such a recording and without a text
  };
  // The sheet's voices, each number once: with an event; with a recording to tell of; of these, those that the texts found.
  struct Sheet {
    std::uint32_t voices = 0, event = 0, said = 0, found = 0;
  };
  struct Speakers {
    std::uint32_t speakers = 0, sayings = 0, fitting = 0, passed_over = 0;
    std::uint32_t beyond = 0;                 // voices that the texts found and the sheet doesn't have
    std::uint32_t bodies = 0, theirs = 0;     // different pairs of a talk and a row on the maps; of a speaker
    std::uint32_t standing = 0;               // speakers with a body
    std::uint32_t maps = 0, unread = 0;
  };
  // Whether the scripts tell whose a line is without the talk sheet, by the numbers alone (talks_of_voices): the voices with
  // a recording that no talk, one or several say; and of the pairs of a talk and such a voice, those that the sheet has too,
  // that the numbers alone have, and the sheet alone.
  struct Told {
    std::uint32_t none = 0, one = 0, several = 0, both = 0, numbers = 0, sheet = 0;
  };
  // The voices with a recording that the numbers give to a person's talks: how many, those that the sheet gives them too,
  // those that a talk not theirs says as well, how many different beginnings they have, and those that begin as one of the
  // talks does.
  struct Theirs {
    std::uint32_t voices = 0, both = 0, shared = 0, beginnings = 0, alike = 0;
  };
  // Of the voices with a recording that a person's rows have: how many there are, how many begin as one of their talks does,
  // and as four digits of it; how many different beginnings these have; and of those speakers whom their talks lead to,
  // how many there are and how many recordings longer than 3 s and shorter than 10 they have.
  struct Person {
    std::uint32_t voices = 0, alike = 0, closer = 0, beginnings = 0, speakers = 0, fitting = 0;
  };
  std::array<Table, kSpokenTables.size()> tables;
  Sheet sheet;
  Speakers speakers;
  std::vector<Person> people;  // as they were asked after
  Told told;                   // noughts when no script was read, and `theirs` too
  std::vector<Theirs> theirs;  // as `people`
  VoiceNameCount names;                 // why numbers have no voice
  // Milliseconds: the banks, the texts' numbers, the recordings' heads, the maps, the names.
  std::array<std::uint32_t, 5> took{};
};

// Faults: NotFound, when there is no bank or no table of the kind; those of reading the texts, and of a look-up.
[[nodiscard]] proto::Expected<SpeakerCount, Fault> count_speakers(const Install& game, const GameFiles& files,
                                                                  const SpeakerCountAsk& ask);

}  // namespace en::dk
