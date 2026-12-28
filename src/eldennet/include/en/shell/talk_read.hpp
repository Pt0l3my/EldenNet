#pragma once
// From whose talk it is to its words (O267; proposals 0017 §3 and 0018; the devkit's 0013 §20): the core says whom the
// Tarnished stands before and what they chose so far (TalkWant); the reader, a process of its own, follows that talk's
// script and gives the lines by their rows; the game's thread reads the flags that the script asks about, and the
// words of the rows. This is the order of it, and what is let go of when the core wants something else.
//
// - **Two questions at most.** The first tells which flags the script asks about; they are read, and the second has
//   them. The next time for the same person the flags are read first, and one question does.
// - **The flags are those that the talk began with.** The reader runs the script from the talk's beginning, also for
//   what stands behind an answer, and the talk sets flags as it goes: that the two have met, for one. So a choice made
//   reads none of them again. While the game offers the talk, and so none runs, they are looked at every kTalkLookMs, and
//   where one has changed the lines are asked for anew: an event may have come after the last talk.
// - **What isn't known is not known** (0017 §3). A line whose words can't be read ends the lines there, and what stands
//   behind the choice goes with it. Where the reader no longer knows the way, the lines up to there hold and nothing
//   after them does: the game says the rest as it made it.
// - **Nothing waits for ever.** Past kTalkReadMs the want is given up, and the talk goes on as the game made it.
//
// Pure. The words are the game's: in memory alone, and gone with the want.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/core/core.hpp"
#include "en/proto/talk_read.hpp"

namespace en::shell {

inline constexpr std::uint64_t kTalkReadMs = 20'000;  // the first look for a body in a session may take seconds
inline constexpr std::uint64_t kTalkLookMs = 3'000;
inline constexpr std::size_t kMostTalkFlags = 512;
inline constexpr std::size_t kMostTalkLines = 32;    // before the choice, and behind each answer
inline constexpr std::size_t kMostTalkAnswers = 16;

struct TalkWhose {  // the person's body, as the game's files know it
  std::uint32_t entity = 0;  // 0: it has none
  std::uint32_t map = 0;     // the block, packed
  std::uint32_t row = 0;     // its NpcParam

  friend bool operator==(const TalkWhose&, const TalkWhose&) = default;
};

// For the reader.
struct TalkQuestion {
  std::uint32_t ref = 0;
  TalkWhose whose;
  std::vector<std::pair<std::uint32_t, bool>> flags;
  std::vector<std::int64_t> chosen;

  friend bool operator==(const TalkQuestion&, const TalkQuestion&) = default;
};

// And from it.
struct TalkRoad {
  struct Answer {
    std::int64_t answer = 0;
    std::optional<std::uint32_t> text;  // the number of its words, where it has one
    std::vector<std::uint32_t> lines;   // rows
  };
  bool known = false;                  // it halts at a choice, or there the talk ends or waits for something
  std::vector<std::uint32_t> lines;    // rows, up to there
  std::vector<Answer> answers;
  std::vector<std::uint32_t> needs;    // flags it hadn't been told
  bool ends = false;                   // known, and there the talk is over: no choice, and it waits for nothing
};

class TalkReading {
 public:
  // What came of a want, for the log: numbers alone.
  struct Note {
    enum class What : std::uint8_t { Wanted, Known, Unknown, Late } what = What::Wanted;
    std::uint32_t flags = 0;
    std::uint32_t lines = 0;
    std::uint32_t answers = 0;
    std::uint32_t questions = 0;
    std::uint32_t ms = 0;
    // Of Unknown: "failed" (the reader had no answer; its own line says why), "empty" (it read, and nobody speaks before
    // the place where the script stays), "flags" or "words" (the game's could not be read). Of Wanted: "changed" (a
    // flag did, and the lines are asked for anew).
    std::string_view why;
  };

  // What the core wants to know now, and whose it is; asked anew whenever either changes.
  void want(const std::optional<core::TalkWant>& want, const TalkWhose& whose, std::uint64_t now_ms);
  // The next question for the reader, once; and the next ask for the game's thread, once.
  [[nodiscard]] std::optional<TalkQuestion> question();
  [[nodiscard]] std::optional<proto::TalkAsk> ask();
  // The reader's answer to the question `ref`; none: it failed.
  void road(std::uint32_t ref, std::optional<TalkRoad> road, std::uint64_t now_ms);
  void told(const proto::TalkTold& told, std::uint64_t now_ms);
  // `offered`: the game offers a talk with them now, so none has begun.
  void tick(std::uint64_t now_ms, bool offered = false);
  // The lines for the core, once. None at all, where a flag has changed and what comes now isn't known.
  [[nodiscard]] std::optional<core::CoreInput::GameLines> lines();
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }

 private:
  enum class Step : std::uint8_t { Idle, Flags, Asking, Words, Look };
  struct Word {
    std::uint32_t id = 0;
    bool answer = false;
    std::optional<proto::TalkTold::Got> got;
    std::string text;
  };
  void read_flags();
  void look(std::uint64_t now_ms);
  void leave_look(std::uint64_t now_ms);
  void looked(std::uint64_t now_ms);
  void put_question();
  void words_read(std::uint64_t now_ms);
  void end(Note::What what, std::uint64_t now_ms, std::string_view why = {});

  std::optional<core::TalkWant> want_;
  TalkWhose whose_;
  Step step_ = Step::Idle;
  std::uint32_t ref_ = 0;       // of what is asked now: an answer to one before is let go
  std::uint32_t questions_ = 0;
  std::uint64_t since_ms_ = 0;
  std::vector<std::uint32_t> needs_;  // the flags this person's script asks about, kept for the next time
  TalkWhose needs_of_;
  std::vector<proto::TalkAsk> asks_;      // to be given out
  std::vector<proto::TalkAsk> awaiting_;  // the flags', given out and not answered
  std::vector<std::pair<std::uint32_t, bool>> flags_;  // as the talk begins
  std::vector<std::pair<std::uint32_t, bool>> seen_;   // by a look
  std::uint64_t looked_ms_ = 0;
  bool offered_ = false;
  bool anew_ = false;  // a flag changed: what the core was told before holds no longer
  std::optional<TalkQuestion> question_;
  TalkRoad road_;
  std::vector<Word> words_;
  std::optional<core::CoreInput::GameLines> lines_;
  std::vector<Note> notes_;
};

[[nodiscard]] std::string_view to_string(TalkReading::Note::What what) noexcept;

}  // namespace en::shell
