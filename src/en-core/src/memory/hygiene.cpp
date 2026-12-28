#include "en/core/memory_hygiene.hpp"

#include "../content/wording.hpp"

namespace en::core {

bool holds_banned_word(const Lexicon& lexicon, std::string_view text) { return wording::banned(lexicon, text); }

}  // namespace en::core
