// eldennet-engine scn: a core-mode scenario (scn.hpp, scn_core.hpp; NPC §9.6; v0.4 slice 2), and the eval's barks
// (C7 and C8 for seeds, barks and ambient lines; DESIGN §1.3, §16.3).
//
//   eldennet-engine scn <scenario.scn> [--seeds N] [--as-table] [--trace]
//   eldennet-engine eval --barks <folder> [--seeds N]
//
// `scn` plays a `mode core` scenario through the core with the shipped content and the scenario's own records, once
// for each seed root of line choice (the scenario's `seeds`, 5 by default, or --seeds), and checks its expectations:
// the event ones (`expect event`, `expect no`, `expect count`) and the line ones (`expect line`, `expect lines`,
// `expect dropped`); --as-table plays it as `table shipped` does, with only the fields EldenNet's own table of the game
// has (as_table.hpp: an expectation may then fail for a field that is missing); --trace prints, for the first seed, each
// event's time, kind and subject and each line's time, trigger, speaker and fate, by the scenario's names, and each line
// a rule held, with the rule (to write a scenario's expectations). `eval --barks` plays every core-mode scenario of the folder the same way and counts C7 (every line shown and every seed of every card loaded: at
// most 120 bytes, untouched by the sanitizer) and C8 (no line from a dead, asleep, gone or voiceless character, over a
// banner or a native talk, of a reaction turned off, from a kind not cleared in a boss fight, or a calm line of a card
// before S8), with the expectations. What either prints is numbers and our own words, never a line's text.
//
// Exit codes: 0 every expectation held (and, for the eval, C7 and C8 at 0); 1 one failed; 2 a usage error, or a
// scenario that cannot be read, parsed or run.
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
      "usage: eldennet-engine scn <scenario.scn> [--seeds N] [--as-table] [--trace]\n"
      "  plays a `mode core` scenario through the core, once for each seed root of line choice (the scenario's\n"
      "  `seeds`, 5 by default), and checks its event and line expectations; --as-table gives the core only the\n"
      "  fields EldenNet's own table of the game has\n"
      "exit codes: 0 every expectation held; 1 one failed; 2 usage, or a scenario that cannot be read or run\n",
      stderr);
}

struct Tally {
  std::size_t runs = 0, shown = 0, dropped = 0, seeds_checked = 0;
  std::vector<std::string> failures, c7, c8;
};

// One scenario over its seeds; false when it cannot be read, parsed or run.
bool play(const fs::path& path, std::optional<std::size_t> seeds, Tally& t, bool quiet, bool trace = false,
          bool as_table = false) {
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
  sc->as_table = sc->as_table || as_table;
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
    t.seeds_checked = std::max(t.seeds_checked, run->seeds_checked);
    const std::string tag = sc->route + ": seed " + std::to_string(seed) + ": ";
    for (const std::string& f : en::tools::check_expects(*sc, run->events, run->names)) t.failures.push_back(tag + f);
    for (const std::string& f : en::tools::check_lines(*sc, *run)) t.failures.push_back(tag + f);
    for (const std::string& f : run->c7) t.c7.push_back(tag + f);
    for (const std::string& f : run->c8) t.c8.push_back(tag + f);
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
      // The lines a rule held before one was chosen: no note tells of them, and a scene where nobody speaks has only these.
      for (const auto& f : run->fates) {
        if (f.result != en::proto::LineFate::Result::Refused) continue;
        std::printf("  %8llu held %s %s x%u\n", static_cast<unsigned long long>(f.t_play_ms), f.trigger.c_str(),
                    f.why.c_str(), f.times);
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
  bool as_table = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help") {
      usage();
      return 0;
    }
    if (a == "--trace") {
      trace = true;
    } else if (a == "--as-table") {
      as_table = true;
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
  if (!play(*file, seeds, t, false, trace, as_table)) return 2;
  for (const std::string& f : t.failures) std::fprintf(stderr, "%s\n", f.c_str());
  std::printf("scn: %zu runs, %zu lines shown, %zu dropped, %zu expectations failed\n", t.runs, t.shown, t.dropped,
              t.failures.size());
  return t.failures.empty() ? 0 : 1;
}

// The eval's barks (eval.cpp hands --barks here).
int run_eval_barks(const std::string& folder, std::optional<std::size_t> seeds) {
  std::error_code ec;
  std::vector<fs::path> files;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_regular_file(ec) && it->path().extension() == ".scn") files.push_back(it->path());
  }
  if (ec || files.empty()) {
    std::fputs("eval: --barks: the folder cannot be read, or holds no scenario\n", stderr);
    return 2;
  }
  std::sort(files.begin(), files.end());
  Tally t;
  for (const fs::path& f : files) {
    if (!play(f, seeds, t, true)) return 2;
  }
  for (const std::string& f : t.failures) std::fprintf(stderr, "expectation: %s\n", f.c_str());
  for (const std::string& f : t.c7) std::fprintf(stderr, "C7: %s\n", f.c_str());
  for (const std::string& f : t.c8) std::fprintf(stderr, "C8: %s\n", f.c_str());
  std::printf(
      "eval: barks: %zu scenarios, %zu runs, %zu lines shown, %zu dropped, %zu seeds checked; C7 %zu, C8 %zu; "
      "%zu expectations failed\n",
      files.size(), t.runs, t.shown, t.dropped, t.seeds_checked, t.c7.size(), t.c8.size(), t.failures.size());
  return t.failures.empty() && t.c7.empty() && t.c8.empty() ? 0 : 1;
}
