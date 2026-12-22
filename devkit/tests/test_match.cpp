#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "devkit_cmd.hpp"
#include "invented.hpp"
#include "match.hpp"

namespace cmd = en::dk::cmd;
namespace fs = std::filesystem;
using en::dk::FaultKind;
using invented::Bytes;

namespace {

// An install in memory of two archives that were never encrypted whole (their files are), and the same files unpacked
// into a folder on disk.
struct Setup {
  std::vector<std::vector<invented::Stored>> files;
  std::vector<invented::Packed> packed;
  fs::path top;

  explicit Setup(const char* name, invented::DigestOf digest = {}) : top(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(top, ec);
    invented::Rng rng(120);
    const Bytes run(900, std::byte{5});
    invented::BinderSpec inner;
    inner.files = {{1, "one", run, false}, {2, "two", {}, false}};
    const Bytes binder = invented::binder(inner);
    const auto kraken = [&](const Bytes& b) {
      return invented::dcx("KRAK", invented::squeeze(b), static_cast<std::uint32_t>(b.size()));
    };
    for (unsigned a = 0; a < 2; ++a) {
      const std::string at = "/map/out/a" + std::to_string(a) + "/";
      std::vector<invented::Stored> f;
      for (unsigned i = 0; i < 90; ++i) {
        f.push_back({at + "plain" + std::to_string(i), invented::random_bytes(rng, 1 + rng() % 900), i % 2 == 0, i % 3 != 0});
      }
      f.push_back({at + "packed.dcx", kraken(run), false, true});
      f.push_back({at + "binder.dcx", kraken(binder), false, false});
      f.push_back({at + "open.bnd", binder, true, true});
      f.push_back({at + "zlib.dcx", invented::dcx("DFLT", run, 5000), false, true});
      f.push_back({at + "odd.dcx", Bytes{std::byte{'D'}, std::byte{'C'}, std::byte{'X'}, std::byte{0}}, false, false});
      files.push_back(f);
      packed.push_back(invented::pack(rng, f, 5, digest));
      for (const invented::Stored& s : f) put(s.path, s.bytes);
    }
  }
  Setup(const Setup&) = delete;
  Setup& operator=(const Setup&) = delete;
  ~Setup() {
    std::error_code ec;
    fs::remove_all(top, ec);
  }

  void put(const std::string& path, const Bytes& bytes) const {
    const fs::path file = top / path.substr(1);
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    REQUIRE(out.good());
  }

  [[nodiscard]] en::dk::Install open() const {
    en::dk::InstallFiles f;
    f.executable = std::make_unique<invented::MemoryFile>(Bytes(100));
    for (const invented::Packed& p : packed) {
      f.archives.push_back({std::make_unique<invented::MemoryFile>(invented::write(p.index).plain),
                            std::make_unique<invented::MemoryFile>(p.data), std::nullopt});
    }
    auto game = en::dk::open_install(std::move(f));
    REQUIRE(game);
    return std::move(*game);
  }
};

constexpr std::size_t kEach = 95;  // files of an archive

cmd::MatchOptions options() {
  cmd::MatchOptions o;
  o.threads = 3;
  return o;
}

struct Ran {
  cmd::Unpacked copy;
  cmd::Shift shift;
  std::vector<cmd::Known> known;
  cmd::LookUps look_ups;
  cmd::SizeCounts sizes;
  cmd::Compared compared;
};

Ran run(const en::dk::Install& game, const fs::path& root, bool oodle = true) {
  Ran r;
  r.copy = cmd::walk(root, cmd::Millis(60'000));
  r.shift = cmd::find_shift(game, r.copy);
  r.look_ups = cmd::look_up_all(game, r.copy, r.shift, options(), r.known);
  r.sizes = cmd::look_at_sizes(game, r.known, options());
  invented::StandInKraken kraken;
  r.compared = cmd::compare(game, r.copy, r.known, oodle ? &kraken : nullptr, options());
  return r;
}

}  // namespace

TEST_CASE("match: every file is found, sized and the same, from whichever folder was chosen") {
  const Setup s("en-devkit-match-whole");
  const en::dk::Install game = s.open();
  struct Case {
    fs::path root;
    int folders;
  };
  fs::create_directories(s.top / "up");
  for (const Case& c : {Case{s.top, 0}, Case{s.top.parent_path() / s.top.filename() / "", 0}, Case{s.top / "map", -1},
                        Case{s.top / "map" / "out" / "", -2}}) {
    CAPTURE(c.folders);
    const Ran r = run(game, c.root);
    CHECK(r.copy.files.size() == 2 * kEach);
    CHECK_FALSE(r.copy.cut);
    CHECK(r.shift.folders == c.folders);
    CHECK(r.shift.found == r.shift.tried);
    const cmd::LookUps& l = r.look_ups;
    CHECK(l.asked == 2 * kEach);
    CHECK(l.found == 2 * kEach);
    CHECK(l.by_archive == std::vector<std::uint64_t>{kEach, kEach});
    CHECK(l.missing + l.in_more + l.refused.all() + l.other_size + l.own_over == 0);
    CHECK(l.as_own + l.as_stored + l.shorter == 2 * kEach);
    CHECK(l.as_own == 2 * 46);  // half of the plain ones and the open binder
    CHECK_FALSE(l.cut);
    const cmd::SizeCounts& z = r.sizes;
    CHECK(z.looked == 2 * kEach);
    CHECK(z.from_index == 2 * 46);
    CHECK(z.from_packed == 2 * 3);
    CHECK(z.nowhere == 2 * 46);
    CHECK(z.packings == std::array<std::uint64_t, 4>{4, 2, 0, 0});
    CHECK(z.odd_header == 2);
    CHECK(z.binders == 2);
    CHECK(z.refused.all() == 0);
    const cmd::Compared& m = r.compared;
    CHECK(m.files == 2 * kEach);
    CHECK(m.encrypted == 2 * (60 + 3));
    CHECK(m.same + m.same_filled + m.other_size == 2 * kEach);
    CHECK(m.other_bytes + m.other_both + m.unreadable + m.refused.all() == 0);
    CHECK(m.unpacked == 4);
    CHECK(m.not_unpacked == 0);
    CHECK(m.binders == 4);
    CHECK(m.binder_files == 8);
    CHECK(m.digest_held == std::array<std::uint64_t, 6>{2 * kEach, 0, 0, m.digest_held[3], 0, 0});
    CHECK(m.digest_tried[0] == 2 * kEach);
    CHECK(m.digest_tried[1] >= 64);
    CHECK(m.digest_tried[1] < 2 * kEach);  // a way that never holds is given up
  }
  // A folder above the right one.
  fs::rename(s.top / "map", s.top / "up" / "map");
  const Ran r = run(game, s.top);
  CHECK(r.shift.folders == 1);
  CHECK(r.look_ups.found == 2 * kEach);
}

TEST_CASE("match: what the digest covers is found out") {
  for (std::size_t way = 0; way < cmd::kDigestWays; ++way) {
    const cmd::DigestWay w = cmd::digest_way(way);
    const Setup s("en-devkit-match-digest", {w.decrypted, w.salt == cmd::DigestWay::Salt::Before,
                                             w.salt == cmd::DigestWay::Salt::After});
    const Ran r = run(s.open(), s.top);
    for (std::size_t i = 0; i < cmd::kDigestWays; ++i) {
      CAPTURE(way);
      CAPTURE(i);
      // A file that isn't encrypted reads the same either way, so the twin holds for those.
      if (i == way) {
        CHECK(r.compared.digest_held[i] == 2 * kEach);
      } else {
        CHECK(r.compared.digest_held[i] <= (i % 3 == way % 3 ? kEach : 0));
      }
    }
  }
}

TEST_CASE("match: each way a copy can differ is counted apart") {
  const Setup s("en-devkit-match-differs");
  const en::dk::Install game = s.open();
  const auto one = [&](unsigned i) -> const invented::Stored& { return s.files[0][i]; };
  Bytes b = one(0).bytes;  // the index gives its size
  b[b.size() / 2] ^= std::byte{1};
  s.put(one(0).path, b);                                        // other bytes
  b = one(2).bytes;
  b.resize(b.size() + 100);
  s.put(one(2).path, b);                                        // another size, the same as far as it goes
  b.assign(b.size() + 40, std::byte{9});
  s.put(one(4).path, b);                                        // both
  b = one(6).bytes;
  b.resize((b.size() + 15) / 16 * 16);
  s.put(one(6).path, b);                                        // with the filling
  s.put("/map/out/a0/new", b);                                  // a file no archive knows
  const Ran r = run(game, s.top);
  CHECK(r.look_ups.missing == 1);
  CHECK(r.look_ups.found == 2 * kEach);
  CHECK(r.look_ups.other_size == 2);
  CHECK(r.compared.other_bytes == 1);
  CHECK(r.compared.other_both == 1);
  CHECK(r.compared.other_size >= 1);
  CHECK(r.compared.same_filled >= 1);
  CHECK_FALSE(r.compared.clean());
  // Without the library, packed files are compared as they are and nothing is unpacked.
  const Ran bare = run(game, s.top, false);
  CHECK(bare.compared.unpacked + bare.compared.not_unpacked == 0);
  CHECK(bare.compared.binders == 2);
}

TEST_CASE("match: a cut is said, and an empty folder or a wrong one finds nothing") {
  const Setup s("en-devkit-match-cut");
  const en::dk::Install game = s.open();
  cmd::Unpacked copy = cmd::walk(s.top, cmd::Millis(60'000), 50);
  CHECK(copy.cut);
  CHECK(copy.files.size() == 50);
  CHECK(cmd::walk(s.top, cmd::Millis(0)).cut);
  copy = cmd::walk(s.top, cmd::Millis(60'000));
  cmd::MatchOptions none = options();
  none.look_up = none.sizes = none.compare = cmd::Millis(0);
  std::vector<cmd::Known> known;
  const cmd::LookUps l = cmd::look_up_all(game, copy, {}, none, known);
  CHECK(l.cut);
  CHECK(l.asked == 0);
  CHECK(known.empty());
  CHECK_FALSE(cmd::compare(game, copy, known, nullptr, options()).clean());
  fs::create_directories(s.top / "empty");
  CHECK(cmd::walk(s.top / "empty", cmd::Millis(60'000)).files.empty());
  CHECK(cmd::walk(s.top / "not there", cmd::Millis(60'000)).files.empty());
  s.put("/wrong/x/y/z", Bytes(5));
  const Ran r = run(game, s.top / "wrong");
  CHECK(r.shift.found == 0);
  CHECK(r.look_ups.missing == 1);
  CHECK(r.compared.files == 0);
}

TEST_CASE("match: the report holds numbers and fixed words, and lints clean") {
  const Setup s("en-devkit-match-report");
  const en::dk::Install game = s.open();
  const Ran r = run(game, s.top);
  cmd::Match m;
  m.archives = {std::nullopt, std::nullopt};
  m.copy_files = r.copy.files.size();
  m.shift = r.shift;
  m.look_ups = r.look_ups;
  m.sizes = r.sizes;
  m.closed = {true, false, r.compared};
  const auto lint = [](const cmd::Match& match) {
    const auto text = cmd::write_report(match);
    if (!text) FAIL(en::gal::report::describe(text.error()));
    const en::gal::report::Vocabulary* known[] = {&cmd::check_vocabulary()};
    const auto linted = en::gal::report::lint(*text, known);
    if (!linted) FAIL(en::gal::report::describe(linted.error().front()));
    return *text;
  };
  CHECK_FALSE(m.complete());  // the second part has not run
  m.closed.compared.other_size = 0;  // plain files without a size: the copy is shorter than what is stored
  m.running = {true, true, m.closed.compared};
  CHECK(m.complete());
  const std::string text = lint(m);
  CHECK(text.find("\"complete\": true") != std::string::npos);
  for (const char* word : {"map", "plain", "packed.dcx", "en-devkit"}) CHECK(text.find(word) == std::string::npos);

  // One of everything that can go wrong.
  m.archives[1] = en::dk::Fault{FaultKind::NoKey, 3, 0, 0};
  m.oodle = en::dk::Fault{FaultKind::NoOodle, 0, 126, 0};
  m.shift.folders = -2;
  for (std::size_t i = 0; i < 10; ++i) {
    m.look_ups.refused.add(static_cast<FaultKind>(i));
    m.closed.compared.refused.add(static_cast<FaultKind>(i));
    m.closed.compared.binder_refused.add(static_cast<FaultKind>(i));
  }
  CHECK_FALSE(m.complete());
  const std::string bad = lint(m);
  CHECK(bad.find("\"fault\": \"no_key\"") != std::string::npos);
  CHECK(bad.find("\"system_error\": 126") != std::string::npos);
  CHECK(bad.find("\"folders_added\": 2") != std::string::npos);
  lint(cmd::Match{});
}
