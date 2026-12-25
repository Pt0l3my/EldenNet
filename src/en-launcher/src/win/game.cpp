// What the launcher and the dashboard's program (O232) both do before anything else: their folders, launcher.toml, and
// where the game is.
#include "win.hpp"  // windows.h first

#include <sddl.h>

#include <fstream>
#include <system_error>

#include "en/launcher/graceui_install.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher::win {

namespace {

// The game EldenNet lies with: beside the program, or beside the folder it lies in (the dashboard's program).
// The game in this very folder: from the one above it, too, resolve_game_path finds it, in its folder Game.
std::optional<fs::path> game_in(const fs::path& folder, const GameSpec& game) {
  auto exe = resolve_game_path(folder, game);
  std::error_code ec;
  if (exe && !fs::equivalent(exe->parent_path(), folder, ec)) exe.reset();
  return exe;
}

std::optional<fs::path> game_beside(const Paths& p, const GameSpec& game) {
  if (auto exe = game_in(p.exe_dir, game)) return exe;
  return p.home == p.exe_dir ? game_in(p.exe_dir.parent_path(), game) : std::nullopt;
}

}  // namespace

std::optional<Paths> find_paths(const std::optional<std::string>& appdata_option,
                                const std::optional<std::string>& roaming_option) {
  Paths p;
  wchar_t self[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  p.exe_dir = fs::path(self).parent_path();
  p.home = home_of(p.exe_dir);
  const auto& option = appdata_option ? appdata_option : roaming_option;
  const auto appdata = option ? std::optional<fs::path>(fs::absolute(path_from_utf8(*option))) : appdata_folder();
  if (!appdata) return std::nullopt;
  p.appdata = *appdata;
  p.en = appdata_option ? p.appdata / L"EldenNet" : p.home / kUserName;
  if (!appdata_option) p.former = p.appdata / L"EldenNet";
  p.config = p.en / L"config";
  p.logs = (appdata_option ? p.en : p.home) / kLogsName;
  p.crashes = p.logs / kCrashesName;
  p.spikes = p.en / L"spikes";
  p.backups = p.en / L"save-backups";
  p.saves = p.appdata / L"EldenRing";
  p.gal = p.home / L"gal";
  return p;
}

bool in_its_place(const std::optional<std::string>& game, const std::optional<std::string>& steam,
                  const std::optional<std::string>& appdata) {
  return !game && !steam && !appdata;
}

namespace {

// The keys' file as eldennet.dll writes it (platform.cpp's write_private): this user's alone, whatever its folder allows.
bool keep_private(const fs::path& file) {
  std::error_code ec;
  if (!fs::exists(file, ec)) return true;
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  union {
    TOKEN_USER user;
    unsigned char bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
  } me{};
  DWORD need = 0;
  const BOOL got = GetTokenInformation(token, TokenUser, &me, sizeof me, &need);
  CloseHandle(token);
  LPWSTR sid = nullptr;
  if (!got || !ConvertSidToStringSidW(me.user.User.Sid, &sid)) return false;
  const std::wstring rule = std::wstring(L"D:P(A;;FA;;;") + sid + L")";
  LocalFree(sid);
  PSECURITY_DESCRIPTOR sd = nullptr;
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rule.c_str(), SDDL_REVISION_1, &sd, nullptr)) return false;
  const BOOL set =
      SetFileSecurityW(file.c_str(), DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd);
  LocalFree(sd);
  return set != FALSE;
}

}  // namespace

Ready make_ready(const Paths& p, const GameSpec& game, bool placed, bool game_runs) {
  Ready r;
  const auto stop = [&](ErrorCode e, const std::string& text) {
    tell_error(e, text);
    r.failed = e;
    return r;
  };
  if (placed && !game_beside(p, game)) {
    // Too high, or beside the game's folder: that one is named; else the one Steam has.
    auto exe = resolve_game_path(p.exe_dir, game);
    if (!exe) exe = resolve_game_path(p.exe_dir.parent_path(), game);
    if (const auto steam = steam_folder(); !exe && steam) exe = find_in_steam(*steam, game).exe;
    std::optional<std::string> folder;
    if (exe) folder = path_to_utf8(exe->parent_path());
    const bool one_up = game_in(p.exe_dir.parent_path(), game).has_value();
    r.lines.push_back("place game=0 one_up=" + std::to_string(one_up ? 1 : 0));
    return stop(ErrorCode::E15, error_text(ErrorCode::E15, one_up ? one_up_text() : wrong_place_text(folder)));
  }
  if (placed && !game_runs && worth_moving(p.former, p.en)) {
    if (ask(ErrorCode::E17, error_text(ErrorCode::E17))) {
      const MoveReport m = move_user_files(p.former, p.en);
      r.lines.push_back("move step=" + std::string(to_string(m.step)) + " files=" + std::to_string(m.files) +
                        " bytes=" + std::to_string(m.bytes) + " at=" + (*m.failed_at ? m.failed_at : "none"));
      if (m.step == MoveStep::NoRoom || m.step == MoveStep::Failed) {
        return stop(ErrorCode::E18, error_text(ErrorCode::E18, move_text(m)));
      }
      r.lines.push_back("move private=" + std::to_string(keep_private(p.config / "secrets.toml") ? 1 : 0));
      tell("EldenNet's files", move_text(m));
    } else {
      r.lines.emplace_back("move step=declined");
      // The player's answer holds: with settings in the new place it is not asked again.
      if (dialogs_on()) save_config(p, load_config(p));
    }
  }
  if (const std::size_t left = settle_logs(p.en, p.logs); left != 0) {
    r.lines.push_back("place logs_left=" + std::to_string(left));
  }
  if (!can_write_in(p.en) || !can_write_in(p.logs)) {
    r.lines.emplace_back("place writable=0");
    return stop(ErrorCode::E16, error_text(ErrorCode::E16));
  }
  return r;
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
