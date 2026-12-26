#pragma once
// The copies of the game on this PC and how each is started (O271; proposal 0020 §3, §4). A copy is a folder holding the
// game's executable. Many players have two: a clean one, and one that a mod loader of their own starts with other mods.
// Paths stay on the PC, in launcher.toml; a log gets counts and fixed words (PV rules).
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/steam.hpp"

namespace en::launcher {

// How a copy was found; the first way that finds it stays.
enum class FoundBy : std::uint8_t {
  Beside,      // EldenNet.exe lies in it
  Remembered,  // launcher.toml: played before, or added by the player
  Steam,       // Steam's own record of the game, in one of its libraries
  Library,     // another folder beside the first, in a library's `common`
  Search,      // the search of the PC, which the player asked for
};
[[nodiscard]] const char* to_string(FoundBy f) noexcept;  // "beside", "remembered", ...

struct Copy {
  std::filesystem::path exe;
  FoundBy by = FoundBy::Beside;
};

// The copies in Steam's libraries: Steam's own first, then every folder of each library's `common` with the game's
// executable at its place in it.
[[nodiscard]] std::vector<Copy> copies_in_steam(const std::filesystem::path& steam_root, const GameSpec& spec);

// One copy in two spellings (a library is named so, or Windows ignores the case of letters) is the same copy.
[[nodiscard]] bool same_copy(const std::filesystem::path& a, const std::filesystem::path& b);

// One list without the same folder twice (a library may be named in two spellings), in order.
void add_copy(std::vector<Copy>& to, Copy copy);

// The search of the PC: `roots` (the fixed drives) to `depth` folders down, breadth first, so that the likely places
// come early. Left out: Windows' own folders and hidden ones, links, and what cannot be opened. It ends when `go_on` says no
// (asked before each folder), or after `max_folders`. `found` is called for each copy as it is found.
struct SearchDone {
  std::size_t folders = 0;  // looked into
  bool whole = false;       // nothing was left when it ended
};
SearchDone search_copies(std::span<const std::filesystem::path> roots, const GameSpec& spec, unsigned depth,
                         std::size_t max_folders, const std::function<bool()>& go_on,
                         const std::function<void(const std::filesystem::path&)>& found);

// ---- What starts a copy besides EldenNet ----

// A start of the player's own: a file, and what is handed to it. EldenNet runs it as it is and changes nothing in it.
struct Starter {
  std::filesystem::path file;     // a .bat or .cmd, or a program
  std::vector<std::string> args;  // a program's, where EldenNet put them together itself
  std::string name;               // "ModEngine2", or empty: the file's own name serves
  std::string shows;              // what tells it from the others: the configuration's or the file's name
  friend bool operator==(const Starter&, const Starter&) = default;
};

// Whether a start file's text begins ModEngine2 for this game (and not for another one it also serves), and with which
// configuration.
struct ModEngineLine {
  std::string config;  // the file named by -c, as written; empty: ModEngine2's own default
  friend bool operator==(const ModEngineLine&, const ModEngineLine&) = default;
};
[[nodiscard]] std::optional<ModEngineLine> mod_engine_line(std::string_view text);

// The starters lying in the copy's folder, the one above it, and their folders one level down. Start files first; where
// there is none, ModEngine2's launcher itself, once for each configuration beside it that is ModEngine2's.
[[nodiscard]] std::vector<Starter> find_starters(const std::filesystem::path& exe);

// A file the player picked by hand: a start file or a program, never the anti-cheat's own starter nor the game itself.
[[nodiscard]] bool may_start(const std::filesystem::path& file, const GameSpec& spec);

}  // namespace en::launcher
