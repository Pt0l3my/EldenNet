#pragma once
// The answer to the question of a talk's next lines (messages.hpp's Lines), out of the talk's script.
#include <cstdint>

#include "en/dk/messages.hpp"
#include "en/dk/talk.hpp"

namespace en::dk::child {

[[nodiscard]] messages::LinesFound lines_of(const Talk& talk, std::uint32_t number, const messages::Lines& question);

}  // namespace en::dk::child
