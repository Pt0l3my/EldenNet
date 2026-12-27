#pragma once
// The launcher's settings, `config\launcher.toml` in the player's folder (ARCH §4.1, §4.5, §4.8): the game's path once
// `--game` or the window has given it, how to start without EAC, when to remove our appid file, the first-screen notices
// seen, and since schema 3 the copies of the game the player knows of, each with what starts it (O271; proposal 0020).
// The launcher writes the file; a player may edit it. A value it does not know is left at its default and named in
// `problems` (fixed words), never quoted.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/appid.hpp"
#include "en/launcher/graceui.hpp"
#include "en/launcher/installs.hpp"

namespace en::launcher {

// A copy of the game the player added, searched for or has started, and how it is started: by EldenNet alone, or by a
// start file or program of the player's own. And the newest GraceUI the launcher has found lying there (see_graceui).
struct CopySetting {
  std::filesystem::path exe;
  std::optional<Starter> starter;
  std::optional<GraceVersion> graceui;
  friend bool operator==(const CopySetting&, const CopySetting&) = default;
};
inline constexpr std::size_t kCopiesMost = 32;
inline constexpr std::size_t kConfigMost = 64u << 10;  // bytes of launcher.toml; a longer one is refused

// What the start found of launcher.toml. Good: read, or there was none. Refused: it stands, and one wrong letter in it
// is enough. Shut: it stands, and could not be opened. After the last two the settings are the defaults, and the
// player's own are still in the file: it isn't written over as if they had been read.
enum class ConfigFile : std::uint8_t { Good, Refused, Shut };

struct LauncherConfig {
  std::optional<std::filesystem::path> game;  // the copy to start: chosen in the window, or remembered from --game
  // The environment since O269 (nothing is written beside the game); File once the game has refused that way. A file of
  // schema 1 names File because every launcher until then wrote its default out: that word is not the player's.
  AppidMethod appid_method = AppidMethod::Env;
  RemoveAfter remove_after = RemoveAfter::Window;
  std::uint32_t notices_seen = 0;  // the first-screen notices' version last ticked "Don't show again"
  bool at_once = false;            // the window's tick: next time, start that copy without it
  // The launcher's own look at GitHub for a new version (O274): once a day at most, as its window opens.
  bool look_daily = true;
  std::string looked_on;    // the day of the last look, "2026-12-26", its own or the player's
  std::string newest_seen;  // the newest version that look found, so that the window still says it later that day
  std::vector<CopySetting> copies;
  ConfigFile file = ConfigFile::Good;  // of the start's reading; no setting, and not in the file

  // The setting of this copy, or null; and the same made where there is none (the oldest goes when the list is full).
  [[nodiscard]] const CopySetting* copy(const std::filesystem::path& exe) const;
  CopySetting& keep(const std::filesystem::path& exe);

  // The newest GraceUI that lay in a copy (proposal 0020 §5; GraceUI D486), for an older one can come by a zip
  // unpacked by hand. `see`: what lies there now, remembered where it is the newer; true when that changed something.
  // `settle`: the player's start has taken what lies there, and it counts from then on.
  bool see_graceui(const std::filesystem::path& exe, const GraceVersion& there);
  bool settle_graceui(const std::filesystem::path& exe, const GraceVersion& there);
  // The one that was there, where `there` is older.
  [[nodiscard]] std::optional<GraceVersion> newer_graceui(const std::filesystem::path& exe,
                                                          const GraceVersion& there) const;

  friend bool operator==(const LauncherConfig&, const LauncherConfig&) = default;
};

struct ConfigRead {
  LauncherConfig config;
  std::vector<std::string> problems;
};

[[nodiscard]] ConfigRead read_config(std::string_view text);
// The file as it stands: read_config's answer, the defaults where there is none, and Shut where it can't be opened.
[[nodiscard]] ConfigRead read_config_file(const std::filesystem::path& file);
// Before the file is written: true when it may be. A refused one is first copied beside itself, as launcher.old.toml,
// for the player to mend; while it is shut, or where that copy can't be made, nothing is written.
[[nodiscard]] bool may_write_config(const std::filesystem::path& file, const LauncherConfig& c);
[[nodiscard]] std::string config_text(const LauncherConfig& c);
// What the window says of it as it opens; empty for a file that was read.
[[nodiscard]] std::string config_note(ConfigFile file);

}  // namespace en::launcher
