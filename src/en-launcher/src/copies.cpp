// What the window says of each copy of the game (copies.hpp).
#include "en/launcher/copies.hpp"

#include <algorithm>
#include <system_error>

#include "en/launcher/graceui.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/release_folder.hpp"

namespace en::launcher {
namespace {

namespace fs = std::filesystem;

HasEldenNet eldennet_in(const fs::path& dir, const fs::path& top, const std::string& version,
                        const VersionOf& version_of, std::string& has) {
  std::error_code ec;
  if (fs::equivalent(dir, top, ec) && !ec) return HasEldenNet::Own;
  const fs::path folder = dir / kHomeName;
  const fs::path program = dir / kProgramFile;
  if (is_there(folder) && !is_real_folder(folder)) return HasEldenNet::Stranger;
  if (is_there(program) && !version_of(program)) return HasEldenNet::Stranger;
  if (!is_there(folder) || !holds_others(folder, kHomeKeeps)) return HasEldenNet::None;
  const auto there = version_of(folder / "eldennet.dll");
  // Its own list without a version to tell: a damaged one, which Launch puts right.
  if (!there) return is_there(folder / kSumsFile) ? HasEldenNet::Older : HasEldenNet::Stranger;
  has = *there;
  const auto order = compare_versions(*there, version);
  if (!order) return HasEldenNet::Stranger;
  return *order > 0 ? HasEldenNet::Newer : *order < 0 ? HasEldenNet::Older : HasEldenNet::Same;
}

std::string starter_name(const Starter& s) { return s.name.empty() ? path_to_utf8(s.file.filename()) : s.name; }

}  // namespace

const char* to_string(HasEldenNet h) noexcept {
  switch (h) {
    case HasEldenNet::Own:
      return "own";
    case HasEldenNet::Same:
      return "same";
    case HasEldenNet::None:
      return "none";
    case HasEldenNet::Older:
      return "older";
    case HasEldenNet::Newer:
      return "newer";
    case HasEldenNet::Stranger:
      return "stranger";
  }
  return "none";
}

std::optional<CopyFacts::GraceBack> CopyFacts::grace_back() const {
  if (!grace_most) return std::nullopt;
  // Launch puts EldenNet's own there where that is the newer, and leaves a copy with a newer EldenNet to that one.
  std::optional<GraceVersion> now = grace;
  if (has != HasEldenNet::Newer && grace_ours && (!now || *now < *grace_ours)) now = grace_ours;
  if (!now || *now >= *grace_most) return std::nullopt;
  return GraceBack{*grace_most, *now};
}

bool has_eldennet(const fs::path& exe, const fs::path& top, const VersionOf& version_of) {
  std::string has;
  return eldennet_in(exe.parent_path(), top, "0.0.0", version_of, has) != HasEldenNet::None;
}

void take_starter(CopyFacts& f, Starter s) {
  const auto same = [&](const Starter& o) { return o.file == s.file && o.args == s.args; };
  const auto it = std::find_if(f.starters.begin(), f.starters.end(), same);
  if (it != f.starters.end() && static_cast<std::size_t>(it - f.starters.begin()) < kStartersShown) {
    f.chosen = static_cast<std::size_t>(it - f.starters.begin()) + 1;
    return;
  }
  if (it != f.starters.end()) f.starters.erase(it);
  f.starters.insert(f.starters.begin(), std::move(s));
  f.chosen = 1;
}

CopyFacts read_copy(const Copy& copy, const fs::path& top, const std::string& version, const fs::path& builds_toml,
                    const CopySetting* setting, const GameSpec& game, const VersionOf& version_of) {
  CopyFacts f;
  f.exe = copy.exe;
  f.by = copy.by;
  f.gate = gate_game(copy.exe, builds_toml);
  f.has = eldennet_in(copy.exe.parent_path(), top, version, version_of, f.version);
  f.starters = find_starters(copy.exe);
  f.mods = find_mods(copy, f.starters);
  const auto there = read_graceui_manifest(copy.exe.parent_path() / "GraceUI" / "graceui.toml");
  const auto ours = read_graceui_manifest(top / "GraceUI" / "graceui.toml");
  if (there) f.grace = there->version;
  if (ours) f.grace_ours = ours->version;
  f.grace_other = there && ours && another_build(*ours, *there);
  if (setting != nullptr) f.grace_most = setting->graceui;
  std::error_code ec;
  if (setting != nullptr && setting->starter && may_start(setting->starter->file, game) &&
      fs::is_regular_file(setting->starter->file, ec)) {
    take_starter(f, *setting->starter);
  }
  return f;
}

home::Card card_of(const CopyFacts& f) {
  home::Card c;
  const Starter* const with = f.chosen > 0 && f.chosen <= f.starters.size() ? &f.starters[f.chosen - 1] : nullptr;
  const fs::path dir = f.exe.parent_path();
  c.name = path_to_utf8((dir.filename() == fs::path("Game") ? dir.parent_path() : dir).filename());
  if (c.name.empty()) c.name = "Elden Ring";
  if (with != nullptr) {
    c.name += ", with " + starter_name(*with);
  } else if (f.by == FoundBy::Steam) {
    c.name += ", from Steam";
  }
  c.path = path_to_utf8(dir);
  for (const Mod m : f.mods.known) c.mods.emplace_back(name_of(m));
  c.mods.insert(c.mods.end(), f.mods.others.begin(), f.mods.others.end());
  if (f.grace) {
    const bool newer = f.grace_ours && *f.grace > *f.grace_ours;
    c.mods.push_back("GraceUI " + to_text(*f.grace) +
                     (f.grace_older() ? ", older" : newer ? ", newer" : f.grace_other ? ", another build" : ""));
  }
  if (const auto back = f.grace_back()) {
    c.hint = "GraceUI was " + to_text(back->was) + " here, now " + to_text(back->now) +
             ": if a mod doesn't show, unpack it again";
  }
  if (std::find(f.mods.known.begin(), f.mods.known.end(), Mod::SeamlessCoop) != f.mods.known.end()) {
    c.hint = "EldenNet stays off while Seamless Co-op runs";
  }
  const std::string along = coming_along(f.mods);
  if (along.empty()) {
    c.choices.push_back({"EldenNet alone", "None of your other mods"});
  } else {
    // The game takes these in from its own folder at every start, so "alone" would be untrue.
    const bool one = along.find(" and ") == std::string::npos;
    c.choices.push_back(
        {"The game and EldenNet", along + (one ? " comes along by itself" : " come along by themselves")});
  }
  for (std::size_t i = 0; i < std::min(f.starters.size(), kStartersShown); ++i) {
    const Starter& s = f.starters[i];
    const std::string shows = s.shows.empty() ? path_to_utf8(s.file.filename()) : s.shows;
    c.choices.push_back({starter_name(s) + " and EldenNet", shows + ", with all it loads"});
  }
  c.chosen = std::min(f.chosen, c.choices.size() - 1);

  const std::string game = f.gate.version.empty() ? "" : "Game " + f.gate.version + " \u00b7 ";
  const auto says = [&](home::Tone tone, std::string state, std::string detail) {
    c.tone = tone;
    c.state = std::move(state);
    c.detail = game + detail;
  };
  switch (f.has) {
    case HasEldenNet::Own:
    case HasEldenNet::Same:
      says(home::Tone::Good, "Ready", f.grace_older() ? "Launch updates GraceUI" : "EldenNet up to date");
      if (f.has == HasEldenNet::Same) c.act = home::Act::Remove;
      break;
    case HasEldenNet::None:
      // Launch starts the game with EldenNet, so there is nothing for it to do yet (the owner, 2026-12-26).
      says(home::Tone::Attention, "EldenNet isn't in this copy yet", "Install it first");
      c.act = home::Act::Install;
      c.can_start = false;
      break;
    case HasEldenNet::Older:
      says(home::Tone::Attention, f.version.empty() ? "EldenNet is damaged here" : "EldenNet is older here",
           f.version.empty() ? "Launch puts it right" : f.grace_older() ? "Launch updates both" : "Launch updates it");
      c.act = f.version.empty() ? home::Act::Repair : home::Act::Update;
      c.go = f.version.empty() ? "Repair and launch" : "Update and launch";
      break;
    case HasEldenNet::Newer:
      says(home::Tone::Good, "A newer EldenNet is in this copy", "Launch starts that one");
      break;
    case HasEldenNet::Stranger:
      says(home::Tone::Attention, "Something else is named EldenNet here", "move it away first");
      c.can_start = false;
      break;
  }
  if (f.gate.kind == GateOutcome::Kind::Unknown) {
    c.tone = home::Tone::Attention;
    c.state = "EldenNet doesn't know this version of the game yet";
  } else if (f.gate.kind == GateOutcome::Kind::Unreadable) {
    says(home::Tone::Attention, "The game's file can't be read", "check it in Steam");
    c.can_start = false;
    if (c.act != home::Act::Remove) c.act = home::Act::None;
  }
  return c;
}

std::size_t first_choice(const std::vector<CopyFacts>& copies, const LauncherConfig& cfg) {
  for (std::size_t i = 0; cfg.game && i < copies.size(); ++i) {
    if (same_copy(copies[i].exe, *cfg.game)) return i;
  }
  for (std::size_t i = 0; i < copies.size(); ++i) {
    if (copies[i].has == HasEldenNet::Own) return i;
  }
  return 0;
}

}  // namespace en::launcher
