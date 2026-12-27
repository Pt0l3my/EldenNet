// A new version of EldenNet by the launcher's Updates page (update.hpp).
#include "en/launcher/update.hpp"

#include <doctest.h>

#include <map>
#include <span>
#include <string>
#include <tuple>

#include "en/launcher/graceui.hpp"
#include "en/launcher/sha256.hpp"
#include "support.hpp"
#include "zip_file.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using en::launcher::test::In;
using en::launcher::test::read_file;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;
using en::launcher::test::zip_of;
using update::Given;
using update::Verdict;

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

using Files = std::map<std::string, std::string>;
Files files_of(const std::string& version) {
  return {{"EldenNet.exe", version + " program"},
          {"EldenNet/eldennet.dll", version + " dll"},
          {"EldenNet/gal/builds.toml", "builds of " + version},
          {"GraceUI/graceui.dll", "another's"}};
}
std::string sums_of(const Files& files) {
  std::string sums;
  for (const auto& [name, bytes] : files) sums += sha_hex(bytes) + "  " + name + "\n";
  return sums;
}
// The download as it is packed: all in one folder.
std::string download(const Files& files, const std::string& sums, const Files& beside = {}) {
  std::vector<In> in;
  for (const auto& [name, bytes] : files) in.push_back({"EldenNet/" + name, bytes});
  in.push_back({"EldenNet/EldenNet/SHA256SUMS", sums});
  for (const auto& [name, bytes] : beside) in.push_back({name, bytes});
  return zip_of(in);
}
std::string download(const std::string& version) { return download(files_of(version), sums_of(files_of(version))); }

void unpacked(const fs::path& top, const std::string& version) {
  const Files files = files_of(version);
  for (const auto& [name, bytes] : files) write_file(grace_path(top, name), bytes);
  write_file(top / "EldenNet" / "SHA256SUMS", sums_of(files));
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
  fs::path home = dir.path() / "EldenNet";
  fs::path file = dir.path() / "download.zip";
  Pc() { unpacked(home, "0.2.0"); }
  Given give(const std::string& zip) {
    write_file(file, zip);
    return update::take_in(file, home, "0.2.0", said_version);
  }
  [[nodiscard]] bool clean() const { return !fs::exists(home / update::kUnpackFolder); }
};

}  // namespace

TEST_CASE("GitHub's list: the newest is told by its version, and only versions of ours count") {
  const std::string sum(64, 'a');
  const auto all = update::read_releases(R"([
    {"tag_name": "v0.1.0-prealpha.9", "published_at": "2026-12-01T10:00:00Z", "prerelease": true},
    {"tag_name": "v0.1.0-prealpha.14", "published_at": "2026-12-27T10:00:00Z", "prerelease": true, "assets": [
      {"name": "EldenNet.zip", "digest": "sha256:)" + sum + R"("}, {"name": "x", "digest": null}, 7,
      {"digest": "sha256:short"}, {"digest": "sha512:)" + sum + R"("}]},
    {"tag_name": "v0.2.0", "draft": true},
    {"tag_name": "lore-notes", "published_at": "2027-01-01T10:00:00Z"},
    {"tag_name": "v9.9.9/../../elsewhere"},
    {"tag_name": 5}, "words", {}])");
  REQUIRE(all.has_value());
  REQUIRE(all->size() == 2);
  const update::Release* const r = update::newest(*all);
  REQUIRE(r != nullptr);
  CHECK(r->version == "0.1.0-prealpha.14");
  CHECK(r->day == "2026-12-27");
  CHECK(r->test);
  CHECK(r->sums.size() == 1);
  CHECK(r->sums[0][0] == 0xAA);
  CHECK(r->page() == "https://github.com/Pt0l3my/EldenNet/releases/tag/v0.1.0-prealpha.14");

  const auto none = update::read_releases("[]");
  REQUIRE(none.has_value());
  CHECK(update::newest(*none) == nullptr);
  for (const char* bad : {"", "{}", "[", R"({"message": "Not Found"})", "null"}) {
    CAPTURE(bad);
    CHECK_FALSE(update::read_releases(bad).has_value());
  }
  // A version without a word is the later one, wherever it stands; a day that isn't one is left out.
  const auto full = update::read_releases(R"([{"tag_name": "v1.0.0", "published_at": "soon, we hope"}, {"tag_name": "1.0.0-rc.3"}])");
  REQUIRE(full.has_value());
  CHECK(update::newest(*full)->version == "1.0.0");
  CHECK_FALSE(update::newest(*full)->test);
  CHECK(update::newest(*full)->day.empty());
}

TEST_CASE("a file the player gave: newer, the same, older") {
  Pc pc;
  Given g = pc.give(download("0.3.0"));
  CHECK(g.verdict == Verdict::Newer);
  CHECK(update::usable(g.verdict));
  CHECK(g.version == "0.3.0");
  CHECK(g.top == pc.home / "EldenNet.update" / "EldenNet");
  CHECK(read_file(g.top / "EldenNet" / "gal" / "builds.toml") == "builds of 0.3.0");
  CHECK(read_file(pc.home / "EldenNet.exe") == "0.2.0 program");  // nothing of the one that runs is touched
  CHECK(update::text(g, "0.2.0", nullptr) ==
        "EldenNet 0.3.0, newer than yours. To see whether it is the file published on GitHub, press Look for a new "
        "version.");
  // What it is to GitHub is said only with GitHub's list at hand.
  std::vector<update::Release> list{{.version = "0.3.0", .day = {}, .test = false, .sums = {g.sha256}, .tag = "v0.3.0"}};
  CHECK(update::text(g, "0.2.0", &list).ends_with("It is the file published on GitHub."));
  list[0].sums[0][31] ^= 1;
  CHECK(update::text(g, "0.2.0", &list).ends_with("use it only if you know who gave it to you."));

  // The library's version counts, not the program's.
  Files old_way = files_of("0.3.0-rc.1");
  old_way["EldenNet.exe"] = "0.3.0 program";
  g = pc.give(download(old_way, sums_of(old_way)));
  CHECK(g.verdict == Verdict::Newer);
  CHECK(g.version == "0.3.0-rc.1");

  g = pc.give(download("0.2.0"));
  CHECK(g.verdict == Verdict::Same);
  CHECK_FALSE(pc.clean());
  g = pc.give(download("0.2.0-rc.1"));
  CHECK(g.verdict == Verdict::Older);
  CHECK(g.version == "0.2.0-rc.1");
  CHECK(g.top.empty());
  CHECK(pc.clean());  // the one unpacked before is gone with it
  CHECK(update::text(g, "0.2.0", &list).find("is older than yours (0.2.0)") != std::string::npos);
}

TEST_CASE("a file the player gave: not ours, or damaged") {
  Pc pc;
  const Files files = files_of("0.3.0");
  const auto verdict = [&](const std::string& zip) {
    const Given g = pc.give(zip);
    CHECK(pc.clean());
    CHECK(g.top.empty());
    CHECK_FALSE(update::usable(g.verdict));
    CHECK_FALSE(update::text(g, "0.2.0", nullptr).empty());
    return g.verdict;
  };
  CHECK(verdict("no zip at all, only words of some length") == Verdict::NotOurs);
  CHECK(verdict(zip_of({{"readme.txt", "another mod"}})) == Verdict::NotOurs);
  CHECK(verdict(zip_of({{"EldenNet/EldenNet.exe", "0.3.0 program"}})) == Verdict::NotOurs);
  CHECK(verdict(download(files, sums_of(files), {{"beside.txt", "outside the one folder"}})) == Verdict::NotOurs);
  // A file changed, one missing, one that the list doesn't name, and a list that isn't one.
  Files other = files;
  other["EldenNet/gal/builds.toml"] = "changed";
  CHECK(verdict(download(other, sums_of(files))) == Verdict::Damaged);
  other = files;
  other.erase("GraceUI/graceui.dll");
  CHECK(verdict(download(other, sums_of(files))) == Verdict::Damaged);
  CHECK(verdict(download(files, sums_of(files), {{"EldenNet/EldenNet/extra.dll", "who put this here"}})) == Verdict::Damaged);
  CHECK(verdict(download(files, "not a list")) == Verdict::Damaged);
  // A program or a library that isn't EldenNet's.
  for (const char* name : {"EldenNet/eldennet.dll", "EldenNet.exe"}) {
    other = files;
    other[name] = "says nothing";
    CHECK(verdict(download(other, sums_of(other))) == Verdict::NotOurs);
  }
  // The file itself gone, and a name that leads out.
  fs::remove(pc.file);
  CHECK(update::take_in(pc.file, pc.home, "0.2.0", said_version).verdict == Verdict::Damaged);
  CHECK(verdict(download(files, sums_of(files), {{"EldenNet/../../up.txt", "x"}})) == Verdict::NotOurs);
  CHECK_FALSE(fs::exists(pc.dir.path().parent_path() / "up.txt"));
}

TEST_CASE("the new version takes the old one's place, and what isn't EldenNet's stays") {
  Pc pc;
  write_file(pc.home / "EldenNet" / "plugins" / "mine" / "plugin.toml", "the player's");
  write_file(pc.home / "EldenNet" / "note.txt", "the player's too");
  const Given g = pc.give(download("0.3.0"));
  REQUIRE(update::usable(g.verdict));
  const update::Done d = update::put(g.top, pc.home, GraceFor::Launcher, said_version);
  CHECK(d.ok());
  CHECK(d.eldennet.step == HomeStep::Updated);
  CHECK(d.eldennet.from == "0.2.0");
  CHECK(read_file(pc.home / "EldenNet.exe") == "0.3.0 program");
  CHECK(read_file(pc.home / "EldenNet" / "eldennet.dll") == "0.3.0 dll");
  CHECK(read_file(pc.home / "EldenNet" / "plugins" / "mine" / "plugin.toml") == "the player's");
  CHECK_FALSE(d.eldennet.aside.empty());
  CHECK(read_file(pc.home / d.eldennet.aside / "note.txt") == "the player's too");
  CHECK(update::text(d).starts_with("EldenNet is now 0.3.0."));
  CHECK(update::clear(pc.home));
  CHECK(pc.clean());

  // The same version again mends what is damaged; the one before it isn't put over it.
  write_file(pc.home / "EldenNet" / "eldennet.dll", "0.3.0 dll, damaged");
  write_file(pc.file, download("0.3.0"));
  const Given again = update::take_in(pc.file, pc.home, "0.3.0", said_version);
  CHECK(again.verdict == Verdict::Same);
  CHECK(update::put(again.top, pc.home, GraceFor::Launcher, said_version).eldennet.step == HomeStep::Repaired);
  CHECK(read_file(pc.home / "EldenNet" / "eldennet.dll") == "0.3.0 dll");
  CHECK(update::take_in(pc.file, pc.home, "0.4.0", said_version).verdict == Verdict::Older);
}

TEST_CASE("an update's GraceUI: over any in the launcher's own folder, and never over a newer one in the game's") {
  // Invented versions, above any floor of EldenNet's for a long while.
  const auto with_grace = [](Files files, const std::string& version) {
    const std::string dll = "graceui " + version;
    files["GraceUI/graceui.dll"] = dll;
    files["GraceUI/graceui.toml"] = "graceui = \"" + version + "\"\nabi = [1, 26]\n[files]\n\"graceui.dll\" = " +
                                    "{ size = " + std::to_string(dll.size()) + ", sha256 = \"" + sha_hex(dll) +
                                    "\" }\n";
    return files;
  };
  const Files files = with_grace(files_of("0.3.0"), "0.9.172");
  for (const auto& [whose, there, stays] : {std::tuple{GraceFor::Game, "0.9.173", true},
                                            std::tuple{GraceFor::Game, "0.9.171", false},
                                            std::tuple{GraceFor::Launcher, "0.9.173", false}}) {
    CAPTURE(there);
    Pc pc;
    for (const auto& [name, bytes] : with_grace({}, there)) write_file(grace_path(pc.home, name), bytes);
    const Given g = pc.give(download(files, sums_of(files)));
    REQUIRE(update::usable(g.verdict));
    const update::Done d = update::put(g.top, pc.home, whose, said_version);
    CHECK(d.whole());
    CHECK(d.graceui.step == (stays ? GraceStep::Kept : GraceStep::Updated));
    CHECK(read_file(pc.home / "GraceUI" / "graceui.dll") == std::string("graceui ") + (stays ? there : "0.9.172"));
    CHECK(read_file(pc.home / "EldenNet.exe") == "0.3.0 program");
  }
}

TEST_CASE("what is said after an update: never less than what stayed as it was") {
  constexpr std::size_t kNoteRoom = 247;  // the two lines of the window's note, by test_home's measure of a letter
  update::Done d;
  d.eldennet.step = HomeStep::Updated;
  d.eldennet.to = "0.3.0";
  for (const GraceStep s : {GraceStep::NotCarried, GraceStep::Kept, GraceStep::Installed, GraceStep::Updated, GraceStep::Repaired}) {
    d.graceui.step = s;
    CHECK(d.whole());
    CHECK(update::text(d) == "EldenNet is now 0.3.0.");
  }
  for (const GraceStep s : {GraceStep::CarriedBad, GraceStep::KeptLink, GraceStep::Failed}) {
    d.graceui.step = s;
    CHECK(d.ok());
    CHECK_FALSE(d.whole());
    CHECK(update::text(d).starts_with("EldenNet is now 0.3.0. Its GraceUI isn't in place ("));
    update::Done longest = d;
    longest.eldennet.to = "0.1.0-prealpha.14";
    longest.eldennet.aside = kHomeAside;
    CHECK(update::text(longest).size() <= kNoteRoom);
  }
  d.eldennet.step = HomeStep::Failed;
  for (const char* const at : {"in_use", "program"}) {
    d.eldennet.failed_at = at;
    CHECK_FALSE(d.whole());
    CHECK(update::text(d).find("still running") != std::string::npos);
    CHECK(update::text(d).find("write-protected") != std::string::npos);
  }
  // Closing the game mends none of these.
  for (const HomeStep s : {HomeStep::CarriedBad, HomeStep::KeptNewer, HomeStep::KeptUnknown, HomeStep::KeptLink}) {
    d.eldennet.step = s;
    CHECK(update::text(d).find("Close") == std::string::npos);
  }
}

TEST_CASE("what the page says of GitHub's list, for the version that runs") {
  const auto list = update::read_releases(R"([{"tag_name": "v0.3.0-beta.1", "published_at": "2026-12-06T10:00:00Z"}])");
  REQUIRE(list.has_value());
  update::Found f = update::text(list, "0.2.0");
  CHECK(f.title == "New: 0.3.0-beta.1");
  CHECK(f.detail == "Published on 6 December 2026. A test version.");
  CHECK(f.page.ends_with("/v0.3.0-beta.1"));
  CHECK(update::text(list, "0.3.0-beta.1").title == "You have the newest one");
  f = update::text(list, "0.3.0");
  CHECK(f.title == "Yours is newer");
  CHECK(f.detail == "The newest there is 0.3.0-beta.1.");
  f = update::text(std::vector<update::Release>{}, "0.3.0");
  CHECK(f.title == "Nothing published yet");
  CHECK(f.page.empty());
  f = update::text(std::nullopt, "0.3.0");
  CHECK(f.title == "GitHub can't be reached");
  CHECK(f.page.empty());
  for (const std::uint32_t wait : {403U, 429U}) {
    CHECK(update::text(std::nullopt, "0.3.0", wait).title == "GitHub asks to wait a while");
  }
  CHECK(update::text(std::nullopt, "0.3.0", 500).title == "GitHub can't be reached");
  CHECK(update::text(std::vector<update::Release>{{.version = "9.0.0", .day = {}, .test = false, .sums = {}, .tag = "v9.0.0"}}, "0.3.0")
            .detail.empty());
}

TEST_CASE("the launcher's own look: once a day at most, and what it found is said until it is had") {
  CHECK(update::day_of("20261226-131500") == "2026-12-26");
  CHECK(update::day_of("2026").empty());
  CHECK(update::day_of("pigeons-131500").empty());
  CHECK(update::look_is_due(true, "", "2026-12-26"));
  CHECK(update::look_is_due(true, "2026-12-25", "2026-12-26"));
  CHECK_FALSE(update::look_is_due(true, "2026-12-26", "2026-12-26"));
  CHECK_FALSE(update::look_is_due(false, "2026-12-25", "2026-12-26"));  // the tick taken away
  CHECK_FALSE(update::look_is_due(true, "", ""));                       // no day to write down
  CHECK(update::look_is_due(true, "2027-01-01", "2026-12-26"));         // a clock put back: once more, then not again that day

  const update::Found f = update::seen("0.1.0-prealpha.15", "0.1.0-prealpha.14", "2026-12-26");
  CHECK(f.title == "New: 0.1.0-prealpha.15");
  CHECK(f.detail == "EldenNet found it on 26 December 2026.");
  CHECK(f.page == update::kPage);
  CHECK(update::seen("0.1.0-prealpha.15", "0.1.0-prealpha.14", "").detail.empty());
  CHECK(update::seen("0.1.0-prealpha.15", "0.1.0-prealpha.15", "2026-12-26").title.empty());  // had since
  CHECK(update::seen("", "0.1.0-prealpha.15", "2026-12-26").title.empty());
}

TEST_CASE("the new program's word for the window it starts") {
  const TempDir dir;
  CHECK_FALSE(update::told(dir.path()).has_value());
  CHECK_FALSE(update::tell(dir.path(), {true, "no folder to leave it in"}));
  fs::create_directories(dir.path() / update::kUnpackFolder);
  CHECK(update::tell(dir.path(), {true, "EldenNet is now 0.3.0."}));
  auto t = update::told(dir.path());
  REQUIRE(t.has_value());
  CHECK(t->good);
  CHECK(t->text == "EldenNet is now 0.3.0.");
  CHECK(update::tell(dir.path(), {false, "two\nlines"}));
  t = update::told(dir.path());
  REQUIRE(t.has_value());
  CHECK_FALSE(t->good);
  CHECK(t->text == "two\nlines");
  for (const char* bad : {"", "good", "good\n", "fine\nwords"}) {
    write_file(dir.path() / update::kUnpackFolder / "told.txt", bad);
    CHECK_FALSE(update::told(dir.path()).has_value());
  }
  CHECK(update::clear(dir.path()));
  CHECK_FALSE(update::told(dir.path()).has_value());
}
