#pragma once
// The player's own Oodle library (O74): loaded by its full path from the game's folder when it is needed, never copied,
// shipped or looked for anywhere else. Windows only: elsewhere it is NoOodle.
#include <filesystem>
#include <memory>

#include "en/dk/dcx.hpp"
#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// The library in the folder that holds the game's executable, as an Unpacker of Packing::Kraken. NoOodle when there is
// none, when Windows doesn't load it (its error number is the fault's value), or when it lacks the one call used.
[[nodiscard]] proto::Expected<std::unique_ptr<Unpacker>, Fault> load_oodle(const std::filesystem::path& game_folder);

}  // namespace en::dk
