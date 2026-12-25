// Where EldenNet lies, and the one move of the player's files (place.hpp; O269).
#include <doctest.h>

#include <filesystem>
#include <string>

#include "en/launcher/config.hpp"
#include "en/launcher/place.hpp"
#include "support.hpp"

using namespace en::launcher;
using en::launcher::test::read_file;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;
namespace fs = std::filesystem;

TEST_CASE("place: EldenNet's folder beside the program where it holds the DLL, else the program's own") {
  const TempDir t;
  CHECK(home_of(t.path()) == t.path());
  fs::create_directories(t.path() / "EldenNet");
  CHECK(home_of(t.path()) == t.path());  // an empty one is not it
  write_file(t.path() / "EldenNet" / "eldennet.dll", "MZ");
  CHECK(home_of(t.path()) == t.path() / "EldenNet");
}

TEST_CASE("place: a folder that can be written to, and one that can't be made") {
  const TempDir t;
  CHECK(can_write_in(t.path() / "EldenNet" / "user"));
  CHECK(fs::is_directory(t.path() / "EldenNet" / "user"));
  CHECK(fs::is_empty(t.path() / "EldenNet" / "user"));  // it leaves nothing
  write_file(t.path() / "file", "x");
  CHECK_FALSE(can_write_in(t.path() / "file" / "user"));  // a file stands where the folder would be
}

TEST_CASE("place: the former files are worth moving once, until the new place holds settings or memories") {
  const TempDir t;
  const fs::path old = t.path() / "roaming" / "EldenNet", user = t.path() / "Game" / "EldenNet" / "user";
  CHECK_FALSE(worth_moving(old, user));  // none
  fs::create_directories(old / "logs");
  CHECK_FALSE(worth_moving(old, user));  // folders alone
  write_file(old / "logs" / "eldennet.log", "a line");
  CHECK(worth_moving(old, user));
  write_file(user / "logs" / "launcher.log", "a refused start");
  CHECK(worth_moving(old, user));
  write_file(user / "config" / "launcher.toml", "schema = 2\n");
  CHECK_FALSE(worth_moving(old, user));
  fs::remove_all(user / "config");
  write_file(user / "saves" / "1" / "pt.sqlite", "x");
  CHECK_FALSE(worth_moving(old, user));
}

TEST_CASE("move: every file in the new place, the old folder gone, and nothing else left") {
  const TempDir t;
  const fs::path old = t.path() / "roaming" / "EldenNet", user = t.path() / "Game" / "EldenNet" / "user";
  const std::string big(300000, 'm');
  write_file(old / "config" / "settings.toml", "schema = 2\n");
  write_file(old / "saves" / "1" / "pt-a.sqlite", big);
  write_file(old / "logs" / "launcher.log", "the old lines");
  write_file(old / "empty.txt", "");
  write_file(t.path() / "roaming" / "EldenRing" / "1" / "ER0000.sl2", "the game's own");
  write_file(user / "logs" / "launcher.log", "a refused start");
  write_file(user / "logs" / "other.log", "of the refused start");
  write_file(user.parent_path() / "user.moving" / "half", "a move cut short");
  const MoveReport r = move_user_files(old, user);
  CHECK(r.step == MoveStep::Moved);
  CHECK(r.files == 4);
  CHECK(r.bytes == 11 + big.size() + 13);
  CHECK(read_file(user / "config" / "settings.toml") == "schema = 2\n");
  CHECK(read_file(user / "saves" / "1" / "pt-a.sqlite") == big);
  CHECK(fs::exists(user / "empty.txt"));
  // What the refused start wrote stays, beside the log that was moved.
  CHECK(read_file(user / "logs" / "launcher.log") == "the old lines");
  CHECK(read_file(user / "logs" / "launcher.log.new-place") == "a refused start");
  CHECK(read_file(user / "logs" / "other.log") == "of the refused start");
  CHECK_FALSE(fs::exists(user / "half"));
  CHECK_FALSE(fs::exists(user.parent_path() / "user.moving"));
  CHECK_FALSE(fs::exists(old));
  CHECK(read_file(t.path() / "roaming" / "EldenRing" / "1" / "ER0000.sl2") == "the game's own");
  CHECK_FALSE(worth_moving(old, user));
}

TEST_CASE("logs: those of a version before go into the folder of the logs, the crash records below it") {
  const TempDir t;
  const fs::path user = t.path() / "EldenNet" / "user", logs = t.path() / "EldenNet" / "logs";
  CHECK(settle_logs(user, logs) == 0);  // nothing to do
  CHECK_FALSE(fs::exists(logs));
  write_file(user / "config" / "settings.toml", "schema = 2\n");
  write_file(user / "logs" / "eldennet.log", "a session");
  write_file(user / "logs" / "launcher.log", "the old lines");
  write_file(user / "crashes" / "crash-20261220-101010-7.json", "{}");
  write_file(logs / "launcher.log", "a refused start");
  CHECK(settle_logs(user, logs) == 0);
  CHECK(read_file(logs / "eldennet.log") == "a session");
  CHECK(read_file(logs / "launcher.log") == "a refused start");
  CHECK(read_file(logs / "launcher.former.log") == "the old lines");
  CHECK(read_file(logs / "crashes" / "crash-20261220-101010-7.json") == "{}");
  CHECK_FALSE(fs::exists(user / "logs"));
  CHECK_FALSE(fs::exists(user / "crashes"));
  CHECK(fs::exists(user / "config" / "settings.toml"));
  // A third of the same name has no place: it stays where it is, and the two that are there stay whole.
  write_file(user / "logs" / "launcher.log", "older still");
  CHECK(settle_logs(user, logs) == 1);
  CHECK(read_file(user / "logs" / "launcher.log") == "older still");
  CHECK(read_file(logs / "launcher.former.log") == "the old lines");
}

TEST_CASE("move: when the new place can't be made, the old files stay whole") {
  const TempDir t;
  const fs::path old = t.path() / "roaming" / "EldenNet";
  write_file(old / "config" / "settings.toml", "schema = 2\n");
  write_file(t.path() / "Game" / "EldenNet", "a file where the folder should be");
  const MoveReport r = move_user_files(old, t.path() / "Game" / "EldenNet" / "user");
  CHECK(r.step == MoveStep::Failed);
  CHECK(std::string(r.failed_at) == "copy");
  CHECK(read_file(old / "config" / "settings.toml") == "schema = 2\n");
  CHECK(move_text(r).find("nothing was changed") != std::string::npos);
}

TEST_CASE("place: the sentences name the place by its folders, and the game's folder only where it was found") {
  CHECK(move_question().find("Game\\EldenNet.") != std::string::npos);
  CHECK(wrong_place_text(std::nullopt).find("the one named Game") != std::string::npos);
  CHECK(wrong_place_text("Library/Game").find("(Library/Game)") != std::string::npos);
  CHECK(one_up_text().find("one folder too deep") != std::string::npos);
  for (const MoveStep s : {MoveStep::Moved, MoveStep::OldLeft, MoveStep::NoRoom, MoveStep::Failed}) {
    CHECK_FALSE(move_text(MoveReport{s}).empty());
  }
}

TEST_CASE("place: a file of the player's is named by the game's folder, or by the package it lies in") {
  CHECK(in_user("voices") == "Game\\EldenNet\\user\\voices");
  CHECK(in_logs("crashes") == "Game\\EldenNet\\logs\\crashes");
  CHECK(in_user("") == "Game\\EldenNet\\user");
  lies_in_a_package(true);
  CHECK(in_user("probe") == "user\\probe in this package's folder");
  CHECK(in_logs("") == "logs in this package's folder");
  lies_in_a_package(false);
}

TEST_CASE("launcher.toml: the environment is the way to start, and a file of schema 1 doesn't say otherwise") {
  CHECK(read_config("").config.appid_method == AppidMethod::Env);
  CHECK(read_config("schema = 1\nappid_method = \"file\"\n").config.appid_method == AppidMethod::Env);
  CHECK(read_config("schema = 2\nappid_method = \"file\"\n").config.appid_method == AppidMethod::File);
  LauncherConfig c;
  c.appid_method = AppidMethod::File;
  CHECK(read_config(config_text(c)).config == c);  // what a refused start keeps
}
