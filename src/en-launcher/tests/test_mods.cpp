// The player's other mods in a copy of the game (mods.hpp): invented folders, told by their files' names alone.
#include "en/launcher/mods.hpp"

#include <doctest.h>

#include <string>
#include <vector>

#include "support.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;

namespace {

struct Pc {
  TempDir dir;
  fs::path install = dir.path() / "ELDEN RING";
  fs::path game = install / "Game";
  Pc() { write_file(game / "eldenring.exe", "the game"); }
  void put(const std::string& name) const { write_file(game / path_from_utf8(name), "x"); }
  std::string found(FoundBy by = FoundBy::Library, bool profiles = false) const {
    const Copy c{game / "eldenring.exe", by};
    return to_log(find_mods(c, find_starters(c.exe), profiles));
  }
};

}  // namespace

TEST_CASE("a clean copy has none, and what a mod left behind without its library is none either") {
  const Pc pc;
  CHECK(pc.found() == "none");
  pc.put("ReShade.ini");
  pc.put("reshade-shaders/one.fx");
  pc.put("mod_loader_config.ini");
  pc.put("mods/a.dll");
  pc.put("ERSS/settings.toml");
  CHECK(pc.found() == "none");
}

TEST_CASE("ERSS in both of its forms, with the libraries it comes in by") {
  Pc now, before, inside;
  now.put("ERSS.dll");
  now.put("dinput8.dll");
  now.put("dxgi.dll");
  CHECK(now.found() == "erss");
  before.put("ERSS-FG.dll");
  before.put("dxgi.dll");
  CHECK(before.found() == "erss");
  inside.put("dinput8.dll");
  inside.put("mods/ERSS-FG.dll");
  CHECK(inside.found() == "erss,eldenmodloader");
}

TEST_CASE("ReShade by itself and beside ERSS") {
  Pc alone, both;
  alone.put("ReShade.ini");
  alone.put("DXGI.dll");
  CHECK(alone.found() == "reshade");
  both.put("ERSS.dll");
  both.put("dxgi.dll");
  both.put("reshade64.dll");
  CHECK(both.found() == "erss,reshade");
}

TEST_CASE("the mod loaders: Elden Mod Loader, ModEngine2 and ModEngine3") {
  Pc loader, engine2, profile, beside, steam;
  loader.put("dinput8.dll");
  loader.put("Mods/one.dll");
  CHECK(loader.found() == "eldenmodloader");
  write_file(engine2.install / "ModEngine2" / "modengine2_launcher.exe", "MZ");
  write_file(engine2.install / "ModEngine2" / "config_eldenring.toml", "[modengine]\n");
  CHECK(engine2.found() == "modengine2");
  profile.put("mine.me3");
  CHECK(profile.found() == "modengine3");
  write_file(beside.install / "profiles" / "mine.ME3", "x");
  CHECK(beside.found() == "modengine3");
  // On this PC with its profiles elsewhere: it starts Steam's own copy.
  CHECK(steam.found(FoundBy::Steam, true) == "modengine3");
  CHECK(steam.found(FoundBy::Steam, false) == "none");
  CHECK(steam.found(FoundBy::Search, true) == "none");
}

TEST_CASE("Seamless Co-op, and a library nobody known explains") {
  Pc coop, other;
  coop.put("SeamlessCoop/ersc.dll");
  CHECK(coop.found() == "seamlesscoop");
  other.put("dinput8.dll");
  other.put("version.dll");
  CHECK(other.found() == "dinput8.dll,version.dll");
}

TEST_CASE("what comes along with every start, in words") {
  CHECK(coming_along({}).empty());
  CHECK(coming_along({{Mod::ModEngine2, Mod::ModEngine3, Mod::SeamlessCoop}, {}}).empty());
  CHECK(coming_along({{Mod::ReShade}, {}}) == "ReShade");
  CHECK(coming_along({{Mod::Erss, Mod::ReShade, Mod::ModEngine2}, {"version.dll"}}) == "ERSS, ReShade and version.dll");
  for (const Mod m : {Mod::Erss, Mod::ReShade, Mod::ModEngine2, Mod::ModEngine3, Mod::ModLoader, Mod::SeamlessCoop}) {
    CHECK(std::string(name_of(m)).size() > 3);
  }
}
