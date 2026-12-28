#pragma once
// Every log in one `.7z`, to send to somebody (O258): by System › Logs' Pack all logs (src/eldennet/win/logpack.cpp)
// and, with the game closed, by the launcher's Logs page (proposal 0020 §9). Both take what goes in from here alone.
//
// - **What goes in** is chosen by name: `*.log` of the logs folder, `*.json` of the crash records (numbers and module
//   names; never a dump, which none of ours writes and O71 keeps on the PC) and GraceUI's own logs. No recording, no
//   memory, no setting, no key's file.
// - **A test build's steps** (O265) go with them: what the tester answered, their notes and the pictures they took, by
//   the launcher's own names in its folder for each start (`steps\<list>-<n>`), the newest starts and pictures first,
//   as many as leave room for the browser's most. The answer says how many pictures there are, and how many were too
//   many.
// - **A folder of the caller's** (a focused job's) goes in whole, its folders too, and single files beside it, less
//   what no archive of ours holds, by its name (kept_back, archive.hpp): a copy of a save, a dump, the keys' file.
// - **One archive stands in the logs folder**, the last: the one before it goes, and a part file that a closed program
//   left. One by a name or in a folder of the caller's is its owner's: it takes no other file's place (`-2`, `-3` and
//   so on behind its name), and no later pack removes it. Till it is whole it stands in the logs folder, or in
//   Windows' folder for such files where no logs folder is given; what a closed program left there goes with the next.
// - **A forget meanwhile** makes it come to nothing, in this program or another one: the calls' files in it hold what
//   was said. A log that stood there at the start and is gone at the end is the sign of one, and so is another file by
//   its name, unless the log was only full and put aside.
//
// Windows alone builds the functions here (win/pack.cpp); the archive's writer beside it is portable (archive.hpp).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/logs/archive.hpp"

namespace en::logs {

struct Places {  // folders; an empty one, or one that isn't there, brings nothing
  std::wstring logs;     // %APPDATA%\EldenNet\logs: the archive goes there too
  std::wstring crashes;
  std::wstring steps;
  std::wstring grace;    // GraceUI's own logs: Game\GraceUI\user
};

struct There {  // what a pack would take now
  std::size_t files = 0;
  std::uint64_t bytes = 0;
};
[[nodiscard]] There look(const Places& places);

struct Packed {
  bool ok = false;
  std::string file;          // the archive's name
  std::size_t files = 0;     // in it
  std::size_t unread = 0;    // there, and not to be opened
  std::size_t pictures = 0;  // of the files, a test's pictures (O265) and those of the caller's folder
  std::size_t left = 0;      // and those there was no room for
  std::size_t others = 0;    // the files of the caller's folder that Ask::takes didn't know
  std::uint64_t bytes = 0;   // the archive's
  std::uint64_t unpacked = 0;
  std::vector<std::uint8_t> data;  // the archive, where it was asked for in memory; empty: it stands in the folder
};

inline constexpr std::uint64_t kPicturesMost = std::uint64_t{44} << 20;  // in the browser's most, beside the logs

struct One {
  std::wstring path;
  std::string name;  // in the archive: UTF-8, `/` between folders
};

struct Ask {
  Places places;
  std::wstring whole;                // a folder that goes in whole
  std::string whole_as = "round";    // what it is called in the archive
  std::vector<std::string> without;  // the names of files that stay out of it, at any depth, in any case
  // Which of its files are the caller's own, by the path in it (`shots/step-1.jpg`): the others stay out and are
  // counted, for a tester may have put anything there. Not given: all of them.
  std::function<bool(std::string_view path)> takes;
  std::vector<One> files;            // and single files
  std::string label;      // the version that packs: in the archive's name, so that a report says which it is of
  std::wstring folder;    // one that is there, for the archive; empty: the logs folder
  std::string name;       // the archive's, without its `.7z`, as file_stem makes it; empty: one of ours, by the time
  std::optional<std::uint64_t> pictures_most = kPicturesMost;  // bytes; none: all of the last starts' and the folder's
  // So many bytes are made smaller at the most, which is what one stream may hold, with room for a log that grows
  // meanwhile. A file past them lies in the archive as it is.
  std::uint64_t packed_most = kLzmaMost - (std::uint64_t{64} << 20);
  std::size_t in_memory = 0;  // the most bytes to hand over in place of a file; one past them goes into the folder
  std::function<bool()> stop;  // asked now and then: true makes it come to nothing
  std::function<void(std::uint64_t done, std::uint64_t whole)> tell;  // how far it is, in the files' bytes
};
[[nodiscard]] Packed pack(const Ask& ask);

// For a forget: every archive in the logs folder, whole or in part, by whatever name, since each holds what was said.
void remove_archives(const std::wstring& logs);

}  // namespace en::logs
