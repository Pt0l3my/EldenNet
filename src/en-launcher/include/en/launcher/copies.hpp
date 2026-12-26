#pragma once
// What the window says of each copy of the game (O271; proposal 0020 §2): read once as the window opens and again after
// a change, and turned into its card. Paths are shown to the player and never written to a log.
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "en/launcher/config.hpp"
#include "en/launcher/eldennet_install.hpp"
#include "en/launcher/exe.hpp"
#include "en/launcher/home.hpp"
#include "en/launcher/installs.hpp"
#include "en/launcher/mods.hpp"

namespace en::launcher {

// The EldenNet that lies in a copy, beside the one that was started.
enum class HasEldenNet : std::uint8_t {
  Own,   // it was started from there
  Same,  // this version
  None,
  Older,
  Newer,     // Launch starts that copy's own EldenNet.exe
  Stranger,  // something of that name which isn't ours or can't be told: nothing is put there
};
[[nodiscard]] const char* to_string(HasEldenNet h) noexcept;  // "own", "same", …

struct CopyFacts {
  std::filesystem::path exe;
  FoundBy by = FoundBy::Beside;
  GateOutcome gate;
  HasEldenNet has = HasEldenNet::None;
  std::string version;            // the one lying there
  std::vector<Starter> starters;  // the player's own ways to start it: the remembered one first where it is another
  std::size_t chosen = 0;         // 0: EldenNet alone; n: starters[n - 1]
  ModsFound mods;
};
inline constexpr std::size_t kStartersShown = 3;

// `top`: the folder EldenNet.exe was started from; `version`: its own. `setting`: what launcher.toml keeps of the copy.
// `profiles_on_pc`: Windows knows a program for ModEngine3's profiles (mods.hpp).
[[nodiscard]] CopyFacts read_copy(const Copy& copy, const std::filesystem::path& top, const std::string& version,
                                  const std::filesystem::path& builds_toml, const CopySetting* setting,
                                  const GameSpec& game, bool profiles_on_pc = false,
                                  const VersionOf& version_of = our_version);

[[nodiscard]] home::Card card_of(const CopyFacts& f);

// Beside the start files found, one the player picked: chosen, and there once.
void take_starter(CopyFacts& f, Starter s);

// The copy the window opens on: the one last started, else the one EldenNet.exe lies in, else the first.
[[nodiscard]] std::size_t first_choice(const std::vector<CopyFacts>& copies, const LauncherConfig& cfg);

}  // namespace en::launcher
