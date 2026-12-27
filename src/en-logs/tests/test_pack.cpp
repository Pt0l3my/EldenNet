// What goes into the archive of all logs and what never does, on a disk (win/pack.cpp). That the archive itself gives
// back what went in is test_archive.cpp's; here its header's names are read.
#include <filesystem>
#include <fstream>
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
  w.write("steps/invented-1/shots/a.jpg", std::string(5000, 'j'));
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
                               "steps/invented-1/notes.txt", "steps/invented-1/shots/a.jpg"}) {
    CAPTURE(in);
    CHECK(holds(made, in));
  }
  for (const char* const never : {"secrets.toml", "one.dmp", "settings.json", "job.toml", ".7z", ".part"}) {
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
    // Out of the way first: Wine, as Windows before 2018, puts nothing in an open file's place.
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
