// The GraceUI that EldenNet carries, put into the game's folder (graceui_install.hpp).
#include "en/launcher/graceui_install.hpp"

#include <system_error>
#include <vector>

#include "en/launcher/release_folder.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

// GraceUI's folder: what its graceui.toml lists, and `user/`, which holds its own settings.
ReleaseFolder grace_folder(const fs::path& folder) {
  ReleaseFolder r;
  r.folder = folder;
  r.marker = "graceui.toml";
  r.keeps = "user";
  r.incoming = kGraceIncoming;
  r.aside = kGraceAside;
  r.listed = [](const fs::path& f) {
    std::vector<std::string> names;
    if (const auto m = read_graceui_manifest(f / "graceui.toml")) {
      for (const GraceFile& file : m->files) names.push_back(file.name);
    }
    return names;
  };
  return r;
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

bool recover_graceui(const fs::path& folder) { return recover(grace_folder(folder)); }

namespace {
// In the launcher's own folder: what is there stays only where it is the very one that came, whole and alone.
GraceStep plan_own(const GraceReport& have, const GraceReport& carried) noexcept {
  const bool told = have.result != GraceCheck::NoFolder && have.result != GraceCheck::NoManifest &&
                    have.result != GraceCheck::Unreadable;
  if (!told) return GraceStep::Installed;
  if (have.version != carried.version || have.abi_major != carried.abi_major) return GraceStep::Updated;
  return have.result == GraceCheck::Ok ? GraceStep::Kept : GraceStep::Repaired;
}
}  // namespace

GraceInstall install_graceui(const fs::path& carried, const fs::path& folder, GraceFor whose) {
  GraceInstall r;
  std::error_code same_ec;
  if (fs::equivalent(carried, folder, same_ec)) return r;
  const auto manifest = read_graceui_manifest(carried / "graceui.toml");
  if (!manifest) {
    r.step = is_there(carried) ? GraceStep::CarriedBad : GraceStep::NotCarried;
    return r;
  }
  r.to = manifest->version;
  if (is_there(folder) && !is_real_folder(folder)) {
    r.step = GraceStep::KeptLink;
    return r;
  }
  recover_graceui(folder);
  const GraceReport have = check_graceui(folder);
  GraceReport named;  // what the carried one says of itself: enough to decide, and most starts end here
  named.version = manifest->version;
  named.abi_major = manifest->abi_major;
  r.step = whose == GraceFor::Launcher ? plan_own(have, named)
                                       : plan_graceui(have, holds_others(folder, "user"), named);
  if (r.step == GraceStep::Kept) {
    const auto there = read_graceui_manifest(folder / "graceui.toml");
    r.other_build = there && another_build(*manifest, *there);
  }
  if (!changed(r.step)) return r;
  r.from = have.version;
  if (check_graceui(carried).result != GraceCheck::Ok) {
    r.step = GraceStep::CarriedBad;
    return r;
  }
  std::vector<std::string> names;
  for (const GraceFile& f : manifest->files) names.push_back(f.name);
  const Replaced done = put_in_place(grace_folder(folder), carried, names,
                                     [](const fs::path& p) { return check_graceui(p).result == GraceCheck::Ok; });
  r.aside = done.aside;
  if (*done.failed_at != '\0') {
    r.step = GraceStep::Failed;
    r.failed_at = done.failed_at;
  }
  return r;
}

std::string graceui_install_text(const GraceInstall& r) {
  std::string text;
  switch (r.step) {
    case GraceStep::Installed:
      text = "GraceUI " + to_text(r.to) +
             ", which shows EldenNet in the game, was put into the game's folder. It came with EldenNet.";
      break;
    case GraceStep::Updated:
      text = "GraceUI, which shows EldenNet in the game, was updated in the game's folder, from " +
             to_text(r.from) + " to " + to_text(r.to) + ". Its settings were kept.";
      break;
    case GraceStep::Repaired:
      text = "GraceUI, which shows EldenNet in the game, was damaged in the game's folder and was put back (" +
             to_text(r.to) + "). Its settings were kept.";
      break;
    default: return {};
  }
  if (!r.aside.empty()) {
    text += " The old folder held files that are not GraceUI's: they are in " + r.aside + ", beside it.";
  }
  return text;
}

std::string graceui_older_text(const GraceVersion& was, const GraceVersion& now) {
  return "GraceUI " + to_text(was) + " was in the game's folder, and now it is " + to_text(now) +
         ", an older one. Another mod may need the newer one: if a mod doesn't show, unpack it again. EldenNet runs "
         "with this one.";
}

}  // namespace en::launcher
