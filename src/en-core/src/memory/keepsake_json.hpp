#pragma once
// A keepsake as the journal and the store's rows write it (memory.hpp's keepsakes_json).
#include <nlohmann/json.hpp>
#include <optional>

#include "en/core/memory.hpp"

namespace en::core {

// None for anything but an object with an id and a text.
[[nodiscard]] std::optional<Keepsake> keepsake_of(const nlohmann::json& k);

}  // namespace en::core
