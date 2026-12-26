// EldenNet put into the copy of the game the player chose (eldennet_install.hpp).
#include "en/launcher/eldennet_install.hpp"

#include <doctest.h>

#include <map>
#include <span>

#include "en/launcher/graceui.hpp"
#include "en/launcher/sha256.hpp"
#include "fake_image.hpp"
#include "support.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using en::launcher::test::read_file;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;

namespace {

std::string sha_hex(const std::string& text) {
  Sha256 h;
  h.update(std::as_bytes(std::span<const char>(text.data(), text.size())));
  std::string out;
  for (const std::uint8_t b : h.finish()) {
    out += "0123456789abcdef"[b >> 4];
    out += "0123456789abcdef"[b & 15];
  }
  return out;
}

// Its programs' texts begin with their version, which the tests' version reader takes from there.
using Files = std::map<std::string, std::string>;
const Files kNew = {{"EldenNet.exe", "0.2.0 program"},
                    {"EldenNet/eldennet.dll", "0.2.0 dll"},
                    {"EldenNet/gal/builds.toml", "new builds"},
                    {"GraceUI/graceui.dll", "not EldenNet's part"}};
const Files kOld = {{"EldenNet.exe", "0.1.0-prealpha.12 program"},
                    {"EldenNet/eldennet.dll", "0.1.0-prealpha.12 dll"},
                    {"EldenNet/gone/old.txt", "gone since"}};

void release(const fs::path& top, const Files& files) {
  std::string sums;
  for (const auto& [name, bytes] : files) {
    write_file(grace_path(top, name), bytes);
    sums += sha_hex(bytes) + "  " + name + "\n";
  }
  write_file(top / "EldenNet" / "SHA256SUMS", sums);
}

std::optional<std::string> said_version(const fs::path& file) {
  std::error_code ec;
  if (!fs::is_regular_file(file, ec)) return std::nullopt;
  const std::string text = read_file(file);
  if (text.empty() || text[0] < '0' || text[0] > '9') return std::nullopt;
  return text.substr(0, text.find(' '));
}

struct Pc {
  TempDir dir;
  fs::path top = dir.path() / "Unpacked";
  fs::path game = dir.path() / "Game";
  fs::path home = game / "EldenNet";
  Pc() {
    release(top, kNew);
    fs::create_directories(game);
    write_file(game / "eldenring.exe", "the game");
  }
  HomeInstall run() const { return install_eldennet(top, game, said_version); }
  void whole() const {
    CHECK(read_file(game / "EldenNet.exe") == "0.2.0 program");
    CHECK(read_file(home / "eldennet.dll") == "0.2.0 dll");
    CHECK(read_file(home / "gal" / "builds.toml") == "new builds");
    CHECK(fs::exists(home / "SHA256SUMS"));
    CHECK_FALSE(fs::exists(game / kHomeIncoming));
    CHECK_FALSE(fs::exists(game / "EldenNet.exe.eldennet-new"));
    CHECK_FALSE(fs::exists(game / "GraceUI"));  // put there by its own step (put_graceui)
    CHECK(read_file(game / "eldenring.exe") == "the game");
  }
};

}  // namespace

TEST_CASE("EldenNet is put into a copy without one, and left alone the next time") {
  Pc pc;
  HomeInstall r = pc.run();
  CHECK(r.step == HomeStep::Installed);
  CHECK(in_place(r.step));
  CHECK(r.to == "0.2.0");
  CHECK(r.aside.empty());
  pc.whole();
  CHECK(eldennet_install_text(r) == "EldenNet 0.2.0 was put into this copy of the game.");
  r = pc.run();
  CHECK(r.step == HomeStep::Kept);
  CHECK(eldennet_install_text(r).empty());
}

TEST_CASE("an older EldenNet is replaced: the plugins folder goes across, a stranger's file is kept beside") {
  Pc pc;
  release(pc.game, kOld);
  write_file(pc.home / "plugins" / "mine" / "plugin.toml", "theirs");
  HomeInstall r = pc.run();
  CHECK(r.step == HomeStep::Updated);
  CHECK(r.from == "0.1.0-prealpha.12");
  CHECK(r.aside.empty());
  pc.whole();
  CHECK(read_file(pc.home / "plugins" / "mine" / "plugin.toml") == "theirs");
  CHECK_FALSE(fs::exists(pc.home / "gone"));
  CHECK_FALSE(fs::exists(pc.game / kHomeAside));
  CHECK(eldennet_install_text(r) == "EldenNet was updated in this copy of the game, from 0.1.0-prealpha.12 to 0.2.0.");

  Pc other;
  release(other.game, kOld);
  write_file(other.home / "notes.txt", "written by hand");
  r = other.run();
  CHECK(r.step == HomeStep::Updated);
  other.whole();
  CHECK(r.aside == kHomeAside);
  CHECK(read_file(other.game / kHomeAside / "notes.txt") == "written by hand");
  CHECK(eldennet_install_text(r).find("they are in EldenNet.eldennet-old, beside it.") != std::string::npos);
}

TEST_CASE("a damaged EldenNet of the same version, another build of it and a missing program are put right") {
  Pc pc;
  REQUIRE(pc.run().step == HomeStep::Installed);
  write_file(pc.home / "gal" / "builds.toml", "damaged");
  CHECK(pc.run().step == HomeStep::Repaired);
  pc.whole();
  fs::remove(pc.home / "eldennet.dll");
  CHECK(pc.run().step == HomeStep::Repaired);
  pc.whole();
  Files again = kNew;
  again["EldenNet/eldennet.dll"] = "0.2.0 of another evening";
  again.erase("GraceUI/graceui.dll");
  release(pc.game, again);
  CHECK(pc.run().step == HomeStep::Repaired);
  pc.whole();
  fs::remove(pc.game / "EldenNet.exe");
  CHECK(pc.run().step == HomeStep::Kept);
  pc.whole();
}

TEST_CASE("a newer EldenNet, a stranger's folder or program and a link are left as they are") {
  Pc pc;
  Files newer = kNew;
  newer["EldenNet/eldennet.dll"] = "0.10.0 dll";
  newer["EldenNet.exe"] = "0.10.0 program";
  release(pc.game, newer);
  HomeInstall r = pc.run();
  CHECK(r.step == HomeStep::KeptNewer);
  CHECK_FALSE(in_place(r.step));
  CHECK(read_file(pc.home / "eldennet.dll") == "0.10.0 dll");
  CHECK(eldennet_install_text(r) ==
        "This copy of the game has a newer EldenNet (0.10.0) than this one (0.2.0). Start it with the EldenNet.exe "
        "that lies in its Game folder.");

  Pc folder;
  write_file(folder.home / "something.txt", "somebody's");
  CHECK(folder.run().step == HomeStep::KeptUnknown);
  CHECK(read_file(folder.home / "something.txt") == "somebody's");
  CHECK_FALSE(fs::exists(folder.game / "EldenNet.exe"));

  Pc program;
  write_file(program.game / "EldenNet.exe", "somebody else's");
  CHECK(program.run().step == HomeStep::KeptUnknown);
  CHECK(read_file(program.game / "EldenNet.exe") == "somebody else's");
  CHECK_FALSE(fs::exists(program.home));

  Pc link;
  std::error_code ec;
  fs::create_directories(link.dir.path() / "Elsewhere");
  fs::create_directory_symlink(link.dir.path() / "Elsewhere", link.home, ec);
  if (!ec && fs::is_symlink(link.home)) {  // Wine answers that it made one, and makes nothing
    CHECK(link.run().step == HomeStep::KeptLink);
    CHECK(fs::is_empty(link.dir.path() / "Elsewhere"));
  }
}

TEST_CASE("started from the very copy, from a build's folder and from a damaged download nothing is put anywhere") {
  Pc pc;
  release(pc.game, kNew);
  CHECK(install_eldennet(pc.game, pc.game, said_version).step == HomeStep::Own);

  Pc build;
  fs::remove(build.top / "EldenNet" / "SHA256SUMS");
  CHECK(build.run().step == HomeStep::NotCarried);
  CHECK_FALSE(fs::exists(build.home));

  Pc damaged;
  write_file(damaged.top / "EldenNet" / "gal" / "builds.toml", "cut sho");
  const HomeInstall r = damaged.run();
  CHECK(r.step == HomeStep::CarriedBad);
  CHECK_FALSE(fs::exists(damaged.home));
  CHECK(eldennet_install_text(r).starts_with("This download of EldenNet is damaged"));

  Pc program;
  write_file(program.top / "EldenNet.exe", "0.2.0 cut sho");
  CHECK(program.run().step == HomeStep::CarriedBad);
  CHECK_FALSE(fs::exists(program.home));
  CHECK_FALSE(fs::exists(program.game / "EldenNet.exe"));
}

TEST_CASE("no copy is left with a folder and a program of two versions") {
  // The new folder with the program of the version before: a zip unpacked over the old folder while that one ran.
  Pc two;
  write_file(two.top / "EldenNet.exe", "0.1.0-prealpha.12 program");
  CHECK(of_two_versions(two.top));
  Pc named;  // under another name it is no other version
  fs::rename(named.top / "EldenNet.exe", named.top / "Elden Ring with EldenNet.exe");
  CHECK_FALSE(of_two_versions(named.top));
  release(two.game, kOld);
  CHECK_FALSE(of_two_versions(two.game));
  CHECK(two.run().step == HomeStep::CarriedBad);
  CHECK(read_file(two.home / "eldennet.dll") == "0.1.0-prealpha.12 dll");
  CHECK(read_file(two.game / "EldenNet.exe") == "0.1.0-prealpha.12 program");

  // The copy's program still runs, which can't be written to. (Neither can a folder of that name.)
  Pc runs;
  release(runs.game, kOld);
  fs::remove(runs.game / "EldenNet.exe");
  fs::create_directories(runs.game / "EldenNet.exe");
  const HomeInstall r = install_eldennet(runs.top, runs.game, [&](const fs::path& f) {
    return f == runs.game / "EldenNet.exe" ? std::optional<std::string>("0.1.0") : said_version(f);
  });
  CHECK(r.step == HomeStep::Failed);
  CHECK(std::string(r.failed_at) == "in_use");
  CHECK(eldennet_install_text(r).find("nothing was changed") != std::string::npos);
  CHECK(eldennet_install_text(r).find("write-protected") != std::string::npos);  // the other cause: no program runs
  CHECK(eldennet_install_text(r).size() <= 240);                                 // the window's two lines
  CHECK(read_file(runs.home / "eldennet.dll") == "0.1.0-prealpha.12 dll");

  Pc bare;  // a build's own folder has no list to differ from
  fs::remove(bare.top / "EldenNet" / "SHA256SUMS");
  CHECK_FALSE(of_two_versions(bare.top));
}

TEST_CASE("taken out of a copy again: its own files alone, and nothing where it isn't EldenNet's") {
  Pc pc;
  const auto leave = [&] { return remove_eldennet(pc.top, pc.game, said_version); };
  CHECK(leave() == HomeLeave::NotThere);
  REQUIRE(pc.run().step == HomeStep::Installed);
  write_file(pc.game / "GraceUI" / "graceui.toml", "another mod's too");
  CHECK(leave() == HomeLeave::Gone);
  CHECK_FALSE(fs::exists(pc.home));
  CHECK_FALSE(fs::exists(pc.game / "EldenNet.exe"));
  CHECK(fs::exists(pc.game / "eldenring.exe"));
  CHECK(fs::exists(pc.game / "GraceUI" / "graceui.toml"));
  CHECK(fs::exists(pc.top / "EldenNet" / "eldennet.dll"));

  // The player's plugins, and a file nobody listed, stay where they were; it goes back in over them.
  REQUIRE(pc.run().step == HomeStep::Installed);
  write_file(pc.home / "plugins" / "mine.toml", "mine");
  write_file(pc.home / "note.txt", "somebody's");
  CHECK(leave() == HomeLeave::YoursLeft);
  CHECK(read_file(pc.home / "plugins" / "mine.toml") == "mine");
  CHECK(read_file(pc.home / "note.txt") == "somebody's");
  CHECK_FALSE(fs::exists(pc.home / "eldennet.dll"));
  CHECK_FALSE(fs::exists(pc.game / "EldenNet.exe"));
  CHECK_FALSE(fs::exists(pc.game / kHomeAside));

  // Its program still runs: nothing is half taken away. (A folder of that name can't be written to either.)
  Pc runs;
  REQUIRE(runs.run().step == HomeStep::Installed);
  fs::remove(runs.game / "EldenNet.exe");
  fs::create_directories(runs.game / "EldenNet.exe");
  CHECK(remove_eldennet(runs.top, runs.game, [](const fs::path&) { return std::optional<std::string>("0.2.0"); }) ==
        HomeLeave::InUse);
  CHECK(fs::exists(runs.home / "eldennet.dll"));

  // Not ours to take: no list, somebody else's program, a link; and this very copy.
  CHECK(leave() == HomeLeave::Kept);
  CHECK(fs::exists(pc.home / "note.txt"));
  fs::remove_all(pc.home);
  write_file(pc.game / "EldenNet.exe", "somebody else's");
  CHECK(leave() == HomeLeave::Kept);
  CHECK(fs::exists(pc.game / "EldenNet.exe"));
  CHECK(remove_eldennet(pc.game, pc.game, said_version) == HomeLeave::Own);
  for (const HomeLeave s : {HomeLeave::Gone, HomeLeave::YoursLeft, HomeLeave::NotThere, HomeLeave::Own, HomeLeave::Kept,
                            HomeLeave::InUse}) {
    CHECK_FALSE(eldennet_remove_text(s).empty());
    CHECK(eldennet_remove_text(s).size() <= 240);  // the window's two lines
  }
}

TEST_CASE("an exchange cut short is finished or taken back by the next start") {
  Pc pc;
  release(pc.game, kOld);
  write_file(pc.home / "plugins" / "plugin.toml", "theirs");
  fs::rename(pc.home, pc.game / kHomeAside);  // stopped between the two renames
  release(pc.dir.path() / "half", kNew);
  fs::rename(pc.dir.path() / "half" / "EldenNet", pc.game / kHomeIncoming);
  CHECK(pc.run().step == HomeStep::Updated);
  pc.whole();
  CHECK(read_file(pc.home / "plugins" / "plugin.toml") == "theirs");
  CHECK_FALSE(fs::exists(pc.game / kHomeAside));
}

TEST_CASE("an update of the launcher's own folder that was cut short is put right by its next start") {
  const auto stopped = [](Pc& pc) {
    release(pc.game, kOld);
    write_file(pc.home / "plugins" / "plugin.toml", "theirs");
    CHECK_FALSE(left_part_way(pc.game));
    CHECK_FALSE(recover_eldennet(pc.game));
    fs::rename(pc.home, pc.game / kHomeAside);
  };
  const auto clean = [](const Pc& pc) {
    CHECK_FALSE(left_part_way(pc.game));
    CHECK(read_file(pc.home / "plugins" / "plugin.toml") == "theirs");
  };
  // Between the two renames: the old one comes back, whole.
  Pc between;
  stopped(between);
  release(between.dir.path() / "half", kNew);
  fs::rename(between.dir.path() / "half" / "EldenNet", between.game / kHomeIncoming);
  CHECK(left_part_way(between.game));
  CHECK(recover_eldennet(between.game));
  clean(between);
  CHECK(read_file(between.home / "eldennet.dll") == "0.1.0-prealpha.12 dll");
  CHECK_FALSE(of_two_versions(between.game));

  // The new folder in its place, the player's not across yet, and the new program half copied.
  Pc after;
  stopped(after);
  release(after.dir.path() / "half", kNew);
  fs::rename(after.dir.path() / "half" / "EldenNet", after.home);
  write_file(after.game / "EldenNet.exe.eldennet-new", "0.2.0 pro");
  CHECK(recover_eldennet(after.game));
  clean(after);
  CHECK(read_file(after.home / "eldennet.dll") == "0.2.0 dll");
  CHECK(of_two_versions(after.game));  // for the window to say: the program is the one before

  // What is the player's alone, left beside by an update that went well, is no such thing to do.
  Pc theirs;
  release(theirs.game, kOld);
  write_file(theirs.game / kHomeAside / "note.txt", "somebody's");
  CHECK_FALSE(recover_eldennet(theirs.game));
  CHECK(read_file(theirs.game / kHomeAside / "note.txt") == "somebody's");
}

TEST_CASE("SHA256SUMS: names below the top alone, and nothing of a list that isn't one") {
  const std::string sum(64, 'a');
  const auto one = read_sums(sum + "  EldenNet/gal/a.toml\r\n\n");
  REQUIRE(one.has_value());
  REQUIRE(one->size() == 1);
  CHECK(one->front().name == "EldenNet/gal/a.toml");
  CHECK(one->front().sha256[31] == 0xAA);
  for (const char* name : {"../a", "EldenNet/../../a", "/a", "a//b", "a/", "C:a", "a\\b", "./a", "a.", "a b ", "a*"}) {
    CAPTURE(name);
    CHECK_FALSE(read_sums(sum + "  " + name + "\n").has_value());
  }
  CHECK_FALSE(read_sums("").has_value());
  CHECK_FALSE(read_sums(sum + " EldenNet/a\n").has_value());
  CHECK_FALSE(read_sums(std::string(64, 'g') + "  EldenNet/a\n").has_value());
}

TEST_CASE("versions: numbers by their size, a word before the version it leads to, the words in their order") {
  const std::vector<std::string> rising = {"0.1.0-spike.9",
                                           "0.1.0-lodestar.67",
                                           "0.1.0-prealpha.9",
                                           "0.1.0-prealpha.12",
                                           "0.1.0-alpha.1",
                                           "0.1.0-beta.1",
                                           "0.1.0-beta.2",
                                           "0.1.0-rc.1",
                                           "0.1.0",
                                           "0.1.1-prealpha.1",
                                           "0.9.0",
                                           "0.10.0",
                                           "1.0.0"};
  for (std::size_t i = 0; i < rising.size(); ++i) {
    for (std::size_t j = 0; j < rising.size(); ++j) {
      CAPTURE(rising[i]);
      CAPTURE(rising[j]);
      CHECK(compare_versions(rising[i], rising[j]) == (i < j ? -1 : i > j ? 1 : 0));
    }
  }
  for (const char* no : {"", "1", "1.0", "1.0.0.0", "1.0.x", "1.0.0-nightly.1", "1.0.0-beta.x", "dev"}) {
    CAPTURE(no);
    CHECK_FALSE(compare_versions(no, "1.0.0").has_value());
  }
  // A developer's own label is the same version as itself, whatever its word.
  CHECK(compare_versions("0.1.0-devkit.12", "0.1.0-devkit.12") == 0);
  CHECK_FALSE(compare_versions("0.1.0-devkit.12", "0.1.0-devkit.13").has_value());
  CHECK_FALSE(compare_versions("", "").has_value());
}

TEST_CASE("the version of a program of ours is its ProductVersion, and nobody else's is read") {
  en::gal::test::FakeImageSpec spec;
  spec.sections.push_back(
      en::gal::test::FakeSection{".text", en::gal::test::kCode, std::vector<std::uint8_t>(64, 0xCC), 0});
  spec.version = en::gal::test::FakeVersion{};
  spec.version->product_version_text = u"0.1.0-prealpha.13";
  const auto written = [&](const char* name) {
    static const TempDir dir;
    const auto bytes = en::gal::test::build(spec).file;
    const fs::path file = dir.path() / name;
    write_file(file, std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    return file;
  };
  CHECK_FALSE(our_version(written("another.dll")).has_value());
  spec.version->product_name = u"EldenNet";
  CHECK(our_version(written("eldennet.dll")) == "0.1.0-prealpha.13");
}
