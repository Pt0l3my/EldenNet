#pragma once
// Voice › Voice samples (O270; proposal 0013 §21): everyone with recordings in the player's own game, each one's
// recordings with their words and their length, the one they speak from, and the player's choice of another. Pure data
// in, JSON out: the DLL fills the facts from en-voice's SampleBook, which en-overlay never sees.
//
// - `voice.people` is the list; `voice.person/<id>` one person's recordings, published while it is watched and for them
//   alone. Its words are the game's: a private topic (PV4), in no log and no report.
// - voice.hear plays one on this PC; voice.use has a character speak from it, and voice.try with their id has the
//   player's server say a sentence as they would; voice.back is EldenNet's choice again;
//   voice.again reads the list anew.
//
// Every word a player reads here is a draft for the owner's review.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::overlay {

inline constexpr std::string_view kVoicePeople = "voice.people";  // members columns, rows
inline constexpr std::string_view kVoicePerson = "voice.person";  // a family: members sentence, now, tried, samples
inline constexpr std::string_view kSampleHear = "voice.hear";    // {id: a recording's}; sensitive: it sounds on this PC
inline constexpr std::string_view kSampleUse = "voice.use";      // {id: a recording's}
inline constexpr std::string_view kSampleBack = "voice.back";    // {id: a person's}
inline constexpr std::string_view kSampleAgain = "voice.again";  // no args

struct SampleFacts {
  enum class Reader : std::uint8_t {
    Waiting,  // not asked yet
    Reading,
    Here,
    None,  // nobody told of, or the files can't be read
  };
  enum class Choice : std::uint8_t { None, EldenNet, Player };
  struct Person {
    std::string id;
    std::string name;  // empty: the game hasn't told it yet
    bool ours = false;
    std::uint32_t number = 0;  // what they are called by without a name
    std::uint32_t recordings = 0;
    std::uint32_t use_ms = 0;  // the one in use, with a choice
    Choice choice = Choice::None;
    bool ready = false;     // its sound is there
    bool own_file = false;  // a file of the player's goes before it
    bool unsure = false;    // some of the recordings may be another's
  };
  struct Line {
    std::uint32_t voice = 0, which = 0;
    std::uint32_t millis = 0;
    bool in_use = false;
    std::string words;
  };
  Reader reader = Reader::Waiting;
  bool on = true;       // the switch
  bool server = false;  // a speech server is given
  std::vector<Person> people;
  std::string open;  // whose lines these are
  bool lines_there = false;
  std::vector<Line> lines;
  bool hearing = false;  // one is being taken out of the game
  std::uint64_t change = 0;
};

// What the player asked for, for the DLL to do.
struct SampleRequest {
  enum class What : std::uint8_t { Hear, Use, Back, Again };
  What what = What::Hear;
  std::string person;
  std::uint32_t voice = 0, which = 0;
  bool operator==(const SampleRequest&) const = default;
};

// A recording's id on the page: `<person>.<voice>.<which>`.
[[nodiscard]] std::string sample_id(std::string_view person, std::uint32_t voice, std::uint32_t which);
[[nodiscard]] std::optional<SampleRequest> read_sample_id(std::string_view id);

[[nodiscard]] nlohmann::json samples_people_body(const SampleFacts& f);
// {} for nobody, and until their lines have come.
[[nodiscard]] nlohmann::json samples_person_body(const SampleFacts& f, std::string_view id, std::string tried = {});
// Why a sentence can't be tried in this character's voice yet; empty where it can.
[[nodiscard]] std::string sample_try_refusal(const SampleFacts& f, std::string_view person);
// How the game's recordings stand, for Text-to-speech.
[[nodiscard]] std::string samples_words(const SampleFacts& f);
// Why a request can't be done, in the player's words; empty: it can.
[[nodiscard]] std::string sample_refusal(const SampleFacts& f, const SampleRequest& r);

}  // namespace en::overlay
