// Whether a line is a greeting, thanks or a leave-taking and nothing more: at most eight words beside the leave, no
// question (but "Hello?"), each word one of these or of the persona's own name. Such a line takes nothing for granted, so block 11
// leaves the Recall ask out (O181); it is about nothing, so it brings no memory back; and a talk of nothing else leaves
// none (WHY§2102). The words are English: a greeting in another language counts as any other line.
#pragma once

#include <string_view>

namespace en::core {

bool only_courtesy(std::string_view line, std::string_view name);

}  // namespace en::core
