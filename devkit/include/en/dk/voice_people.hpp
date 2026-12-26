#pragma once
// Everybody whose voice the game has, and what each of their recordings says (0013 §21.7; O270):
//
//   auto people = en::dk::VoicePeople::open(install, banks, numbers);  // of the texts, and by the scripts (below)
//   people->stand(en::dk::talking_bodies(files).bodies, talks);        // en/dk/talk_scripts.hpp, talk_rows.hpp
//   for (const auto& p : people->people()) {
//     for (const auto& s : people->sayings(p)) ...                     // s.voice is LIKELY its text's number too
//   }
//
// It needs none of the game's data tables, and rests on two leads instead. A line's voice LIKELY has the number of the
// line's text, for the talk sheet has both, and nearly as many voices as texts are numbers of the talk texts (Lodestar's
// 44). And a line's number LIKELY begins like its speaker's talks do: 326 of 326001110. Neither is taken for granted: a
// number counts only where the banks have a voice of its name, and a body only where its talk's beginning has recordings
// or its script says some. Two people may share a beginning: then the scripts tell which of them says a line.
//
// The first lead fails for a voice whose text has another number: of the talk sheet's 6,924 voices with a recording the
// texts lead to 6,796 (en-0116). So `numbers` are the texts' and those that the scripts' own rows lead to (talk_rows.hpp's
// numbered_voices), whose words this reader doesn't know.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/install.hpp"
#include "en/dk/recording.hpp"
#include "en/dk/talk_rows.hpp"
#include "en/dk/talk_scripts.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::uint32_t kVoicesOfOne = 1'000'000;  // voices whose numbers differ below it are one speaker's, LIKELY
inline constexpr std::uint32_t kMostOfOneVoice = 1'000;   // recordings
inline constexpr double kLongestSaying = 60;              // seconds, as voice_sound.hpp's: a longer one isn't told of
inline constexpr std::uint32_t kFittingFrom = 3'000, kFittingBelow = 10'000;  // milliseconds: a sample's, by O270

// The tables of the menus' binder that hold what people say: the game's own, and LIKELY what its two expansions add.
inline constexpr std::array<std::int32_t, 3> kSpokenTables = {1, 360, 460};

class VoicePeople {
 public:
  struct Saying {
    std::int32_t voice = 0;       // its number, and LIKELY its text's
    std::uint32_t which = 0;      // of the voice's recordings, by VoiceBanks::played's order
    std::uint32_t recording = 0;  // which of VoiceBanks::recordings()
    std::uint32_t millis = 0;     // from its head: nothing is decoded
    bool sure = true;             // the voice has no other recording, so the text is LIKELY this one's
  };
  struct Person {
    std::uint32_t key = 0;  // what their voices' numbers begin with: the same from start to start
    std::uint32_t first = 0, count = 0;  // of the sayings
    std::uint32_t fitting = 0;           // of them, longer than 3 s and shorter than 10
    std::vector<std::int32_t> rows;      // of the table of characters, of the bodies with a talk of theirs, rising
    std::vector<std::uint32_t> talks;    // of those bodies, and those without a body whose lines are theirs, rising
  };

  // `numbers` in any order, also twice; one that no voice has is passed over, and so is a recording that this
  // reader can't decode or tell the length of. Faults: those of a look-up.
  [[nodiscard]] static proto::Expected<VoicePeople, Fault> open(const Install& game, const VoiceBanks& banks,
                                                                std::vector<std::int32_t> numbers);
  // Whose bodies they are, and which talks say which voice (talks_of_voices, over these sayings' voices). A body whose talk
  // begins like nobody's voices, and a talk that no body has, are theirs whose voices the script says the most of; without
  // a script that does, they are passed over.
  void stand(std::span<const TalkingBody> bodies, const TalksOfVoices& talks = {});

  [[nodiscard]] std::span<const Person> people() const noexcept { return people_; }  // by rising key, none without a saying
  [[nodiscard]] const Person* find(std::uint32_t key) const noexcept;                // nullptr for a key of nobody
  [[nodiscard]] std::span<const Saying> sayings() const noexcept { return sayings_; }
  [[nodiscard]] std::span<const Saying> sayings(const Person& p) const noexcept {  // by rising voice, then `which`
    return sayings().subspan(p.first, p.count);
  }
  // The rows of the bodies whose talk says this voice, rising; none when no script is known to, or none with a body.
  [[nodiscard]] std::vector<std::int32_t> rows_saying(std::int32_t voice) const;
  [[nodiscard]] std::vector<std::int32_t> voices() const;  // of all sayings, rising, each once
  [[nodiscard]] std::uint32_t passed_over() const noexcept { return passed_over_; }  // recordings of a voice with a text

 private:
  VoicePeople() = default;

  std::vector<Saying> sayings_;
  std::vector<Person> people_;
  std::vector<std::pair<std::int32_t, std::vector<std::int32_t>>> rows_;  // by the voice, of those with any
  std::uint32_t passed_over_ = 0;
};

}  // namespace en::dk
