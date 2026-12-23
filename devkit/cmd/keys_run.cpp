// eldennet-engine devkit keys: the key check (proposal 0013 §9.1).
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "devkit_cmd.hpp"
#include "en/dk/file.hpp"
#include "en/dk/limits.hpp"
#include "installed.hpp"
#include "key_check.hpp"
#include "say.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

constexpr std::uint64_t kMaxIndexBytes = 64ull << 20;

Word how(OpenedBy by) {
  switch (by) {
    case OpenedBy::Plain: return "opened, never encrypted";
    case OpenedBy::Text: return "opened, with a key found in its text form";
    case OpenedBy::Binary: return "opened, with a key found in its binary form";
    case OpenedBy::Trial: return "opened, with a key found by the trial";
    case OpenedBy::None: break;
  }
  return "not opened";
}

}  // namespace

int run_keys(int argc, char** argv) {
  Given given;
  std::string out;
  KeyCheckOptions options;
  options.threads = usual_threads();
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
    } else if (!given.exe) {
      given.exe = fs::path(a);
    } else {
      return usage("one executable at a time");
    }
  }
  if (given.ways() != 1 || out.empty()) return usage("one of <exe>, --installed and --ask, and --out, are needed");
  show_disclosure(stdout);
  keep_log(out);
  if (const int none = find_executable(given); none != 0) return none;
  const std::optional<fs::path>& exe_path = given.exe;

  const auto exe = read_file(*exe_path, kMaxExeBytes);
  if (!exe) {
    complain("the executable cannot be read, or is larger than 1 GiB");
    return 3;
  }
  const auto image = en::gal::read_image(en::gal::SpanSource(*exe), en::gal::ImageLayout::File);
  if (!image) {
    complain("the executable is not a PE32+ image for x64");
    return 3;
  }

  const FoundArchives found = find_archives(exe_path->has_parent_path() ? exe_path->parent_path() : ".");
  const std::vector<ArchivePaths>& archives = found.archives;
  if (archives.empty()) {
    complain("no archives beside the executable. Choose the eldenring.exe in the game's Game folder, where\n"
             "the large .bdt files are.");
    return 4;
  }
  std::vector<std::vector<std::byte>> indexes;
  std::vector<ArchiveInput> input;
  for (const ArchivePaths& a : archives) {
    auto index = read_file(a.index, kMaxIndexBytes);
    std::error_code ec;
    const std::uintmax_t data_bytes = fs::file_size(a.data, ec);
    if (!index || ec) {
      complain("archive {} cannot be read, or its index is larger than 64 MiB", indexes.size());
      return 4;
    }
    indexes.push_back(std::move(*index));
    input.push_back(ArchiveInput{indexes.back(), data_bytes, a.depth});
  }

  say("{} archives. Looking for their keys; this takes from a few seconds to about {} minutes.",
      archives.size(), options.trial_limit.count() / 60'000 + 1);
  const KeyCheck check = check_keys(*exe, *image, input, options);

  if (const int refused = put_report(write_report(check), keys_vocabulary(), out); refused != 0) return refused;

  for (std::size_t i = 0; i < check.archives.size(); ++i) {
    const ArchiveCheck& a = check.archives[i];
    if (a.opened()) {
      say("archive {}: {}; {} entries, {}", i, how(a.by), a.index.entries,
          a.index.holds() ? Word("its index holds") : Word("its index is not as expected"));
    } else {
      say("archive {}: {}", i, how(a.by));
    }
  }
  if (check.trial_ran) {
    say("every number in the file was tried as a key: {} s{}",
        check.trial_millis / 1000, check.trial_cut ? Word(", cut by its time limit") : Word(""));
  }
  if (found.alone != 0) say("{} more index files have no data file beside them", found.alone);
  say("{} of {} archives opened; the report is written", check.opened(), check.archives.size());
  return check.complete() ? 0 : 1;
}

}  // namespace en::dk::cmd
