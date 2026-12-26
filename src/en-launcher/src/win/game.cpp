// What the launcher and the dashboard's program (O232) both do before anything else: their folders, launcher.toml, and
// where the game is.
#include "win.hpp"  // windows.h first

#include <fstream>
#include <system_error>

#include "en/launcher/graceui_install.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher::win {

namespace {

// The game in this very folder: from the one above it, too, resolve_game_path finds it, in its folder Game.
std::optional<fs::path> game_in(const fs::path& folder, const GameSpec& game) {
  auto exe = resolve_game_path(folder, game);
  std::error_code ec;
  if (exe && !fs::equivalent(exe->parent_path(), folder, ec)) exe.reset();
  return exe;
}

// The game EldenNet lies with: beside the program, or beside the folder it lies in (the dashboard's program).
std::optional<fs::path> game_beside(const Paths& p, const GameSpec& game) {
  if (auto exe = game_in(p.exe_dir, game)) return exe;
  return p.home == p.exe_dir ? game_in(p.exe_dir.parent_path(), game) : std::nullopt;
}

// What the file holds is asked to be on the disk: Windows holds it back for some seconds, so a PC that loses its power
// just after a rename may have the new file with nothing in it, and the one before it is gone. A disk that can't be
// asked keeps the file as it always did.
void put_on_disk(const fs::path& file) {
  const HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return;
  (void)FlushFileBuffers(f);
  CloseHandle(f);
}

}  // namespace

std::optional<Paths> find_paths(const std::optional<std::string>& appdata_option) {
  Paths p;
  wchar_t self[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  p.exe_dir = fs::path(self).parent_path();
  p.home = home_of(p.exe_dir);
  const auto appdata =
      appdata_option ? std::optional<fs::path>(fs::absolute(path_from_utf8(*appdata_option))) : appdata_folder();
  if (!appdata) return std::nullopt;
  p.appdata = *appdata;
  p.en = p.appdata / L"EldenNet";
  p.config = p.en / L"config";
  p.logs = p.en / L"logs";
  p.crashes = p.en / L"crashes";
  p.spikes = p.en / L"spikes";
  p.backups = p.en / L"save-backups";
  p.saves = p.appdata / L"EldenRing";
  p.gal = p.home / L"gal";
  return p;
}

bool in_its_place(const Paths& p, const GameSpec& game) {
  if (game_beside(p, game)) return true;
  // Too high, or beside the game's folder: that one is named; else the one Steam has.
  auto exe = resolve_game_path(p.exe_dir, game);
  if (!exe) exe = resolve_game_path(p.exe_dir.parent_path(), game);
  if (const auto steam = steam_folder(); !exe && steam) exe = find_in_steam(*steam, game).exe;
  std::optional<std::string> folder;
  if (exe) folder = path_to_utf8(exe->parent_path());
  const bool one_up = game_in(p.exe_dir.parent_path(), game).has_value();
  say("place game=0 one_up=%d", one_up ? 1 : 0);
  tell_error(ErrorCode::E15, error_text(ErrorCode::E15, one_up ? one_up_text() : wrong_place_text(folder)));
  return false;
}

bool write_text(const fs::path& file, const std::string& text) {
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  const fs::path tmp = file.wstring() + L".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    if (!out) return false;
  }
  put_on_disk(tmp);
  fs::rename(tmp, file, ec);
  return !ec;
}

LauncherConfig load_config(const Paths& p) {
  ConfigRead r = read_config_file(p.config / "launcher.toml");
  for (int i = 0; i < 5 && r.config.file == ConfigFile::Shut; ++i) {  // an editor or a scanner that has it for a moment
    Sleep(50);
    r = read_config_file(p.config / "launcher.toml");
  }
  for (const auto& problem : r.problems) say("config problem=\"%s\"", problem.c_str());
  return r.config;
}

bool save_config(const Paths& p, LauncherConfig& c) {
  const fs::path file = p.config / "launcher.toml";
  const ConfigFile was = c.file;
  const bool kept = may_write_config(file, c) && write_text(file, config_text(c));
  if (kept) c.file = ConfigFile::Good;
  if (was != ConfigFile::Good) say("config refused=%d kept=%d", was == ConfigFile::Refused ? 1 : 0, kept ? 1 : 0);
  return kept;
}

std::string game_exe_name(const std::optional<std::string>& game_option, const LauncherConfig& cfg,
                          const GameSpec& game) {
  if (game_option) {
    if (const auto p = resolve_game_path(path_from_utf8(*game_option), game)) return narrow(p->filename().wstring());
  }
  if (cfg.game) {
    if (const auto p = resolve_game_path(*cfg.game, game)) return narrow(p->filename().wstring());
  }
  return game.exe_name();
}

Found find_game(const GameAsk& ask, const Paths& p, LauncherConfig& cfg, const GameSpec& game, bool remember) {
  Found f;
  if (ask.game) {
    f.how = "game_option";
    if (const auto exe = resolve_game_path(path_from_utf8(*ask.game), game)) {
      f.exe = fs::absolute(*exe);
      if (remember && cfg.game != f.exe) {
        cfg.game = f.exe;
        save_config(p, cfg);
      }
    }
    return f;
  }
  if (auto exe = game_beside(p, game)) {
    f.how = "beside";
    f.exe = std::move(exe);
    return f;
  }
  if (cfg.game) {
    f.how = "remembered";
    if (const auto exe = resolve_game_path(*cfg.game, game)) {
      f.exe = *exe;
      return f;
    }
  }
  const auto steam = ask.steam ? std::optional<fs::path>(path_from_utf8(*ask.steam)) : steam_folder();
  if (steam) {
    f.how = "steam";
    const SteamScan scan = find_in_steam(*steam, game);
    f.libraries = scan.libraries.size();
    f.manifests = scan.manifests;
    for (const auto& note : scan.notes) say("discovery note=\"%s\"", note.c_str());
    f.exe = scan.exe;
  }
  return f;
}

std::vector<Copy> known_copies(const std::optional<std::string>& steam, const Paths& p, const LauncherConfig& cfg,
                               const GameSpec& game) {
  std::vector<Copy> out;
  if (const auto root = steam ? std::optional<fs::path>(path_from_utf8(*steam)) : steam_folder()) {
    out = copies_in_steam(*root, game);
  }
  if (auto exe = game_beside(p, game)) add_copy(out, Copy{std::move(*exe), FoundBy::Beside});
  const auto remembered = [&](const fs::path& at) {
    if (const auto exe = resolve_game_path(at, game)) add_copy(out, Copy{*exe, FoundBy::Remembered});
  };
  if (cfg.game) remembered(*cfg.game);
  for (const CopySetting& c : cfg.copies) remembered(c.exe);
  return out;
}

std::optional<fs::path> ask_for_game(const Paths& p, LauncherConfig& cfg, const GameSpec& game) {
  if (!ask(ErrorCode::E01, error_text(ErrorCode::E01))) return std::nullopt;
  auto exe = pick_game(game.exe_name());
  if (exe) {
    cfg.game = *exe;
    save_config(p, cfg);
  }
  return exe;
}

void put_graceui(const fs::path& carried, const fs::path& into, bool tells) {
  const GraceInstall gi = install_graceui(carried, into);
  say("graceui step=%s from=%u.%u.%u to=%u.%u.%u aside=%d at=%s", to_string(gi.step), gi.from[0], gi.from[1],
      gi.from[2], gi.to[0], gi.to[1], gi.to[2], gi.aside.empty() ? 0 : 1, *gi.failed_at ? gi.failed_at : "none");
  if (tells && changed(gi.step)) tell("GraceUI", graceui_install_text(gi));
}

}  // namespace en::launcher::win
