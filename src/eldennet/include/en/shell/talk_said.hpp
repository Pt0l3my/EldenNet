#pragma once
// Whether the game then says what the reader's run named (O267; the devkit's 0013 §20.13): the files can't prove a run
// right, only the talk itself can. For each stretch of a talk, up to the next answer the player gives, the lines that
// the game's own record told are held against those that were named, and what comes of it is numbers alone: no line's
// own number, nor whose it is.
//
// And whether the number that the game holds for the entry chosen last (Ui::talk_entry, a lead) is the script's own: a
// choice is a number that comes after a look at an open list with nothing chosen, and it is held against the answers
// that the reader said were on offer.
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
    std::uint32_t offers = 0;    // answers on offer where the run stops, by the reader; 0: it named none
    std::uint32_t chose = 0;     // choices that the game's number showed; 0: none was made, it isn't read, or only a
                                 // question inside a talk was answered, which leaves no number (round 64)
    std::uint32_t on_offer = 0;  // of these, how many were one of the answers on offer
  };

  void want(const std::optional<core::TalkWant>& want, std::uint64_t now_ms);
  void named(std::span<const core::GameLine> lines, std::span<const core::TalkAhead::Answer> answers,
             std::uint64_t now_ms);
  // The line that the person says now, by the game's record; 0: none.
  void line(std::uint32_t id, std::uint64_t now_ms);
  // The game's number for the entry chosen last, at every look; empty: not read.
  void entry(std::optional<std::uint32_t> number);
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
  bool open_ = false;  // a list was up at the last look that read the number, and nothing chosen
  std::vector<std::int64_t> offers_;
  std::vector<std::uint32_t> chose_;
  std::vector<Note> notes_;
};

}  // namespace en::shell
