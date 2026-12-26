#pragma once
// A folder of ours in the game's folder, put there or replaced as a whole: `GraceUI` (graceui_install.hpp) and, since
// the window (O271), `EldenNet` (eldennet_install.hpp). The new folder is copied beside the old one and checked in full
// there before anything of the player's moves; then renames put it in place, the player's own folder within it last.
// Whatever stops it part way, the next start finishes or takes back (`recover`). Of the old folder only the files its
// own list names are deleted; a file somebody else put there stays, in a folder beside it.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace en::launcher {

struct ReleaseFolder {
  std::filesystem::path folder;  // where it belongs, which may not exist yet
  std::string marker;            // the file in it that lists the others
  std::string keeps;             // a folder in it that is the player's and goes across; empty: none
  std::string incoming;          // the copy's name beside it, until it is whole and checked
  std::string aside;             // the replaced one's; where an earlier one still holds somebody's files, "-2" to "-9"
  // The files that a folder's marker lists, the marker itself left out, by their names with '/'. Empty when unreadable.
  std::function<std::vector<std::string>(const std::filesystem::path&)> listed;
};

struct Replaced {
  const char* failed_at = "";  // "copy", "check", "rename" (never a path); empty: it is in place
  std::string aside;           // files that were not ours are left in this folder, beside it
};

// `files` of `carried` and the marker, copied beside, checked there by `sound`, and put in place.
[[nodiscard]] Replaced put_in_place(const ReleaseFolder& to, const std::filesystem::path& carried,
                                    const std::vector<std::string>& files,
                                    const std::function<bool(const std::filesystem::path&)>& sound);

// What an exchange cut short left behind: the old folder back under its name when the new one never got it, the
// player's folder brought across when only that was missing, the half copy removed. True when it changed something.
bool recover(const ReleaseFolder& r);

// The folder taken out again: it moves aside, where the files its marker lists are deleted, and only when the move went
// through, so that a folder in use loses nothing. What is left (the player's own folder, somebody else's files) goes
// back to its place. A folder without a list of ours is left alone.
enum class Taken : std::uint8_t { Gone, OthersLeft, NoList, InUse };
[[nodiscard]] Taken take_away(const ReleaseFolder& r);

// Whether anything is there, a link among it; and whether it is a folder and no link.
[[nodiscard]] bool is_there(const std::filesystem::path& p);
[[nodiscard]] bool is_real_folder(const std::filesystem::path& p);
// Any file or folder in it besides the one named: true too where it can't be read, for it may hold some.
[[nodiscard]] bool holds_others(const std::filesystem::path& folder, const std::string& besides);

// A rename that waits a moment: what guards the PC against malware reads a program just copied, and what has just been told
// to end may still hold its files. Refused for such a reason, it tries again for `patience_ms`.
[[nodiscard]] bool move_patiently(const std::filesystem::path& from, const std::filesystem::path& to,
                                  int patience_ms = 2000);

}  // namespace en::launcher
