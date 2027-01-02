#pragma once
// One talk with the devkit's reader beside the running game (proposal 0013 §13, §20), for whoever asks it one question
// at a time, or a few ahead: a process is started and opens the player's game, each question is held to a time of its
// own, and what doesn't come, comes wrong or out of turn, or comes from another build's program ends the talk. When it
// is wanted, what is asked and how often it is started again are the asker's (talk_scripts.hpp, recordings.hpp).
//
// Stepped by one thread, which never waits.
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include "en/dk/messages.hpp"
#include "en/shell/devkit.hpp"

namespace en::shell {

class ReaderTalk {
 public:
  // As Devkit's: this build's label, and the game's executable as UTF-8, or empty when it isn't known; none for a talk
  // about the player's own files alone, which opens no game. `open_ms` is for the answer to `open`.
  ReaderTalk(ReaderProcess& process, std::string label, std::optional<std::string> game, std::uint64_t open_ms);

  // What has come, one thing a call.
  struct Said {
    enum class What : std::uint8_t { Nothing, Opened, Answer, Ended } what = What::Nothing;
    dk::messages::Answer answer{};  // of Answer: to the question, or a Fault with its id
    std::uint64_t ms = 0;           // since it was asked, or the answer before it came; of Ended, since the start
    // Of Ended: "ended", "broken", "no_answer", "release", "no_game", "no_program", "no_start" or the word of a fault,
    // whether another start would end the same way, and the exit code of a process that had ended by itself.
    std::string_view why;
    bool for_good = false;
    std::optional<std::uint32_t> exit;
  };

  // While none runs. Ended when it couldn't be started, else Nothing.
  [[nodiscard]] Said start(std::uint64_t now_ms);
  [[nodiscard]] Said read(std::uint64_t now_ms);
  // One question, while open and with fewer than dk::messages::kMostWaiting unanswered; `within_ms` is its time, from
  // when none before it waits. Its id is next_id()'s.
  [[nodiscard]] std::uint32_t next_id() noexcept;
  [[nodiscard]] Said ask(const dk::messages::Question& question, std::uint64_t within_ms, std::uint64_t now_ms);
  // The answer isn't one to what was asked: Ended, "broken".
  [[nodiscard]] Said refuse(std::uint64_t now_ms) { return over("broken", now_ms); }
  // It isn't wanted any more: Ended, "ok".
  [[nodiscard]] Said close(std::uint64_t now_ms) { return over("ok", now_ms); }

  [[nodiscard]] bool runs() const noexcept { return state_ != State::Closed; }
  [[nodiscard]] bool open() const noexcept { return state_ == State::Open; }
  [[nodiscard]] bool waits() const noexcept { return !asked_.empty(); }

 private:
  enum class State : std::uint8_t { Closed, Opening, Open };
  Said over(std::string_view why, std::uint64_t now_ms, bool for_good = false);
  Said opened(const dk::messages::Answer& answer, std::uint64_t now_ms);

  ReaderProcess& process_;
  std::string label_;
  std::optional<std::string> game_;
  std::uint64_t open_ms_;
  State state_ = State::Closed;
  std::string in_;  // what has come and is not yet a whole message
  struct Asked {
    std::uint32_t id = 0;
    std::uint64_t within_ms = 0;
  };
  std::uint64_t started_ms_ = 0;
  std::deque<Asked> asked_;      // the questions that wait, in order
  std::uint64_t since_ms_ = 0;   // from when the first of them has its time: asked, or the one before it answered
  std::uint32_t id_ = 0;         // the last given
};

}  // namespace en::shell
