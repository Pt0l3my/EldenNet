// The GraceUI that EldenNet carries, put into the game's folder (graceui_install.hpp), on invented folders of ours:
// what is replaced and what never is, the player's settings and somebody's files, and an install cut short at each
// step.
#include <doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "en/launcher/blake3.hpp"
#include "en/launcher/graceui_install.hpp"
#include "en/launcher/sha256.hpp"
#include "support.hpp"

using namespace en::launcher;
using en::launcher::test::read_file;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;
namespace fs = std::filesystem;

namespace {

std::string sha_hex(std::string_view text) {
  Sha256 h;
  h.update(std::as_bytes(std::span<const char>(text.data(), text.size())));
  const auto d = h.finish();
  return to_hex(d);
}

using Files = std::vector<std::pair<std::string, std::string>>;

void release(const fs::path& folder, const std::string& version, const Files& files,
             const std::string& abi = "[1, 20]") {
  std::string toml = "graceui = \"" + version + "\"\nabi = " + abi + "\n[files]\n";
  for (const auto& [name, bytes] : files) {
    write_file(grace_path(folder, name), bytes);
    toml += "\"" + name + "\" = { size = " + std::to_string(bytes.size()) + ", sha256 = \"" + sha_hex(bytes) + "\" }\n";
  }
  write_file(folder / "graceui.toml", toml);
}

const Files kNew = {{"fonts/a.ttf", "new font"}, {"graceui.dll", "new dll"}, {"web/app/index.html", "new page"}};
const Files kOld = {{"fonts/a.ttf", "old font"}, {"fonts/gone/b.ttf", "gone since"}, {"graceui.dll", "old dll"}};

// Invented versions, 0.9.171 to 0.9.173: above any floor of EldenNet's for a long while (graceui_pin.hpp).
struct Pc {
  TempDir dir;
  fs::path carried = dir.path() / "EldenNet" / "GraceUI";
  fs::path game = dir.path() / "Game";
  fs::path grace = game / "GraceUI";
  fs::path aside = game / kGraceAside;
  Pc() {
    release(carried, "0.9.172", kNew);
    fs::create_directories(game);
  }
  GraceInstall run() const { return install_graceui(carried, grace); }
  // The game's GraceUI is the carried one, whole, and nothing of ours is left beside it.
  void whole() const {
    CHECK(check_graceui(grace).result == GraceCheck::Ok);
    CHECK(read_file(grace / "graceui.dll") == "new dll");
    CHECK_FALSE(fs::exists(game / kGraceIncoming));
  }
};

}  // namespace

TEST_CASE("carried GraceUI: one of the same version but another build stays, and is told apart") {
  Pc pc;
  release(pc.grace, "0.9.172", kOld);
  GraceInstall r = pc.run();
  CHECK(r.step == GraceStep::Kept);
  CHECK(r.other_build);
  CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  // The way back to the carried one: a file of it gone, and the next start puts it right.
  write_file(pc.grace / "user" / "settings.toml", "theirs");
  fs::remove(pc.grace / "graceui.dll");
  r = pc.run();
  CHECK(r.step == GraceStep::Repaired);
  CHECK_FALSE(r.other_build);
  pc.whole();
  CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
  CHECK(pc.run().step == GraceStep::Kept);
  CHECK_FALSE(pc.run().other_build);
  // Of a newer version nothing of the kind is said: another build is what a version is.
  release(pc.grace, "0.9.173", kOld);
  fs::remove_all(pc.grace / "web");
  CHECK(pc.run().step == GraceStep::Kept);
  CHECK_FALSE(pc.run().other_build);
}

TEST_CASE("carried GraceUI: put in place where there is none, and left alone the next time") {
  Pc pc;
  write_file(pc.carried / "notes.txt", "a file its graceui.toml doesn't list");
  GraceInstall r = pc.run();
  CHECK(r.step == GraceStep::CarriedBad);  // a download that isn't as GraceUI released it
  CHECK_FALSE(fs::exists(pc.grace));
  fs::remove(pc.carried / "notes.txt");
  r = pc.run();
  CHECK(r.step == GraceStep::Installed);
  CHECK(r.aside.empty());
  pc.whole();
  CHECK(graceui_install_text(r) ==
        "GraceUI 0.9.172, which shows EldenNet in the game, was put into the game's folder. It came with EldenNet.");
  r = pc.run();
  CHECK(r.step == GraceStep::Kept);
  CHECK(graceui_install_text(r).empty());
}

TEST_CASE("carried GraceUI: an older one is replaced, with the player's settings kept") {
  Pc pc;
  release(pc.grace, "0.9.171", kOld);
  write_file(pc.grace / "user" / "settings.toml", "theirs");
  const GraceInstall r = pc.run();
  CHECK(r.step == GraceStep::Updated);
  CHECK(r.aside.empty());
  pc.whole();
  CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
  CHECK_FALSE(fs::exists(pc.grace / "fonts" / "gone"));
  CHECK_FALSE(fs::exists(pc.aside));
  CHECK(graceui_install_text(r) ==
        "GraceUI, which shows EldenNet in the game, was updated in the game's folder, from 0.9.171 to 0.9.172. Its "
        "settings were kept.");
}

TEST_CASE("carried GraceUI: a damaged one of the same version is put back, one older than the floor too") {
  Pc pc;
  release(pc.grace, "0.9.172", kNew);
  write_file(pc.grace / "user" / "settings.toml", "theirs");
  fs::remove(pc.grace / "graceui.dll");
  CHECK(pc.run().step == GraceStep::Repaired);
  pc.whole();
  CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
  write_file(pc.grace / "graceui.dll", "changed");
  CHECK(pc.run().step == GraceStep::Repaired);
  pc.whole();
  fs::remove_all(pc.grace);
  release(pc.grace, "0.1.3", kOld);
  CHECK(check_graceui(pc.grace).result == GraceCheck::TooOld);
  CHECK(pc.run().step == GraceStep::Updated);
  pc.whole();
}

TEST_CASE("carried GraceUI: in the launcher's own folder it goes in whatever lies there") {
  Pc pc;
  const auto run = [&] { return install_graceui(pc.carried, pc.grace, GraceFor::Launcher); };
  SUBCASE("one of another ABI major, or a newer one: their settings stay") {
    for (const auto& [version, abi] : {std::pair{"0.9.171", "[0, 9]"}, {"0.9.171", "[2, 0]"}, {"0.9.173", "[1, 0]"}}) {
      fs::remove_all(pc.grace);
      release(pc.grace, version, kOld, abi);
      write_file(pc.grace / "user" / "settings.toml", "theirs");
      CHECK(run().step == GraceStep::Updated);
      pc.whole();
      CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
    }
  }
  SUBCASE("one whose version cannot be told: what isn't GraceUI's is kept beside it") {
    write_file(pc.grace / "graceui.dll", "whose is it?");
    const GraceInstall r = run();
    CHECK(r.step == GraceStep::Installed);
    pc.whole();
    REQUIRE_FALSE(r.aside.empty());
    CHECK(read_file(pc.grace.parent_path() / r.aside / "graceui.dll") == "whose is it?");
  }
  SUBCASE("the same one with a file of somebody's in it") {
    release(pc.grace, "0.9.172", kNew);
    CHECK(run().step == GraceStep::Kept);
    write_file(pc.grace / "fonts" / "mine.ttf", "theirs");
    const GraceInstall r = run();
    CHECK(r.step == GraceStep::Repaired);
    pc.whole();
    REQUIRE_FALSE(r.aside.empty());
    CHECK(read_file(pc.grace.parent_path() / r.aside / "fonts" / "mine.ttf") == "theirs");
  }
  SUBCASE("a damaged one that came with EldenNet replaces nothing") {
    release(pc.grace, "0.9.171", kOld);
    write_file(pc.carried / "graceui.dll", "cut");
    CHECK(run().step == GraceStep::CarriedBad);
    CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  }
}

TEST_CASE("carried GraceUI: what is never replaced") {
  Pc pc;
  SUBCASE("a newer one, sound or damaged") {
    release(pc.grace, "0.9.173", kOld);
    CHECK(pc.run().step == GraceStep::Kept);
    fs::remove(pc.grace / "graceui.dll");
    CHECK(pc.run().step == GraceStep::KeptNewer);
    CHECK_FALSE(fs::exists(pc.grace / "graceui.dll"));
  }
  SUBCASE("another ABI major") {
    release(pc.grace, "0.9.171", kOld, "[2, 0]");
    CHECK(pc.run().step == GraceStep::KeptNewer);
    release(pc.grace, "0.9.171", kOld, "[0, 9]");
    CHECK(pc.run().step == GraceStep::KeptMajor);
    CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  }
  SUBCASE("one whose version cannot be told") {
    write_file(pc.grace / "graceui.dll", "whose is it?");
    CHECK(pc.run().step == GraceStep::KeptUnknown);
    write_file(pc.grace / "graceui.toml", "not one of GraceUI's");
    CHECK(pc.run().step == GraceStep::KeptUnknown);
    CHECK(read_file(pc.grace / "graceui.dll") == "whose is it?");
  }
  SUBCASE("a sound one with a file of somebody's in it, which E12 names") {
    release(pc.grace, "0.9.172", kNew);
    write_file(pc.grace / "fonts" / "mine.ttf", "theirs");
    CHECK(pc.run().step == GraceStep::Kept);
    CHECK(read_file(pc.grace / "fonts" / "mine.ttf") == "theirs");
  }
  SUBCASE("nothing carried") {
    fs::remove_all(pc.carried);
    CHECK(pc.run().step == GraceStep::NotCarried);
    CHECK_FALSE(fs::exists(pc.grace));
  }
  SUBCASE("EldenNet unpacked into the game's folder") {
    release(pc.grace, "0.9.171", kOld);
    CHECK(install_graceui(pc.game / "." / "GraceUI", pc.grace).step == GraceStep::NotCarried);
    CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  }
  SUBCASE("a damaged download") {
    release(pc.grace, "0.9.171", kOld);
    write_file(pc.carried / "graceui.dll", "cut sh");
    CHECK(pc.run().step == GraceStep::CarriedBad);
    CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  }
#ifndef _WIN32
  SUBCASE("a link") {
    release(pc.dir.path() / "elsewhere", "0.9.171", kOld);
    fs::create_directory_symlink(pc.dir.path() / "elsewhere", pc.grace);
    CHECK(pc.run().step == GraceStep::KeptLink);
    CHECK(read_file(pc.grace / "graceui.dll") == "old dll");
  }
#endif
  CHECK_FALSE(fs::exists(pc.game / kGraceIncoming));
  CHECK_FALSE(fs::exists(pc.aside));
}

TEST_CASE("carried GraceUI: somebody's files in the replaced folder are kept beside it, every time") {
  Pc pc;
  for (const char* name : {"GraceUI.eldennet-old", "GraceUI.eldennet-old-2"}) {
    fs::remove_all(pc.grace);
    release(pc.grace, "0.9.171", kOld);
    write_file(pc.grace / "fonts" / "mine.ttf", "theirs");
    const GraceInstall r = pc.run();
    CHECK(r.step == GraceStep::Updated);
    CHECK(r.aside == name);
    CHECK(graceui_install_text(r).ends_with("are in " + std::string(name) + ", beside it."));
    pc.whole();
    CHECK(read_file(pc.game / name / "fonts" / "mine.ttf") == "theirs");
    CHECK_FALSE(fs::exists(pc.game / name / "graceui.dll"));
  }
  // It is not taken for a GraceUI once the player removes the game's.
  fs::remove_all(pc.grace);
  CHECK(pc.run().step == GraceStep::Installed);
  CHECK(read_file(pc.aside / "fonts" / "mine.ttf") == "theirs");
}

TEST_CASE("carried GraceUI: a folder with its settings alone gets the rest") {
  Pc pc;
  write_file(pc.grace / "user" / "settings.toml", "theirs");
  CHECK(pc.run().step == GraceStep::Installed);
  pc.whole();
  CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
  CHECK_FALSE(fs::exists(pc.aside));
}

TEST_CASE("carried GraceUI: an install cut short is finished or taken back at the next start") {
  Pc pc;
  SUBCASE("while copying") {
    release(pc.grace, "0.9.171", kOld);
    write_file(pc.game / kGraceIncoming / "graceui.dll", "new d");
  }
  SUBCASE("the old one moved away, the new one not yet in its place") {
    release(pc.aside, "0.9.171", kOld);
    write_file(pc.aside / "user" / "settings.toml", "theirs");
    release(pc.game / kGraceIncoming, "0.9.172", kNew);
  }
  SUBCASE("in place, without the settings") {
    release(pc.aside, "0.9.171", kOld);
    write_file(pc.aside / "user" / "settings.toml", "theirs");
    release(pc.grace, "0.9.172", kNew);
  }
  SUBCASE("in place, the old one half deleted") {
    release(pc.aside, "0.9.171", kOld);
    fs::remove(pc.aside / "graceui.dll");
    release(pc.grace, "0.9.172", kNew);
    write_file(pc.grace / "user" / "settings.toml", "theirs");
  }
  const bool settings = fs::exists(pc.aside / "user") || fs::exists(pc.grace / "user");
  const GraceInstall r = pc.run();
  CHECK((r.step == GraceStep::Updated || r.step == GraceStep::Kept));
  pc.whole();
  CHECK_FALSE(fs::exists(pc.aside));
  if (settings) CHECK(read_file(pc.grace / "user" / "settings.toml") == "theirs");
}
