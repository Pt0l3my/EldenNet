#pragma once
// What the memory job's validation is given to hold a model's text to (MEM §3.6 step 3), made the same way by the core
// and by the memory set that runs outside the game (en-tools' eval_memory.hpp).
#include <string_view>

namespace en::core {

struct Lexicon;

// Whether the text holds a word of the lexicon's banned or safety words.
[[nodiscard]] bool holds_banned_word(const Lexicon& lexicon, std::string_view text);

}  // namespace en::core
