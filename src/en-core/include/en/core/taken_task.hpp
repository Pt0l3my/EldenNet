// The task of a line of the game's own talk that the person says in their own words (O267; proposal 0018 §4): block
// 11's third form, `prompts/dialogue/11_taken.j2`, in the place of blocks 10 and 11. Nobody has asked: it is what the
// person has to say now. The game's words are in it, so what holds for a passage in a reply's prompt holds here
// (proposal 0017 §6): the call's row and our logs keep none of them. Pure.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "en/core/game_lines.hpp"

namespace en::core {

inline constexpr std::uint32_t kTakenCap = 520;       // the task block's tokens: a passage of one line of 800 bytes
inline constexpr std::size_t kTakenAfterBytes = 240;  // of what was said just before: its end is enough to go on from

struct TakenTask {
  std::string words;       // the passage
  bool again = false;      // all of it was told in this journey before
  std::string after;       // what the person said just before it; empty: the talk begins
  std::string answered;    // what the Tarnished has just chosen; empty: nothing
  std::uint32_t most = 0;  // the version's most words

  friend bool operator==(const TakenTask&, const TakenTask&) = default;
};

// The end of a text: its last sentences that go into `bytes`, else its last words.
[[nodiscard]] std::string_view text_end(std::string_view text, std::size_t bytes);

// `usual` is the person's most words in a reply. Of `after` its last sentences are kept, else its last words.
[[nodiscard]] TakenTask taken_task(const Passage& passage, bool again, std::string_view after,
                                   std::string_view answered, std::uint16_t usual);

}  // namespace en::core
