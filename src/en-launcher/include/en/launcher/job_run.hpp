#pragma once
// A focused job's run from its file (handover-2026-11-21, JOB-FILES.md; Engine's K315 and K326): the file checked by
// en-gal's one reader and against the hash the package names, and the run's own folder made. Portable, tested on Linux.
//
// One id, one file: `job-<id>` keeps the file its first run was made from (job.toml). A run of another file under the
// same id is refused, since two jobs' data in one folder could not be told apart. A run of the same file adds to the
// folder: the first run's files stay as they are, and each later run writes into `again-1`, `again-2` and so on. The
// summary beside them (job-runs.json) says which run each file came from.
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "en/gal/job_file.hpp"
#include "en/proto/expected.hpp"

namespace en::launcher {

inline constexpr std::string_view kJobCopy = "job.toml";
inline constexpr std::string_view kJobSummary = "job-runs.json";
inline constexpr std::string_view kSheetPage = "foes-sheet.html";  // the pictures' page: it stays on the tester's PC
inline constexpr std::uint32_t kMaxAgain = 99;

struct CheckedJob {
  gal::job::JobFile job;
  std::string text;    // the file's bytes, as they were read and hashed
  std::array<std::uint8_t, 32> sha256_bytes{};
  std::string sha256;  // the same as 64 lower-case hex digits
};
// `want`: the hash the start file carries, or nothing where there is none (--check-job alone). The error is for the
// tester's console: each problem on a line of its own, the file's line and the rule, and no value of it.
[[nodiscard]] proto::Expected<CheckedJob, std::string> check_job(std::string_view text, std::string_view want,
                                                                 const gal::job::ReadOptions& words);

struct JobRun {
  std::uint32_t again = 0;       // 0: the job's first run
  std::filesystem::path folder;  // where this run's files go: job-<id>, or job-<id>/again-N
};
// The run's folder made, under `probe`, with the file's copy in it.
[[nodiscard]] proto::Expected<JobRun, std::string> make_job_run(const std::filesystem::path& probe,
                                                                const CheckedJob& checked);

// EldenNet's log puts itself aside under this name once it is past its size, and begins anew (one older file is kept).
inline constexpr std::string_view kOlderLog = "eldennet.1.log";
// The logs of the run whose folder that is, oldest first, by their names in `logs`: the two, and the one put aside where
// it was written to since the run began (the file's copy in its folder tells when). One of a day before is not this run's.
[[nodiscard]] std::vector<std::string> run_logs(const std::filesystem::path& logs, const std::filesystem::path& folder);

// job-runs.json written anew from what lies in `job-<id>`: each run's files by our own names, with their sizes and
// hashes, its pictures by their count, and anything else by its count alone; and how the run ended, by its own two logs:
// the game's exit code, and the last line that EldenNet wrote (Engine's K478). False: it could not be written.
bool write_job_summary(const std::filesystem::path& probe, std::string_view id);

// F7 at a job's end (the owner, 2026-12-27): its files into one, for sending. The launcher that watches the game only
// keeps the word, in the probe folder: the game has yet to close, and the page of the pictures to be written. The start
// file's last line packs them (--pack-job). False: it could not be kept.
bool ask_pack(const std::filesystem::path& probe, std::string_view id);
// Whether it was asked for this job. The word is gone after that, whichever job it was for.
[[nodiscard]] bool take_pack(const std::filesystem::path& probe, std::string_view id);
// What the packed file is called, without its end: what it is and the day, as in EldenNet-p70-compass-2026-12-28.
// `stamp` is the launcher's local time (YYYYMMDD-HHMMSS), whose time of day stays out of it. Empty: no job's id.
[[nodiscard]] std::string pack_name(std::string_view id, std::string_view stamp);
// The files that go in beside the job's own folder, each with its name in there: the two logs that lie in the probe
// folder itself, and the crash records written since the job's last run began.
struct PackFile {
  std::filesystem::path file;
  std::string name;
};
[[nodiscard]] std::vector<PackFile> pack_files(const std::filesystem::path& probe, const std::filesystem::path& crashes,
                                               std::string_view id);

// Whether a file of a job's folder is one that the round or the launcher wrote there, by its path in it
// (`answers.jsonl`, `again-2/shots/...`): what goes into the packed file. A tester may have put anything else beside
// them, a save packed by hand among it, and a save holds the player's account number.
[[nodiscard]] bool is_job_file(std::string_view path) noexcept;

// What --check-job prints of a file that is good: its marks, waits, watches and hash.
[[nodiscard]] std::string job_line(const CheckedJob& checked);

}  // namespace en::launcher
