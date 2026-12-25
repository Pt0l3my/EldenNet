// eldennet-engine devkit words: EldenNet's own text against the game's (own_words.hpp).
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "devkit_cmd.hpp"
#include "installed.hpp"
#include "own_words.hpp"
#include "say.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

int run(const fs::path& exe, const std::vector<fs::path>& ours, const std::string& out) {
  OpenGame game;
  if (const int bad = open_the_game(exe, game); bad != 0) return bad;
  const GameFiles files(*game.install, game.oodle.get());
  say("reading our own files, then the English text tables");
  WordsCheck c = check_words(files, ours);
  c.game = &game;
  const auto not_read = std::count_if(c.ours.begin(), c.ours.end(), [](const OwnFile& f) { return !f.read; });
  say("ours: {} files, {} not read, {} words", c.ours.size(), not_read, c.own_words);
  if (c.cut) complain("not every file of ours was reached");
  if (c.fault) complain("a table or a file of tables: {} at {}", word_of(c.fault->kind), c.fault->at);
  say("the game's: {} tables in {} files, {} texts compared", c.tables, c.binders, c.texts);
  std::uint32_t most = 0;
  std::size_t names = 0;
  for (const Stretch& s : c.stretches) {
    names += s.whole ? 1 : 0;
    if (!s.whole) most = std::max(most, s.words);
  }
  say("the same {} words on end or more: at {} places of ours; at {} of them it is a whole text of the game's, as a "
      "name is; the longest of the others has {} words",
      kWordsOnEnd, c.stretches.size(), names, most);
  if (const int bad = put_report(write_report(c), words_vocabulary(), out); bad != 0) return bad;
  const bool well = c.complete() && c.stretches.size() == names;
  say("{}; what was asked for is written",
      well ? Word("no line of ours is the game's") : Word("there is something for us to look at"));
  return well ? 0 : 1;
}

}  // namespace

int run_words(int argc, char** argv) {
  std::vector<fs::path> ours;
  std::string out;
  Given given;
  for (int i = 0; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") {
      show_usage(stdout);
      return 0;
    }
    if (a == "--ask") {
      given.ask = true;
    } else if (a == "--installed") {
      given.installed = true;
    } else if (a == "--out" || a == "--ours") {
      if (i + 1 >= argc) return usage("an option needs a value");
      if (a == "--out") {
        out = argv[++i];
      } else {
        ours.emplace_back(argv[++i]);
      }
    } else if (a.rfind("--", 0) == 0) {
      return usage("an option it does not know");
    } else if (!given.exe) {
      given.exe = fs::path(a);
    } else {
      return usage("one executable at a time");
    }
  }
  if (given.ways() != 1 || out.empty()) return usage("one of <exe>, --installed and --ask, and --out, are needed");
  if (ours.empty()) return usage("words needs our own files, --ours");
  std::error_code ec;
  if (!std::all_of(ours.begin(), ours.end(), [&](const fs::path& p) { return fs::exists(p, ec); })) {
    return usage("a place given with --ours is not there");
  }
  show_disclosure(stdout);
  keep_log(out);
  if (const int none = find_executable(given); none != 0) return none;
  return run(*given.exe, ours, out);
}

}  // namespace en::dk::cmd
