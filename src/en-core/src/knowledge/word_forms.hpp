// Words by their forms, for the matching of what is said: plurals aside (forms, same_word), common endings aside
// (stems), and the words of a line that tell of something (describing_words). English endings alone; words come as
// lint_words gives them (speech_lint.hpp).
#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

// A word with a plural's ending aside: itself, and without a final `s` or `es` where enough of it is left.
[[nodiscard]] std::array<std::string_view, 3> forms(std::string_view w);
[[nodiscard]] bool same_word(std::string_view a, std::string_view b);
// A word's stems, for a thing described: its forms, each also without a common ending ("rising" and "risen" meet in
// "ris"), where three letters or more are left; a doubled last letter counts once ("stunned", "stun").
[[nodiscard]] std::vector<std::string> stems(std::string_view w);
// The stems of the words by which a question describes a thing: those of three letters and more, without the ones any
// question or any talk has; each word once.
[[nodiscard]] std::vector<std::vector<std::string>> describing_words(std::span<const std::string> words);

}  // namespace en::core
