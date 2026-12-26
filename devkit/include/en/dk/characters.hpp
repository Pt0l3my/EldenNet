#pragma once
// The characters that have a model: each lies in a binder of its own, under its number of four digits (0013 §19.4).
#include <cstdint>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// Their numbers, in order; none is no fault. Each number that there could be is looked up. Faults: those of a look-up.
[[nodiscard]] proto::Expected<std::vector<std::uint16_t>, Fault> characters_with_model(const GameFiles& files);

}  // namespace en::dk
