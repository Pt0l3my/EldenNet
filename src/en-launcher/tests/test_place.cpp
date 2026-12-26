// Where EldenNet lies (place.hpp; O269), and how a start begins.
#include <doctest.h>

#include <filesystem>
#include <string>

#include "en/launcher/config.hpp"
#include "en/launcher/place.hpp"
#include "support.hpp"

using namespace en::launcher;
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

TEST_CASE("place: the sentences name the game's folder only where it was found") {
  CHECK(wrong_place_text(std::nullopt).find("the one named Game") != std::string::npos);
  CHECK(wrong_place_text("Library/Game").find("(Library/Game)") != std::string::npos);
  CHECK(one_up_text().find("one folder too deep") != std::string::npos);
}

TEST_CASE("launcher.toml: the environment is the way to start, and a file of schema 1 doesn't say otherwise") {
  CHECK(read_config("").config.appid_method == AppidMethod::Env);
  CHECK(read_config("schema = 1\nappid_method = \"file\"\n").config.appid_method == AppidMethod::Env);
  CHECK(read_config("schema = 2\nappid_method = \"file\"\n").config.appid_method == AppidMethod::File);
  LauncherConfig c;
  c.appid_method = AppidMethod::File;
  CHECK(read_config(config_text(c)).config == c);  // what a refused start keeps
}
