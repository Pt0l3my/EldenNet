#include <doctest.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "en/dk/install.hpp"
#include "invented.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace en::dk;
using invented::Bytes;
using invented::MemoryFile;
namespace fs = std::filesystem;

namespace {

const std::vector<invented::Pair>& pairs() {
  static const std::vector<invented::Pair> p = [] {
    invented::Rng rng(90);
    std::vector<invented::Pair> v;
    for (int i = 0; i < 3; ++i) v.emplace_back(rng, 257);
    return v;
  }();
  return p;
}

template <class T>
std::optional<FaultKind> kind(const en::proto::Expected<T, Fault>& e) {
  return e ? std::nullopt : std::optional(e.error().kind);
}

// An executable's worth of invented bytes with the first two keys in it, one in each usual form.
Bytes executable(invented::Rng& rng) {
  Bytes exe = invented::random_bytes(rng, 60'000);
  const std::string pem = pairs()[0].pem();
  for (std::size_t i = 0; i < pem.size(); ++i) exe[20'000 + i] = static_cast<std::byte>(pem[i]);
  const Bytes der = pairs()[1].der();
  std::copy(der.begin(), der.end(), exe.begin() + 40'000);
  return exe;
}

struct Made {
  std::vector<std::vector<invented::Stored>> files;
  std::vector<Bytes> index;
  std::vector<Bytes> data;
  Bytes exe;
};

// Four archives: the first key opens two of them, the second one, and the last was never encrypted. "/both" lies in
// the second and in the third.
Made make(invented::Rng& rng) {
  Made m;
  m.exe = executable(rng);
  for (unsigned i = 0; i < 4; ++i) {
    std::vector<invented::Stored> files;
    for (unsigned j = 0; j < 12; ++j) {
      files.push_back({"/a" + std::to_string(i) + "/f" + std::to_string(j), invented::random_bytes(rng, 50 + 7 * j), true,
                       j % 2 == 0});
    }
    if (i == 1 || i == 2) files.push_back({"/both", invented::random_bytes(rng, 40 + i), true, true});
    const invented::Packed p = invented::pack(rng, files, 3);
    const Bytes plain = invented::write(p.index).plain;
    m.index.push_back(i == 3 ? plain : pairs()[i == 2 ? 1 : 0].close_all(plain));
    m.data.push_back(p.data);
    m.files.push_back(std::move(files));
  }
  return m;
}

InstallFiles in_memory(const Made& m, std::vector<MemoryFile*>* indexes = nullptr) {
  InstallFiles f;
  f.executable = std::make_unique<MemoryFile>(m.exe);
  for (std::size_t i = 0; i < m.index.size(); ++i) {
    auto index = std::make_unique<MemoryFile>(m.index[i]);
    if (indexes != nullptr) indexes->push_back(index.get());
    f.archives.push_back({std::move(index), std::make_unique<MemoryFile>(m.data[i]), std::nullopt});
  }
  return f;
}

void write_file(const fs::path& path, const Bytes& bytes) {
  fs::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  REQUIRE(out.good());
}

// A folder of the test's own, taken away at the end.
struct Folder {
  fs::path path;
  explicit Folder(const char* name) : path(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  ~Folder() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

void read_all(const Install& game, const Made& m) {
  for (std::size_t i = 0; i < m.files.size(); ++i) {
    for (const invented::Stored& f : m.files[i]) {
      const auto e = game.find(f.path);
      REQUIRE(e);
      if (f.path != "/both") CHECK(e->archive() == i);
      const auto got = game.read(*e);
      REQUIRE(got);
      if (f.path != "/both" || i == 1) CHECK(got->bytes == f.bytes);  // the first archive that has it answers
    }
  }
}

}  // namespace

TEST_CASE("install: keys found, paired with their archives, and every file read by its path") {
  invented::Rng rng(91);
  const Made m = make(rng);
  auto made = open_install(in_memory(m));
  REQUIRE(made);
  const Install game = std::move(*made);  // what the archives point at stays where it is
  CHECK(game.archives() == 4);
  for (std::size_t i = 0; i < 4; ++i) CHECK_FALSE(game.fault(i));
  CHECK(game.fault(4)->kind == FaultKind::NotFound);
  CHECK(game.archive(4) == nullptr);
  read_all(game, m);
  CHECK(kind(game.find("/nowhere")) == FaultKind::NotFound);
  CHECK(kind(game.find("")) == FaultKind::Unsupported);
}

TEST_CASE("install: no such file is said only when every archive was asked and none refused") {
  invented::Rng rng(92);
  Made m = make(rng);
  std::vector<MemoryFile*> indexes;
  const auto game = open_install(in_memory(m, &indexes));
  REQUIRE(game);
  indexes[1]->fails = true;
  CHECK(kind(game->find("/nowhere")) == FaultKind::Io);
  CHECK(game->find("/a0/f0"));
  CHECK(game->find("/a2/f0"));  // another archive's file is still found
  CHECK(game->find("/both")->archive() == 2);
  indexes[1]->fails = false;
  CHECK(kind(game->find("/nowhere")) == FaultKind::NotFound);

  // An archive that never opened refuses too.
  m.index[2] = pairs()[2].close_all(invented::write(invented::spec(rng, 5, 2)).plain);
  InstallFiles files = in_memory(m);
  files.archives[0].index = nullptr;
  files.archives[0].fault = Fault{FaultKind::Busy, 0, 32, 0};
  const auto some = open_install(std::move(files));
  REQUIRE(some);
  CHECK(some->fault(0)->kind == FaultKind::Busy);
  CHECK_FALSE(some->fault(1));
  CHECK(some->fault(2)->kind == FaultKind::NoKey);
  CHECK(some->archive(2) == nullptr);
  CHECK(some->find("/a1/f3"));
  CHECK(some->find("/a3/f3"));
  CHECK(kind(some->find("/a0/f3")) == FaultKind::Busy);
}

TEST_CASE("install: why an archive did not open is the fault of the key that came furthest") {
  invented::Rng rng(93);
  Made m = make(rng);
  invented::WrittenIndex w = invented::write(invented::spec(rng, 5, 2));
  w.plain[0x10] = w.plain[0x11] = w.plain[0x12] = w.plain[0x13] = std::byte{0};  // no buckets
  m.index[0] = pairs()[0].close_all(w.plain);
  m.index[1][m.index[1].size() - 100] ^= std::byte{1};
  const auto game = open_install(in_memory(m));
  REQUIRE(game);
  CHECK(*game->fault(0) == Fault{FaultKind::Malformed, 0x10, 0, game->fault(0)->bound});
  CHECK(game->fault(1)->kind == FaultKind::NoKey);
  CHECK(game->fault(1)->at == m.index[1].size() / 256 - 1);  // the last block, which the right key didn't open
  CHECK_FALSE(game->fault(2));
}

TEST_CASE("install: an executable without keys, a stop, and none at all") {
  invented::Rng rng(94);
  Made m = make(rng);
  m.exe = invented::random_bytes(rng, 5000);
  const auto game = open_install(in_memory(m));
  REQUIRE(game);
  CHECK(game->fault(0)->kind == FaultKind::NoKey);
  CHECK_FALSE(game->fault(3));  // it needs none
  const StopToken now([](const void*) noexcept { return true; }, nullptr);
  CHECK(kind(open_install(in_memory(m), {}, now)) == FaultKind::Stopped);
  CHECK(kind(open_install(InstallFiles{})) == FaultKind::NotFound);
}

TEST_CASE("folder: archives found by looking, and the game read from disk") {
  invented::Rng rng(95);
  const Made m = make(rng);
  const Folder folder("en-devkit-install-test");
  const fs::path exe = folder.path / "Game" / "invented.exe";
  CHECK(kind(open_game(exe)) == FaultKind::NotFound);
  write_file(exe, m.exe);
  CHECK(kind(open_game(exe)) == FaultKind::NotFound);  // an executable with no archive beside it
  const char* names[] = {"b1", "B2", "dlc", "sd/x"};
  for (std::size_t i = 0; i < 4; ++i) {
    write_file(folder.path / "Game" / (std::string(names[i]) + ".bhd"), m.index[i]);
    write_file(folder.path / "Game" / (std::string(names[i]) + ".bdt"), m.data[i]);
  }
  write_file(folder.path / "Game" / "alone.bhd", m.index[0]);
  write_file(folder.path / "Game" / "deep" / "down" / "x.bhd", m.index[0]);
  write_file(folder.path / "Game" / "deep" / "down" / "x.bdt", m.data[0]);
  const FoundArchives found = find_archives(exe.parent_path());
  REQUIRE(found.archives.size() == 4);
  CHECK(found.alone == 1);
  CHECK(found.archives[2].depth == 0);
  CHECK(found.archives[3].depth == 1);
  auto files = open_game(exe);
  REQUIRE(files);
  const auto game = open_install(std::move(*files));
  REQUIRE(game);
  read_all(*game, m);
  CHECK(kind(game->find("/nowhere")) == FaultKind::NotFound);

  const auto file = open_file(exe);
  REQUIRE(file);
  CHECK((*file)->size() == m.exe.size());
  Bytes some(100);
  REQUIRE((*file)->read(40'000, some));
  CHECK(std::equal(some.begin(), some.end(), m.exe.begin() + 40'000));
  CHECK_FALSE((*file)->read(m.exe.size() - 99, some));
  CHECK_FALSE((*file)->read(~std::uint64_t{0}, some));
  CHECK((*file)->read(m.exe.size(), {}));
  CHECK(open_file(exe.parent_path()).error().kind == FaultKind::Io);
#ifdef _WIN32
  // Another program that shares the file can write, rename and delete it while it is open here.
  const fs::path data = folder.path / "Game" / "b1.bdt";
  const HANDLE writer = CreateFileW(data.c_str(), GENERIC_WRITE | DELETE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0,
                                    nullptr);
  CHECK(writer != INVALID_HANDLE_VALUE);
  CloseHandle(writer);
  // One that keeps a file to itself makes its archive busy, and the others go on.
  const fs::path held = folder.path / "Game" / "dlc.bdt";
  const Folder second("en-devkit-install-busy");
  write_file(second.path / "invented.exe", m.exe);
  for (const char* name : {"b1", "dlc"}) {
    const std::size_t i = name[0] == 'b' ? 0 : 2;
    write_file(second.path / (std::string(name) + ".bhd"), m.index[i]);
    write_file(second.path / (std::string(name) + ".bdt"), m.data[i]);
  }
  const HANDLE alone = CreateFileW((second.path / "dlc.bdt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  REQUIRE(alone != INVALID_HANDLE_VALUE);
  {
    auto busy_files = open_game(second.path / "invented.exe");
    REQUIRE(busy_files);
    const auto busy = open_install(std::move(*busy_files));
    REQUIRE(busy);
    CHECK(busy->fault(1)->kind == FaultKind::Busy);
    CHECK(busy->find("/a0/f1"));
    CHECK(kind(busy->find("/a2/f1")) == FaultKind::Busy);
  }
  CloseHandle(alone);
#endif
}

TEST_CASE("mods: whether a folder the player named holds the same path") {
  const Folder folder("en-devkit-mods-test");
  const fs::path one = folder.path / "one", two = folder.path / "two";
  fs::create_directories(one);
  write_file(two / "map" / "m1.dcx", Bytes(3));
  write_file(folder.path / "outside", Bytes(3));
  const fs::path both[] = {one, two};
  CHECK(mod_state({}, "/map/m1.dcx") == ModState::NotChecked);
  CHECK(mod_state(both, "/map/m1.dcx") == ModState::Replaced);
  CHECK(mod_state(both, "map\\m1.dcx") == ModState::Replaced);
  CHECK(mod_state(both, "/map/m2.dcx") == ModState::AsInstalled);
  CHECK(mod_state(both, "/map") == ModState::AsInstalled);  // a folder is no file
  // Nothing outside the folders is ever looked at.
  for (const char* bad : {"", "/", "/../outside", "../outside", "/map/../../outside", "c:/map/m1.dcx", "/./map/m1.dcx",
                          "/ma\tp"}) {
    CHECK(mod_state(both, bad) == ModState::NotChecked);
  }
}
