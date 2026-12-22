// eldennet-engine devkit: the devkit's commands (O73 to O75; proposal 0013). Built so far:
//
//   eldennet-engine devkit keys <exe> --out <report.json>
//
// keys reads a game's executable file and the archives' indexes beside it, never a running game, and looks for the keys
// that open them. It says which archives opened, in a report of the kind `devkit_keys`: whole numbers, booleans and
// fixed words. A key is used in memory and nowhere else: it is not written, printed or logged, nor is where it lies.
//
// Exit codes: 0 written, every archive opened and its index holds; 1 written, something to read first; 2 usage; 3 the
// executable refused; 4 no archive beside it, or one that cannot be read; 5 the report refused (a defect); 6 the output
// not written.
#include "devkit_cmd.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "ask_file.hpp"
#include "key_check.hpp"

namespace {

namespace fs = std::filesystem;
namespace cmd = en::dk::cmd;

constexpr std::uint64_t kMaxExeBytes = 1ull << 30;
constexpr std::uint64_t kMaxIndexBytes = 64ull << 20;
constexpr std::size_t kMaxArchives = 64;
constexpr unsigned kMaxThreads = 32;

constexpr const char* kUsage =
    "usage: eldennet-engine devkit keys (<exe> | --ask) --out <report.json> [--trial-seconds N] [--threads N]\n"
    "\n"
    "Reads a game's executable file and the archives' indexes beside it (never a running game), looks in the\n"
    "executable for the keys that open those indexes, and writes a report of numbers: which archives opened, by\n"
    "which search, and how much of what is said of their format holds. The report holds whole numbers, booleans\n"
    "and fixed words only: no key, no name, no path and nothing of the game's data.\n"
    "\n"
    "  --ask               choose the executable in a file window (Windows)\n"
    "  --out FILE          where the report goes (replaced if it exists)\n"
    "  --trial-seconds N   the most time for trying every number in the file as a key, when no key is written in a\n"
    "                      usual form: 0 to 3600, 240 unless given; 0 leaves it out\n"
    "  --threads N         1 to 32; one fewer than the processor has, unless given\n"
    "\n"
    "Exit codes: 0 written, every archive opened; 1 written, something to read first; 2 usage; 3 the executable\n"
    "refused; 4 no archive beside it, or one that cannot be read; 5 the report refused (a defect); 6 the output\n"
    "not written.\n"
    "\n";

// Proposal 0002 §2.4, in the words the devkit's other commands use.
constexpr const char* kDisclosure =
    "Safe use. The EldenNet devkit reads your own copy of the game on your own PC, so that you can make and check\n"
    "mods and study your own install. It never changes the game's files, keeps no keys and shares nothing.\n"
    "What we condemn: sharing the game's files, models, textures, text, sounds or keys; using the game's content\n"
    "commercially; leaking unreleased content; cheating, or any use online or against other players; getting round\n"
    "anti-cheat; using a copy of the game you do not own. The devkit is not built for any of these, and we will not\n"
    "help with them.\n";

// A usage problem, said without repeating what was given (it may be a path).
int usage(const char* problem) {
  std::fprintf(stderr, "devkit: %s\n", problem);
  std::fputs(kUsage, stderr);
  std::fputs(kDisclosure, stderr);
  return 2;
}

int help() {
  std::fputs(kUsage, stdout);
  std::fputs(kDisclosure, stdout);
  return 0;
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

struct Archive {
  fs::path index;
  fs::path data;
  unsigned depth = 0;
};

fs::path::string_type lower(fs::path::string_type s) {
  for (auto& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<fs::path::value_type>(c - 'A' + 'a');
  }
  return s;
}

// The archives beside the executable and one folder down: each .bhd with a .bdt of the same name, numbered by folder
// depth, then by path. They are found by looking, so no list of the game's files is carried. `alone` counts the .bhd
// files without a .bdt.
std::vector<Archive> find_archives(const fs::path& folder, std::size_t* alone) {
  std::vector<Archive> found;
  const auto look = [&](const fs::path& dir, unsigned depth) {
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
      std::error_code kind;
      if (!it->is_regular_file(kind) || lower(it->path().extension().native()) != fs::path(".bhd").native()) continue;
      fs::path data = it->path();
      data.replace_extension(".bdt");
      if (!fs::is_regular_file(data, kind)) {
        ++*alone;
      } else if (found.size() < kMaxArchives) {
        found.push_back(Archive{it->path(), data, depth});
      }
    }
  };
  look(folder, 0);
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    if (it->is_directory(kind)) look(it->path(), 1);
  }
  std::sort(found.begin(), found.end(), [](const Archive& a, const Archive& b) {
    return a.depth != b.depth ? a.depth < b.depth : lower(a.index.native()) < lower(b.index.native());
  });
  return found;
}

std::optional<unsigned> number(const std::string& text, unsigned max) {
  unsigned v = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), v);
  if (error != std::errc{} || end != text.data() + text.size() || v > max) return std::nullopt;
  return v;
}

const char* how(cmd::OpenedBy by) {
  switch (by) {
    case cmd::OpenedBy::Plain: return "opened, never encrypted";
    case cmd::OpenedBy::Text: return "opened, with a key found in its text form";
    case cmd::OpenedBy::Binary: return "opened, with a key found in its binary form";
    case cmd::OpenedBy::Trial: return "opened, with a key found by the trial";
    case cmd::OpenedBy::None: break;
  }
  return "not opened";
}

int run_keys(int argc, char** argv) {
  std::optional<fs::path> exe_path;
  std::string out;
  bool ask = false;
  cmd::KeyCheckOptions options;
  const unsigned cores = std::thread::hardware_concurrency();
  options.threads = std::clamp(cores > 1 ? cores - 1 : 1, 1u, kMaxThreads);
  for (int i = 0; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") return help();
    if (a == "--ask") {
      ask = true;
    } else if (a == "--out" || a == "--trial-seconds" || a == "--threads") {
      if (i + 1 >= argc) return usage("an option needs a value");
      const std::string value = argv[++i];
      if (a == "--out") {
        out = value;
        continue;
      }
      const std::optional<unsigned> n = number(value, a == "--threads" ? kMaxThreads : 3600);
      if (!n || (a == "--threads" && *n == 0)) return usage("a number is outside its range");
      if (a == "--threads") {
        options.threads = *n;
      } else {
        options.trial_limit = std::chrono::seconds(*n);
      }
    } else if (a.rfind("--", 0) == 0) {
      return usage("an option it does not know");
    } else if (!exe_path) {
      exe_path = fs::path(a);
    } else {
      return usage("one executable at a time");
    }
  }
  if (exe_path.has_value() == ask || out.empty()) return usage("one of <exe> and --ask, and --out, are needed");
  std::fputs(kDisclosure, stdout);
  std::fputs("\n", stdout);
  std::fflush(stdout);
  if (ask) {
    exe_path = cmd::ask_executable();
    if (!exe_path) {
      std::fputs("devkit: no file was chosen in the file window, so nothing was read\n", stderr);
      return 2;
    }
  }

  const auto exe = read_file(*exe_path, kMaxExeBytes);
  if (!exe) {
    std::fputs("devkit: the executable cannot be read, or is larger than 1 GiB\n", stderr);
    return 3;
  }
  const auto image = en::gal::read_image(en::gal::SpanSource(*exe), en::gal::ImageLayout::File);
  if (!image) {
    std::fprintf(stderr, "devkit: the executable is not a PE32+ image for x64: %s\n",
                 en::gal::describe(image.error()).c_str());
    return 3;
  }

  std::size_t alone = 0;
  const std::vector<Archive> archives = find_archives(exe_path->has_parent_path() ? exe_path->parent_path() : ".", &alone);
  if (archives.empty()) {
    std::fputs("devkit: no archives beside the executable. Choose the eldenring.exe in the game's Game folder, where\n"
               "the large .bdt files are.\n", stderr);
    return 4;
  }
  std::vector<std::vector<std::byte>> indexes;
  std::vector<cmd::ArchiveInput> input;
  for (const Archive& a : archives) {
    auto index = read_file(a.index, kMaxIndexBytes);
    std::error_code ec;
    const std::uintmax_t data_bytes = fs::file_size(a.data, ec);
    if (!index || ec) {
      std::fprintf(stderr, "devkit: archive %zu cannot be read, or its index is larger than 64 MiB\n", indexes.size());
      return 4;
    }
    indexes.push_back(std::move(*index));
    input.push_back(cmd::ArchiveInput{indexes.back(), data_bytes, a.depth});
  }

  std::printf("devkit: %zu archives. Looking for their keys; this takes from a few seconds to about %u minutes.\n",
              archives.size(), static_cast<unsigned>(options.trial_limit.count() / 60'000 + 1));
  std::fflush(stdout);
  const cmd::KeyCheck check = cmd::check_keys(*exe, *image, input, options);

  const auto text = cmd::write_report(check);
  if (!text) {
    std::fprintf(stderr, "devkit: the report was refused by its writer: %s\n",
                 en::gal::report::describe(text.error()).c_str());
    return 5;
  }
  const en::gal::report::Vocabulary* known[] = {&cmd::keys_vocabulary()};
  if (const auto linted = en::gal::report::lint(*text, known); !linted) {
    for (const auto& p : linted.error()) {
      std::fprintf(stderr, "devkit: the report was refused by the lint: %s\n", en::gal::report::describe(p).c_str());
    }
    return 5;
  }
  if (!write_file(out, *text)) {
    std::fputs("devkit: the report cannot be written\n", stderr);
    return 6;
  }

  for (std::size_t i = 0; i < check.archives.size(); ++i) {
    const cmd::ArchiveCheck& a = check.archives[i];
    std::printf("devkit: archive %zu: %s", i, how(a.by));
    if (a.opened()) {
      std::printf("; %llu entries, %s", static_cast<unsigned long long>(a.index.entries),
                  a.index.holds() ? "its index holds" : "its index is not as expected");
    }
    std::puts("");
  }
  if (check.trial_ran) {
    std::printf("devkit: every number in the file was tried as a key: %llu s%s\n",
                static_cast<unsigned long long>(check.trial_millis / 1000), check.trial_cut ? ", cut by its time limit" : "");
  }
  if (alone != 0) std::printf("devkit: %zu more index files have no data file beside them\n", alone);
  std::printf("devkit: %zu of %zu archives opened; the report is written\n", check.opened(), check.archives.size());
  return check.complete() ? 0 : 1;
}

}  // namespace

int run_devkit(int argc, char** argv) {
  if (argc >= 2) {
    const std::string sub = argv[1];
    if (sub == "keys") return run_keys(argc - 2, argv + 2);
    if (sub == "--help" || sub == "-h") return help();
  }
  return usage("keys is the command built so far");
}
