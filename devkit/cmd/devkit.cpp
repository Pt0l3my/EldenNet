// eldennet-engine devkit: the devkit's commands (O73 to O75; proposal 0013).
//
//   eldennet-engine devkit keys <exe> --out <report.json>
//   eldennet-engine devkit check <exe> --unpacked <folder> --out <report.json>
//   eldennet-engine devkit map <exe> --out <report.json> [--text <report.json>]
//   eldennet-engine devkit text <exe> --out <report.json>
//
// All read a game's files, never a running game's memory, and answer in a report of whole numbers, booleans and fixed
// words. `keys` looks for the keys that open the archives' indexes and says which archives opened (`devkit_keys`);
// `check` looks up and reads files with those keys and compares them with a copy that another tool unpacked
// (`devkit_check`); `map` and `text` read some of the map's files and the English text, and answer how much they hold
// and what a few measures give (`devkit_map`, `devkit_text`). What a command says is also in a log beside its report. A
// key is used in memory and nowhere else: it is not written, printed or logged, nor is where it lies.
//
// Exit codes: 0 written, all well; 1 written, something to read first; 2 usage, or nothing chosen in a window; 3 the
// executable refused; 4 no archive beside it, or one that cannot be read; 5 the report refused (a defect); 6 the output
// not written; 7 no file in the unpacked folder; 8 no installed game found.
#include "devkit_cmd.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "say.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

constexpr const char* kUsage =
    "usage: eldennet-engine devkit keys (<exe> | --installed | --ask) --out <report.json> [--trial-seconds N]\n"
    "                                   [--threads N]\n"
    "       eldennet-engine devkit check ((<exe> | --installed) --unpacked <folder> | --ask) --out <report.json>\n"
    "                                    [--seconds N] [--wait-seconds N] [--settle-seconds N] [--threads N]\n"
    "       eldennet-engine devkit map (<exe> | --installed | --ask) --out <report.json> [--text <report.json>]\n"
    "                                  [--seconds N] [--number N]... [--talk <place>]\n"
    "       eldennet-engine devkit text (<exe> | --installed | --ask) --out <report.json> [--talk <place>]\n"
    "       eldennet-engine devkit words (<exe> | --installed | --ask) --out <report.json> --ours <place>...\n"
    "\n"
    "All read a game's executable file and the archives beside it, never a running game's memory, and write a\n"
    "report of whole numbers, booleans and fixed words: no key, no name, no path and nothing of the game's data.\n"
    "(words alone names files, and only those it was given with --ours.)\n"
    "\n"
    "keys looks in the executable for the keys that open the archives' indexes, and says which archives opened, by\n"
    "which search, and how much of what is said of their format holds.\n"
    "\n"
    "check looks up, in the archives, every file of a folder that another tool unpacked the game into, reads an even\n"
    "sample of them and compares it with that copy: with the game closed, then for a shorter time while it runs.\n"
    "\n"
    "map reads two squares of the open world, one map under the ground, the far view, the areas' images and the map\n"
    "tiles with their masks, and says how much each holds and how the pieces of the ground meet. With --number it\n"
    "also says in which event scripts that number is set down.\n"
    "\n"
    "text reads the English text tables and says how many numbers and texts each holds: never a text. With --talk it\n"
    "also says how many of the lines that Lodestar's reports tell of have a text there: never which.\n"
    "\n"
    "words reads the English text tables beside files of EldenNet's own, and says where six words on end or more of\n"
    "ours stand in a text of the game as well: our file, the line and the word it begins at, and how many. It never\n"
    "says a word, nor which text of the game it was.\n"
    "\n"
    "  --installed         the game that EldenNet's launcher would start: the one it remembers, else the one in Steam's\n"
    "                      libraries; no window opens, and nothing is written there (Windows)\n"
    "  --ask               choose the executable, and for check the folder, in a window (Windows)\n"
    "  --unpacked FOLDER   the folder the game's files were unpacked into\n"
    "  --out FILE          where the report goes (replaced if it exists); a log goes beside it, x-log.txt for x.json\n"
    "  --text FILE         map checks the text as well, and its report goes there\n"
    "  --number N          a number to look for in the event scripts; up to 64 of them, each with its own --number\n"
    "  --talk PLACE        a lodestar-found.json, or a folder: it and the folders in it, six deep, are searched for\n"
    "                      files whose name begins so, and no other file is opened\n"
    "  --ours PLACE        a text file, or a folder with such files, of our own; may be given more than once\n"
    "  --trial-seconds N   the most time for trying every number in the file as a key, when no key is written in a\n"
    "                      usual form: 0 to 3600, 240 unless given; 0 leaves it out\n"
    "  --seconds N         the most time for each step of check, 120 unless given, or for map's sample of tiles, 60\n"
    "                      unless given: 1 to 3600\n"
    "  --wait-seconds N    how long check waits for the game to start: 0 to 3600, 600 unless given; 0 leaves the\n"
    "                      second part out\n"
    "  --settle-seconds N  how long check lets the game settle once it sees it: 0 to 3600, 30 unless given\n"
    "  --threads N         1 to 32; one fewer than the processor has, unless given\n"
    "\n"
    "Exit codes: 0 written, all well; 1 written, something to read first; 2 usage, or nothing chosen in a window;\n"
    "3 the executable refused; 4 no archive beside it, or one that cannot be read; 5 the report refused (a defect);\n"
    "6 the output not written; 7 no file in the unpacked folder; 8 no installed game found.\n"
    "\n";

// Proposal 0002 §2.4, in the words the devkit's other commands use.
constexpr const char* kDisclosure =
    "Safe use. The EldenNet devkit reads your own copy of the game on your own PC, so that you can make and check\n"
    "mods and study your own install. It never changes the game's files, keeps no keys and shares nothing.\n"
    "What we condemn: sharing the game's files, models, textures, text, sounds or keys; using the game's content\n"
    "commercially; leaking unreleased content; cheating, or any use online or against other players; getting round\n"
    "anti-cheat; using a copy of the game you do not own. The devkit is not built for any of these, and we will not\n"
    "help with them.\n";

}  // namespace

void show_disclosure(std::FILE* to) {
  std::fputs(kDisclosure, to);
  std::fputs("\n", to);
  std::fflush(to);
}

void show_usage(std::FILE* to) {
  std::fputs(kUsage, to);
  std::fputs(kDisclosure, to);
}

int usage(const char* problem) {
  std::fprintf(stderr, "devkit: %s\n", problem);
  show_usage(stderr);
  return 2;
}

unsigned usual_threads() {
  const unsigned cores = std::thread::hardware_concurrency();
  return std::clamp(cores > 1 ? cores - 1 : 1, 1u, kMaxThreads);
}

std::optional<unsigned> number(const std::string& text, unsigned max) {
  unsigned v = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), v);
  if (error != std::errc{} || end != text.data() + text.size() || v > max) return std::nullopt;
  return v;
}

std::optional<std::vector<std::byte>> read_file(const fs::path& path, std::uint64_t max) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return std::nullopt;
  const std::uintmax_t size = fs::file_size(path, ec);
  if (ec || size > max) return std::nullopt;
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::vector<std::byte> bytes(static_cast<std::size_t>(size));
  // SAFETY: a byte vector's storage read into as characters, its own length.
  if (size != 0 && !in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) return std::nullopt;
  return bytes;
}

bool write_file(const fs::path& path, const std::string& text) {
  fs::path part = path;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) return false;
  }
  std::error_code ec;
  fs::rename(part, path, ec);
  if (ec) {
    fs::remove(part, ec);
    return false;
  }
  return true;
}

int put_report(const proto::Expected<std::string, gal::report::Problem>& text,
               const gal::report::Vocabulary& vocabulary, const std::string& out) {
  if (!text) {
    complain("the report was refused by its writer");
    std::fprintf(stderr, "%s\n", gal::report::describe(text.error()).c_str());  // for us, and not for the log
    return 5;
  }
  const gal::report::Vocabulary* known[] = {&vocabulary};
  if (const auto linted = gal::report::lint(*text, known); !linted) {
    complain("the report was refused by the lint, for {} problems", linted.error().size());
    for (const auto& p : linted.error()) std::fprintf(stderr, "%s\n", gal::report::describe(p).c_str());
    return 5;
  }
  if (!write_file(out, *text)) {
    complain("the report cannot be written");
    return 6;
  }
  return 0;
}

}  // namespace en::dk::cmd

int run_devkit(int argc, char** argv) {
  using namespace en::dk::cmd;
  if (argc >= 2) {
    const std::string sub = argv[1];
    if (sub == "keys") return run_keys(argc - 2, argv + 2);
    if (sub == "check") return run_check(argc - 2, argv + 2);
    if (sub == "map") return run_map(argc - 2, argv + 2);
    if (sub == "text") return run_text(argc - 2, argv + 2);
    if (sub == "words") return run_words(argc - 2, argv + 2);
    if (sub == "--help" || sub == "-h") {
      show_usage(stdout);
      return 0;
    }
  }
  return usage("the commands are keys, check, map, text and words");
}
