#include "game_files.hpp"

#include <cstdio>
#include <utility>

#include "en/dk/file.hpp"
#include "en/dk/oodle.hpp"
#include "en/gal/pe.hpp"
#include "say.hpp"
#include "shared.hpp"

namespace en::dk::cmd {

proto::Expected<std::vector<std::byte>, Fault> GameFiles::opened(std::vector<std::byte> bytes) const {
  if (!looks_packed(bytes)) return bytes;
  if (oodle_ == nullptr) return proto::Unexpected{Fault{FaultKind::NoOodle, 0, 0, 0}};
  return unpack(bytes, *oodle_);
}

proto::Expected<std::vector<std::byte>, Fault> GameFiles::read(std::string_view path) const {
  const auto entry = game_->find(path);
  if (!entry) return proto::Unexpected{entry.error()};
  auto file = game_->read(*entry);
  if (!file) return proto::Unexpected{file.error()};
  return opened(std::move(file->bytes));
}

proto::Expected<std::vector<std::byte>, Fault> GameFiles::read_inner(const Entry& entry, std::uint64_t at,
                                                                     std::uint64_t bytes) const {
  auto piece = game_->read_piece(entry, at, bytes);
  if (!piece) return proto::Unexpected{piece.error()};
  if (piece->size() != bytes) return proto::Unexpected{Fault{FaultKind::Malformed, at, piece->size(), bytes}};
  return opened(std::move(*piece));
}

int open_the_game(const std::filesystem::path& executable, OpenGame& out) {
  const auto refused = [](const Fault& fault) {
    complain_of("the game's files can't be read", fault);
    return fault.kind == FaultKind::NotFound ? 4 : 3;
  };
  {
    const auto exe = open_file(executable);
    if (!exe) return refused(exe.error());
    const auto image = gal::read_image(**exe, gal::ImageLayout::File);
    if (!image || (*exe)->size() > kMaxExeBytes) {
      complain("the file chosen is not a 64-bit Windows program");
      return 3;
    }
    out.file_bytes = (*exe)->size();
    if (image->version) {
      out.has_version = true;
      out.file_version = image->version->file_version;
    }
  }
  auto files = open_game(executable);
  if (!files) return refused(files.error());
  auto game = open_install(std::move(*files));
  if (!game) return refused(game.error());
  out.install.emplace(std::move(*game));
  for (std::size_t i = 0; i < out.install->archives(); ++i) out.usable += out.install->fault(i) ? 0 : 1;
  auto oodle = load_oodle(executable.has_parent_path() ? executable.parent_path() : std::filesystem::path("."));
  if (oodle) {
    out.oodle = std::move(*oodle);
  } else {
    out.oodle_fault = oodle.error();
  }
  say("{} of {} archives can be read; the game's Oodle library is {}", out.usable,
      out.install->archives(), out.oodle ? Word("loaded") : Word("not loaded"));
  return 0;
}

}  // namespace en::dk::cmd
