#include "en/dk/install.hpp"

#include <algorithm>
#include <utility>

namespace en::dk {
namespace {

// Why no key opened an archive: the fault of the key that came furthest. A key that isn't the archive's gives a first
// block that doesn't open or, once in about 185, one that doesn't begin as an index does; both are NoKey.
void keep(std::optional<Fault>& kept, Fault fault) noexcept {
  if (fault.kind == FaultKind::Malformed && fault.at == 0 && fault.value == 0) fault = {FaultKind::NoKey, 0, 0, 0};
  if (!kept || (kept->kind == FaultKind::NoKey && (fault.kind != FaultKind::NoKey || fault.at > kept->at))) kept = fault;
}

}  // namespace

proto::Expected<InstallFiles, Fault> open_game(const std::filesystem::path& executable) {
  InstallFiles files;
  auto exe = open_file(executable);
  if (!exe) return proto::Unexpected{exe.error()};
  files.executable = std::move(*exe);
  const FoundArchives found =
      find_archives(executable.has_parent_path() ? executable.parent_path() : std::filesystem::path("."));
  if (found.archives.empty()) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
  for (const ArchivePaths& paths : found.archives) {
    ArchiveFiles a;
    auto index = open_file(paths.index);
    auto data = open_file(paths.data);
    if (index && data) {
      a.index = std::move(*index);
      a.data = std::move(*data);
    } else {
      a.fault = index ? data.error() : index.error();
    }
    files.archives.push_back(std::move(a));
  }
  return files;
}

proto::Expected<Install, Fault> open_install(InstallFiles files, const Limits& limits, StopToken stop) {
  if (files.executable == nullptr) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
  auto found = find_keys(*files.executable, {}, stop);
  if (!found) return proto::Unexpected{found.error()};
  Install install;
  install.files_ = std::move(files);
  std::vector<std::unique_ptr<PublicKey>>& keys = install.keys_;  // each at a place of its own, which an archive keeps
  for (FoundKey& k : found->keys) keys.push_back(std::make_unique<PublicKey>(std::move(k.key)));
  std::vector<bool> used(keys.size(), false);
  for (const ArchiveFiles& a : install.files_.archives) {
    const auto number = static_cast<unsigned>(install.archives_.size());
    Install::Slot slot;
    if (a.fault || a.index == nullptr || a.data == nullptr) {
      slot.fault = a.fault.value_or(Fault{FaultKind::NotFound, 0, 0, 0});
      install.archives_.push_back(std::move(slot));
      continue;
    }
    const auto opens = [&](const PublicKey* key) {
      auto archive = Archive::open(number, *a.index, *a.data, key, limits);
      if (!archive) {
        keep(slot.fault, archive.error());
        return false;
      }
      slot.archive.emplace(std::move(*archive));
      slot.fault.reset();
      return true;
    };
    bool open = opens(nullptr);  // an index that was never encrypted
    for (std::size_t k = 0; k < keys.size() && !open; ++k) {
      if (stop.stop()) return proto::Unexpected{Fault{FaultKind::Stopped, number, 0, 0}};
      open = opens(keys[k].get());
      if (open) used[k] = true;
    }
    install.archives_.push_back(std::move(slot));
  }
  for (std::size_t k = keys.size(); k-- != 0;) {
    if (!used[k]) keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(k));
  }
  return install;
}

std::optional<Fault> Install::fault(std::size_t archive) const noexcept {
  if (archive >= archives_.size()) return Fault{FaultKind::NotFound, archive, 0, 0};
  return archives_[archive].fault;
}

const Archive* Install::archive(std::size_t archive) const noexcept {
  return archive < archives_.size() && archives_[archive].archive ? &*archives_[archive].archive : nullptr;
}

void Install::keep_rows() {
  for (Slot& slot : archives_) {
    if (slot.archive) slot.archive->keep_rows();
  }
}

proto::Expected<Entry, Fault> Install::find(std::string_view path, StopToken stop) const {
  const auto hash = hash_path(path);
  if (!hash) return proto::Unexpected{hash.error()};
  std::optional<Fault> refused;
  for (const Slot& slot : archives_) {
    if (!slot.archive) {
      if (!refused) refused = slot.fault;
      continue;
    }
    auto entry = slot.archive->find(*hash, stop);
    if (entry || entry.error().kind == FaultKind::Stopped) return entry;
    if (!refused && entry.error().kind != FaultKind::NotFound) refused = entry.error();
  }
  return proto::Unexpected{refused.value_or(Fault{FaultKind::NotFound, 0, 0, 0})};
}

proto::Expected<FileBytes, Fault> Install::read(const Entry& entry, StopToken stop) const {
  const Archive* const a = archive(entry.archive());
  if (a == nullptr) return proto::Unexpected{Fault{FaultKind::NotFound, entry.archive(), 0, 0}};
  return a->read(entry, stop);
}

proto::Expected<std::vector<std::byte>, Fault> Install::read_piece(const Entry& entry, std::uint64_t at,
                                                                   std::uint64_t bytes) const {
  const Archive* const a = archive(entry.archive());
  if (a == nullptr) return proto::Unexpected{Fault{FaultKind::NotFound, entry.archive(), 0, 0}};
  return a->read_piece(entry, at, bytes);
}

}  // namespace en::dk
