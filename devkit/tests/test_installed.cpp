// --installed: the launcher's remembered game first, then Steam's libraries, on invented folders; nothing is written.
#include <doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>

#include "installed.hpp"

namespace cmd = en::dk::cmd;
namespace fs = std::filesystem;

namespace {

struct Pc {
  fs::path root = fs::temp_directory_path() / "en-dk-installed";
  fs::path settings = root / "settings", steam = root / "steam", second = root / "a second library";

  Pc() {
    fs::remove_all(root);
    fs::create_directories(root);
  }
  Pc(const Pc&) = delete;
  Pc& operator=(const Pc&) = delete;
  ~Pc() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }

  static void put(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
  }
  static std::string quoted(const fs::path& path) {
    std::string out;
    for (const char c : path.string()) out += c == '\\' ? std::string("\\\\") : std::string(1, c);
    return out;
  }
  // The game in a library of Steam's, and its executable's path.
  static fs::path install(const fs::path& library) {
    put(library / "steamapps" / "appmanifest_1245620.acf", "\"AppState\" { \"installdir\" \"Invented\" }");
    const fs::path exe = library / "steamapps" / "common" / "Invented" / "Game" / "eldenring.exe";
    put(exe, "a game");
    return exe;
  }
  void list_second() const {
    put(steam / "steamapps" / "libraryfolders.vdf",
        "\"libraryfolders\" { \"0\" { \"path\" \"" + quoted(steam) + "\" } \"1\" { \"path\" \"" + quoted(second) + "\" } }");
  }
  void remember(const fs::path& game) const {
    put(settings / "launcher.toml", "game = \"" + quoted(game) + "\"\n");
  }
  // Every file with what it holds and when it was written.
  [[nodiscard]] std::map<fs::path, std::pair<std::string, fs::file_time_type>> files() const {
    std::map<fs::path, std::pair<std::string, fs::file_time_type>> out;
    for (const auto& f : fs::recursive_directory_iterator(root)) {
      if (!f.is_regular_file()) continue;
      std::ifstream in(f.path(), std::ios::binary);
      out[f.path()] = {std::string(std::istreambuf_iterator<char>(in), {}), f.last_write_time()};
    }
    return out;
  }
};

bool same(const std::optional<fs::path>& a, const fs::path& b) { return a && fs::equivalent(*a, b); }

}  // namespace

TEST_CASE("the installed game: the launcher's before Steam's, and nothing is written") {
  const Pc pc;
  const fs::path in_steam = Pc::install(pc.second);
  pc.list_second();
  const fs::path own = pc.root / "elsewhere" / "Game" / "eldenring.exe";
  Pc::put(own, "another copy");

  // The launcher remembers none: Steam's, in the second library. Without its settings' folder too.
  for (const std::optional<fs::path>& settings : {std::optional<fs::path>(pc.settings), std::optional<fs::path>()}) {
    const cmd::Installed found = cmd::find_installed(settings, pc.steam);
    CHECK(same(found.exe, in_steam));
    CHECK_FALSE(found.remembered);
    CHECK_FALSE(found.gone);
    CHECK(found.libraries == 2);
  }

  // The one it remembers, by its file or by a folder above it, with Steam or without.
  for (const fs::path& way : {own, own.parent_path(), own.parent_path().parent_path()}) {
    pc.remember(way);
    const auto before = pc.files();
    for (const std::optional<fs::path>& steam : {std::optional<fs::path>(pc.steam), std::optional<fs::path>()}) {
      const cmd::Installed found = cmd::find_installed(pc.settings, steam);
      CHECK(same(found.exe, own));
      CHECK(found.remembered);
      CHECK_FALSE(found.gone);
      CHECK(found.libraries == 0);
    }
    CHECK(pc.files() == before);
  }

  // One that is gone: Steam's again, or none.
  pc.remember(pc.root / "gone" / "eldenring.exe");
  const auto before = pc.files();
  const cmd::Installed found = cmd::find_installed(pc.settings, pc.steam);
  CHECK(same(found.exe, in_steam));
  CHECK_FALSE(found.remembered);
  CHECK(found.gone);
  const cmd::Installed none = cmd::find_installed(pc.settings, std::nullopt);
  CHECK_FALSE(none.exe);
  CHECK(none.gone);
  CHECK(pc.files() == before);
}

TEST_CASE("the installed game: none, and settings that can't be read") {
  const Pc pc;
  CHECK_FALSE(cmd::find_installed(std::nullopt, std::nullopt).exe);
  cmd::Installed found = cmd::find_installed(pc.settings, pc.steam);
  CHECK_FALSE(found.exe);
  CHECK_FALSE(found.gone);
  CHECK(found.libraries == 1);
  CHECK(pc.files().empty());  // no launcher.toml was made

  const fs::path in_steam = Pc::install(pc.steam);
  for (const std::string& text : {std::string("game = \"half a"), std::string("game = 7\n"), std::string(70'000, '#')}) {
    Pc::put(pc.settings / "launcher.toml", text);
    found = cmd::find_installed(pc.settings, pc.steam);
    CHECK(same(found.exe, in_steam));
    CHECK_FALSE(found.remembered);
  }
  fs::remove(in_steam);  // the manifest is left, the game is not
  CHECK_FALSE(cmd::find_installed(pc.settings, pc.steam).exe);
}
