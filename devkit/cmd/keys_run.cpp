// eldennet-engine devkit keys: the key check (proposal 0013 §9.1).
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "ask_file.hpp"
#include "devkit_cmd.hpp"
#include "en/dk/file.hpp"
#include "key_check.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

constexpr std::uint64_t kMaxIndexBytes = 64ull << 20;

const char* how(OpenedBy by) {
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
  std::optional<fs::path> exe_path;
  std::string out;
  bool ask = false;
  KeyCheckOptions options;
  options.threads = usual_threads();
  for (int i = 0; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") {
      show_usage(stdout);
      return 0;
    }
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
  show_disclosure(stdout);
  if (ask) {
    exe_path = asked(ask_executable(), "the game's executable");
    if (!exe_path) return 2;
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

  const FoundArchives found = find_archives(exe_path->has_parent_path() ? exe_path->parent_path() : ".");
  const std::vector<ArchivePaths>& archives = found.archives;
  if (archives.empty()) {
    std::fputs("devkit: no archives beside the executable. Choose the eldenring.exe in the game's Game folder, where\n"
               "the large .bdt files are.\n", stderr);
    return 4;
  }
  std::vector<std::vector<std::byte>> indexes;
  std::vector<ArchiveInput> input;
  for (const ArchivePaths& a : archives) {
    auto index = read_file(a.index, kMaxIndexBytes);
    std::error_code ec;
    const std::uintmax_t data_bytes = fs::file_size(a.data, ec);
    if (!index || ec) {
      std::fprintf(stderr, "devkit: archive %zu cannot be read, or its index is larger than 64 MiB\n", indexes.size());
      return 4;
    }
    indexes.push_back(std::move(*index));
    input.push_back(ArchiveInput{indexes.back(), data_bytes, a.depth});
  }

  std::printf("devkit: %zu archives. Looking for their keys; this takes from a few seconds to about %u minutes.\n",
              archives.size(), static_cast<unsigned>(options.trial_limit.count() / 60'000 + 1));
  std::fflush(stdout);
  const KeyCheck check = check_keys(*exe, *image, input, options);

  if (const int refused = put_report(write_report(check), keys_vocabulary(), out); refused != 0) return refused;

  for (std::size_t i = 0; i < check.archives.size(); ++i) {
    const ArchiveCheck& a = check.archives[i];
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
  if (found.alone != 0) std::printf("devkit: %u more index files have no data file beside them\n", found.alone);
  std::printf("devkit: %zu of %zu archives opened; the report is written\n", check.opened(), check.archives.size());
  return check.complete() ? 0 : 1;
}

}  // namespace en::dk::cmd
