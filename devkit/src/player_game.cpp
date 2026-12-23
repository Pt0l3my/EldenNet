#include "en/dk/player_game.hpp"

#include <utility>

#include "en/dk/file.hpp"
#include "en/dk/oodle.hpp"
#include "en/gal/pe.hpp"

namespace en::dk {

std::size_t PlayerGame::usable() const noexcept {
  std::size_t out = 0;
  for (std::size_t i = 0; i < install.archives(); ++i) out += install.fault(i) ? 0 : 1;
  return out;
}

proto::Expected<PlayerGame, Fault> open_player_game(const std::filesystem::path& executable, const Limits& limits) {
  std::optional<std::array<std::uint32_t, 4>> version;
  {
    const auto exe = open_file(executable);
    if (!exe) return proto::Unexpected{exe.error()};
    const std::uint64_t size = (*exe)->size();
    if (size > kMaxExeBytes) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, size, kMaxExeBytes}};
    const auto image = gal::read_image(**exe, gal::ImageLayout::File);
    if (!image) return proto::Unexpected{Fault{FaultKind::Malformed, 0, 0, 0}};
    if (image->version) {
      auto& numbers = version.emplace();
      for (std::size_t i = 0; i < numbers.size(); ++i) numbers[i] = image->version->file_version[i];
    }
  }
  auto files = open_game(executable);
  if (!files) return proto::Unexpected{files.error()};
  auto install = open_install(std::move(*files), limits);
  if (!install) return proto::Unexpected{install.error()};
  auto oodle = load_oodle(executable.parent_path());
  PlayerGame out{std::move(*install), nullptr, std::nullopt, version};
  if (oodle) out.oodle = std::move(*oodle);
  else out.oodle_fault = oodle.error();
  return out;
}

}  // namespace en::dk
