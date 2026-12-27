// The player's other mods in a copy of the game (mods.hpp).
#include "en/launcher/mods.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <system_error>

#include "en/launcher/exe.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMost = 4096;  // entries of one folder

std::string lowered(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
  return s;
}

struct Names {
  std::vector<std::string> files;
  std::vector<std::string> folders;
  [[nodiscard]] bool file(std::string_view n) const { return std::find(files.begin(), files.end(), n) != files.end(); }
  [[nodiscard]] bool folder(std::string_view n) const {
    return std::find(folders.begin(), folders.end(), n) != folders.end();
  }
  [[nodiscard]] bool ends(std::string_view with) const {
    return std::any_of(files.begin(), files.end(), [&](const std::string& f) { return f.ends_with(with); });
  }
};

// In small letters, for Windows makes no difference. What cannot be opened has none.
Names names_in(const fs::path& folder) {
  Names out;
  std::error_code ec;
  fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
  for (std::size_t n = 0; !ec && it != fs::directory_iterator() && n < kMost; it.increment(ec), ++n) {
    std::error_code one;
    std::string name = lowered(path_to_utf8(it->path().filename()));
    (it->is_directory(one) && !one ? out.folders : out.files).push_back(std::move(name));
  }
  return out;
}

// The folder of `in` by this name in whatever letters it is written.
Names below(const fs::path& in, std::string_view name) {
  std::error_code ec;
  fs::directory_iterator it(in, fs::directory_options::skip_permission_denied, ec);
  for (std::size_t n = 0; !ec && it != fs::directory_iterator() && n < kMost; it.increment(ec), ++n) {
    if (lowered(path_to_utf8(it->path().filename())) == name) return names_in(it->path());
  }
  return {};
}

// Libraries of Windows' own names: the game takes the one in its folder in place of Windows', and mods come in so.
constexpr std::array<std::string_view, 8> kStandIns = {"dinput8.dll", "dxgi.dll",  "winhttp.dll",   "d3d12.dll",
                                                       "version.dll", "winmm.dll", "xinput1_4.dll", "dsound.dll"};

}  // namespace

const char* to_string(Mod m) noexcept {
  switch (m) {
    case Mod::Erss:
      return "erss";
    case Mod::ReShade:
      return "reshade";
    case Mod::ModEngine2:
      return "modengine2";
    case Mod::ModEngine3:
      return "modengine3";
    case Mod::ModLoader:
      return "eldenmodloader";
    case Mod::SeamlessCoop:
      return "seamlesscoop";
  }
  return "none";
}

const char* name_of(Mod m) noexcept {
  switch (m) {
    case Mod::Erss:
      return "ERSS";
    case Mod::ReShade:
      return "ReShade";
    case Mod::ModEngine2:
      return "ModEngine2";
    case Mod::ModEngine3:
      return "ModEngine3";
    case Mod::ModLoader:
      return "Elden Mod Loader";
    case Mod::SeamlessCoop:
      return "Seamless Co-op";
  }
  return "";
}

ModsFound find_mods(const Copy& copy, const std::vector<Starter>& starters) {
  ModsFound out;
  const fs::path game = copy.exe.parent_path();
  const Names here = names_in(game);
  const Names mods = here.folder("mods") ? below(game, "mods") : Names{};

  const bool erss =
      here.file("erss.dll") || here.file("erss-fg.dll") || mods.file("erss.dll") || mods.file("erss-fg.dll");
  const bool shades = here.file("reshade.ini") || here.folder("reshade-shaders");
  const bool reshade = here.file("reshade64.dll") || (shades && (here.file("dxgi.dll") || here.file("d3d12.dll")));
  const bool loader = here.file("dinput8.dll") && (here.file("mod_loader_config.ini") || mods.ends(".dll"));
  const bool engine2 =
      here.file("modengine2_launcher.exe") ||
      std::any_of(starters.begin(), starters.end(), [](const Starter& s) { return s.name == "ModEngine2"; });
  const bool coop =
      here.file("ersc_launcher.exe") || (here.folder("seamlesscoop") && below(game, "seamlesscoop").file("ersc.dll"));

  // A profile lies where the player put it: in the copy, beside it, or a folder further down. Its program being on this PC
  // says nothing of this copy, and is not asked for (the owner's copy without it wore its name, 2026-12-26).
  bool profile = here.ends(".me3");
  const fs::path above = game.parent_path();
  for (const fs::path& in : {game, above}) {
    if (profile || in.empty() || in == in.root_path()) continue;
    const Names there = names_in(in);
    profile = there.ends(".me3") || std::any_of(there.folders.begin(), there.folders.end(),
                                                [&](const std::string& f) { return below(in, f).ends(".me3"); });
  }

  const std::array<std::pair<Mod, bool>, 6> all = {{{Mod::Erss, erss},
                                                    {Mod::ReShade, reshade},
                                                    {Mod::ModEngine2, engine2},
                                                    {Mod::ModEngine3, profile},
                                                    {Mod::ModLoader, loader},
                                                    {Mod::SeamlessCoop, coop}}};
  for (const auto& [m, there] : all) {
    if (there) out.known.push_back(m);
  }
  for (const std::string_view name : kStandIns) {
    if (!here.file(name)) continue;
    const bool told = (name == "dinput8.dll" && (loader || erss)) || (name == "dxgi.dll" && (reshade || erss)) ||
                      (name == "d3d12.dll" && reshade);
    if (!told) out.others.emplace_back(name);
  }
  return out;
}

std::string coming_along(const ModsFound& m) {
  std::vector<std::string> names;
  for (const Mod k : m.known) {
    if (loads_itself(k)) names.emplace_back(name_of(k));
  }
  names.insert(names.end(), m.others.begin(), m.others.end());
  std::string out;
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (i > 0) out += i + 1 == names.size() ? " and " : ", ";
    out += names[i];
  }
  return out;
}

std::string to_log(const ModsFound& m) {
  std::string out;
  for (const Mod k : m.known) out += (out.empty() ? "" : ",") + std::string(to_string(k));
  for (const std::string& o : m.others) out += (out.empty() ? "" : ",") + o;
  return out.empty() ? "none" : out;
}

}  // namespace en::launcher
