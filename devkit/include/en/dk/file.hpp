#pragma once
// The game's files on disk, read at a position (proposal 0013 §3). A file is opened for reading alone and shared for
// reading, writing and deleting, so the reader never stands in the way of the game, Steam or a tool.
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/gal/pe.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// A file on disk. Several threads may read from it at once. Faults: NotFound; Busy, when another program holds it for
// itself; Io, with the system's error number.
[[nodiscard]] proto::Expected<std::unique_ptr<gal::ByteSource>, Fault> open_file(const std::filesystem::path& file);

// An archive's two files, found by looking: each .bhd with a .bdt of the same name beside it.
struct ArchivePaths {
  std::filesystem::path index;
  std::filesystem::path data;
  unsigned depth = 0;  // 0 in the folder itself, 1 one folder down
};

struct FoundArchives {
  std::vector<ArchivePaths> archives;  // by depth, then by path in small letters: an archive's number is its place here
  std::uint32_t alone = 0;             // .bhd files with no .bdt
};

inline constexpr std::size_t kMaxArchives = 64;  // later ones are left out

// Looks in the folder and one folder down, so no list of the game's files is carried.
[[nodiscard]] FoundArchives find_archives(const std::filesystem::path& folder);

// Whether a mod folder that the player named holds a file at the path that was read from the install (WHY§1165). The
// devkit looks only where it is told to: it never seeks out a mod loader's files or profile (O47).
enum class ModState : std::uint8_t {
  NotChecked,   // no folder was named, or the path is none a folder could hold
  AsInstalled,  // folders were named, and none holds this path
  Replaced,     // one does, so the game may run other data than was read
};
[[nodiscard]] ModState mod_state(std::span<const std::filesystem::path> folders, std::string_view path);

}  // namespace en::dk
