#pragma once
// The game's own silent sounds for one person's voice, asked once of the devkit's reader beside the running game (the
// silent voice's trial, docs/ops/spikes/2026-12-25-first-writes.md §7): a process is started, opens the player's game
// while nobody speaks yet, answers once somebody does, and ends. The numbers stand in memory alone; for the log there
// are words, counts and lengths.
//
// Stepped by one thread, which never waits.
#include <cstdint>
#include <string>
#include <string_view>

#include "en/shell/reader_talk.hpp"

namespace en::shell {

class SilentAsk {
 public:
  static constexpr std::uint64_t kOpenMs = 60'000;    // for the game to be opened, beside the game itself
  static constexpr std::uint64_t kAnswerMs = 45'000;  // the first answer of a process reads all the banks of voices
  static constexpr std::uint64_t kAgainMs = 1'000;    // before the one other start
  static constexpr std::uint32_t kStarts = 2;

  SilentAsk(ReaderProcess& process, std::string label, std::string game);

  // Whose: the number of one of their voices, above 0. Once: what comes later is not asked.
  void want(std::uint32_t voice) noexcept {
    if (voice_ == 0) voice_ = voice;
  }
  void step(std::uint64_t now_ms);  // the first one starts the process
  void close(std::uint64_t now_ms);  // the process goes; without an answer yet there will be none

  struct Sound {
    std::uint32_t number = 0;  // 0: there is none
    std::uint32_t ms = 0;
    bool own = false;          // in a bank of that person's voices, else in the common one
  };
  enum class State : std::uint8_t { Nothing, Asking, Found, None, Failed };
  [[nodiscard]] State state() const noexcept { return state_; }
  [[nodiscard]] bool over() const noexcept { return state_ != State::Nothing && state_ != State::Asking; }
  // The longest there is, and the longest that lasts no more than half as long.
  [[nodiscard]] const Sound& longest() const noexcept { return longest_; }
  [[nodiscard]] const Sound& shorter() const noexcept { return shorter_; }
  [[nodiscard]] std::string_view why() const noexcept { return why_; }  // of Failed: the talk's word, or a fault's
  [[nodiscard]] std::uint32_t starts() const noexcept { return starts_; }
  [[nodiscard]] std::uint32_t told() const noexcept { return told_; }   // sounds in the answer
  [[nodiscard]] std::uint64_t open_ms() const noexcept { return open_ms_; }  // how long the last game took to open
  [[nodiscard]] std::uint64_t took_ms() const noexcept { return took_ms_; }  // from the first question to the end

 private:
  void end(State state, std::string_view why, std::uint64_t now_ms);
  void hear(const ReaderTalk::Said& said, std::uint64_t now_ms);
  void ask(std::uint64_t now_ms);

  ReaderTalk talk_;
  State state_ = State::Nothing;
  std::uint32_t voice_ = 0, starts_ = 0, told_ = 0;
  std::uint64_t asked_ms_ = 0, again_ms_ = 0, open_ms_ = 0, took_ms_ = 0;
  Sound longest_, shorter_;
  std::string_view why_;
};

}  // namespace en::shell
