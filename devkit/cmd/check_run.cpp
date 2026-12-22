// eldennet-engine devkit check: the match (proposal 0013 §9.2).
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "ask_file.hpp"
#include "devkit_cmd.hpp"
#include "en/dk/install.hpp"
#include "en/dk/oodle.hpp"
#include "match.hpp"
#include "running.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr unsigned kThreadsBesideGame = 2;
constexpr unsigned kMostThreads = 8;  // of a disk's work

struct Options {
  std::optional<fs::path> exe;
  std::optional<fs::path> unpacked;
  std::string out;
  bool ask = false;
  unsigned seconds = 120;
  unsigned wait_seconds = 600;
  unsigned settle_seconds = 30;  // after the game is seen, so that it has its files open
  unsigned threads = 1;
};

unsigned long long n(std::uint64_t v) { return static_cast<unsigned long long>(v); }

void say(const char* line) {
  std::printf("devkit: %s\n", line);
  std::fflush(stdout);
}

// Opens the install anew and compares; the first time, everything that comes before the comparison too.
std::optional<Fault> open_and_compare(const Options& o, const MatchOptions& options, const Unpacked& copy,
                                      std::vector<Known>& known, Match& m, MatchPart& part, bool first) {
  const Clock::time_point begin = Clock::now();
  auto files = open_game(*o.exe);
  if (!files) return files.error();
  const auto game = open_install(std::move(*files));
  if (!game) return game.error();
  auto oodle = load_oodle(o.exe->has_parent_path() ? o.exe->parent_path() : fs::path("."));
  if (first) {
    m.open_millis = static_cast<std::uint64_t>(std::chrono::duration_cast<Millis>(Clock::now() - begin).count());
    std::size_t usable = 0;
    for (std::size_t i = 0; i < game->archives(); ++i) {
      m.archives.push_back(game->fault(i));
      usable += m.archives.back() ? 0 : 1;
    }
    if (!oodle) m.oodle = oodle.error();
    std::printf("devkit: %zu of %zu archives can be read; the game's Oodle library is %s\n", usable, game->archives(),
                oodle ? "loaded" : "not loaded");
    m.shift = find_shift(*game, copy);
    std::printf("devkit: looking up %zu files; at most %u seconds\n", copy.files.size(), o.seconds);
    std::fflush(stdout);
    m.look_ups = look_up_all(*game, copy, m.shift, options, known);
    std::printf("devkit: %llu looked up: %llu found, %llu in no archive, %llu refused\n", n(m.look_ups.asked),
                n(m.look_ups.found), n(m.look_ups.missing), n(m.look_ups.refused.all()));
    std::printf("devkit: looking at where their sizes come from; at most %u seconds\n", (o.seconds + 1) / 2);
    std::fflush(stdout);
    m.sizes = look_at_sizes(*game, known, options);
  }
  std::printf("devkit: comparing files with the unpacked copy; at most %u seconds\n",
              static_cast<unsigned>(options.compare.count() / 1000));
  std::fflush(stdout);
  part.game_running = is_running(*o.exe);
  part.compared = compare(*game, copy, known, oodle ? oodle->get() : nullptr, options);
  part.ran = true;
  const Compared& c = part.compared;
  std::printf("devkit: %llu files compared: %llu the same, %llu differ, %llu refused, %llu left out; %llu unpacked, %llu "
              "not\n", n(c.files), n(c.same + c.same_filled), n(c.other_size + c.other_bytes + c.other_both),
              n(c.refused.all() + c.unreadable), n(c.too_large), n(c.unpacked), n(c.not_unpacked));
  std::fflush(stdout);
  return std::nullopt;
}

// Waits for the game to be seen, then for it to settle. False when the time is up first.
bool wait_for_game(const Options& o) {
  const Clock::time_point deadline = Clock::now() + std::chrono::seconds(o.wait_seconds);
  while (!is_running(*o.exe)) {
    if (Clock::now() >= deadline) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }
  std::printf("devkit: the game is running; going on in %u seconds\n", o.settle_seconds);
  std::fflush(stdout);
  std::this_thread::sleep_for(std::chrono::seconds(o.settle_seconds));
  return is_running(*o.exe);
}

int refused(const Fault& fault) {
  std::fprintf(stderr, "devkit: the game's files can't be read: %s\n", describe(fault).c_str());
  return fault.kind == FaultKind::NotFound ? 4 : 3;
}

int run(const Options& o) {
  Match m;
  m.threads = std::min(o.threads, kMostThreads);
  {
    const auto exe = open_file(*o.exe);
    if (!exe) return refused(exe.error());
    const auto image = gal::read_image(**exe, gal::ImageLayout::File);
    if (!image || (*exe)->size() > kMaxExeBytes) {
      std::fputs("devkit: the file chosen is not a 64-bit Windows program\n", stderr);
      return 3;
    }
    m.file_bytes = (*exe)->size();
    if (image->version) {
      m.has_version = true;
      m.file_version = image->version->file_version;
    }
  }
  say("listing the unpacked folder");
  const Unpacked copy = walk(*o.unpacked, std::chrono::seconds(o.seconds));
  m.copy_files = copy.files.size();
  m.copy_unsupported = copy.unsupported;
  m.copy_cut = copy.cut;
  if (copy.files.empty()) {
    std::fputs("devkit: the folder chosen for the unpacked files holds no file. Is it the one Smithbox unpacked the game\n"
               "into, and is it still there? Nothing was compared.\n", stderr);
    return 7;
  }

  MatchOptions options;
  options.threads = m.threads;
  options.look_up = std::chrono::seconds(o.seconds);
  options.sizes = Millis(std::chrono::seconds(o.seconds)) / 2;
  options.compare = std::chrono::seconds(o.seconds);
  std::vector<Known> known;
  if (is_running(*o.exe)) say("the game is running already: close it, and start again, for the whole answer");
  if (const auto fault = open_and_compare(o, options, copy, known, m, m.closed, true)) return refused(*fault);
  // The first part's answer is on disk before the second begins.
  if (const int bad = put_report(write_report(m), check_vocabulary(), o.out); bad != 0) return bad;

  if (known.empty()) {
    say("no file of that folder is in the game's archives, so there is nothing to repeat while the game runs");
  } else if (o.wait_seconds != 0) {
    std::printf("devkit: the first part is written. NOW START THE GAME, offline, as the README says. This goes on by itself\n"
                "devkit: when it sees the game, and ends without it after %u minutes.\n", (o.wait_seconds + 59) / 60);
    std::fflush(stdout);
    if (wait_for_game(o)) {
      options.threads = std::min(m.threads, kThreadsBesideGame);
      options.compare /= 4;
      options.seed += 100;  // other files than the first time
      if (const auto fault = open_and_compare(o, options, copy, known, m, m.running, false)) return refused(*fault);
      m.running.game_running = m.running.game_running && is_running(*o.exe);  // all the way through
      if (const int bad = put_report(write_report(m), check_vocabulary(), o.out); bad != 0) return bad;
      say("done: you can close the game");
    } else {
      say("the game was not seen, so the second part is left out");
    }
  }
  std::printf("devkit: %s; the report is written\n",
              m.complete() ? "everything matches" : "there is something for us to read");
  return m.complete() ? 0 : 1;
}

}  // namespace

int run_check(int argc, char** argv) {
  Options o;
  o.threads = usual_threads();
  for (int i = 0; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") {
      show_usage(stdout);
      return 0;
    }
    if (a == "--ask") {
      o.ask = true;
    } else if (a == "--out" || a == "--unpacked" || a == "--seconds" || a == "--wait-seconds" || a == "--threads" ||
               a == "--settle-seconds") {
      if (i + 1 >= argc) return usage("an option needs a value");
      const std::string value = argv[++i];
      if (a == "--out") {
        o.out = value;
      } else if (a == "--unpacked") {
        o.unpacked = fs::path(value);
      } else {
        const std::optional<unsigned> v = number(value, a == "--threads" ? kMaxThreads : 3600);
        if (!v || (*v == 0 && (a == "--seconds" || a == "--threads"))) return usage("a number is outside its range");
        (a == "--threads" ? o.threads : a == "--seconds" ? o.seconds : a == "--wait-seconds" ? o.wait_seconds
                                                                                           : o.settle_seconds) = *v;
      }
    } else if (a.rfind("--", 0) == 0) {
      return usage("an option it does not know");
    } else if (!o.exe) {
      o.exe = fs::path(a);
    } else {
      return usage("one executable at a time");
    }
  }
  if (o.out.empty() || (!o.ask && (!o.exe || !o.unpacked))) {
    return usage("<exe> and --unpacked, or --ask for what is not given, and --out are needed");
  }
  show_disclosure(stdout);
  if (!o.exe && !(o.exe = asked(ask_executable(), "the game's executable"))) return 2;
  if (!o.unpacked && !(o.unpacked = asked(ask_folder(), "the unpacked folder"))) return 2;
  return run(o);
}

}  // namespace en::dk::cmd
