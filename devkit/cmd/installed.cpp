#include "installed.hpp"

#include "ask_file.hpp"
#include "en/launcher/config.hpp"
#include "en/launcher/steam.hpp"
#include "say.hpp"

#ifdef _WIN32
#include <array>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <objbase.h>
#include <shlobj.h>
#endif

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostSettings = std::size_t{64} << 10;  // as the launcher reads them

#ifdef _WIN32

std::optional<fs::path> settings_folder() {
  PWSTR path = nullptr;
  std::optional<fs::path> out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)) && path != nullptr) {
    out = fs::path(path) / L"EldenNet" / L"config";
  }
  CoTaskMemFree(path);
  return out;
}

std::optional<fs::path> in_registry(HKEY root, const wchar_t* key, const wchar_t* value) {
  std::array<wchar_t, 1024> text{};
  DWORD size = sizeof(text);
  if (RegGetValueW(root, key, value, RRF_RT_REG_SZ, nullptr, text.data(), &size) != ERROR_SUCCESS) return std::nullopt;
  if (text[0] == L'\0') return std::nullopt;
  return fs::path(text.data());
}

// Where Steam says it is, as the launcher looks: the user's own value first.
std::optional<fs::path> steam_folder() {
  if (auto own = in_registry(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath")) return own;
  return in_registry(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
}

#else

std::optional<fs::path> settings_folder() { return std::nullopt; }
std::optional<fs::path> steam_folder() { return std::nullopt; }

#endif

}  // namespace

Installed find_installed(const std::optional<fs::path>& settings, const std::optional<fs::path>& steam) {
  Installed out;
  const launcher::GameSpec game = launcher::elden_ring();
  if (settings) {
    const auto text = launcher::read_text(*settings / "launcher.toml", kMostSettings);
    if (const auto remembered = text ? launcher::read_config(*text).config.game : std::nullopt) {
      out.exe = launcher::resolve_game_path(*remembered, game);
      out.remembered = out.exe.has_value();
      out.gone = !out.remembered;
    }
  }
  if (!out.exe && steam) {
    launcher::SteamScan scan = launcher::find_in_steam(*steam, game);
    out.libraries = scan.libraries.size();
    out.exe = std::move(scan.exe);
  }
  return out;
}

int find_executable(Given& given) {
  if (given.exe) return 0;
  if (!given.installed) {
    given.exe = asked(ask_executable(), "the game's executable");
    return given.exe ? 0 : 2;
  }
  Installed found = find_installed(settings_folder(), steam_folder());
  if (!found.exe) {
    complain("no installed game was found, so nothing was read: {}, and {} of Steam's libraries were searched",
             found.gone ? Word("the one EldenNet's launcher remembers is gone")
                        : Word("EldenNet's launcher remembers none"),
             found.libraries);
    return kNoGame;
  }
  say("the game is the one {}",
      found.remembered ? Word("that EldenNet's launcher remembers") : Word("in Steam's libraries"));
  given.exe = std::move(found.exe);
  return 0;
}

}  // namespace en::dk::cmd
