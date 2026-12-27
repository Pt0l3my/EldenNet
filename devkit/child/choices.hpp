#pragma once
// The answer to the question of a person's lists (messages.hpp's Choices), out of their talk's script.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "en/dk/messages.hpp"
#include "en/dk/talk.hpp"

namespace en::dk::child {

// The words of a text of the menus: asked for the sure rows alone, and for the boxes that have one.
using MenuWords = std::function<std::optional<std::string>(std::int32_t)>;

[[nodiscard]] messages::ChoicesFound choices_of(const Talk& talk, std::uint32_t number, const messages::Choices& question,
                                                const MenuWords& words);

}  // namespace en::dk::child
