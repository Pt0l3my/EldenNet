#pragma once
// The GraceUI that EldenNet carries, put into the game's folder before the game starts (ARCH §4.3; GraceUI D53, D83):
// where none is installed, over an older one, and over a damaged one that is not newer. Never over a newer one, never
// over another ABI major (GraceUI D74: a later step asks the player), never over a folder whose version cannot be read,
// and never through a link: there E12 says what is wrong, and the player decides.
//
// The folder goes as a whole, checked beside the old one first, and `user/` (GraceUI's own settings, D84) goes across
// (release_folder.hpp). A file somebody else put into the old one stays, in the folder named kGraceAside.
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

#include "en/launcher/graceui.hpp"

namespace en::launcher {

// Beside the game's GraceUI: the one replaced. Where an earlier one still holds somebody's files, the next is "-2", to
// "-9".
inline constexpr const char* kGraceAside = "GraceUI.eldennet-old";
inline constexpr const char* kGraceIncoming = "GraceUI.eldennet-new";  // the copy, until it is whole and checked

enum class GraceStep : std::uint8_t {
  Kept,         // the one installed fits and is no older than the carried one, or has a file of somebody else's in it
  NotCarried,   // no GraceUI beside the launcher, or it is the game's own: EldenNet unpacked into the game's folder
  CarriedBad,   // the carried one fails its own check: a damaged download
  Installed,    // there was none
  Updated,      // over an older one
  Repaired,     // over a damaged one of the same version
  KeptNewer,    // what is installed does not fit, and is newer than the carried one
  KeptMajor,    // it speaks an older ABI major, which other mods may still need
  KeptUnknown,  // there are files and no readable graceui.toml: its version cannot be told
  KeptLink,     // the game's GraceUI folder is a link
  Failed,       // copying or renaming failed: what was there is there again
};
[[nodiscard]] const char* to_string(GraceStep s) noexcept;  // "kept", "not_carried", ...
[[nodiscard]] constexpr bool changed(GraceStep s) noexcept {
  return s == GraceStep::Installed || s == GraceStep::Updated || s == GraceStep::Repaired;
}

// What to do with an installed GraceUI (`have`, as check_graceui found it; `holds_files`: its folder has a file outside
// `user/`) when a sound one of `carried`'s version is at hand. Installed, Updated and Repaired mean: put it in place.
[[nodiscard]] GraceStep plan_graceui(const GraceReport& have, bool holds_files, const GraceReport& carried) noexcept;

struct GraceInstall {
  GraceStep step = GraceStep::NotCarried;
  GraceVersion from{};  // the version replaced, with Updated
  GraceVersion to{};    // the carried one's version, once read
  std::string aside;                    // files that were not GraceUI's are left in this folder, beside the game's
  const char* failed_at = "";           // with Failed: "copy", "check", "rename" (never a path)
  bool other_build = false;             // with Kept: of the carried one's version, and not the same files
};

// The folder is the game's, where other mods may use what lies in it, or the launcher's own, where nobody else does:
// there the one that came with EldenNet goes in whatever lies there, a link apart (K1033).
enum class GraceFor : std::uint8_t { Game, Launcher };

// `carried`: the GraceUI folder in EldenNet's download. `folder`: the `GraceUI` folder to fill, which may not exist.
[[nodiscard]] GraceInstall install_graceui(const std::filesystem::path& carried, const std::filesystem::path& folder,
                                           GraceFor whose = GraceFor::Game);

// What an install cut short left behind: the old folder back under its name when the new one never got it, `user/`
// brought across when only that was missing, the half copy removed. True when it changed something.
bool recover_graceui(const std::filesystem::path& folder);

// The sentence the player reads after a change; empty for every other step.
[[nodiscard]] std::string graceui_install_text(const GraceInstall& r);
// An older one lies where a newer one was (proposal 0020 §5): a zip unpacked by hand put it there.
[[nodiscard]] std::string graceui_older_text(const GraceVersion& was, const GraceVersion& now);

}  // namespace en::launcher
