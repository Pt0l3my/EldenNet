// A folder of ours in the game's folder, exchanged as a whole (release_folder.hpp).
#include "en/launcher/release_folder.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <system_error>
#include <thread>

#include "en/launcher/disk.hpp"
#include "en/launcher/graceui.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

constexpr int kAsides = 9;

fs::path beside(const ReleaseFolder& r, const std::string& name) { return r.folder.parent_path() / name; }

std::string aside_name(const ReleaseFolder& r, int i) { return i == 1 ? r.aside : r.aside + "-" + std::to_string(i); }

// The carried folder's files, and nothing else that may lie in it.
bool copy_files(const ReleaseFolder& r, const fs::path& carried, const std::vector<std::string>& files,
                const fs::path& to) {
  std::error_code ec;
  if (!fs::create_directories(to, ec) || ec) return false;
  const auto copy = [&](const std::string& name) {
    const fs::path target = grace_path(to, name);
    fs::create_directories(target.parent_path(), ec);
    if (ec) return false;
    return fs::copy_file(grace_path(carried, name), target, fs::copy_options::none, ec) && !ec;
  };
  return std::all_of(files.begin(), files.end(), copy) && copy(r.marker);
}

// The replaced folder: the files its marker lists, the marker, and the folders this leaves empty. False when something
// else is left in it, the player's folder among it.
bool remove_listed(const ReleaseFolder& r, const fs::path& folder) {
  std::error_code ec;
  const std::vector<std::string> files = r.listed(folder);
  if (!files.empty()) {
    std::vector<fs::path> folders;
    for (const std::string& f : files) {
      const fs::path p = grace_path(folder, f);
      fs::remove(p, ec);
      for (fs::path d = p.parent_path(); d != folder && d.has_relative_path(); d = d.parent_path()) {
        folders.push_back(d);
      }
    }
    fs::remove(folder / r.marker, ec);
    // The deepest first; fs::remove leaves a folder that is not empty.
    std::sort(folders.begin(), folders.end(), [](const fs::path& a, const fs::path& b) {
      return std::distance(a.begin(), a.end()) > std::distance(b.begin(), b.end());
    });
    for (const fs::path& d : folders) fs::remove(d, ec);
  }
  fs::remove(folder, ec);
  return !is_there(folder);
}

}  // namespace

bool is_real_folder(const fs::path& p) {
  std::error_code ec;
  return fs::symlink_status(p, ec).type() == fs::file_type::directory;
}

bool is_there(const fs::path& p) {
  std::error_code ec;
  const fs::file_type t = fs::symlink_status(p, ec).type();
  return t != fs::file_type::not_found && t != fs::file_type::none;
}

bool holds_others(const fs::path& folder, const std::string& besides) {
  std::error_code ec;
  fs::directory_iterator it(folder, ec);
  for (const fs::directory_iterator end; !ec && it != end; it.increment(ec)) {
    if (besides.empty() || it->path().filename() != fs::path(besides)) return true;
  }
  return static_cast<bool>(ec);
}

bool recover(const ReleaseFolder& r) {
  bool did = false;
  for (int i = 1; i <= kAsides; ++i) {
    const fs::path aside = beside(r, aside_name(r, i));
    if (!is_real_folder(aside)) continue;
    const bool own = !r.keeps.empty() && is_real_folder(aside / r.keeps);
    // One left with somebody's files alone has neither, and is not a folder of ours to bring back.
    if (!is_there(r.folder) && (own || is_there(aside / r.marker))) {
      did = move_patiently(aside, r.folder) || did;
      continue;
    }
    if (own && is_there(r.folder) && !is_there(r.folder / r.keeps)) {
      did = move_patiently(aside / r.keeps, r.folder / r.keeps) || did;
    }
    if (is_there(r.folder)) did = remove_listed(r, aside) || did;
  }
  const fs::path incoming = beside(r, r.incoming);
  if (is_real_folder(incoming)) {
    std::error_code ec;
    did = (fs::remove_all(incoming, ec) > 0 && !ec) || did;
  }
  return did;
}

bool move_patiently(const fs::path& from, const fs::path& to, int patience_ms) {
  constexpr int kEachMs = 100;
  for (int waited = 0;; waited += kEachMs) {
    std::error_code ec;
    fs::rename(from, to, ec);
    if (!ec) return true;
    const bool held = ec == std::errc::permission_denied || ec == std::errc::device_or_resource_busy ||
                      ec == std::errc::text_file_busy;
    if (!held || waited >= patience_ms) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(kEachMs));
  }
}

Replaced put_in_place(const ReleaseFolder& to, const fs::path& carried, const std::vector<std::string>& files,
                      const std::function<bool(const fs::path&)>& sound) {
  const fs::path incoming = beside(to, to.incoming);
  int n = 1;
  while (n <= kAsides && is_there(beside(to, aside_name(to, n)))) ++n;
  if (n > kAsides || is_there(incoming)) return {"rename", {}};
  const auto fail = [&](const char* at) {
    std::error_code ec;
    fs::remove_all(incoming, ec);
    return Replaced{at, {}};
  };
  const fs::path aside = beside(to, aside_name(to, n));
  if (!copy_files(to, carried, files, incoming)) return fail("copy");
  if (!sound(incoming)) return fail("check");
  for (const std::string& name : files) put_on_disk(grace_path(incoming, name));
  put_on_disk(incoming / to.marker);
  const bool replaces = is_there(to.folder);
  if (replaces && !move_patiently(to.folder, aside)) return fail("rename");
  if (!move_patiently(incoming, to.folder)) {
    if (replaces) (void)move_patiently(aside, to.folder);  // if this fails too, the next start does it (recover)
    return fail("rename");
  }
  Replaced done;
  if (replaces) {
    // The player's folder that could not be brought across stays aside, whole, and the next start tries again.
    const bool own = !to.keeps.empty();
    if (own && is_real_folder(aside / to.keeps)) (void)move_patiently(aside / to.keeps, to.folder / to.keeps);
    if (!(own && is_there(aside / to.keeps)) && !remove_listed(to, aside)) done.aside = aside_name(to, n);
  }
  return done;
}

Taken take_away(const ReleaseFolder& r) {
  if (r.listed(r.folder).empty()) return Taken::NoList;
  int n = 1;
  while (n <= kAsides && is_there(beside(r, aside_name(r, n)))) ++n;
  if (n > kAsides) return Taken::InUse;
  const fs::path aside = beside(r, aside_name(r, n));
  if (!move_patiently(r.folder, aside)) return Taken::InUse;
  if (remove_listed(r, aside)) return Taken::Gone;
  (void)move_patiently(aside, r.folder);  // if this fails, the player finds it beside, under the name of a replaced one
  return Taken::OthersLeft;
}

}  // namespace en::launcher
