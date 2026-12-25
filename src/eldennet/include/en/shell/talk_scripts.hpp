#pragma once
// The game's own side of the reader of talk scripts (O267; the devkit's proposal 0013 §20): when eldennet-devkit.exe
// runs beside the game, what it is asked, and when it is given up. The questions are TalkReading's (talk_read.hpp); the
// process and its pipes stand behind ReaderProcess (devkit.hpp), as the dashboard's do.
//
// - It runs while the game's own talk is to be taken over (debug.game_talk) and the Tarnished is in the world, and ends
//   with either. What it opened stays open between two talks: the first of a session waits for it, no other does.
// - One question at a time, and the newest alone waits: whoever is asked about now, the one before is of no use.
// - A process that stopped, was stopped for what it said, or said nothing, is started again after a while, a few times a
//   session, and then no more. A game that can't be read, or another build's program, isn't tried twice.
// - T6 steps this and never waits.
// - For the log there are a word and counts. What a question or an answer holds is the game's.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/shell/devkit.hpp"
#include "en/shell/talk_read.hpp"

namespace en::shell {

class TalkScripts {
 public:
  static constexpr std::uint64_t kOpenMs = 60'000;    // for the answer to `open`, beside a game that loads
  // For each other. A body whose talk has no script costs one look at every map, once in a session of the reader: the
  // talk has long gone on without it (kTalkReadMs), and the look is let end, since every later question gains by it.
  static constexpr std::uint64_t kAnswerMs = 60'000;
  static constexpr std::uint64_t kAgainMs = 30'000;   // from a stop to the next start
  static constexpr std::uint32_t kMostStarts = 3;     // of a session
  static constexpr std::uint64_t kBetweenMs = 100;    // from an answer to the next question

  // As Devkit's: this build's label, and the game's executable as UTF-8, or empty when it isn't known.
  TalkScripts(ReaderProcess& process, std::string label, std::string game);

  void step(bool wanted, std::uint64_t now_ms);
  void ask(TalkQuestion question) { next_ = std::move(question); }

  // A question's end: its number, and what the script says; none when it could not be asked or answered.
  struct Heard {
    std::uint32_t ref = 0;
    std::optional<TalkRoad> road;
  };
  [[nodiscard]] std::vector<Heard> take_heard() { return std::exchange(heard_, {}); }

  struct Note {
    enum class What : std::uint8_t { Started, Opened, Road, Stopped, Closed } what = What::Started;
    std::string_view how;  // "ok", a fault's word, or why it halted there or stopped
    std::uint64_t ms = 0;  // since it was asked, or since the start
    std::uint32_t lines = 0, answers = 0, needs = 0;  // of Road, as are the next two
    std::optional<std::uint32_t> asks;  // the kind of question it halted at, by the game's number for the kind
    bool more = false;                  // something was left out for a limit of the message
    std::optional<std::uint32_t> exit;                          // of a process that had ended by itself
  };
  [[nodiscard]] std::vector<Note> take_notes() { return std::exchange(notes_, {}); }

  [[nodiscard]] bool open() const noexcept { return state_ == State::Open; }
  [[nodiscard]] bool runs() const noexcept { return state_ == State::Opening || state_ == State::Open; }

 private:
  enum class State : std::uint8_t { Closed, Opening, Open, Stopped, Off };
  void start(std::uint64_t now_ms);
  void read(std::uint64_t now_ms);
  // False when it isn't what was due, or the reader was stopped for it.
  bool take(dk::messages::Answer& answer, std::uint64_t now_ms);
  void stop(std::string_view why, std::uint64_t now_ms, bool for_good = false);
  void forget();

  ReaderProcess& process_;
  std::string label_, game_;
  State state_ = State::Closed;
  std::uint32_t starts_ = 0;
  std::uint64_t started_ms_ = 0;
  std::uint64_t stopped_ms_ = 0;
  std::string in_;                                  // what has come and is not yet a whole message
  std::optional<TalkQuestion> next_;                // not asked yet
  std::optional<std::uint32_t> asked_;              // the ref of the one that waits for its answer
  std::uint32_t id_ = 0;                            // its message's
  std::uint64_t asked_ms_ = 0;                      // and since when; of `open` too
  std::uint64_t told_ms_ = 0;                       // the last answer
  std::vector<Heard> heard_;
  std::vector<Note> notes_;
};

[[nodiscard]] std::string_view to_string(TalkScripts::Note::What what) noexcept;

}  // namespace en::shell
