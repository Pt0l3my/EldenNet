#pragma once
// Every log in one `.7z`, to send to somebody (O258): by System › Logs' Pack all logs (src/eldennet/win/logpack.cpp)
// and, with the game closed, by the launcher's Logs page (proposal 0020 §9). Both take what goes in from here alone.
//
// - **What goes in** is chosen by name: `*.log` of the logs folder, `*.json` of the crash records (numbers and module
//   names; never a dump, which none of ours writes and O71 keeps on the PC) and GraceUI's own logs. No recording, no
//   memory, no setting, no key's file.
// - **A test build's steps** (O265) go with them: what the tester answered, their notes and the pictures they took, by
//   the launcher's own folder for each start (`steps\<list>-<n>`), the newest starts and pictures first, as many as
//   leave room for the browser's most. The answer says how many pictures there are, and how many were too many.
// - **One archive stands in the folder**, the last: the one before it goes, and a part file that a closed program left.
// - **A forget meanwhile** makes it come to nothing, in this program or another one: the calls' files in it hold what
//   was said. A log that stood there at the start and is gone at the end is the sign of one, and so is another file by
//   its name, unless the log was only full and put aside.
//
// Windows alone builds the functions here (win/pack.cpp); the archive's writer beside it is portable (archive.hpp).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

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
  std::size_t pictures = 0;  // of the files, a test's pictures (O265)
  std::size_t left = 0;      // and those there was no room for
  std::uint64_t bytes = 0;   // the archive's
  std::uint64_t unpacked = 0;
  std::vector<std::uint8_t> data;  // the archive, where it was asked for in memory; empty: it stands in the folder
};

struct Ask {
  Places places;
  std::string label;      // the version that packs: in the archive's name, so that a report says which it is of
  std::size_t in_memory = 0;  // the most bytes to hand over in place of a file; one past them goes into the folder
  std::function<bool()> stop;  // asked now and then: true makes it come to nothing
  std::function<void(std::uint64_t done, std::uint64_t whole)> tell;  // how far it is, in the files' bytes
};
[[nodiscard]] Packed pack(const Ask& ask);

// The archives in the logs folder, whole or in part.
void remove_archives(const std::wstring& logs);

}  // namespace en::logs
