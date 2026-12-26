// EldenNet put into the copy of the game the player chose (eldennet_install.hpp).
#include "en/launcher/eldennet_install.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <string_view>
#include <system_error>
#include <thread>

#include "en/launcher/disk.hpp"
#include "en/launcher/exe.hpp"
#include "en/launcher/graceui.hpp"
#include "en/launcher/graceui_install.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/release_folder.hpp"
#include "en/launcher/sha256.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostFiles = 4096;
constexpr std::size_t kSumsBytes = 1u << 20;

int digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Below the top and nowhere else: no root, no drive, no way up, no empty part, none of Windows' own signs.
bool plain_name(std::string_view name) {
  if (name.empty() || name.size() > 512) return false;
  std::size_t start = 0;
  for (std::size_t i = 0; i <= name.size(); ++i) {
    if (i < name.size() && name[i] != '/') {
      const char c = name[i];
      if (static_cast<unsigned char>(c) < 0x20 || c == '\\' || c == ':' || c == '*' || c == '?') return false;
      continue;
    }
    const std::string_view part = name.substr(start, i - start);
    if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ') return false;
    start = i + 1;
  }
  return true;
}

struct Version {
  std::array<std::uint32_t, 3> main{};
  int word = 0;  // its place in kWords; a version without one comes last
  std::uint32_t number = 0;
};

constexpr std::array<std::string_view, 6> kWords = {"spike", "lodestar", "prealpha", "alpha", "beta", "rc"};

std::optional<std::uint32_t> number(std::string_view s) {
  std::uint32_t n = 0;
  const auto r = std::from_chars(s.data(), s.data() + s.size(), n);
  if (s.empty() || r.ec != std::errc{} || r.ptr != s.data() + s.size()) return std::nullopt;
  return n;
}

std::optional<Version> read_version(std::string_view s) {
  Version v;
  const std::size_t dash = s.find('-');
  std::string_view main = s.substr(0, dash);
  for (std::size_t i = 0; i < 3; ++i) {
    const std::size_t dot = main.find('.');
    if ((dot == std::string_view::npos) != (i == 2)) return std::nullopt;
    const auto n = number(main.substr(0, dot));
    if (!n) return std::nullopt;
    v.main[i] = *n;
    main = i == 2 ? std::string_view{} : main.substr(dot + 1);
  }
  v.word = static_cast<int>(kWords.size());
  if (dash == std::string_view::npos) return v;
  const std::string_view rest = s.substr(dash + 1);
  const std::size_t dot = rest.find('.');
  const auto word = std::find(kWords.begin(), kWords.end(), rest.substr(0, dot));
  if (word == kWords.end()) return std::nullopt;
  v.word = static_cast<int>(word - kWords.begin());
  if (dot == std::string_view::npos) return v;
  const auto n = number(rest.substr(dot + 1));
  if (!n) return std::nullopt;
  v.number = *n;
  return v;
}

// The folder's own part of the list, by its names within it.
std::vector<SumLine> in_home(const std::vector<SumLine>& all) {
  const std::string head = std::string(kHomeName) + "/";
  std::vector<SumLine> out;
  for (const SumLine& l : all) {
    if (l.name.starts_with(head) && l.name != head + kSumsFile) out.push_back({l.sha256, l.name.substr(head.size())});
  }
  return out;
}

std::optional<std::vector<SumLine>> sums_of(const fs::path& home) {
  const auto text = read_text(home / kSumsFile, kSumsBytes);
  return text ? read_sums(*text) : std::nullopt;
}

bool sound(const fs::path& home, const std::vector<SumLine>& files) {
  return std::all_of(files.begin(), files.end(), [&](const SumLine& l) {
    const auto have = sha256_file(grace_path(home, l.name));
    return have && have->sha256 == l.sha256;
  });
}

ReleaseFolder home_folder(const fs::path& folder) {
  ReleaseFolder r;
  r.folder = folder;
  r.marker = kSumsFile;
  r.keeps = kHomeKeeps;
  r.incoming = kHomeIncoming;
  r.aside = kHomeAside;
  r.listed = [](const fs::path& f) {
    std::vector<std::string> names;
    if (const auto all = sums_of(f)) {
      for (const SumLine& l : in_home(*all)) names.push_back(l.name);
    }
    return names;
  };
  return r;
}

bool is_it(const fs::path& file, const SumLine& want) {
  const auto have = sha256_file(file);
  return have && have->sha256 == want.sha256;
}

const SumLine* program_line(const std::vector<SumLine>& all) {
  const auto at = std::find_if(all.begin(), all.end(), [](const SumLine& l) { return l.name == kProgramFile; });
  return at == all.end() ? nullptr : &*at;
}

fs::path half_program(const fs::path& exe) { return exe.parent_path() / (std::string(kProgramFile) + ".eldennet-new"); }

// A program that runs can't be opened for writing.
bool can_write(const fs::path& exe) { return static_cast<bool>(std::ofstream(exe, std::ios::binary | std::ios::app)); }

// The same, waited for as a renaming is (move_patiently): the program may be on its way out.
bool let_go(const fs::path& exe) {
  for (int i = 0; i < 20; ++i) {
    if (can_write(exe)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return can_write(exe);
}

// EldenNet.exe beside the folder: copied under a name of its own, checked, then renamed over the old one.
bool put_program(const fs::path& from, const fs::path& to, const SumLine& want) {
  const fs::path half = half_program(to);
  std::error_code ec;
  fs::copy_file(from, half, fs::copy_options::overwrite_existing, ec);
  if (!ec && is_it(half, want)) {
    put_on_disk(half);
    if (move_patiently(half, to)) return true;
  }
  fs::remove(half, ec);
  return false;
}

}  // namespace

std::optional<std::vector<SumLine>> read_sums(std::string_view text) {
  std::vector<SumLine> out;
  while (!text.empty()) {
    const std::size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    if (line.size() < 67 || line.substr(64, 2) != "  " || out.size() >= kMostFiles) return std::nullopt;
    SumLine l;
    for (std::size_t i = 0; i < 32; ++i) {
      const int hi = digit(line[2 * i]);
      const int lo = digit(line[2 * i + 1]);
      if (hi < 0 || lo < 0) return std::nullopt;
      l.sha256[i] = static_cast<std::uint8_t>(hi * 16 + lo);
    }
    l.name = std::string(line.substr(66));
    if (!plain_name(l.name)) return std::nullopt;
    out.push_back(std::move(l));
  }
  if (out.empty()) return std::nullopt;
  return out;
}

std::optional<int> compare_versions(std::string_view a, std::string_view b) {
  if (a == b && !a.empty()) return 0;  // a label of a developer's own, too
  const auto x = read_version(a);
  const auto y = read_version(b);
  if (!x || !y) return std::nullopt;
  if (x->main != y->main) return x->main < y->main ? -1 : 1;
  if (x->word != y->word) return x->word < y->word ? -1 : 1;
  if (x->number != y->number) return x->number < y->number ? -1 : 1;
  return 0;
}

const char* to_string(HomeStep s) noexcept {
  switch (s) {
    case HomeStep::Own:
      return "own";
    case HomeStep::NotCarried:
      return "not_carried";
    case HomeStep::CarriedBad:
      return "carried_bad";
    case HomeStep::Kept:
      return "kept";
    case HomeStep::Installed:
      return "installed";
    case HomeStep::Updated:
      return "updated";
    case HomeStep::Repaired:
      return "repaired";
    case HomeStep::KeptNewer:
      return "kept_newer";
    case HomeStep::KeptUnknown:
      return "kept_unknown";
    case HomeStep::KeptLink:
      return "kept_link";
    case HomeStep::Failed:
      return "failed";
  }
  return "failed";
}

std::optional<std::string> our_version(const fs::path& file) {
  const auto image = read_pe_file(file);
  if (!image || !image->version || !image->version->product_name) return std::nullopt;
  if (*image->version->product_name != kOurProductName) return std::nullopt;
  return image->version->product_version_text;
}

HomeInstall install_eldennet(const fs::path& top, const fs::path& game_dir, const VersionOf& version_of) {
  HomeInstall r;
  std::error_code ec;
  if (fs::equivalent(top, game_dir, ec) && !ec) {
    r.step = HomeStep::Own;
    return r;
  }
  const fs::path carried = top / kHomeName;
  const auto all = sums_of(carried);
  if (!all) return r;
  const std::vector<SumLine> files = in_home(*all);
  const SumLine* const program = program_line(*all);
  const auto to = version_of(carried / "eldennet.dll");
  if (files.empty() || program == nullptr || !to) {
    r.step = HomeStep::CarriedBad;
    return r;
  }
  r.to = *to;

  const ReleaseFolder folder = home_folder(game_dir / kHomeName);
  if (is_there(folder.folder) && !is_real_folder(folder.folder)) {
    r.step = HomeStep::KeptLink;
    return r;
  }
  recover(folder);
  const fs::path exe = game_dir / kProgramFile;
  if (is_there(exe) && !version_of(exe)) {
    r.step = HomeStep::KeptUnknown;  // a program of that name which isn't ours
    return r;
  }
  if (is_there(folder.folder) && holds_others(folder.folder, kHomeKeeps)) {
    const auto from = version_of(folder.folder / "eldennet.dll");
    const std::optional<int> told = from ? compare_versions(*from, *to) : std::nullopt;
    const int newer = told.value_or(0);
    r.from = from.value_or(std::string{});
    if (!told) {
      // No version to tell: only a folder that EldenNet's own list stands in is EldenNet's to mend.
      r.step = sums_of(folder.folder) ? HomeStep::Repaired : HomeStep::KeptUnknown;
      if (r.step == HomeStep::KeptUnknown) return r;
    } else if (newer > 0) {
      r.step = HomeStep::KeptNewer;
      return r;
    } else if (newer < 0) {
      r.step = HomeStep::Updated;
    } else {
      const auto have = sums_of(folder.folder);
      r.step = have && *have == *all && sound(folder.folder, files) ? HomeStep::Kept : HomeStep::Repaired;
    }
  } else {
    r.step = HomeStep::Installed;
  }

  // Both asked before anything is changed, so that no copy is left with a folder and a program of two versions: the
  // program is the download's own, and the one in its place isn't running (which can't be opened for writing).
  const bool has_program = is_it(exe, *program);
  if (!has_program && !is_it(top / kProgramFile, *program)) {
    r.step = HomeStep::CarriedBad;
    return r;
  }
  if (!has_program && is_there(exe) && !let_go(exe)) {
    r.step = HomeStep::Failed;
    r.failed_at = "in_use";
    return r;
  }
  if (r.step != HomeStep::Kept) {
    if (!sound(carried, files)) {
      r.step = HomeStep::CarriedBad;
      return r;
    }
    std::vector<std::string> names;
    for (const SumLine& l : files) names.push_back(l.name);
    const Replaced done = put_in_place(folder, carried, names, [&](const fs::path& p) { return sound(p, files); });
    if (*done.failed_at != '\0') {
      r.step = HomeStep::Failed;
      r.failed_at = done.failed_at;
      return r;
    }
    r.aside = done.aside;
  }
  if (!has_program && !put_program(top / kProgramFile, exe, *program)) {
    r.step = HomeStep::Failed;
    r.failed_at = "program";
  }
  return r;
}

bool left_part_way(const fs::path& top) {
  std::error_code ec;
  if (is_there(half_program(top / kProgramFile))) return true;
  for (fs::directory_iterator it(top, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = path_to_utf8(it->path().filename());
    if (name.starts_with(kHomeAside) || name == kHomeIncoming) return true;
    if (name.starts_with(kGraceAside) || name == kGraceIncoming) return true;
  }
  return false;
}

bool recover_eldennet(const fs::path& top) {
  std::error_code ec;
  const bool half = fs::remove(half_program(top / kProgramFile), ec) && !ec;
  return recover(home_folder(top / kHomeName)) || half;
}

bool of_two_versions(const fs::path& top) {
  const auto all = sums_of(top / kHomeName);
  const SumLine* const program = all ? program_line(*all) : nullptr;
  return program != nullptr && is_there(top / kProgramFile) && !is_it(top / kProgramFile, *program);
}

std::string eldennet_install_text(const HomeInstall& r) {
  std::string text;
  switch (r.step) {
    case HomeStep::Installed:
      text = "EldenNet " + r.to + " was put into this copy of the game.";
      break;
    case HomeStep::Updated:
      text = "EldenNet was updated in this copy of the game, from " + r.from + " to " + r.to + ".";
      break;
    case HomeStep::Repaired:
      text = "EldenNet " + r.to + " was put back into this copy of the game.";
      break;
    case HomeStep::CarriedBad:
      return "This download of EldenNet is damaged or not complete. Unpack it again, into a new folder.";
    case HomeStep::KeptNewer:
      return "This copy of the game has a newer EldenNet (" + r.from + ") than this one (" + r.to +
             "). Start it with the EldenNet.exe that lies in its Game folder.";
    case HomeStep::KeptUnknown:
      return "In this copy's Game folder there is an \"EldenNet\" that isn't this program's. Move it away, then try "
             "again.";
    case HomeStep::KeptLink:
      return "The folder EldenNet in this copy of the game is a link to somewhere else, so nothing was changed there.";
    case HomeStep::Failed:
      if (r.failed_at == std::string_view("in_use")) {
        // Two causes that look alike from here, so both are named; the first is the common one.
        return "Windows doesn't let EldenNet.exe in this copy of the game be replaced, so nothing was changed there. "
               "If that copy was played just now, wait a moment, then try again. If not, the file or its folder may be "
               "write-protected.";
      }
      if (r.failed_at == std::string_view("program")) {
        return "EldenNet's folder in this copy of the game is the new one, but the EldenNet.exe beside it could not be "
               "replaced. If that copy was played just now, wait until its EldenNet has ended, then press Launch.";
      }
      return "EldenNet could not be put into this copy of the game, and what was there is unchanged. Close the game "
             "and every program that uses its folder, then try again.";
    default:
      return {};
  }
  if (!r.aside.empty()) {
    text += " The old folder held files that are not EldenNet's: they are in " + r.aside + ", beside it.";
  }
  return text;
}

const char* to_string(HomeLeave s) noexcept {
  switch (s) {
    case HomeLeave::Gone:
      return "gone";
    case HomeLeave::YoursLeft:
      return "yours_left";
    case HomeLeave::NotThere:
      return "not_there";
    case HomeLeave::Own:
      return "own";
    case HomeLeave::Kept:
      return "kept";
    case HomeLeave::InUse:
      return "in_use";
  }
  return "kept";
}

HomeLeave remove_eldennet(const fs::path& top, const fs::path& game_dir, const VersionOf& version_of) {
  std::error_code ec;
  if (fs::equivalent(top, game_dir, ec) && !ec) return HomeLeave::Own;
  const ReleaseFolder folder = home_folder(game_dir / kHomeName);
  const fs::path exe = game_dir / kProgramFile;
  const bool has_folder = is_there(folder.folder);
  const bool has_program = is_there(exe);
  if (!has_folder && !has_program) return HomeLeave::NotThere;
  if ((has_folder && !is_real_folder(folder.folder)) || (has_program && !version_of(exe))) return HomeLeave::Kept;
  // Asked first, so that nothing is half taken away.
  if (has_program && !can_write(exe)) return HomeLeave::InUse;
  bool left = false;
  if (has_folder) {
    switch (take_away(folder)) {
      case Taken::Gone:
        break;
      case Taken::OthersLeft:
        left = true;
        break;
      case Taken::NoList:
        return HomeLeave::Kept;
      case Taken::InUse:
        return HomeLeave::InUse;
    }
  }
  if (has_program) {
    fs::remove(exe, ec);
    if (is_there(exe)) return HomeLeave::InUse;
  }
  return left ? HomeLeave::YoursLeft : HomeLeave::Gone;
}

std::string eldennet_remove_text(HomeLeave s) {
  switch (s) {
    case HomeLeave::Gone:
      return "EldenNet was taken out of this copy of the game. Your settings, memories and saves are untouched.";
    case HomeLeave::YoursLeft:
      return "EldenNet was taken out of this copy of the game. Files in its folder that aren't EldenNet's, such as "
             "your plugins, are still there.";
    case HomeLeave::NotThere:
      return "EldenNet isn't in this copy of the game.";
    case HomeLeave::Own:
      return "This EldenNet runs from the game's own folder, so it can't take itself out. Close it, then delete "
             "EldenNet.exe and the folder EldenNet there.";
    case HomeLeave::Kept:
      return "In this copy's Game folder there is an \"EldenNet\" that isn't this program's, so nothing was changed.";
    case HomeLeave::InUse:
      return "Windows doesn't let go of EldenNet in this copy of the game. Close the game, wait a moment, then try "
             "again. If it stays so, EldenNet.exe or its folder may be write-protected.";
  }
  return {};
}

}  // namespace en::launcher
