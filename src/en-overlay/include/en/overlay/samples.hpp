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
// - The player's own files (O277; proposal 0022), for each of ours and for the Tarnished, "You", who stands first:
//   voice.hear and voice.use take one by its id too, voice.part has another stretch of it, voice.words says what it
//   says, voice.remove takes it off this PC, and voice.add, the drop zone's, brings a new one. "You" may also have any other's voice, by voice.use with their id.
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
inline constexpr std::string_view kFilePart = "voice.part";      // {id: a file's}
inline constexpr std::string_view kFileWords = "voice.words";    // {id: a person's, words}: of their file in use
inline constexpr std::string_view kFileRemove = "voice.remove";  // {id: a file's}; sensitive: it goes from this PC
inline constexpr std::string_view kVoiceYou = "you";             // the Tarnished among them (en-voice's kPlayerVoice)

struct SampleFacts {
  enum class Reader : std::uint8_t {
    Waiting,  // not asked yet
    Reading,
    Here,
    None,  // nobody told of, or the files can't be read
  };
  enum class Choice : std::uint8_t {
    None,
    EldenNet,
    Player,
    File,   // one of the files the player gave them here
    Other,  // somebody else's voice
  };
  struct Person {
    std::string id;
    std::string name;  // empty: the game hasn't told it yet
    bool ours = false;
    std::uint32_t number = 0;  // what they are called by without a name
    std::uint32_t recordings = 0;
    std::uint32_t use_ms = 0;  // the one in use, with a choice
    Choice choice = Choice::None;
    bool ready = false;     // its sound is there
    bool own_file = false;  // a file of the player's in the recordings' folder goes before it
    std::string other = {};  // with Choice::Other: whose voice
    std::uint32_t files = 0;
    bool unsure = false;    // some of the recordings may be another's
    bool unread = false;    // the player's file in use couldn't be read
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
  struct File {
    std::uint32_t number = 0;
    std::uint32_t length_ms = 0;               // all of it
    std::uint32_t from_ms = 0, to_ms = 0;      // the stretch in use,
    std::uint32_t part = 0, parts = 1;         // which one of how many,
    std::string words;                         // and what it says, where the player wrote it
    bool in_use = false;
    bool unread = false;                       // it is there and couldn't be read; Use tries once more
  };
  std::vector<File> files;  // of `open`
  std::string from_folder;  // of `open`: what came of the last file put into their folder, in words; empty for none
  bool hearing = false;  // one is being taken out of the game
  std::uint64_t change = 0;
};

// A file of the player's (O277), from the drop zone: GraceUI's upload, with the character's id as its key. The space
// checks whom it is for and hands the bytes to the DLL; the answer waits for what became of them.
inline constexpr std::string_view kFileAdd = "voice.add";
inline constexpr std::uint32_t kFilesMost = 20;  // en-voice's OwnVoices::kFilesEach
struct AddedFile {
  std::string person;
  std::vector<std::uint8_t> bytes;
};
enum class FileEnd : std::uint8_t {
  InUse,        // kept, and their voice from now on
  NotKept,      // their voice, but it couldn't be written to the disk: it lasts as long as the game runs
  NotSound,     // no kind of sound file that is read
  NoDecoder,    // a kind this Windows has nothing to read with
  OtherWav,     // a WAV packed in a way that isn't read
  Damaged,      // no sound in it that can be read
  TooLarge,
  NoVoice,      // not three seconds of anybody speaking
  Full,         // as many files as one character may have
  NoReader,     // the program that reads sound files isn't there
  Stopped,      // it stopped, or gave no answer
};
struct FileEnded {
  FileEnd end = FileEnd::Stopped;
  std::uint32_t number = 0, length_ms = 0;  // of one that is kept, as much of it as is kept
  bool cut = false;                         // it had more sound than that
  bool longer = false;                      // and only its beginning was read, for there is a most
};
// In words that may follow the file's own name and a colon, as the page shows them where several were added.
[[nodiscard]] std::string file_end_words(const FileEnded& how, bool you);
// Whether they are somebody EldenNet speaks for, or the player.
[[nodiscard]] bool sample_ours(const SampleFacts& f, std::string_view person);
// Why no file can be added for `person` now; empty when one can.
[[nodiscard]] std::string file_refusal(const SampleFacts& f, std::string_view person);

// What the player asked for, for the DLL to do.
struct SampleRequest {
  enum class What : std::uint8_t { Hear, Use, Back, Again, Part, Words, Remove, Like };
  What what = What::Hear;
  std::string person;
  std::uint32_t voice = 0, which = 0;
  std::uint32_t file = 0;  // Hear, Use, Part and Remove: a file's number, and no recording's
  std::string text;        // Words: them; Like: the other's id
  bool operator==(const SampleRequest&) const = default;
};

// A recording's id on the page: `<person>.<voice>.<which>`.
[[nodiscard]] std::string sample_id(std::string_view person, std::uint32_t voice, std::uint32_t which);
// A file's: `<person>.file.<number>`; and somebody else's voice for them: `<person>.like.<the other's id>`.
[[nodiscard]] std::string voice_file_id(std::string_view person, std::uint32_t number);
[[nodiscard]] std::string voice_like_id(std::string_view person, std::string_view other);
// Whichever of the three it is, as something to hear; Like for the last.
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
