#pragma once
// Every character's recordings in the player's own game, and the one each of them speaks from (O62, O270; proposal 0013
// §21): who has spoken lines, what each line says and how long it is, which EldenNet chose or the player, and the
// sample made of it, kept as a file in EldenNet's own folder. A list is asked for once for each version of the game;
// one person's lines when the player opens them or their voice is wanted; the sound of one recording when it is chosen
// or heard. Pure, one thread's: who asks the reader and who writes the files is told by next() and take_files().
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/voice/client.hpp"
#include "en/voice/sound.hpp"

namespace en::voice {

// A sample out of a recording: the near silence off its ends, brought to one loudness, and at half its rate from 44.1
// kHz on, since a voice is made at 24 kHz and a sample goes with every line to some servers. Nothing when what is left
// isn't kSampleMinS to kSampleMaxS long.
[[nodiscard]] std::shared_ptr<const Sample> sample_of(Sound sound, std::string_view words);

// Half the rate, with what lies above it taken out first.
[[nodiscard]] Sound half_rate(const Sound& sound);

// One recording, by the two numbers that name it in the game's files.
struct GameRecording {
  std::uint32_t voice = 0;
  std::uint32_t which = 0;
  auto operator<=>(const GameRecording&) const = default;
};
struct GameLine {
  GameRecording recording;
  std::uint32_t millis = 0;
  bool sure = false;  // the words are surely this recording's: a sample's words must be
  std::string words;
  std::vector<std::uint32_t> rows = {};  // whose talk says it, by their bodies; none: the scripts don't tell
  bool theirs = true;                    // false: it may be another's who speaks under the same number
  bool operator==(const GameLine&) const = default;
};
// One who speaks in the game, by the number their lines share, and the bodies that say them.
struct GameSpeaker {
  std::uint32_t key = 0;
  std::vector<std::uint32_t> rows;
  std::uint32_t recordings = 0;
  std::uint32_t fitting = 0;              // of 3 to 10 seconds
  std::vector<std::uint32_t> talks = {};  // their talks' numbers
  bool operator==(const GameSpeaker&) const = default;
};

// What EldenNet chooses by itself (the owner, O270): longer than 3 seconds and shorter than 10.
inline constexpr std::uint32_t kPickOverMs = 3'000, kPickUnderMs = 10'000, kPickNearMs = 8'000;
[[nodiscard]] constexpr bool may_be_picked(std::uint32_t millis) noexcept {
  return millis > kPickOverMs && millis < kPickUnderMs;
}
// How fast it is said: letters and marks a second, 0 when its words aren't known.
[[nodiscard]] std::uint32_t pace_of(std::string_view words, std::uint32_t millis) noexcept;
// A model that speaks from a slowly said sample runs past the end of a sentence far more often, and the server makes
// the sentence anew, seconds late: below 10 letters a second one in nine, from 15 on one in a hundred (WHY§2075). So a
// line said slowly counts as if it were so much further from 8 seconds.
[[nodiscard]] std::uint32_t slow_as_ms(std::uint32_t pace) noexcept;
// Of a person's lines: one that is surely theirs before one that may be another's, one whose words are surely its own
// before one whose aren't, the nearest to 8 seconds that isn't said too slowly, and the first of two alike, so that it
// is the same each time. Those of `without` are left out.
[[nodiscard]] const GameLine* pick_line(std::span<const GameLine> lines, std::span<const GameRecording> without = {});

// Those EldenNet speaks for: the persona's id, the name they are shown by, their bodies' rows, and their talk code: the
// number that their lines begin with, which is the key of the speaker who says them. The rows say whose a voice is, for
// two of ours may share a code. The code finds a speaker who has no body on any map, and, for somebody who would have
// none otherwise, one with strangers' bodies.
struct SamplePerson {
  std::string id;
  std::string name;
  std::vector<std::uint32_t> rows;
  std::uint32_t talk_code = 0;  // 0: none known
  bool own = false;             // the player wrote them: no log names them
  std::vector<std::string> also = {};  // what else they may be looked for by, never shown (O278)
  bool operator==(const SamplePerson&) const = default;
};

class SampleBook {
 public:
  static constexpr std::size_t kLinesMost = 4;  // people whose lines are held at once: the last ones opened
  static constexpr int kTries = 3;              // for a question that the reader fails at, before it is let be
  // EldenNet's own choice is given up for another when so many of its last sentences ran on while the others' didn't;
  // so often for one person at the most.
  static constexpr std::size_t kLastSaid = 5, kRanOn = 2, kOthersLeast = 3, kGivenUpMost = 2;

  enum class Who : std::uint8_t {
    NotAsked,
    Asked,
    Here,
    None,  // the game's files told of nobody
  };
  struct Use {
    GameRecording recording;
    std::uint32_t millis = 0;
    bool player = false;  // the player's choice, not EldenNet's
    bool operator==(const Use&) const = default;
  };
  struct Entry {
    std::string id;    // a persona's, or "speaker-<key>" of somebody EldenNet doesn't speak for
    std::string name;  // empty: nobody has told it yet
    bool ours = false;
    bool shared = false;  // another of ours speaks under a number of theirs
    bool unsure = false;  // ... and nothing says of some of the lines whose they are
    std::vector<std::uint32_t> keys;
    std::vector<std::uint32_t> rows;
    std::uint32_t recordings = 0;
    std::uint32_t fitting = 0;
    std::optional<Use> use;
    std::shared_ptr<const Sample> sample;  // the one they speak from: of `made`, until that of `use` has come
    std::optional<GameRecording> made;
    bool none = false;  // no recording of theirs makes a sample
    bool own = false;   // SamplePerson's
    std::vector<std::string> also;  // SamplePerson's
    std::size_t unnamed = 0;  // so many of the rows, from the first, the game has no name for

    // What the page says of them: the choice, or the file they speak from while the choice is being made anew.
    [[nodiscard]] std::optional<Use> in_use() const {
      if (use || !ours || !sample || !made) return use;
      return Use{*made, sample->length_ms, false};
    }
    // Whether they speak from it now, so that somebody else may have it too.
    [[nodiscard]] bool ready() const { return sample && (!use || made == use->recording); }
  };

  // Whom EldenNet speaks for, in the order they are shown. The list made anew keeps what was chosen.
  void people(std::vector<SamplePerson> people);
  // The player's switch: off, nothing is asked for to speak from, and the samples there are go, their files too.
  void allow(bool on);

  // What the kept file holds, for the game of version `game`. Another version's list of speakers is asked for anew; the
  // choices stay, as the numbers of a recording don't change.
  void read_kept(std::string_view json, std::string_view game);
  // Whether a list is one that read_kept() takes. Any other must not be written over: the player's choices are in it.
  [[nodiscard]] static bool is_kept(std::string_view json);
  // The kept file, whenever it has changed since the last call.
  [[nodiscard]] std::optional<std::string> take_kept();
  // A sample's file as it was read at the start: the persona, and its sound and words.
  void read_sample(std::string_view id, std::string_view wav, std::string_view words);

  // What to ask the reader now, one thing at a time: `soon` when somebody waits for it.
  struct Ask {
    enum class What : std::uint8_t { Who, Lines, Sound };
    What what = What::Who;
    std::uint32_t key = 0;    // Lines
    GameRecording recording;  // Sound
    bool soon = false;
    bool operator==(const Ask&) const = default;
  };
  // `voices`: a speech server is there, so that samples are wanted; `page`: the list is looked at; `near`: those who
  // may speak soon, the one spoken with first.
  [[nodiscard]] std::optional<Ask> next(bool voices, bool page, std::span<const std::string> near);

  // The answers; none of them: there is nothing of it in the game's files. What nobody asked for is passed over.
  void told_who(std::optional<std::vector<GameSpeaker>> all);
  void told_lines(std::uint32_t key, std::optional<std::vector<GameLine>> lines);
  void told_sound(GameRecording recording, std::optional<Sound> sound);
  // The reader could not tell: it stopped, or took too long. The question is asked again, kTries times in all, then not
  // until the next start of the game or look_again(). What was chosen stays chosen, and none of it is kept.
  void failed();

  // The page: the person whose lines it shows ("" for nobody), and the player's choice among them.
  void open(std::string_view id);
  bool choose(std::string_view id, GameRecording recording);
  bool choose_own(std::string_view id);  // EldenNet's choice again
  // To be heard once: its sound comes from take_heard().
  bool hear(GameRecording recording);
  [[nodiscard]] bool hearing() const noexcept { return hear_.has_value(); }
  [[nodiscard]] std::optional<Sound> take_heard() { return std::exchange(heard_, std::nullopt); }
  void look_again();  // the list of speakers anew, and whoever had no recording to speak from

  // A sentence was made from the sample `id` (Sample::id), anybody's: `ran`, when the model ran past its end. True when
  // somebody's sample is given up for that: another recording of theirs is looked for, and the old one speaks until it
  // has come.
  bool said(std::string_view id, bool ran);

  // Files to write or to remove, in the samples' own folder: `<id>.wav` and `<id>.txt`. Both empty: remove them.
  struct File {
    std::string id;
    std::string wav;
    std::string words;
  };
  [[nodiscard]] std::vector<File> take_files() { return std::exchange(files_, {}); }

  [[nodiscard]] Who who() const noexcept { return who_; }
  [[nodiscard]] const std::vector<Entry>& entries() const noexcept { return entries_; }
  // The game's speakers, each once: two of our characters may speak with one's voice.
  [[nodiscard]] const std::vector<GameSpeaker>& speakers() const noexcept { return speakers_; }
  [[nodiscard]] const Entry* entry(std::string_view id) const noexcept;
  // The lines of the person who is open, all their keys' together; nothing while they are asked for.
  [[nodiscard]] const std::vector<GameLine>* lines(std::string_view id) const noexcept;
  [[nodiscard]] const std::string& opened() const noexcept { return open_; }
  // Goes up with each change that a page shows, and with each change of a sample.
  [[nodiscard]] std::uint64_t change() const noexcept { return change_; }
  [[nodiscard]] std::uint64_t samples_change() const noexcept { return samples_change_; }
  [[nodiscard]] std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples() const;

  // Names of those EldenNet doesn't speak for, which the running game tells: a row of each whose name isn't known, and
  // what the game says of it. With no name for that row the next of theirs is asked for, and then nobody's: whoever has
  // none keeps no other from their turn.
  [[nodiscard]] std::vector<std::uint32_t> nameless(std::size_t most) const;
  void told_name(std::uint32_t row, std::string_view name);

 private:
  struct Held {
    std::string id;
    std::map<std::uint32_t, std::vector<GameLine>> by_key;
    std::vector<GameLine> all;  // once every key has answered
    bool whole = false;
    bool failed = false;  // the reader failed at one of the keys: some may be missing
  };
  struct Kept {
    std::optional<Use> use;
    std::optional<GameRecording> made;  // the one their file is of: until the sound of `use` has come, another
    bool none = false;
    std::string name;  // of somebody EldenNet doesn't speak for
    std::vector<GameRecording> given_up;  // the model ran on with them (said())
  };
  [[nodiscard]] Entry* find(std::string_view id) noexcept;
  [[nodiscard]] Held* held(std::string_view id) noexcept;
  [[nodiscard]] const Held* held(std::string_view id) const noexcept;
  Held& hold(std::string_view id);
  void rebuild();
  void take_file(Entry& e, std::shared_ptr<const Sample> sample);
  [[nodiscard]] const GameLine* pick(const Entry& e, const Held& h) const;
  void settle(Entry& e, const Held& h);
  void lines_here(std::uint32_t key, const std::vector<GameLine>& theirs, bool failed);
  void part(Entry& e, std::vector<GameLine>& lines) const;
  void use(Entry& e, const GameLine& line, bool player);
  [[nodiscard]] std::optional<Ask> lines_for(const Entry& e, bool soon) const;
  [[nodiscard]] std::optional<Ask> sample_for(const Entry& e, bool soon) const;

  bool on_ = true;
  std::string game_;
  Who who_ = Who::NotAsked;
  std::vector<SamplePerson> people_;
  std::vector<GameSpeaker> speakers_;
  std::vector<Entry> entries_;
  std::map<std::string, Kept, std::less<>> kept_;
  std::vector<std::pair<std::string, std::shared_ptr<const Sample>>> read_;  // files read before the list was there
  std::vector<Held> held_;                                                   // the newest last
  std::map<std::string, std::vector<GameRecording>, std::less<>> poor_;      // made no sample: too short once trimmed
  std::string open_;
  std::optional<Ask> asked_;
  std::map<std::uint32_t, int> failures_;  // on end, by the speaker's number; 0: the list of them
  std::map<GameRecording, int> mute_;      // the same of a sound; at kTries it isn't asked for
  std::optional<GameRecording> hear_;
  std::optional<Sound> heard_;
  std::vector<File> files_;
  std::vector<std::pair<std::string, bool>> said_;  // the last sentences: which sample, and did the model run on
  bool kept_changed_ = false;
  std::uint64_t change_ = 1;
  std::uint64_t samples_change_ = 1;
};

}  // namespace en::voice
