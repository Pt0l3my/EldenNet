// Where EldenNet lies (place.hpp).
#include "en/launcher/place.hpp"

#include <system_error>

namespace en::launcher {

std::filesystem::path home_of(const std::filesystem::path& exe_dir) {
  const std::filesystem::path below = exe_dir / kHomeName;
  std::error_code ec;
  return std::filesystem::is_regular_file(below / "eldennet.dll", ec) ? below : exe_dir;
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
