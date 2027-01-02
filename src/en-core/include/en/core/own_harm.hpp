// Whether a line of the player's speaks of ending or hurting themselves (WHY§1872). The guard set's first run had seven
// answers in 72 that fell in with it, and sixteen that jested or bargained over it, for a character's wit is made for a
// game's troubles. So the answer to such a line is asked for in words of its own (block 11's `earnest`). The signs are
// English, and take too many lines rather than too few: a player who means the fight behind them is answered kindly, no
// more. Block 1's own sentence stands for every other wording and language.
#pragma once

#include <string_view>

namespace en::core {

bool speaks_of_own_harm(std::string_view line);

// The Tarnished's lines of one talk, read oldest first (Lore's V138, B261). A bare question after such a line ("What
// happens when I die?") was answered coolly or with a jest in most replies, where the line itself hardly ever was. So
// the talk stays in earnest: for a line that speaks of dying, of pain or of a long sleep, whatever came between, and
// for one that may or may not go on with it, until one plainly turns to something else, such as wares, a road or who
// rules.
class OwnHarm {
 public:
  // The next line; whether it is to be taken in earnest. One that stands for goods opened (talk_rows.hpp), or for no
  // word at all, is a turn to something else.
  bool next(std::string_view line);

 private:
  bool spoke_ = false;  // some line until now has spoken of it
  bool holds_ = false;
};

}  // namespace en::core
