// What the launcher and the dashboard's program (O232) both do before anything else: their folders, launcher.toml, and
// where the game is.
#include "win.hpp"  // windows.h first

#include <fstream>
#include <system_error>

#include "en/launcher/graceui_install.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher::win {

std::optional<Paths> find_paths(const std::optional<std::string>& appdata_option) {
  Paths p;
  wchar_t self[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  p.exe_dir = fs::path(self).parent_path();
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
  p.gal = p.exe_dir / L"gal";
  return p;
}

void write_text(const fs::path& file, const std::string& text) {
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  const fs::path tmp = file.wstring() + L".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << text;
  }
  fs::rename(tmp, file, ec);
}

LauncherConfig load_config(const Paths& p) {
  const auto text = read_text(p.config / "launcher.toml", 64u << 10);
  if (!text) return {};
  ConfigRead r = read_config(*text);
  for (const auto& problem : r.problems) say("config problem=\"%s\"", problem.c_str());
  return r.config;
}

void save_config(const Paths& p, const LauncherConfig& c) { write_text(p.config / "launcher.toml", config_text(c)); }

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

std::optional<fs::path> ask_for_game(const Paths& p, LauncherConfig& cfg, const GameSpec& game) {
  if (!ask(ErrorCode::E01, error_text(ErrorCode::E01))) return std::nullopt;
  auto exe = pick_game(game.exe_name());
  if (exe) {
    cfg.game = *exe;
    save_config(p, cfg);
  }
  return exe;
}

void put_graceui(const fs::path& carried, const fs::path& into) {
  const GraceInstall gi = install_graceui(carried, into);
  say("graceui step=%s from=%u.%u.%u to=%u.%u.%u aside=%d at=%s", to_string(gi.step), gi.from[0], gi.from[1],
      gi.from[2], gi.to[0], gi.to[1], gi.to[2], gi.aside.empty() ? 0 : 1, *gi.failed_at ? gi.failed_at : "none");
  if (changed(gi.step)) tell("GraceUI", graceui_install_text(gi));
}

}  // namespace en::launcher::win
