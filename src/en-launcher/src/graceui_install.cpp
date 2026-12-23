// The GraceUI that EldenNet carries, put into the game's folder (graceui_install.hpp).
#include "en/launcher/graceui_install.hpp"

#include <algorithm>
#include <system_error>
#include <vector>

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

std::string version_text(const std::array<std::uint16_t, 3>& v) {
  return std::to_string(v[0]) + "." + std::to_string(v[1]) + "." + std::to_string(v[2]);
}

fs::path beside(const fs::path& folder, const std::string& name) { return folder.parent_path() / name; }

constexpr int kAsides = 9;
std::string aside_name(int i) {
  return i == 1 ? std::string(kGraceAside) : std::string(kGraceAside) + "-" + std::to_string(i);
}

bool real_directory(const fs::path& p) {
  std::error_code ec;
  return fs::symlink_status(p, ec).type() == fs::file_type::directory;
}

bool there(const fs::path& p) {
  std::error_code ec;
  const fs::file_type t = fs::symlink_status(p, ec).type();
  return t != fs::file_type::not_found && t != fs::file_type::none;
}

bool moved(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  fs::rename(from, to, ec);
  return !ec;
}

// Any file outside `user/`: with none, a folder without a graceui.toml is one the player emptied but for its settings.
bool holds_files(const fs::path& folder) {
  std::error_code ec;
  fs::directory_iterator it(folder, ec);
  for (const fs::directory_iterator end; !ec && it != end; it.increment(ec)) {
    if (it->path().filename() != fs::path("user")) return true;
  }
  return static_cast<bool>(ec);  // a folder that cannot be read may hold some
}

// The carried folder's files, and nothing else that may lie in it, copied to a folder of our own.
bool copy_release(const fs::path& carried, const GraceManifest& m, const fs::path& to) {
  std::error_code ec;
  if (!fs::create_directories(to, ec) || ec) return false;
  const auto copy = [&](const std::string& name) {
    const fs::path target = grace_path(to, name);
    fs::create_directories(target.parent_path(), ec);
    if (ec) return false;
    return fs::copy_file(grace_path(carried, name), target, fs::copy_options::none, ec) && !ec;
  };
  if (!std::all_of(m.files.begin(), m.files.end(), [&](const GraceFile& f) { return copy(f.name); })) return false;
  return copy("graceui.toml");
}

// The replaced folder: the files its graceui.toml lists, that file, and the folders this leaves empty. False when
// something else is left in it, `user/` among it.
bool remove_listed(const fs::path& folder) {
  std::error_code ec;
  if (const auto m = read_graceui_manifest(folder / "graceui.toml")) {
    std::vector<fs::path> folders;
    for (const GraceFile& f : m->files) {
      const fs::path p = grace_path(folder, f.name);
      fs::remove(p, ec);
      for (fs::path d = p.parent_path(); d != folder && d.has_relative_path(); d = d.parent_path()) {
        folders.push_back(d);
      }
    }
    fs::remove(folder / "graceui.toml", ec);
    // The deepest first; fs::remove leaves a folder that is not empty.
    std::sort(folders.begin(), folders.end(), [](const fs::path& a, const fs::path& b) {
      return std::distance(a.begin(), a.end()) > std::distance(b.begin(), b.end());
    });
    for (const fs::path& d : folders) fs::remove(d, ec);
  }
  fs::remove(folder, ec);
  return !there(folder);
}

}  // namespace

const char* to_string(GraceStep s) noexcept {
  switch (s) {
    case GraceStep::Kept: return "kept";
    case GraceStep::NotCarried: return "not_carried";
    case GraceStep::CarriedBad: return "carried_bad";
    case GraceStep::Installed: return "installed";
    case GraceStep::Updated: return "updated";
    case GraceStep::Repaired: return "repaired";
    case GraceStep::KeptNewer: return "kept_newer";
    case GraceStep::KeptMajor: return "kept_major";
    case GraceStep::KeptUnknown: return "kept_unknown";
    case GraceStep::KeptLink: return "kept_link";
    case GraceStep::Failed: return "failed";
  }
  return "failed";
}

GraceStep plan_graceui(const GraceReport& have, bool holds_files, const GraceReport& carried) noexcept {
  switch (have.result) {
    case GraceCheck::NoFolder: return GraceStep::Installed;
    case GraceCheck::NoManifest:
    case GraceCheck::Unreadable: return holds_files ? GraceStep::KeptUnknown : GraceStep::Installed;
    default: break;
  }
  if (have.abi_major != carried.abi_major) {
    return have.abi_major > carried.abi_major ? GraceStep::KeptNewer : GraceStep::KeptMajor;
  }
  if (have.version > carried.version) return have.result == GraceCheck::Ok ? GraceStep::Kept : GraceStep::KeptNewer;
  if (have.version < carried.version) return GraceStep::Updated;
  // The same version. A file that is not GraceUI's is somebody's: nothing is replaced for it, and E12 names it.
  return have.result == GraceCheck::Ok || have.result == GraceCheck::NotListed ? GraceStep::Kept : GraceStep::Repaired;
}

bool recover_graceui(const fs::path& folder) {
  bool did = false;
  for (int i = 1; i <= kAsides; ++i) {
    const fs::path aside = beside(folder, aside_name(i));
    if (!real_directory(aside)) continue;
    const bool settings = real_directory(aside / "user");
    // One left with somebody's files alone has neither, and is not a GraceUI to bring back.
    if (!there(folder) && (settings || there(aside / "graceui.toml"))) {
      did = moved(aside, folder) || did;
      continue;
    }
    if (settings && there(folder) && !there(folder / "user")) did = moved(aside / "user", folder / "user") || did;
    if (there(folder)) did = remove_listed(aside) || did;
  }
  const fs::path incoming = beside(folder, kGraceIncoming);
  if (real_directory(incoming)) {
    std::error_code ec;
    did = (fs::remove_all(incoming, ec) > 0 && !ec) || did;
  }
  return did;
}

GraceInstall install_graceui(const fs::path& carried, const fs::path& folder) {
  GraceInstall r;
  std::error_code same_ec;
  if (fs::equivalent(carried, folder, same_ec)) return r;
  const auto manifest = read_graceui_manifest(carried / "graceui.toml");
  if (!manifest) {
    r.step = there(carried) ? GraceStep::CarriedBad : GraceStep::NotCarried;
    return r;
  }
  r.to = manifest->version;
  if (there(folder) && !real_directory(folder)) {
    r.step = GraceStep::KeptLink;
    return r;
  }
  recover_graceui(folder);
  const GraceReport have = check_graceui(folder);
  GraceReport named;  // what the carried one says of itself: enough to decide, and most starts end here
  named.version = manifest->version;
  named.abi_major = manifest->abi_major;
  r.step = plan_graceui(have, holds_files(folder), named);
  if (!changed(r.step)) return r;
  r.from = have.version;
  if (check_graceui(carried).result != GraceCheck::Ok) {
    r.step = GraceStep::CarriedBad;
    return r;
  }
  const GraceStep planned = r.step;
  const fs::path incoming = beside(folder, kGraceIncoming);
  const auto fail = [&](const char* at) {
    std::error_code ec;
    fs::remove_all(incoming, ec);
    r.step = GraceStep::Failed;
    r.failed_at = at;
    return r;
  };
  int n = 1;
  while (n <= kAsides && there(beside(folder, aside_name(n)))) ++n;
  if (n > kAsides || there(incoming)) return fail("rename");
  const fs::path aside = beside(folder, aside_name(n));
  if (!copy_release(carried, *manifest, incoming)) return fail("copy");
  if (check_graceui(incoming).result != GraceCheck::Ok) return fail("check");
  const bool replaces = there(folder);
  if (replaces && !moved(folder, aside)) return fail("rename");
  if (!moved(incoming, folder)) {
    if (replaces) moved(aside, folder);  // if this fails too, the next start does it (recover_graceui)
    return fail("rename");
  }
  if (replaces) {
    // A `user/` that could not be brought across stays aside, whole, and the next start tries again.
    if (real_directory(aside / "user")) moved(aside / "user", folder / "user");
    if (!there(aside / "user") && !remove_listed(aside)) r.aside = aside_name(n);
  }
  r.step = planned;
  return r;
}

std::string graceui_install_text(const GraceInstall& r) {
  std::string text;
  switch (r.step) {
    case GraceStep::Installed:
      text = "GraceUI " + version_text(r.to) +
             ", which shows EldenNet in the game, was put into the game's folder. It came with EldenNet.";
      break;
    case GraceStep::Updated:
      text = "GraceUI, which shows EldenNet in the game, was updated in the game's folder, from " +
             version_text(r.from) + " to " + version_text(r.to) + ". Its settings were kept.";
      break;
    case GraceStep::Repaired:
      text = "GraceUI, which shows EldenNet in the game, was damaged in the game's folder and was put back (" +
             version_text(r.to) + "). Its settings were kept.";
      break;
    default: return {};
  }
  if (!r.aside.empty()) {
    text += " The old folder held files that are not GraceUI's: they are in " + r.aside + ", beside it.";
  }
  return text;
}

}  // namespace en::launcher
