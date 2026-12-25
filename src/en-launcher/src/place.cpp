// Where EldenNet lies, and the one move of the player's files into the game's folder (place.hpp).
#include "en/launcher/place.hpp"

#include <chrono>
#include <fstream>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "en/launcher/blake3.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

struct Listed {
  fs::path name;  // relative to the folder listed
  std::uint64_t bytes = 0;
};

bool there(const fs::path& p) {
  std::error_code ec;
  const fs::file_type t = fs::symlink_status(p, ec).type();
  return t != fs::file_type::not_found && t != fs::file_type::none;
}

// Every file below `dir`, by its name relative to it; nothing when a folder of it cannot be read.
std::optional<std::vector<Listed>> list_files(const fs::path& dir) {
  std::vector<Listed> out;
  std::error_code ec;
  fs::recursive_directory_iterator it(dir, ec);
  for (const fs::recursive_directory_iterator end; !ec && it != end; it.increment(ec)) {
    std::error_code file_ec;
    if (!it->is_regular_file(file_ec)) continue;
    const std::uint64_t bytes = it->file_size(file_ec);
    if (file_ec) return std::nullopt;
    out.push_back(Listed{it->path().lexically_relative(dir), bytes});
  }
  if (ec) return std::nullopt;
  return out;
}

bool holds_a_file(const fs::path& dir) {
  std::error_code ec;
  fs::recursive_directory_iterator it(dir, ec);
  for (const fs::recursive_directory_iterator end; !ec && it != end; it.increment(ec)) {
    std::error_code file_ec;
    if (it->is_regular_file(file_ec)) return true;
  }
  return false;
}

bool same_file(const fs::path& a, const fs::path& b) {
  const auto one = digest_file(a), other = digest_file(b);
  return one && other && one->size == other->size && one->blake3 == other->blake3;
}

// A folder just written may be held for a moment by whatever looks at new files: tried for a second.
bool renamed(const fs::path& from, const fs::path& to) {
  for (int i = 0; i < 10; ++i) {
    std::error_code ec;
    fs::rename(from, to, ec);
    if (!ec) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

}  // namespace

fs::path home_of(const fs::path& exe_dir) {
  const fs::path below = exe_dir / kHomeName;
  std::error_code ec;
  return fs::is_regular_file(below / "eldennet.dll", ec) ? below : exe_dir;
}

bool can_write_in(const fs::path& dir) {
  std::error_code ec;
  fs::create_directories(dir, ec);
  const fs::path file = dir / "write-check.tmp";
  {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << "EldenNet";
    out.flush();
    if (!out) return false;
  }
  fs::remove(file, ec);
  return true;
}

bool worth_moving(const fs::path& old, const fs::path& user) {
  return holds_a_file(old) && !holds_a_file(user / "config") && !holds_a_file(user / "saves");
}

const char* to_string(MoveStep s) noexcept {
  switch (s) {
    case MoveStep::Moved: return "moved";
    case MoveStep::OldLeft: return "old_left";
    case MoveStep::NoRoom: return "no_room";
    case MoveStep::Failed: return "failed";
  }
  return "failed";
}

MoveReport move_user_files(const fs::path& old, const fs::path& user) {
  MoveReport r;
  std::error_code ec;
  const fs::path incoming = user.parent_path() / kIncomingName;
  const auto fail = [&](const char* at) {
    std::error_code gone;
    fs::remove_all(incoming, gone);
    r.step = MoveStep::Failed;
    r.failed_at = at;
    return r;
  };
  fs::remove_all(incoming, ec);  // a move cut short: its copy, never the originals
  const auto files = list_files(old);
  if (!files) return fail("list");
  for (const Listed& f : *files) r.bytes += f.bytes;
  fs::create_directories(incoming, ec);
  if (ec) return fail("copy");
  const fs::space_info room = fs::space(incoming, ec);
  constexpr std::uint64_t kSpare = std::uint64_t{64} << 20;
  if (!ec && room.available < r.bytes + kSpare) {
    fs::remove_all(incoming, ec);
    r.step = MoveStep::NoRoom;
    return r;
  }
  for (const Listed& f : *files) {
    const fs::path to = incoming / f.name;
    fs::create_directories(to.parent_path(), ec);
    if (ec || !fs::copy_file(old / f.name, to, fs::copy_options::none, ec) || ec) return fail("copy");
    if (!same_file(old / f.name, to)) return fail("check");
    ++r.files;
  }
  if (there(user)) {
    // Only what a refused start left: it stays, under a name of its own where the moved files hold the same one.
    const auto left = list_files(user);
    if (!left) return fail("place");
    for (const Listed& f : *left) {
      fs::path to = incoming / f.name;
      if (there(to)) to += ".new-place";
      fs::create_directories(to.parent_path(), ec);
      if (ec || !fs::copy_file(user / f.name, to, fs::copy_options::overwrite_existing, ec) || ec) return fail("place");
    }
    fs::remove_all(user, ec);
    if (there(user)) return fail("place");
  }
  if (!renamed(incoming, user)) return fail("place");
  fs::remove_all(old, ec);
  r.step = there(old) ? MoveStep::OldLeft : MoveStep::Moved;
  return r;
}

std::size_t settle_logs(const fs::path& user, const fs::path& logs) {
  std::size_t left = 0;
  std::error_code ec;
  for (const auto& [from, to] :
       {std::pair(user / kLogsName, logs), std::pair(user / kCrashesName, logs / kCrashesName)}) {
    if (!there(from)) continue;
    const auto files = list_files(from);
    if (!files) {
      ++left;
      continue;
    }
    std::size_t stay = 0;
    for (const Listed& f : *files) {
      fs::path at = to / f.name;
      if (there(at)) at.replace_filename(at.stem().native() + fs::path(".former").native() + at.extension().native());
      fs::create_directories(at.parent_path(), ec);
      if (there(at) || !renamed(from / f.name, at)) ++stay;
    }
    if (stay == 0) fs::remove_all(from, ec);
    left += stay;
  }
  return left;
}

namespace {
bool g_package = false;  // set once, before anything is told

std::string named_in(const char* folder, std::string_view name) {
  const std::string below = name.empty() ? std::string(folder) : std::string(folder) + "\\" + std::string(name);
  return g_package ? below + " in this package's folder" : "Game\\EldenNet\\" + below;
}
}

void lies_in_a_package(bool yes) noexcept { g_package = yes; }

std::string in_user(std::string_view name) { return named_in(kUserName, name); }
std::string in_logs(std::string_view name) { return named_in(kLogsName, name); }

std::string move_question() {
  return "EldenNet now lives in the game's own folder, and your settings, memories and logs with it, in "
         "Game\\EldenNet. The files of the version before are still in %APPDATA%\\EldenNet. Move them? Each is "
         "copied and checked first, and the old folder is removed only when all of them are in the new place. If you "
         "close this, EldenNet starts afresh, and the old files stay where they are.";
}

std::string move_action() { return "Move my files"; }

std::string move_text(const MoveReport& r) {
  switch (r.step) {
    case MoveStep::Moved:
      return "Your settings and memories are now in Game\\EldenNet\\user, and your logs in "
             "Game\\EldenNet\\logs.";
    case MoveStep::OldLeft:
      return "Your settings and memories are now in Game\\EldenNet\\user, and your logs in Game\\EldenNet\\logs. "
             "Something in the old folder could not be removed: you can delete %APPDATA%\\EldenNet yourself.";
    case MoveStep::NoRoom:
      return "There is too little room on the game's drive for your settings, memories and logs. Nothing was changed. "
             "Free some room, then start EldenNet again.";
    case MoveStep::Failed:
      return "Your files could not be moved, and nothing was changed: they are still in %APPDATA%\\EldenNet. Close "
             "whatever has one of them open, then start EldenNet again.";
  }
  return {};
}

std::string wrong_place_text(const std::optional<std::string>& game_folder) {
  return "EldenNet.exe belongs beside eldenring.exe, with the folders EldenNet and GraceUI. Unpack the download into the "
         "game's folder" +
         (game_folder ? " (" + *game_folder + ")" : std::string(", the one named Game that holds eldenring.exe")) +
         ", then start EldenNet.exe there.";
}

std::string one_up_text() {
  return "EldenNet.exe is one folder too deep. Move EldenNet.exe and the folders EldenNet and GraceUI up into the folder "
         "that holds eldenring.exe, then start EldenNet.exe there.";
}

}  // namespace en::launcher
