// The copies of the game on a PC and what starts them (O271): invented folders, games and start files.
#include "en/launcher/installs.hpp"

#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "support.hpp"

using namespace en::launcher;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;
namespace fs = std::filesystem;

namespace {

const GameSpec kSpec{4242420, {"Bin", "fake_game.exe"}};

void make_copy(const fs::path& install) { write_file(install / "Bin" / "fake_game.exe", "MZ"); }

// A path as Steam writes it into its file: each backslash twice.
std::string in_vdf(const fs::path& p) {
  std::string out;
  for (const char c : path_to_utf8(p)) out += c == '\\' ? std::string("\\\\") : std::string(1, c);
  return out;
}

std::vector<fs::path> exes(const std::vector<Copy>& copies) {
  std::vector<fs::path> out;
  for (const Copy& c : copies) out.push_back(c.exe);
  return out;
}

}  // namespace

TEST_CASE("Copies in Steam's libraries: Steam's own first, then every other folder that holds the game") {
  TempDir t;
  const fs::path steam = t.path() / "steam", lib = t.path() / "lib";
  write_file(steam / "steamapps" / "libraryfolders.vdf",
             "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + in_vdf(steam) +
                 "\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + in_vdf(lib) + "\"\n\t}\n}\n");
  write_file(lib / "steamapps" / "appmanifest_4242420.acf",
             "\"AppState\"\n{\n\t\"appid\"\t\t\"4242420\"\n\t\"installdir\"\t\t\"Invented Game\"\n}\n");
  const fs::path common = lib / "steamapps" / "common";
  make_copy(common / "Invented Game");
  make_copy(common / "An older copy");
  make_copy(steam / "steamapps" / "common" / "Third");
  write_file(common / "Another game" / "Bin" / "other.exe", "MZ");
  const auto found = copies_in_steam(steam, kSpec);
  REQUIRE(found.size() == 3);
  CHECK(found[0].exe == common / "Invented Game" / "Bin" / "fake_game.exe");
  CHECK(found[0].by == FoundBy::Steam);
  CHECK(std::all_of(found.begin() + 1, found.end(), [](const Copy& c) { return c.by == FoundBy::Library; }));
  const auto all = exes(found);
  CHECK(std::count(all.begin(), all.end(), common / "An older copy" / "Bin" / "fake_game.exe") == 1);
  CHECK(std::count(all.begin(), all.end(), steam / "steamapps" / "common" / "Third" / "Bin" / "fake_game.exe") == 1);
  // No Steam there: no copies, and no fault.
  CHECK(copies_in_steam(t.path() / "nowhere", kSpec).empty());
}

TEST_CASE("One list of copies: the first way that found a copy stays, and one folder in two spellings is one copy") {
  TempDir t;
  make_copy(t.path() / "a");
  const fs::path exe = t.path() / "a" / "Bin" / "fake_game.exe";
  std::vector<Copy> list;
  add_copy(list, Copy{exe, FoundBy::Beside});
  add_copy(list, Copy{exe, FoundBy::Steam});
  add_copy(list, Copy{t.path() / "a" / ".." / "a" / "Bin" / "fake_game.exe", FoundBy::Library});
  REQUIRE(list.size() == 1);
  CHECK(list[0].by == FoundBy::Beside);
  // One that is remembered and gone since stays a row of its own: the window says that it isn't there.
  add_copy(list, Copy{t.path() / "gone" / "Bin" / "fake_game.exe", FoundBy::Remembered});
  CHECK(list.size() == 2);
}

TEST_CASE("The search of the PC: to its depth, without Windows' own folders, and ended when the player says so") {
  TempDir t;
  make_copy(t.path() / "Games" / "One");                       // two down
  make_copy(t.path() / "a" / "b" / "c" / "Deep");              // four down
  make_copy(t.path() / "a" / "b" / "c" / "d" / "Too deep");    // five down
  make_copy(t.path() / "Windows" / "Two");
  make_copy(t.path() / "$Recycle.Bin" / "Three");
  make_copy(t.path() / ".hidden" / "Four");
  write_file(t.path() / "Loose" / "fake_game.exe", "MZ");      // the game's own folder, moved out of its install folder
  const std::vector<fs::path> roots{t.path()};
  std::vector<fs::path> found;
  const auto take = [&](const fs::path& p) { found.push_back(p); };
  const SearchDone all = search_copies(roots, kSpec, 4, 100000, [] { return true; }, take);
  CHECK(all.whole);
  std::sort(found.begin(), found.end());
  std::vector<fs::path> want{t.path() / "Games" / "One" / "Bin" / "fake_game.exe",
                             t.path() / "Loose" / "fake_game.exe",
                             t.path() / "a" / "b" / "c" / "Deep" / "Bin" / "fake_game.exe"};
  std::sort(want.begin(), want.end());
  CHECK(found == want);
  // Cancelled: at once, and it says that it isn't whole.
  found.clear();
  int asked = 0;
  const SearchDone some = search_copies(roots, kSpec, 4, 100000, [&] { return ++asked <= 2; }, take);
  CHECK_FALSE(some.whole);
  CHECK(some.folders == 2);
  // A PC with more folders than it will look into.
  CHECK_FALSE(search_copies(roots, kSpec, 4, 3, [] { return true; }, take).whole);
}

TEST_CASE("A start file's line: ModEngine2 for this game, with its configuration, and no other's") {
  const auto line = [](std::string_view s) { return mod_engine_line(s); };
  const auto first = line("@echo off\r\n.\\modengine2_launcher.exe -t er -c .\\config_eldenring.toml\r\npause\r\n");
  REQUIRE(first);
  CHECK(first->config == ".\\config_eldenring.toml");
  const auto quoted =
      line("start \"\" \"tools\\ModEngine2_Launcher.exe\" -t er -p \"fake game.exe\" -c \"my mods.toml\"\n");
  REQUIRE(quoted);
  CHECK(quoted->config == "my mods.toml");
  const auto equals = line("modengine2_launcher --launch-target=er --config=x.toml");
  REQUIRE(equals);
  CHECK(equals->config == "x.toml");
  const auto bare = line("modengine2_launcher.exe");  // its own default configuration, the game beside it
  REQUIRE(bare);
  CHECK(bare->config.empty());
  CHECK_FALSE(line("modengine2_launcher.exe -t ds3 -c config_darksouls3.toml"));
  CHECK_FALSE(line("rem modengine2_launcher.exe -t er\n:: modengine2_launcher.exe -t er\n"));
  CHECK_FALSE(line("echo hello\n"));
  CHECK_FALSE(line(""));
  // A cut-off line is no reason to fail.
  CHECK(line("modengine2_launcher.exe -t er -c"));
}

TEST_CASE("The player's own starters: start files in and around the game's folder; else ModEngine2") {
  TempDir t;
  const fs::path install = t.path() / "Invented Game", exe = install / "Bin" / "fake_game.exe";
  make_copy(install);
  CHECK(find_starters(exe).empty());
  // ModEngine2 unpacked into a folder beside the game's: its launcher, once for each configuration of its own.
  const fs::path engine = install / "ModEngine";
  write_file(engine / "modengine2_launcher.exe", "MZ");
  write_file(engine / "config_mine.toml", "[modengine]\ndebug = false\n");
  write_file(engine / "config_other.toml", "[something]\n");
  auto found = find_starters(exe);
  REQUIRE(found.size() == 1);
  CHECK(found[0].file == engine / "modengine2_launcher.exe");
  CHECK(found[0].shows == "config_mine.toml");
  CHECK(found[0].args == std::vector<std::string>{"-t", "er", "-p", path_to_utf8(exe), "-c",
                                                  path_to_utf8(engine / "config_mine.toml")});
  // With a start file of the player's own that one serves, as it is, and other start files are none of ours.
  write_file(install / "Bin" / "play modded.bat", "modengine2_launcher.exe -t er -c config_mine.toml\r\n");
  write_file(install / "Bin" / "tidy up.bat", "del *.tmp\r\n");
  found = find_starters(exe);
  REQUIRE(found.size() == 1);
  CHECK(found[0].file == install / "Bin" / "play modded.bat");
  CHECK(found[0].args.empty());
  CHECK(found[0].name == "ModEngine2");
  CHECK(found[0].shows == "config_mine.toml");
}

TEST_CASE("A starter picked by hand: a program or a start file, and never the anti-cheat's own or the game itself") {
  CHECK(may_start("loader.exe", kSpec));
  CHECK(may_start("Play Modded.BAT", kSpec));
  CHECK(may_start("play.cmd", kSpec));
  CHECK_FALSE(may_start("notes.txt", kSpec));
  CHECK_FALSE(may_start("mod.dll", kSpec));
  CHECK_FALSE(may_start("Start_Protected_Game.exe", kSpec));
  CHECK_FALSE(may_start("Fake_Game.exe", kSpec));
  CHECK_FALSE(may_start("EldenNet.exe", kSpec));
}
