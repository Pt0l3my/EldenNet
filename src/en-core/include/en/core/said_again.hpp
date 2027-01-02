// What was said before in a talk (the owner, 2026-12-28, on a merchant asked the same thing three times: "he repeated
// the same exact reply"; WHY§2120). A model that sees a question and its answer in the talk so far, and then the same
// question once more, is apt to copy the answer beside it. So block 11 tells it when the newest line was answered
// before (`answered_before`), and a sentence of its reply that says again what the persona has said is no answer: the
// reply is asked for once more, and on the second try such a sentence is left out where anything else came
// (`says_again`; conversation.cpp's take()). Whoever asks to hear something again may hear it as it was
// (`wants_it_again`). All by the words alone, which are English; pure.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "en/core/address.hpp"
#include "en/core/prompt.hpp"  // Turn

namespace en::core {

// Whether two lines of the Tarnished's put the same: the same words in the same order, whatever their capitals and
// marks, without the small words that lead in or press ("please", "tell me", "then", "again") and without what is only
// said to the persona: `who` holds its names ("Kalé, who rules here?"; address.hpp). A line of fewer than three words
// says too little ("yes", "why?"), and so does one that only points ("what is that?") or hangs on what was said just
// before ("How do you know?"); and one that asks for more, or for another thing, asks for the next (e707).
[[nodiscard]] bool same_line(std::string_view a, std::string_view b, const CalledBy& who = {});

// How many times the newest line was put to the persona before and answered, in this talk (`history`): the last one may
// have been days ago and elsewhere, where "Is it safe here?" was another question (e707). `name`: the persona's.
[[nodiscard]] std::size_t answered_before(std::string_view line, std::span<const Turn> history,
                                          std::string_view name = {});

// Whether a line asks to hear something once more ("What did you say?", "Say that again").
[[nodiscard]] bool wants_it_again(std::string_view line);

// Whether a sentence says again what the persona has said in one of these turns: all of its words on end, from four
// words on, or of a longer one at least seven in ten of them on end, and six.
[[nodiscard]] bool says_again(std::string_view sentence, std::span<const Turn> earlier, std::span<const Turn> history);

// Whether a sentence is short enough to be a manner of speaking ("Mind the dark between lamps."): eight words at most.
// One such may stand again after something new, as somebody's refrain does.
[[nodiscard]] bool a_refrain(std::string_view sentence);

}  // namespace en::core
