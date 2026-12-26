#pragma once
// Whether the game then says what the reader's run named (O267; the devkit's 0013 §20.13): the files can't prove a run
// right, only the talk itself can. For each stretch of a talk, up to the next answer the player gives, the lines that
// the game's own record told are held against those that were named, and what comes of it is numbers alone: no line's
// own number, nor whose it is.
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/core/taken_lines.hpp"

namespace en::shell {

class TalkSaid {
 public:
  struct Note {
    std::uint32_t named = 0;     // lines, by the reader's run
    std::uint32_t said = 0;      // lines, by the game since the question was put
    std::uint32_t first = 0;     // the place among the named of the first one said, from 1; 0: it is none of them
    std::uint32_t in_order = 0;  // of those said, how many come one after the other as named, from the first named on
    std::uint32_t known_ms = 0;  // since the question was put, until the run was known; 0: it never was
    std::uint32_t first_ms = 0;  // and until the first line; 0: none was said
  };

  void want(const std::optional<core::TalkWant>& want, std::uint64_t now_ms);
  void named(std::span<const core::GameLine> lines, std::uint64_t now_ms);
  // The line that the person says now, by the game's record; 0: none.
  void line(std::uint32_t id, std::uint64_t now_ms);
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }

 private:
  static constexpr std::size_t kMost = 64;

  std::optional<core::TalkWant> want_;
  std::uint64_t since_ms_ = 0;
  std::uint32_t now_ = 0;  // the line under way, which an answer may leave standing
  std::vector<std::uint32_t> named_;
  std::vector<std::uint32_t> said_;
  std::uint32_t known_ms_ = 0;
  std::uint32_t first_ms_ = 0;
  std::vector<Note> notes_;
};

}  // namespace en::shell
