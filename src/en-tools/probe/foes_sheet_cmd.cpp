// eldennet-engine foes-sheet: writes the contact sheet of a run of the foes watch (foes_sheet.hpp; Engine's K289)
// beside the run's report. It reads the report (which must pass its own lint first) and the NAMES of the files in
// the pictures' folder; it opens no picture, and writes one file, under a fixed name, over the one of the run
// before. Only in a tree with the probe option on (CMakeLists.txt).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "en/gal/job_file.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/report.hpp"
#include "en/proto/watch.hpp"
#include "foes_sheet.hpp"

#ifdef _WIN32
#include <windows.h>

#include <shlobj.h>
#endif

namespace {
namespace fs = std::filesystem;

int usage() {
  std::fputs("usage: eldennet-engine foes-sheet [--plan <the run's plan> | --job <the job's id>]\n"
             "                                  [--folder <the folder of lodestar-found.json>]\n"
             "  a focused job's plan (20 to 23) names the job's own folder, inside the probe's; a job file's id names\n"
             "  the folder of that job's last run there\n"
             "  writes foes-sheet.html there from the report's moment rows and the names in its shots folder\n",
             stderr);
  return 2;
}

// The folder the read-only round writes to, as the launcher finds it. Nothing on other systems: --folder says it.
std::optional<fs::path> round_folder() {
#ifdef _WIN32
  PWSTR path = nullptr;
  std::optional<fs::path> folder;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)) && path != nullptr) {
    folder = fs::path(path) / L"EldenNet" / L"probe";
  }
  CoTaskMemFree(path);
  return folder;
#else
  return std::nullopt;
#endif
}

std::optional<std::string> read_file(const fs::path& path, std::uintmax_t max_bytes) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return std::nullopt;
  const std::uintmax_t size = fs::file_size(path, ec);
  if (ec || size > max_bytes) return std::nullopt;
  std::ifstream in(path, std::ios::binary);
  std::string text(static_cast<std::size_t>(size), '\0');
  if (!in || (size != 0 && !in.read(text.data(), static_cast<std::streamsize>(size)))) return std::nullopt;
  return text;
}

// A file's name as plain ASCII, or "?" (which no rule passes): no conversion that could fail or change a letter.
std::string plain_name(const fs::path& file) {
  const fs::path::string_type& native = file.native();
  std::string name;
  name.reserve(native.size());
  for (const auto unit : native) {
    if (unit < 0x20 || unit > 0x7E) return "?";
    name += static_cast<char>(unit);
  }
  return name.empty() ? "?" : name;
}
}  // namespace

int run_foes_sheet(int argc, char** argv) {
  std::optional<fs::path> folder;
  bool by_id = false;
  std::string job;  // a focused job's own folder (Engine's K303), by the one rule of whoever writes there
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--folder") == 0 && i + 1 < argc) {
      folder = fs::path(argv[++i]);
    } else if (std::strcmp(argv[i], "--plan") == 0 && i + 1 < argc) {
      char* end = nullptr;
      const unsigned long plan = std::strtoul(argv[++i], &end, 10);
      if (end == argv[i] || *end != '\0' || plan >= en::proto::watch::kPlanCount || !job.empty()) return usage();
      job = std::string(en::proto::watch::job_folder(static_cast<std::uint32_t>(plan)));
      if (job.empty()) return usage();  // no focused job's, or a job file's, whose folder is by its id
    } else if (std::strcmp(argv[i], "--job") == 0 && i + 1 < argc) {
      if (!job.empty()) return usage();
      job = en::gal::job::folder_of(argv[++i]);
      if (job.empty()) return usage();
      by_id = true;
    } else {
      return usage();
    }
  }
  const bool by_default = !folder.has_value();
  if (by_default) folder = round_folder();
  if (!folder) return usage();
  if (!job.empty()) *folder /= job;
  if (by_id) {
    // The last run of the job (job_run.hpp): the highest again-N, where there is one.
    for (std::uint32_t n = 99; n != 0; --n) {
      const fs::path again = *folder / ("again-" + std::to_string(n));
      std::error_code ec;
      if (!fs::is_regular_file(again / "job.toml", ec)) continue;
      *folder = again;
      break;
    }
  }

  // The page of the run before goes first: a run that gives no page leaves none of an older run behind.
  const fs::path page = *folder / fs::path(std::string(en::tools::kFoesSheetFile));
  std::error_code ec;
  fs::remove(page, ec);

  namespace gal = en::gal;
  const auto report = read_file(*folder / "lodestar-found.json", gal::lodestar::vocabulary().max_bytes);
  if (!report) {
    std::puts("foes-sheet: page=none reason=no_report");
    return 1;
  }
  const gal::report::Vocabulary* kinds[] = {&gal::lodestar::vocabulary()};
  if (const auto lint = gal::report::lint(*report, kinds); !lint) {
    std::printf("foes-sheet: page=none reason=report_refused problems=%zu\n", lint.error().size());
    return 1;
  }

  // The names in the pictures' folder: plain files only, in name's order. A folder that is not there gives none.
  std::vector<std::string> names;
  std::uint32_t unread = 0;
  const fs::path shots = *folder / fs::path(std::string(en::tools::kFoesSheetShots));
  for (fs::directory_iterator it(shots, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code file_ec;
    if (!it->is_regular_file(file_ec) || file_ec) continue;
    if (names.size() >= en::tools::kFoesSheetNames * 2) {
      ++unread;
      continue;
    }
    names.push_back(plain_name(it->path().filename()));
  }
  std::sort(names.begin(), names.end());

  const en::tools::FoesSheet sheet = en::tools::foes_sheet(*report, names);
  if (!sheet.ok) {
    std::printf("foes-sheet: page=none reason=no_moments (%s)\n", sheet.error.c_str());
    return 1;
  }
  {
    std::ofstream out(page, std::ios::binary | std::ios::trunc);
    out.write(sheet.html.data(), static_cast<std::streamsize>(sheet.html.size()));
    out.flush();
    if (!out) {
      fs::remove(page, ec);
      std::puts("foes-sheet: page=none reason=not_written");
      return 1;
    }
  }
  const en::tools::FoesSheetCounts& c = sheet.counts;
  std::printf("foes-sheet: page=%s rows=%u told=%u linked=%u bare=%u names=%u refused=%u loose=%u more=%u bytes=%zu\n",
              std::string(en::tools::kFoesSheetFile).c_str(), c.rows, c.told, c.linked, c.bare, c.names, c.refused,
              c.loose, c.more + unread, sheet.html.size());
  if (by_default) {
    std::printf("The run's pictures, each beside what it was taken for (it stays on your PC; do not pack it):\n"
                "  %%APPDATA%%\\EldenNet\\probe\\%s%sfoes-sheet.html\n", job.c_str(), job.empty() ? "" : "\\");
  }
  return 0;
}
