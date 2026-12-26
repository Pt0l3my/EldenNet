// Joining a game that a start of the player's own begins: which process is the one, and when the wait is over.
#include <doctest.h>

#include <filesystem>
#include <fstream>

#include "en/launcher/join.hpp"
#include "support.hpp"

using namespace en::launcher;
namespace fs = std::filesystem;

namespace {

fs::path put_file(const fs::path& p) {
  fs::create_directories(p.parent_path());
  std::ofstream(p) << "x";
  return p;
}

}  // namespace

TEST_CASE("join: the chosen copy is joined, another one is not, and what ran before is nobody's start") {
  const test::TempDir dir;
  const fs::path mine = put_file(dir.path() / "one" / "Game" / "fake_game.exe");
  const fs::path other = put_file(dir.path() / "two" / "Game" / "fake_game.exe");

  JoinLook a(mine, {7});
  CHECK_FALSE(a.asks(7, "fake_game.exe"));  // ran before
  CHECK_FALSE(a.asks(8, "loader.exe"));
  CHECK_FALSE(a.saw({8, "loader.exe", other}).has_value());
  CHECK_FALSE(a.saw({7, "fake_game.exe", mine}).has_value());
  CHECK(a.asks(9, "FAKE_GAME.EXE"));  // Windows doesn't mind the case of letters
  CHECK(a.saw({9, "FAKE_GAME.EXE", dir.path() / "one" / "." / "Game" / "fake_game.exe"}) == JoinEnd::Game);
  CHECK(a.pid() == 9);
  CHECK_FALSE(a.asks(9, "fake_game.exe"));  // looked at once

  JoinLook b(mine, {});
  CHECK(b.saw({3, "fake_game.exe", other}) == JoinEnd::OtherCopy);
  JoinLook c(mine, {});
  CHECK(c.saw({3, "fake_game.exe", std::nullopt}) == JoinEnd::Closed);
  JoinLook d(mine, {});
  CHECK(d.saw({3, "start_protected_game.exe", std::nullopt}) == JoinEnd::AntiCheat);
}

TEST_CASE("join: the wait lasts while anything the file began runs, and a while after for a game that Steam brings") {
  JoinLook a("fake_game.exe", {}, {1000, 60000});
  CHECK_FALSE(a.at(0, true).has_value());
  CHECK_FALSE(a.at(50000, true).has_value());  // a loader's window waits for the player
  CHECK_FALSE(a.at(50100, false).has_value());
  CHECK_FALSE(a.at(51000, false).has_value());
  CHECK_FALSE(a.at(51050, true).has_value());  // something of it runs again: the while begins anew
  CHECK_FALSE(a.at(51200, false).has_value());
  CHECK(a.at(52200, false) == JoinEnd::NoGame);
  JoinLook b("fake_game.exe", {}, {1000, 60000});
  CHECK_FALSE(b.at(59999, true).has_value());
  CHECK(b.at(60000, true) == JoinEnd::NoGame);
  CHECK(to_string(JoinEnd::OtherCopy) == "other_copy");
}

TEST_CASE("join: a start file goes to its interpreter by its name alone, a program with its arguments quoted") {
  const StarterCall bat = starter_call(fs::path("some % folder & more") / "start it.BAT", {"left out"});
  CHECK(bat.interpreter);
  CHECK(bat.line == L"cmd.exe /d /s /c \"\".\\start it.BAT\"\"");
  const StarterCall exe = starter_call("loader.exe", {"-t", "er", "-c", "a config.toml", "say \"so\"", ""});
  CHECK_FALSE(exe.interpreter);
  CHECK(exe.line == L"loader.exe -t er -c \"a config.toml\" \"say \\\"so\\\"\" \"\"");
  CHECK(quoted_argument(L"ends with \\") == L"\"ends with \\\\\"");
}
