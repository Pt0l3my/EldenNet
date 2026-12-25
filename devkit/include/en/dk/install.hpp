#pragma once
// The player's own install, read and never changed (proposal 0013 §3): its archives found by looking, their keys found
// in its own executable, and a file read by its path.
//
//   auto files = en::dk::open_game(folder / "game.exe");  // the archives lie beside the executable
//   auto game = en::dk::open_install(std::move(*files));
//   auto entry = game->find("/some/path.dcx");
//   auto bytes = game->read(*entry);
//
// The caller brings the path; the devkit carries no list of them, has no call that lists what an archive holds, and
// writes no file. It starts no thread, reads no clock and never retries. An Install may be used by several threads at
// once, but never by one of the game's: a look-up reads the disk, however short it is.
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "en/dk/archive.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/file.hpp"
#include "en/dk/keys.hpp"
#include "en/dk/limits.hpp"
#include "en/dk/rsa.hpp"
#include "en/dk/stop.hpp"
#include "en/gal/pe.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// The files an Install reads: on disk, or in memory for the tests.
struct ArchiveFiles {
  std::unique_ptr<gal::ByteSource> index;
  std::unique_ptr<gal::ByteSource> data;
  std::optional<Fault> fault;  // why one of them could not be opened; it is then none
};
struct InstallFiles {
  std::unique_ptr<gal::ByteSource> executable;
  std::vector<ArchiveFiles> archives;
};

// The executable and the archives beside it and one folder down (file.hpp). An archive that can't be opened stands in
// the list with its fault, so the numbers don't shift. The faults of open_file for the executable; NotFound when there
// is no archive.
[[nodiscard]] proto::Expected<InstallFiles, Fault> open_game(const std::filesystem::path& executable);

class Install {
 public:
  [[nodiscard]] std::size_t archives() const noexcept { return archives_.size(); }
  // Why an archive can't be used; none when it can. The others go on working. An expansion that is not installed has no
  // number here at all.
  [[nodiscard]] std::optional<Fault> fault(std::size_t archive) const noexcept;
  // An archive that can be used; nullptr for one that can't.
  [[nodiscard]] const Archive* archive(std::size_t archive) const noexcept;

  // Archive::keep_rows for each: for whoever looks up thousands of paths. Before a second thread uses the install.
  void keep_rows();

  // The first archive that holds the path. NotFound only when every archive was asked and none refused: else it is the
  // first refusal, as the file may lie there.
  [[nodiscard]] proto::Expected<Entry, Fault> find(std::string_view path, StopToken stop = {}) const;
  // Archive::read of the entry's archive.
  [[nodiscard]] proto::Expected<FileBytes, Fault> read(const Entry& entry, StopToken stop = {}) const;
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read_piece(const Entry& entry, std::uint64_t at,
                                                                          std::uint64_t bytes) const;

 private:
  friend proto::Expected<Install, Fault> open_install(InstallFiles files, const Limits& limits, StopToken stop);
  Install() = default;

  struct Slot {
    std::optional<Archive> archive;
    std::optional<Fault> fault;
  };
  InstallFiles files_;                             // what the archives read from
  std::vector<std::unique_ptr<PublicKey>> keys_;  // those that open an archive
  std::vector<Slot> archives_;
};

// Finds the archives' keys in the executable by the quick searches (keys.hpp) and pairs each with its archives, by the
// first and the last block of their indexes. Faults: those of find_keys. An archive that no key opens has NoKey.
[[nodiscard]] proto::Expected<Install, Fault> open_install(InstallFiles files, const Limits& limits = {},
                                                           StopToken stop = {});

}  // namespace en::dk
