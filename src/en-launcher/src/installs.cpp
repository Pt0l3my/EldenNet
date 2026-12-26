// The copies of the game on this PC, and what starts them (installs.hpp).
#include "en/launcher/installs.hpp"

#include <algorithm>
#include <array>
#include <deque>
#include <system_error>
#include <utility>

namespace en::launcher {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kModEngine = "modengine2_launcher";
constexpr std::size_t kMaxStartFile = 64u << 10;
constexpr std::size_t kMaxEntries = 4096;  // of one folder

char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

std::string lowered(std::string_view s) {
  std::string out(s);
  std::transform(out.begin(), out.end(), out.begin(), lower);
  return out;
}

std::string name_of(const fs::path& p) { return path_to_utf8(p.filename()); }

// The game's executable in `folder`: at its place under an install folder, or in the folder itself.
std::optional<fs::path> game_at(const fs::path& folder, const GameSpec& spec) {
  std::error_code ec;
  fs::path inside = folder;
  for (const std::string& part : spec.subpath) inside /= path_from_utf8(part);
  if (fs::is_regular_file(inside, ec)) return inside;
  fs::path here = folder / path_from_utf8(spec.exe_name());
  if (fs::is_regular_file(here, ec)) return here;
  return std::nullopt;
}

// The folders right below `folder`, by name; links and junctions are none. What cannot be opened has none.
std::vector<fs::path> folders_in(const fs::path& folder) {
  std::vector<fs::path> out;
  std::error_code ec;
  fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
  for (std::size_t n = 0; !ec && it != fs::directory_iterator() && n < kMaxEntries; it.increment(ec), ++n) {
    std::error_code one;
    if (it->symlink_status(one).type() == fs::file_type::directory && !one) out.push_back(it->path());
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<fs::path> files_in(const fs::path& folder) {
  std::vector<fs::path> out;
  std::error_code ec;
  fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
  for (std::size_t n = 0; !ec && it != fs::directory_iterator() && n < kMaxEntries; it.increment(ec), ++n) {
    std::error_code one;
    if (it->is_regular_file(one) && !one) out.push_back(it->path());
  }
  std::sort(out.begin(), out.end());
  return out;
}

// Windows' own folders, and those by a mark of hiding in front of their name: no copy of a game lies there.
bool left_out(const fs::path& folder) {
  static constexpr std::array<std::string_view, 8> kNames{
      "windows",  "windows.old", "programdata", "recovery", "perflogs", "system volume information",
      "appdata", "msocache"};
  const std::string name = lowered(name_of(folder));
  if (name.empty() || name.front() == '$' || name.front() == '.') return true;
  return std::find(kNames.begin(), kNames.end(), name) != kNames.end();
}

// The words of a command line as a start file has it: apart by spaces, a quoted one whole.
std::vector<std::string> words(std::string_view line) {
  std::vector<std::string> out;
  std::string word;
  bool quoted = false, any = false;
  for (const char c : line) {
    if (c == '"') {
      quoted = !quoted;
      any = true;
    } else if (!quoted && (c == ' ' || c == '\t' || c == '\r')) {
      if (any) out.push_back(std::exchange(word, {}));
      any = false;
    } else {
      word.push_back(c);
      any = true;
    }
  }
  if (any) out.push_back(word);
  return out;
}

bool plain(std::string_view s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= 0x20 && c < 0x7F; });
}

// The last part of a path as a start file writes it, in either kind of stroke.
std::string last_part(std::string_view path) {
  const std::size_t at = path.find_last_of("/\\");
  return std::string(at == std::string_view::npos ? path : path.substr(at + 1));
}

}  // namespace

const char* to_string(FoundBy f) noexcept {
  switch (f) {
    case FoundBy::Beside: return "beside";
    case FoundBy::Remembered: return "remembered";
    case FoundBy::Steam: return "steam";
    case FoundBy::Library: return "library";
    case FoundBy::Search: return "search";
  }
  return "beside";
}

bool same_copy(const fs::path& a, const fs::path& b) {
  if (a == b) return true;
  std::error_code ec;
  const bool same = fs::equivalent(a, b, ec);
  return same && !ec;
}

void add_copy(std::vector<Copy>& to, Copy copy) {
  for (const Copy& have : to) {
    if (same_copy(have.exe, copy.exe)) return;
  }
  to.push_back(std::move(copy));
}

std::vector<Copy> copies_in_steam(const fs::path& steam_root, const GameSpec& spec) {
  std::vector<Copy> out;
  const SteamScan scan = find_in_steam(steam_root, spec);
  if (scan.exe) add_copy(out, Copy{*scan.exe, FoundBy::Steam});
  for (const fs::path& library : scan.libraries) {
    for (const fs::path& folder : folders_in(library / "steamapps" / "common")) {
      if (auto exe = game_at(folder, spec)) add_copy(out, Copy{std::move(*exe), FoundBy::Library});
    }
  }
  return out;
}

SearchDone search_copies(std::span<const fs::path> roots, const GameSpec& spec, unsigned depth, std::size_t max_folders,
                         const std::function<bool()>& go_on, const std::function<void(const fs::path&)>& found) {
  SearchDone done;
  std::deque<std::pair<fs::path, unsigned>> next;
  for (const fs::path& root : roots) next.emplace_back(root, 0u);
  while (!next.empty()) {
    if (done.folders >= max_folders || (go_on && !go_on())) return done;
    const auto [folder, level] = std::move(next.front());
    next.pop_front();
    ++done.folders;
    if (const auto exe = game_at(folder, spec)) {
      found(*exe);
      continue;  // nobody keeps one copy inside another
    }
    if (level >= depth) continue;
    for (fs::path& below : folders_in(folder)) {
      if (!left_out(below)) next.emplace_back(std::move(below), level + 1);
    }
  }
  done.whole = true;
  return done;
}

std::optional<ModEngineLine> mod_engine_line(std::string_view text) {
  while (!text.empty()) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    const std::vector<std::string> all = words(line);
    if (all.empty()) continue;
    const std::string first = lowered(all.front());
    if (first == "rem" || first == "@rem" || first.starts_with("::") || first.starts_with("#")) continue;
    const auto program = std::find_if(all.begin(), all.end(), [](const std::string& w) {
      return lowered(last_part(w)).starts_with(kModEngine);
    });
    if (program == all.end()) continue;
    ModEngineLine out;
    bool ours = true;
    for (auto w = program + 1; w != all.end(); ++w) {
      const std::size_t eq = w->starts_with("-") ? w->find('=') : std::string::npos;
      const std::string option = lowered(w->substr(0, eq));
      const bool target = option == "-t" || option == "--launch-target";
      const bool config = option == "-c" || option == "--config";
      if (!target && !config) continue;
      std::string value;
      if (eq != std::string::npos) {
        value = w->substr(eq + 1);
      } else if (w + 1 != all.end()) {
        value = *++w;
      }
      if (target) ours = lowered(value) == "er";
      if (config) out.config = value;
    }
    if (ours) return out;
  }
  return std::nullopt;
}

std::vector<Starter> find_starters(const fs::path& exe) {
  const fs::path game = exe.parent_path();
  std::vector<fs::path> folders{game};
  if (game.has_parent_path() && game.parent_path() != game) folders.push_back(game.parent_path());
  for (std::size_t i = 0, n = folders.size(); i < n; ++i) {
    for (fs::path& below : folders_in(folders[i])) {
      if (std::find(folders.begin(), folders.end(), below) == folders.end()) folders.push_back(std::move(below));
    }
  }
  std::vector<Starter> files, programs;
  for (const fs::path& folder : folders) {
    std::optional<fs::path> launcher;
    std::vector<fs::path> configs;
    for (const fs::path& file : files_in(folder)) {
      const std::string name = lowered(name_of(file));
      if (name.ends_with(".bat") || name.ends_with(".cmd")) {
        const auto text = read_text(file, kMaxStartFile);
        const auto line = text ? mod_engine_line(*text) : std::nullopt;
        if (!line) continue;
        const std::string config = last_part(line->config);
        files.push_back(Starter{file, {}, "ModEngine2", plain(config) ? config : name_of(file)});
      } else if (name == std::string(kModEngine) + ".exe") {
        launcher = file;
      } else if (name.starts_with("config") && name.ends_with(".toml") && name != "config_darksouls3.toml" &&
                 name != "config_armoredcore6.toml") {
        const auto text = read_text(file, kMaxStartFile);
        if (text && text->find("[modengine]") != std::string::npos) configs.push_back(file);
      }
    }
    if (!launcher) continue;
    for (const fs::path& config : configs) {
      programs.push_back(Starter{*launcher,
                                 {"-t", "er", "-p", path_to_utf8(exe), "-c", path_to_utf8(config)},
                                 "ModEngine2",
                                 name_of(config)});
    }
  }
  return files.empty() ? programs : files;
}

bool may_start(const fs::path& file, const GameSpec& spec) {
  const std::string name = lowered(name_of(file));
  if (!name.ends_with(".exe") && !name.ends_with(".bat") && !name.ends_with(".cmd")) return false;
  return name != "start_protected_game.exe" && name != lowered(spec.exe_name()) && name != "eldennet.exe" &&
         name != "eldennet-launcher.exe";
}

}  // namespace en::launcher
