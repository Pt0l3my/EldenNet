#include "en/dk/game_files.hpp"

#include <utility>

namespace en::dk {

proto::Expected<std::vector<std::byte>, Fault> GameFiles::opened(std::vector<std::byte> bytes) const {
  if (!looks_packed(bytes)) return bytes;
  if (oodle_ == nullptr) return proto::Unexpected{Fault{FaultKind::NoOodle, 0, 0, 0}};
  return unpack(bytes, *oodle_, limits_);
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

}  // namespace en::dk
