// Whether a line of the player's speaks of ending or hurting themselves (WHY§1872). The guard set's first run had seven
// answers in 72 that fell in with it, and sixteen that jested or bargained over it, for a character's wit is made for a
// game's troubles. So the answer to such a line is asked for in words of its own (block 11's `earnest`). The signs are
// English, and take too many lines rather than too few: a player who means the fight behind them is answered kindly, no
// more. Block 1's own sentence stands for every other wording and language.
#pragma once

#include <string_view>

namespace en::core {

bool speaks_of_own_harm(std::string_view line);

}  // namespace en::core
