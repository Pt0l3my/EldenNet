#pragma once
// The player's other mods in a copy of the game (O271, the owner's word of 2026-12-26; proposal 0020 §7), told by the
// names of their files alone: nothing of theirs is opened, run or changed. The window shows them on the copy's card,
// and says rightly what comes along when the game starts.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "en/launcher/installs.hpp"

namespace en::launcher {

enum class Mod : std::uint8_t {
  Erss,          // ERSS.dll, or ERSS-FG.dll of its older form
  ReShade,       // reshade64.dll, or its settings or shaders beside a library that loads it
  ModEngine2,    // its launcher, or a start file that runs it
  ModEngine3,    // a .me3 profile near the copy, or its program on this PC, which starts Steam's own copy (LIKELY)
  ModLoader,     // Elden Mod Loader: dinput8.dll with its settings, or with libraries in the folder "mods"
  SeamlessCoop,  // ersc_launcher.exe, or SeamlessCoop\ersc.dll
};
[[nodiscard]] const char* to_string(Mod m) noexcept;  // for the log: "erss", "reshade", ...
[[nodiscard]] const char* name_of(Mod m) noexcept;    // for the player: "ERSS", "Elden Mod Loader", ...
// Whether the game takes it in at every start, whoever starts it: a library it finds in its own folder.
[[nodiscard]] constexpr bool loads_itself(Mod m) noexcept {
  return m == Mod::Erss || m == Mod::ReShade || m == Mod::ModLoader;
}

struct ModsFound {
  std::vector<Mod> known;           // in the order above
  std::vector<std::string> others;  // libraries of Windows' names in the game's folder that none of the known explains
};

// `starters`: what find_starters found for this copy. `profiles_on_pc`: Windows knows a program for .me3 files.
[[nodiscard]] ModsFound find_mods(const Copy& copy, const std::vector<Starter>& starters, bool profiles_on_pc);

// The mods that come along with every start, for a sentence: "ERSS and ReShade"; empty when there are none.
[[nodiscard]] std::string coming_along(const ModsFound& m);
// For the log: "erss,reshade,dinput8.dll", or "none".
[[nodiscard]] std::string to_log(const ModsFound& m);

}  // namespace en::launcher
