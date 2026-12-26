#pragma once
// GraceUI's pre-flight (ARCH §4.3's "GraceUI is installed and fits"; GraceUI D51, D52, D74, D83, D88; part 12): before
// the game starts, `Game\GraceUI\graceui.toml` must be readable, every file it lists must match its size and SHA-256,
// its ABI major must be the one EldenNet speaks and its version at least EldenNet's floor (en-proto's graceui_pin.hpp).
// What fails is told to the player in E12, E08's manner, and the game starts all the same: EldenNet runs with nothing
// shown in game (headless, L2 at most; ARCH §10.3) until GraceUI is installed again. Before the check, the launcher puts
// the GraceUI that EldenNet carries in place, where it may (graceui_install.hpp).
//
// graceui.toml's form is GraceUI's DESIGN §2.7 (D52), as GraceUI's own writer, tools/release/manifest.py, lays it out
// in every build's `GraceUI/` folder (D165): `graceui = "a.b.c"`, `abi = [major, minor]`, and a `[files]` table of
// `"relative/name" = { size = N, sha256 = "<64 hex digits>" }`. Its other keys, `protocol`, `caps` and `released`, are
// GraceUI's: accepted whatever they hold and not read here, since nothing EldenNet checks before the start rests on
// them (ARCH §4.3; the bridge protocol is the browser view's, not v0.1's).
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/expected.hpp"

namespace en::launcher {

using GraceVersion = std::array<std::uint16_t, 3>;
[[nodiscard]] std::string to_text(const GraceVersion& v);                                        // "0.2.179"
[[nodiscard]] std::optional<GraceVersion> read_grace_version(std::string_view text) noexcept;  // of "a.b.c" alone

struct GraceFile {
  std::string name;  // relative to GraceUI's folder, with '/' between its parts
  std::uint64_t size = 0;
  std::array<std::uint8_t, 32> sha256{};
};

struct GraceManifest {
  GraceVersion version{};
  std::uint32_t abi_major = 0;
  std::uint32_t abi_minor = 0;
  std::vector<GraceFile> files;
};

inline constexpr std::size_t kGraceTomlMaxBytes = 1u << 20;
inline constexpr std::size_t kGraceFilesMax = 4096;

// The path of a listed file, whose name has '/' between its parts, in GraceUI's folder.
[[nodiscard]] std::filesystem::path grace_path(const std::filesystem::path& folder, std::string_view name);

// graceui.toml's text: the manifest, or what is wrong with it (fixed words, never a value of the file).
[[nodiscard]] proto::Expected<GraceManifest, std::string> read_graceui_toml(std::string_view text);

enum class GraceCheck : std::uint8_t {
  Ok,
  NoFolder,     // no GraceUI folder beside the game's executable
  NoManifest,   // the folder holds no graceui.toml, or it cannot be read
  Unreadable,   // graceui.toml is not one GraceUI writes
  FileMissing,  // a listed file is missing
  NotListed,    // a file in the folder that graceui.toml does not list (GraceUI's manifest.py check, D349)
  SizeDiffers,  // a listed file's size differs
  HashDiffers,  // a listed file's SHA-256 differs
  AbiMajor,     // its ABI major is not the one EldenNet speaks
  TooOld,       // its version is older than EldenNet's floor
};
[[nodiscard]] const char* to_string(GraceCheck c) noexcept;  // "ok", "no_folder", ...

struct GraceReport {
  GraceCheck result = GraceCheck::NoFolder;
  GraceVersion version{};  // as graceui.toml names it
  std::uint32_t abi_major = 0;
  std::uint32_t abi_minor = 0;
  std::size_t files = 0;    // listed
  std::size_t checked = 0;  // matched, before the first that did not
  std::string file;         // the first file that did not match (its relative name, never a path)
  std::string problem;      // with Unreadable: what read_graceui_toml said
};

// A file of the page an earlier GraceUI was built with, whose names change with what they hold
// (`web/assets/<name>-<8 letters or digits>.js` and its like). A newer GraceUI unpacked over it leaves it there: GraceUI
// serves none that its list does not name, so the check minds none of them, and nothing of ours deletes in that folder.
[[nodiscard]] bool of_an_earlier_page(std::string_view name) noexcept;

// The check on `folder`, the game's `GraceUI` folder: the ABI and the version first, then the files as GraceUI's own
// `manifest.py check` reports them (D349), the first one it would name: a listed file missing, then a file present but
// not listed (its top-level `user/`, which GraceUI writes at run time, D84, and graceui.toml itself left out), then a
// listed file of another size or hash, each kind in the order of the names; every listed file read in full (a few MB in
// all).
[[nodiscard]] GraceReport check_graceui(const std::filesystem::path& folder);

// What E12's text names, in plain words: "graceui.dll does not match graceui.toml", and the like.
[[nodiscard]] std::string graceui_problem(const GraceReport& r);

// A test package's GraceUI against the game's (--expect-graceui; the owner's request of 2026-11-23, after a run that
// loaded an older GraceUI from the game's folder than the package carried): graceui.toml read from a file, or what is
// wrong with it (fixed words).
[[nodiscard]] proto::Expected<GraceManifest, std::string> read_graceui_manifest(const std::filesystem::path& toml);
// Empty when `have` (the game's) is the GraceUI `want` (the package's) names: the same version, ABI and files, each of
// the same size and SHA-256. Otherwise what differs, in plain words, for E13: versions and a relative file name only.
[[nodiscard]] std::string graceui_differs(const GraceManifest& want, const GraceManifest& have);
// Two of the same version whose lists differ: built by two hands (proposal 0020 §5).
[[nodiscard]] bool another_build(const GraceManifest& one, const GraceManifest& other);

}  // namespace en::launcher
