// What goes into the archive of all logs and what never does, on a disk (win/pack.cpp). That the archive itself gives
// back what went in is test_archive.cpp's; here its header's names are read.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <windows.h>

#include <doctest.h>
#include "en/logs/pack.hpp"

namespace {

namespace fs = std::filesystem;
using namespace en::logs;

// A player's folder and a game's, gone with the case.
struct World {
  fs::path at = fs::current_path() / (L"pack-" + std::to_wstring(GetCurrentProcessId()));
  World() {
    std::error_code ec;
    fs::remove_all(at, ec);
    fs::create_directories(at / "logs");
  }
  ~World() {
    std::error_code ec;
    fs::remove_all(at, ec);
  }
  World(const World&) = delete;
  World& operator=(const World&) = delete;
  void write(const char* name, const std::string& text) const {
    fs::create_directories((at / name).parent_path());
    std::ofstream(at / name, std::ios::binary) << text;
  }
  [[nodiscard]] Places places() const {
    return {(at / "logs").wstring(), (at / "crashes").wstring(), (at / "steps").wstring(), (at / "user").wstring()};
  }
  [[nodiscard]] std::vector<std::string> archives() const {
    std::vector<std::string> out;
    for (const auto& e : fs::directory_iterator(at / "logs")) {
      const std::string name = e.path().filename().string();
      if (name.starts_with("EldenNet-logs-")) out.push_back(name);
    }
    return out;
  }
  [[nodiscard]] std::string read(const std::string& name) const {
    std::ifstream f(at / "logs" / name, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
  }
};

// Whether the archive's header names a file.
bool holds(const std::string& archive, const std::string& name) {
  std::string wide;
  for (const char c : name) (wide += c) += '\0';
  wide += std::string(2, '\0');
  return archive.find(wide) != std::string::npos;
}

Ask ask(const World& w) {
  Ask a;
  a.places = w.places();
  a.label = "0.1.0-invented.1";
  return a;
}

}  // namespace

TEST_CASE("pack: the logs, the crash records, GraceUI's and a test's answers go in, and nothing else does") {
  const World w;
  w.write("logs/eldennet.log", "ELDENNET start\n");
  w.write("logs/launcher.1.log", "LAUNCHER start\n");
  w.write("logs/requests.log", "invented words\n");
  w.write("logs/secrets.toml", "key = 'invented'\n");
  w.write("logs/EldenNet-logs-0.0.1-2020-01-01-000000.7z", "an old one");
  w.write("logs/EldenNet-logs-0.0.1-2020-01-01-000001.part", "cut off");
  w.write("crashes/one.json", "{}\n");
  w.write("crashes/one.dmp", "never");
  w.write("user/graceui.log", "GRACE start\n");
  w.write("user/graceui-previous.log", "GRACE start\n");
  w.write("user/settings.json", "{}\n");
  w.write("steps/invented-1/answers.jsonl", "{}\n");
  w.write("steps/invented-1/notes.txt", "a note\n");
  w.write("steps/invented-1/job.toml", "x = 1\n");
  w.write("steps/invented-1/shots/shot-000001000-press.jpg", std::string(5000, 'j'));
  w.write("steps/invented-1/shots/holiday.jpg", "x");  // which the tester put there
  const There there = look(w.places());
  CHECK(there.files == 9);
  CHECK(there.bytes == 15 + 15 + 15 + 3 + 12 + 12 + 3 + 7 + 5000);

  std::uint64_t last = 0;
  Ask a = ask(w);
  a.tell = [&](std::uint64_t done, std::uint64_t whole) {
    CHECK(done >= last);
    CHECK(whole == there.bytes);
    last = done;
  };
  const Packed p = pack(a);
  REQUIRE(p.ok);
  CHECK(last == there.bytes);
  CHECK(p.files == 9);
  CHECK(p.unread == 0);
  CHECK(p.pictures == 1);
  CHECK(p.left == 0);
  CHECK(p.unpacked == there.bytes);
  CHECK(p.data.empty());
  CHECK(p.file.starts_with("EldenNet-logs-0.1.0-invented.1-20"));
  CHECK(w.archives() == std::vector<std::string>{p.file});  // the old ones are gone
  const std::string made = w.read(p.file);
  CHECK(made.size() == p.bytes);
  for (const char* const in : {"eldennet.log", "launcher.1.log", "requests.log", "crashes/one.json",
                               "GraceUI/graceui.log", "GraceUI/graceui-previous.log", "steps/invented-1/answers.jsonl",
                               "steps/invented-1/notes.txt", "steps/invented-1/shots/shot-000001000-press.jpg"}) {
    CAPTURE(in);
    CHECK(holds(made, in));
  }
  for (const char* const never : {"secrets.toml", "one.dmp", "settings.json", "job.toml", "holiday", ".7z", ".part"}) {
    CAPTURE(never);
    CHECK_FALSE(holds(made, never));
  }
}

TEST_CASE("pack: a forget while it is made, by this program or another, and nothing of it stays") {
  const World w;
  w.write("logs/eldennet.log", "ELDENNET start\n");
  w.write("logs/requests.log", "invented words\n");
  Ask a = ask(w);
  a.tell = [&](std::uint64_t, std::uint64_t) { DeleteFileW((w.at / "logs" / "requests.log").c_str()); };
  SUBCASE("in the folder") {}
  SUBCASE("and a new one by its name at once") {  // (moved off here, for Wine keeps an open file's name as it goes)
    bool once = false;
    a.tell = [&, once](std::uint64_t, std::uint64_t) mutable {
      if (std::exchange(once, true)) return;
      CHECK(MoveFileExW((w.at / "logs" / "requests.log").c_str(), (w.at / "gone").c_str(), 0) != 0);
      w.write("logs/requests.log", "a new call\n");
    };
  }
  SUBCASE("in memory") { a.in_memory = 1u << 20; }
  const Packed p = pack(a);
  CHECK_FALSE(p.ok);
  CHECK(p.data.empty());
  CHECK(p.file.empty());
  CHECK(w.archives().empty());
}

TEST_CASE("pack: a full log that its writer puts aside meanwhile is no forget") {
  const World w;
  w.write("logs/requests.log", "invented words\n");
  bool anew = false;
  SUBCASE("the first") {}
  SUBCASE("with one put aside before, and a new one begun") {
    w.write("logs/requests.1.log", "older words\n");
    anew = true;
  }
  Ask a = ask(w);
  bool once = false;
  a.tell = [&](std::uint64_t, std::uint64_t) {
    if (std::exchange(once, true)) return;
    // Out of the way first: Wine puts nothing in an open file's place.
    if (anew) CHECK(MoveFileExW((w.at / "logs" / "requests.1.log").c_str(), (w.at / "gone").c_str(), 0) != 0);
    CHECK(MoveFileExW((w.at / "logs" / "requests.log").c_str(), (w.at / "logs" / "requests.1.log").c_str(),
                      MOVEFILE_REPLACE_EXISTING) != 0);
    if (anew) w.write("logs/requests.log", "a new call\n");
  };
  const Packed p = pack(a);
  CHECK(p.ok);
  CHECK(w.archives().size() == 1);
}

TEST_CASE("pack: stopped, it leaves nothing; and one that is too large for memory goes into the folder") {
  const World w;
  w.write("logs/eldennet.log", std::string(200'000, 'x') + "\n");
  Ask a = ask(w);
  SUBCASE("stopped") {
    a.stop = [] { return true; };
    CHECK_FALSE(pack(a).ok);
    CHECK(w.archives().empty());
  }
  SUBCASE("in memory") {
    a.in_memory = 1u << 20;
    const Packed p = pack(a);
    REQUIRE(p.ok);
    CHECK(p.data.size() == p.bytes);
    CHECK(holds(std::string(p.data.begin(), p.data.end()), "eldennet.log"));
    CHECK(w.archives().empty());
  }
  SUBCASE("too large for it") {
    a.in_memory = 40;
    const Packed p = pack(a);
    REQUIRE(p.ok);
    CHECK(p.data.empty());
    CHECK(w.archives() == std::vector<std::string>{p.file});
  }
}

TEST_CASE("pack: a log that another program holds for itself is left out and counted; no log at all makes no archive") {
  const World w;
  CHECK(look(w.places()).files == 0);
  const Packed none = pack(ask(w));
  CHECK_FALSE(none.ok);
  CHECK(none.files == 0);
  CHECK(w.archives().empty());

  w.write("logs/eldennet.log", "ELDENNET start\n");
  w.write("logs/held.log", "ELDENNET start\n");
  const HANDLE h =
      CreateFileW((w.at / "logs" / "held.log").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  REQUIRE(h != INVALID_HANDLE_VALUE);
  const Packed p = pack(ask(w));
  CloseHandle(h);
  CHECK(p.ok);
  CHECK(p.files == 1);
  CHECK(p.unread == 1);
}

TEST_CASE("pack: a folder of the caller's goes in whole and never a save, a dump or the keys; and single files") {
  const World w;
  w.write("logs/eldennet.log", "ELDENNET start\n");
  w.write("probe/invented-job/answers.jsonl", "{}\n");
  w.write("probe/invented-job/report.json", "{}\n");
  w.write("probe/invented-job/sheet.html", "stays here");
  w.write("probe/invented-job/shots/step-1.jpg", std::string(700, 'j'));
  w.write("probe/invented-job/again-2/report.json", "{}\n");
  w.write("probe/invented-job/again-2/sheet.html", "stays here");
  w.write("probe/invented-job/again-2/shots/step-1.jpg", std::string(800, 'j'));
  w.write("probe/invented-job/ER0000.sl2", "a save");
  w.write("probe/invented-job/before/er0000.SL2.bak", "a save");
  w.write("probe/invented-job/game.dmp", "a dump");
  w.write("probe/invented-job/secrets.toml", "key = 'invented'\n");
  w.write("probe/invented-job/old.7z", "an old one");
  w.write("probe/other-job/report.json", "{}\n");
  w.write("start.log", "a start\n");
  w.write("ER0000.sl2", "a save");
  Ask a = ask(w);
  a.whole = (w.at / "probe" / "invented-job").wstring();
  a.without = {"Sheet.html"};
  a.files = {{(w.at / "start.log").wstring(), "start-files.log"},
             {(w.at / "none.json").wstring(), "newest.json"},
             {(w.at / "ER0000.sl2").wstring(), "notes.txt"}};
  std::string under = "round/", made;
  std::vector<std::string> in = {"eldennet.log"};
  SUBCASE("beside the logs") {
    const Packed p = pack(a);
    REQUIRE(p.ok);
    CHECK(p.files == 7);
    CHECK(p.unread == 1);  // the one that isn't there
    CHECK(p.pictures == 2);
    made = w.read(p.file);
  }
  SUBCASE("alone, by a name of its own, with no logs folder") {
    a.places = {};
    CHECK_FALSE(pack(a).ok);  // nowhere to put it
    a.whole_as = under = "invented-job";
    under += '/';
    a.folder = (w.at / "user").wstring();
    fs::create_directories(w.at / "user");
    const Packed p = pack(a);
    REQUIRE(p.ok);
    CHECK(p.files == 6);
    made = w.read("../user/" + p.file);
    CHECK(made.size() == p.bytes);
    CHECK(std::distance(fs::directory_iterator(w.at / "user"), fs::directory_iterator()) == 1);
    CHECK_FALSE(holds(made, "eldennet.log"));
    in.clear();
  }
  for (const char* const name : {"answers.jsonl", "report.json", "shots/step-1.jpg", "again-2/report.json",
                                 "again-2/shots/step-1.jpg"}) {
    in.push_back(under + name);
  }
  in.emplace_back("start-files.log");
  for (const std::string& name : in) {
    CAPTURE(name);
    CHECK(holds(made, name));
  }
  for (const char* const never : {".sl2", ".SL2.bak", ".dmp", "secrets.toml", ".7z", "sheet.html", "newest.json",
                                  "notes.txt"}) {
    CAPTURE(never);
    CHECK_FALSE(holds(made, never));
  }
}

TEST_CASE("pack: of the caller's folder only the files they know as their own, and the others are counted") {
  const World w;
  w.write("job/report.json", "{}\n");
  w.write("job/my-save.rar", "the player's");
  w.write("job/shots/step-1.jpg", std::string(700, 'j'));
  w.write("job/shots/holiday.jpg", std::string(700, 'j'));
  w.write("job/again-2/report.json", "{}\n");
  w.write("job/sheet.html", "stays here");
  w.write("out/x", "");
  Ask a;
  a.whole = (w.at / "job").wstring();
  a.whole_as = "invented";
  a.without = {"sheet.html"};
  a.folder = (w.at / "out").wstring();
  a.name = "EldenNet-invented";
  std::vector<std::string> asked;
  a.takes = [&](std::string_view path) {
    asked.emplace_back(path);
    return path == "report.json" || path == "again-2/report.json" || path == "shots/step-1.jpg";
  };
  // What a pack that was cut off left in Windows' folder for such files.
  const fs::path part = fs::temp_directory_path() / "EldenNet-logs-0.0.1-2020-01-01-000001.part";
  std::ofstream(part, std::ios::binary) << "cut off";
  const Packed p = pack(a);
  REQUIRE(p.ok);
  CHECK_FALSE(fs::exists(part));
  CHECK(p.files == 3);
  CHECK(p.others == 2);
  std::sort(asked.begin(), asked.end());
  CHECK(asked == std::vector<std::string>{"again-2/report.json", "my-save.rar", "report.json", "shots/holiday.jpg",
                                          "shots/step-1.jpg"});
  const std::string made = w.read("../out/" + p.file);
  CHECK(holds(made, "invented/again-2/report.json"));
  CHECK(holds(made, "invented/shots/step-1.jpg"));
  CHECK_FALSE(holds(made, "my-save.rar"));
  CHECK_FALSE(holds(made, "holiday.jpg"));
}

TEST_CASE("pack: what one packed stream has no room for lies in the archive as it is") {
  const World w;
  w.write("logs/eldennet.log", std::string(50'000, 'x'));
  w.write("job/points.json", std::string(60'000, 'x'));
  w.write("job/report.json", std::string(40'000, 'x'));
  Ask a = ask(w);
  a.whole = (w.at / "job").wstring();
  const Packed all = pack(a);
  REQUIRE(all.ok);
  CHECK(all.bytes < 5'000);
  a.packed_most = 100'000;
  const Packed some = pack(a);
  REQUIRE(some.ok);
  CHECK(some.files == 3);
  CHECK(some.unpacked == 150'000);
  CHECK(some.bytes > 60'000);  // the points alone: the report, after them, still fits
  CHECK(some.bytes < 65'000);
}

TEST_CASE("pack: by a name and in a folder of the caller's it takes no other file's place, and none is removed") {
  const World w;
  w.write("logs/eldennet.log", "ELDENNET start\n");
  w.write("logs/EldenNet-logs-0.0.1-2020-01-01-000000.7z", "one of ours");
  w.write("out/EldenNet-invented.7z", "the player's");
  const auto in_out = [&] {
    std::vector<std::string> names;
    for (const auto& e : fs::directory_iterator(w.at / "out")) names.push_back(e.path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
  };
  Ask a = ask(w);
  a.name = "EldenNet-invented";
  SUBCASE("in a folder") {
    a.folder = (w.at / "out").wstring();
    const Packed second = pack(a), third = pack(a);
    REQUIRE(second.ok);
    REQUIRE(third.ok);
    CHECK(second.file == "EldenNet-invented-2.7z");
    CHECK(third.file == "EldenNet-invented-3.7z");
    CHECK(in_out() == std::vector<std::string>{"EldenNet-invented-2.7z", "EldenNet-invented-3.7z",
                                               "EldenNet-invented.7z"});
    CHECK(fs::file_size(w.at / "out" / "EldenNet-invented.7z") == 12);
    CHECK(fs::file_size(w.at / "out" / second.file) == second.bytes);
    CHECK(w.archives() == std::vector<std::string>{"EldenNet-logs-0.0.1-2020-01-01-000000.7z"});  // nor a part of it
    remove_archives(a.places.logs);
    CHECK(in_out().size() == 3);
  }
  SUBCASE("in the logs folder") {
    CHECK(pack(a).file == "EldenNet-invented.7z");
    CHECK(pack(a).file == "EldenNet-invented-2.7z");
    CHECK(w.archives().size() == 1);
    a.name.clear();
    REQUIRE(pack(a).ok);  // the next by our own name takes the place of the last by that name alone
    CHECK(w.archives().size() == 1);
    CHECK(fs::exists(w.at / "logs" / "EldenNet-invented.7z"));
    remove_archives(a.places.logs);  // a forget takes them all: each holds what was said
    CHECK(w.archives().empty());
    CHECK_FALSE(fs::exists(w.at / "logs" / "EldenNet-invented.7z"));
    CHECK_FALSE(fs::exists(w.at / "logs" / "EldenNet-invented-2.7z"));
    CHECK(fs::exists(w.at / "logs" / "eldennet.log"));
  }
  SUBCASE("in a folder, by our own name") {
    a.name.clear();
    a.folder = (w.at / "out").wstring();
    const Packed p = pack(a);
    REQUIRE(p.ok);
    CHECK(p.file.starts_with("EldenNet-logs-0.1.0-invented.1-20"));
    CHECK(in_out().size() == 2);
    CHECK(w.archives().size() == 1);
  }
  SUBCASE("a folder that isn't there") {
    a.folder = (w.at / "none").wstring();
    CHECK_FALSE(pack(a).ok);
    CHECK_FALSE(fs::exists(w.at / "none"));
    CHECK(w.archives().size() == 1);
  }
  SUBCASE("a forget meanwhile takes it from there too") {
    a.folder = (w.at / "out").wstring();
    w.write("logs/requests.log", "invented words\n");
    a.tell = [&](std::uint64_t, std::uint64_t) { DeleteFileW((w.at / "logs" / "requests.log").c_str()); };
    CHECK_FALSE(pack(a).ok);
    CHECK(in_out() == std::vector<std::string>{"EldenNet-invented.7z"});
    CHECK(w.archives().size() == 1);
  }
}

TEST_CASE("pack: the most of the pictures, in bytes, or all of them") {
  const World w;
  w.write("logs/eldennet.log", "ELDENNET start\n");
  for (int i = 0; i < 6; ++i) {
    w.write(("steps/invented-1/shots/shot-" + std::to_string(i) + ".jpg").c_str(), std::string(1000, 'j'));
  }
  Ask a = ask(w);
  a.whole = (w.at / "round").wstring();
  w.write("round/shots/a.jpg", std::string(1000, 'j'));
  a.pictures_most = 2500;
  const Packed some = pack(a);
  REQUIRE(some.ok);
  CHECK(some.pictures == 2);
  CHECK(some.left == 5);
  a.pictures_most = std::nullopt;
  const Packed all = pack(a);
  REQUIRE(all.ok);
  CHECK(all.pictures == 7);
  CHECK(all.left == 0);
}
