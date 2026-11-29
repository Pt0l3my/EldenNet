// eldennet-engine scn: a core-mode scenario (scn.hpp, scn_core.hpp; NPC §9.6; v0.4 slice 2).
//
//   eldennet-engine scn <scenario.scn> [--seeds N] [--trace]
//
// `scn` plays a `mode core` scenario through the core with the shipped content and the scenario's own records, once
// for each seed root of line choice (the scenario's `seeds`, 5 by default, or --seeds), and checks its expectations:
// the event ones (`expect event`, `expect no`, `expect count`) and the line ones (`expect line`, `expect lines`,
// `expect dropped`); --trace prints, for the first seed, each event's time, kind and subject and each line's time,
// trigger, speaker and fate, by the scenario's names (to write a scenario's expectations). What it prints is numbers
// and our own words, never a line's text.
//
// Exit codes: 0 every expectation held; 1 one failed; 2 a usage error, or a scenario that cannot be read, parsed or
// run.
#include "scn.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "golden_run.hpp"
#include "scn_core.hpp"

namespace {

namespace fs = std::filesystem;

void usage() {
  std::fputs(
      "usage: eldennet-engine scn <scenario.scn> [--seeds N] [--trace]\n"
      "  plays a `mode core` scenario through the core, once for each seed root of line choice (the scenario's\n"
      "  `seeds`, 5 by default), and checks its event and line expectations\n"
      "exit codes: 0 every expectation held; 1 one failed; 2 usage, or a scenario that cannot be read or run\n",
      stderr);
}

struct Tally {
  std::size_t runs = 0, shown = 0, dropped = 0;
  std::vector<std::string> failures;
};

// One scenario over its seeds; false when it cannot be read, parsed or run.
bool play(const fs::path& path, std::optional<std::size_t> seeds, Tally& t, bool quiet, bool trace = false) {
  const auto text = en::tools::read_file(path.string(), 256 * 1024);
  if (!text) {
    std::fprintf(stderr, "scn: %s: the scenario cannot be read, or is larger than 256 KiB\n",
                 path.filename().string().c_str());
    return false;
  }
  auto sc = en::tools::parse_scn(*text);
  if (!sc) {
    std::fprintf(stderr, "scn: %s: line %zu: %s\n", path.filename().string().c_str(), sc.error().line,
                 sc.error().problem.c_str());
    return false;
  }
  if (!sc->core) {
    std::fprintf(stderr, "scn: %s: not a `mode core` scenario (a golden route is `golden check`'s)\n",
                 path.filename().string().c_str());
    return false;
  }
  const std::size_t n = seeds.value_or(sc->seeds);
  for (std::size_t seed = 0; seed < n; ++seed) {
    auto run = en::tools::run_core_mode(*sc, path.parent_path(), seed);
    if (!run) {
      std::fprintf(stderr, "scn: %s: %s\n", sc->route.c_str(), run.error().c_str());
      return false;
    }
    ++t.runs;
    t.shown += run->shown.size();
    for (const auto& note : run->notes) {
      if (note.what == en::core::BarkNote::What::Dropped) ++t.dropped;
    }
    const std::string tag = sc->route + ": seed " + std::to_string(seed) + ": ";
    for (const std::string& f : en::tools::check_expects(*sc, run->events, run->names)) t.failures.push_back(tag + f);
    for (const std::string& f : en::tools::check_lines(*sc, *run)) t.failures.push_back(tag + f);
    if (!quiet) {
      std::printf("scn: %s: seed %zu: %zu lines shown\n", sc->route.c_str(), seed, run->shown.size());
    }
    if (trace && seed == 0) {
      for (const auto& e : run->events) {
        const std::string who = e.subject ? en::tools::name_of(run->names, e.subject->handle.raw) : std::string("-");
        std::printf("  %8llu event %s %s\n", static_cast<unsigned long long>(e.t_mono_ms),
                    std::string(en::augur::kind_name(e.kind)).c_str(),
                    e.subject && e.subject->kind == en::augur::ActorRef::Kind::Player ? "player" : who.c_str());
      }
      for (const auto& n : run->notes) {
        std::printf("  %8llu line %s %s %s %s\n", static_cast<unsigned long long>(n.at), en::core::to_string(n.what),
                    n.trigger.c_str(), en::tools::name_of(run->names, n.speaker.raw).c_str(), n.why.c_str());
      }
    }
  }
  return true;
}

}  // namespace

int run_scn(int argc, char** argv) {
  std::optional<std::string> file;
  std::optional<std::size_t> seeds;
  bool trace = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help") {
      usage();
      return 0;
    }
    if (a == "--trace") {
      trace = true;
    } else if (a == "--seeds" && i + 1 < argc && !seeds) {
      const long v = std::strtol(argv[++i], nullptr, 10);
      if (v < 1 || v > 16) {
        usage();
        return 2;
      }
      seeds = static_cast<std::size_t>(v);
    } else if (a.rfind("--", 0) == 0 || file) {
      usage();
      return 2;
    } else {
      file = a;
    }
  }
  if (!file) {
    usage();
    return 2;
  }
  Tally t;
  if (!play(*file, seeds, t, false, trace)) return 2;
  for (const std::string& f : t.failures) std::fprintf(stderr, "%s\n", f.c_str());
  std::printf("scn: %zu runs, %zu lines shown, %zu dropped, %zu expectations failed\n", t.runs, t.shown, t.dropped,
              t.failures.size());
  return t.failures.empty() ? 0 : 1;
}
