#pragma once
// A new version of EldenNet, by the launcher's Updates page (O274; proposal 0021): what GitHub lists, what a zip file is
// that the player gave, and the new version put in the place of the one that runs. The unpacked new EldenNet.exe does the
// last itself, once the old one has ended: Windows changes no program that runs. Everything here is portable.
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/eldennet_install.hpp"
#include "en/launcher/graceui_install.hpp"
#include "en/launcher/zip.hpp"

namespace en::launcher::update {

inline constexpr const char* kHost = "api.github.com";
inline constexpr const char* kList = "/repos/Pt0l3my/EldenNet/releases?per_page=30";
inline constexpr const char* kPage = "https://github.com/Pt0l3my/EldenNet/releases";
inline constexpr std::size_t kListMost = 2u << 20;  // bytes of an answer that are read

// ---- What GitHub lists ----

struct Release {
  std::string version;  // "0.1.0-prealpha.14"
  std::string day;      // "2026-12-26"
  bool test = false;    // marked there as one, or a version with a word
  std::vector<std::array<std::uint8_t, 32>> sums;  // the SHA-256 of its zip files, where GitHub names them
  // Its page, made of its tag here: nothing that the answer says is opened as it stands.
  [[nodiscard]] std::string page() const;
  std::string tag;  // "v0.1.0-prealpha.14"
};
// The published releases with a version of ours, drafts left out; nothing where the answer isn't such a list.
[[nodiscard]] std::optional<std::vector<Release>> read_releases(std::string_view json);
// The latest by its version, whatever the list's order is.
[[nodiscard]] const Release* newest(const std::vector<Release>& all);

// What the page says of it.
struct Found {
  std::string title;
  std::string detail;
  std::string page;  // its page, where there is one to open
};
// `status`: what GitHub answered, 0 where nothing came. Too many questions from one address are refused for up to an hour.
[[nodiscard]] Found text(const std::optional<std::vector<Release>>& list, std::string_view running,
                         std::uint32_t status = 0);

// ---- The launcher's own look, once a day at most (the owner, 2026-12-26) ----

[[nodiscard]] bool is_day(std::string_view text) noexcept;                // "2026-12-26"
[[nodiscard]] std::string day_of(std::string_view stamp);                 // of "20261226-131500"; empty of anything else
// The day decides, not the hours: a clock put back asks once more, never every time.
[[nodiscard]] bool look_is_due(bool daily, std::string_view looked_on, std::string_view today) noexcept;
// What the page says before anybody asks today, of the version an earlier look found; an empty title where that is none,
// or no newer than the one that runs.
[[nodiscard]] Found seen(std::string_view version, std::string_view running, const std::string& day);
// The sentence over the copies: a newer version is there.
[[nodiscard]] std::string is_out(std::string_view version);

// ---- A file the player gave ----

enum class Verdict : std::uint8_t {
  Newer,      // it can be put in place
  Same,       // this very version: it can, over a damaged one
  Older,      // than the one that runs: not put in place, for its settings and memories may be newer than it knows
  NotOurs,    // no zip, or not EldenNet's download
  Damaged,    // cut short, or a file in it isn't what its list says
  NoRoom,     // it couldn't be unpacked here: a full disk, or a folder that can't be written
};
[[nodiscard]] const char* to_string(Verdict v) noexcept;  // "newer", …
[[nodiscard]] constexpr bool usable(Verdict v) noexcept { return v == Verdict::Newer || v == Verdict::Same; }

struct Given {
  Verdict verdict = Verdict::NotOurs;
  std::string version;                        // the file's, once read
  std::array<std::uint8_t, 32> sha256{};      // of the zip itself
  zip::Fault fault = zip::Fault::None;        // for the log
  std::filesystem::path top;                  // the unpacked download's folder, where it can be put in place
};

// Beside EldenNet.exe: where a new version is unpacked; removed again by the next start.
inline constexpr const char* kUnpackFolder = "EldenNet.update";

// `file` checked and unpacked into kUnpackFolder of `home`, the folder EldenNet.exe lies in: one folder EldenNet, each
// file as SHA256SUMS says and none beside them, EldenNet's own programs. `running`: this program's version. Whatever isn't
// usable leaves nothing behind.
[[nodiscard]] Given take_in(const std::filesystem::path& file, const std::filesystem::path& home,
                            std::string_view running, const VersionOf& version_of = our_version);
// The unpacked one deleted; false where Windows holds some of it still.
bool clear(const std::filesystem::path& home);

// What the page says of it. `list`: GitHub's answer, where there was one.
[[nodiscard]] std::string text(const Given& g, std::string_view running, const std::vector<Release>* list);

// ---- Put in place, by the new program ----

struct Done {
  HomeInstall eldennet;
  GraceInstall graceui;
  [[nodiscard]] bool ok() const noexcept { return in_place(eldennet.step); }
  [[nodiscard]] bool whole() const noexcept;  // and the GraceUI that came with it, or none came
};
// `top`: the unpacked download, which this program lies in. `home`: the folder of the one that is replaced, and `whose`
// it is: the GraceUI in the game's own folder may be another mod's, and a newer one stays there.
[[nodiscard]] Done put(const std::filesystem::path& top, const std::filesystem::path& home, GraceFor whose,
                       const VersionOf& version_of = our_version);
[[nodiscard]] std::string text(const Done& d);

// The new program's word for the one it starts, left in kUnpackFolder: that one's window says it, and clears the folder.
struct Told {
  bool good = false;
  std::string text;
};
bool tell(const std::filesystem::path& home, const Told& t);
[[nodiscard]] std::optional<Told> told(const std::filesystem::path& home);

}  // namespace en::launcher::update
