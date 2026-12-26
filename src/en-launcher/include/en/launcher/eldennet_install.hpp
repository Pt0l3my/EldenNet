#pragma once
// EldenNet put into the copy of the game the player chose (O271; proposal 0020 §5), from the one EldenNet.exe was
// started from: into a copy that has none, over an older one, and over a damaged one of the same version. Never over a
// newer one: then that copy's own EldenNet.exe is the one to start. The folder `EldenNet` goes as a whole
// (release_folder.hpp), each file checked against SHA256SUMS; `EldenNet\plugins`, which is the player's, goes across.
// `EldenNet.exe` beside it comes last, since a mod loader's start needs it there as the watcher.
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::launcher {

inline constexpr const char* kHomeAside = "EldenNet.eldennet-old";
inline constexpr const char* kHomeIncoming = "EldenNet.eldennet-new";
inline constexpr const char* kHomeKeeps = "plugins";
inline constexpr const char* kSumsFile = "SHA256SUMS";
inline constexpr const char* kProgramFile = "EldenNet.exe";

// SHA256SUMS: a line for each file of the download, its sum and its name from the download's top, with '/'.
struct SumLine {
  std::array<std::uint8_t, 32> sha256{};
  std::string name;
  friend bool operator==(const SumLine&, const SumLine&) = default;
};
// Nothing when a line isn't one, a name leads anywhere else than below the top, or there are more than 4,096.
[[nodiscard]] std::optional<std::vector<SumLine>> read_sums(std::string_view text);

// Which of two versions is the later one: below 0 the first is older, 0 the same, above 0 newer. X.Y.Z comes after
// X.Y.Z with a word (spike, lodestar, prealpha, alpha, beta, rc, in this order, each with its number). Nothing for
// another form but its very equal: whoever can't tell replaces nothing.
[[nodiscard]] std::optional<int> compare_versions(std::string_view a, std::string_view b);

enum class HomeStep : std::uint8_t {
  Own,          // EldenNet.exe was started from this very copy
  NotCarried,   // no download's form around EldenNet.exe: a build's folder
  CarriedBad,   // the download this EldenNet.exe lies in is damaged
  Kept,         // the same one is there already, whole
  Installed,    // there was none
  Updated,      // over an older one
  Repaired,     // over a damaged one of the same version, or another build of it
  KeptNewer,    // a newer one is there: its own EldenNet.exe is to be started
  KeptUnknown,  // files are there and no version can be told, or EldenNet.exe is somebody else's
  KeptLink,     // the copy's EldenNet folder is a link
  Failed,       // copying or renaming failed: what was there is there again
};
[[nodiscard]] const char* to_string(HomeStep s) noexcept;  // "own", "not_carried", …
// Whether the copy has a sound EldenNet of this version now.
[[nodiscard]] constexpr bool in_place(HomeStep s) noexcept {
  return s == HomeStep::Own || s == HomeStep::Kept || s == HomeStep::Installed || s == HomeStep::Updated ||
         s == HomeStep::Repaired;
}

struct HomeInstall {
  HomeStep step = HomeStep::NotCarried;
  std::string from;            // the version replaced or kept, where it was told
  std::string to;              // the carried one's
  std::string aside;           // files that were not EldenNet's are left in this folder, beside it
  // With Failed: "in_use" (its EldenNet.exe runs, or can't be written for another reason: nothing was touched), "copy",
  // "check", "rename", "program" (the folder is the new one, EldenNet.exe the old). Never a path.
  const char* failed_at = "";
};

// The version a program or library of ours says of itself: its ProductVersion, where its ProductName is EldenNet.
[[nodiscard]] std::optional<std::string> our_version(const std::filesystem::path& file);

// `top`: the folder EldenNet.exe lies in. `game_dir`: the chosen copy's Game folder. `version_of` for the tests.
using VersionOf = std::function<std::optional<std::string>(const std::filesystem::path&)>;
[[nodiscard]] HomeInstall install_eldennet(const std::filesystem::path& top, const std::filesystem::path& game_dir,
                                           const VersionOf& version_of = our_version);

// EldenNet's folder beside `top`'s own EldenNet.exe, where an update was stopped part way (proposal 0021 §5): the
// program there does this at its start, for `install_eldennet` leaves its own folder alone. `left_part_way` only looks,
// at GraceUI's folder too; `recover_eldennet` finishes the exchange or takes it back, and is true when it did something.
[[nodiscard]] bool left_part_way(const std::filesystem::path& top);
bool recover_eldennet(const std::filesystem::path& top);
// EldenNet.exe isn't the one that the list in the folder beside it names: that folder is of another version, as after an
// update stopped before its last step, or a zip unpacked over the old folder while the program ran. False without one:
// the player has given it another name, and which version that is nobody asks.
[[nodiscard]] bool of_two_versions(const std::filesystem::path& top);

// The sentence the player reads: after a change, and where nothing could be put there. Empty for the others.
[[nodiscard]] std::string eldennet_install_text(const HomeInstall& r);

// EldenNet taken out of a copy again, as the player asked: its folder's listed files, and EldenNet.exe beside it where
// that is ours. `plugins` and whatever isn't EldenNet's stay; GraceUI stays, for other mods may use it; the player's
// settings, memories and logs lie elsewhere (%APPDATA%) and are not touched.
enum class HomeLeave : std::uint8_t {
  Gone,
  YoursLeft,  // gone, but files that aren't EldenNet's are still in its folder
  NotThere,
  Own,    // EldenNet.exe was started from this very copy: it can't take itself away
  Kept,   // a link, a folder without EldenNet's list, or somebody else's program: nothing was changed
  InUse,  // Windows didn't let go of it: nothing was changed, or EldenNet.exe alone is left
};
[[nodiscard]] const char* to_string(HomeLeave s) noexcept;  // "gone", "yours_left", …
[[nodiscard]] HomeLeave remove_eldennet(const std::filesystem::path& top, const std::filesystem::path& game_dir,
                                        const VersionOf& version_of = our_version);
[[nodiscard]] std::string eldennet_remove_text(HomeLeave s);

}  // namespace en::launcher
