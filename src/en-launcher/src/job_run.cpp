// A focused job's run from its file (job_run.hpp).
#include "en/launcher/job_run.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <optional>
#include <span>
#include <system_error>
#include <vector>

#include "en/launcher/answers.hpp"
#include "en/launcher/notes.hpp"
#include "en/launcher/sha256.hpp"
#include "en/proto/log_stamp.hpp"
#include "en/proto/watch.hpp"

namespace en::launcher {

namespace fs = std::filesystem;
using proto::Unexpected;

namespace {

// A run's files by the names the round and the launcher give them; anything else in the folder is not ours to name.
constexpr std::array<std::string_view, 14> kOurs{
    kJobCopy,       "lodestar-found.json", "lodestar-table.toml", "lodestar-tape.bin", "lodestar-points.bin",
    "lodestar-turns.bin", "lodestar-turns-2.bin", "lodestar-turns-3.bin", "lodestar-turns-4.bin",
    kOlderLog,      "eldennet.log",        "launcher.log",        kNotesFile,          kAnswersFile};
constexpr std::string_view kShots = "shots";
constexpr std::string_view kPackWord = "pack-asked.txt";
constexpr std::array<std::string_view, 2> kPackBeside{"start-files.log", "launcher-last.log"};

std::string hex(std::span<const std::uint8_t> bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string out;
  out.reserve(bytes.size() * 2);
  for (const std::uint8_t b : bytes) {
    out += digits[b >> 4];
    out += digits[b & 15];
  }
  return out;
}

std::array<std::uint8_t, 32> sha256_of(std::string_view text) {
  Sha256 h;
  h.update(std::as_bytes(std::span(text.data(), text.size())));
  return h.finish();
}

std::string again_folder(std::uint32_t n) { return "again-" + std::to_string(n); }

bool put(const fs::path& file, std::string_view text) {
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  out.write(text.data(), static_cast<std::streamsize>(text.size()));
  out.close();
  return !out.fail();
}

bool is_file(const fs::path& p) {
  std::error_code ec;
  return fs::is_regular_file(fs::symlink_status(p, ec)) && !ec;
}

bool is_folder(const fs::path& p) {
  std::error_code ec;
  return fs::is_directory(fs::symlink_status(p, ec)) && !ec;
}

bool empty_folder(const fs::path& p) {
  std::error_code ec;
  const bool none = fs::is_empty(p, ec);
  return none && !ec;
}

// The last line of a run's log that begins with `head`, without its date and time and its end; empty: none.
std::string last_line(const fs::path& file, std::string_view head) {
  std::ifstream in(file, std::ios::binary);
  std::string line, last;
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (const std::string_view row = proto::without_stamp(line); row.starts_with(head)) last = std::string(row);
  }
  return last;
}

// The value of `key` in a line of our logs' form (`key=value`, no blank in it); empty: it has none.
std::string value_of(std::string_view line, std::string_view key) {
  const std::string want = " " + std::string(key) + "=";
  const std::size_t at = line.find(want);
  if (at == std::string_view::npos) return {};
  const std::size_t from = at + want.size();
  return std::string(line.substr(from, line.find(' ', from) - from));
}

// How the run ended (Engine's K478): the process's exit code, and what the launcher called the end; the milliseconds
// from the round's leaving, after which nothing of EldenNet's works any more, to that end; and the last line of
// EldenNet's own log. All of it from the run's two logs, which the launcher checked as it kept them.
std::string end_text(const fs::path& folder) {
  const auto plain = [](std::string_view text) {
    std::string out;
    for (const char c : text.substr(0, 400)) {
      if (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') out += c;
    }
    return "\"" + out + "\"";
  };
  const auto ms = [](const std::string& line) -> std::optional<long long> {
    const std::string t = value_of(line, "t");
    if (t.empty() || t.size() > 15 || t.find_first_not_of("0123456789") != std::string::npos) return std::nullopt;
    return std::stoll(t);
  };
  const std::string end = last_line(folder / "launcher.log", "LAUNCHER end ");
  const auto left_ms = ms(last_line(folder / "launcher.log", "LAUNCHER round left ")), end_ms = ms(end);
  std::string out = "\"exit_code\": " + plain(value_of(end, "exit_code")) + ", \"end\": " + plain(value_of(end, "kind"));
  if (left_ms && end_ms && *end_ms >= *left_ms) out += ", \"after_leaving_ms\": " + std::to_string(*end_ms - *left_ms);
  return out + ", \"last_line\": " + plain(last_line(folder / "eldennet.log", "ELDENNET "));
}

// One run of the summary.
std::optional<std::string> run_text(const fs::path& folder, std::string_view name, bool first) {
  std::string files;
  std::size_t shots = 0, others = 0;
  std::error_code ec;
  for (const std::string_view ours : kOurs) {
    if (!is_file(folder / ours)) continue;
    const auto h = sha256_file(folder / ours);
    if (!h) return std::nullopt;
    files += std::string(files.empty() ? "" : ",") + "\n    {\"name\": \"" + std::string(ours) +
             "\", \"bytes\": " + std::to_string(h->size) + ", \"sha256\": \"" + hex(h->sha256) + "\"}";
  }
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string entry = it->path().filename().string();
    if (std::find(kOurs.begin(), kOurs.end(), entry) != kOurs.end()) continue;
    if (entry == kShots) continue;
    if (first && (entry == kJobSummary || entry.rfind("again-", 0) == 0)) continue;
    ++others;
  }
  if (ec) return std::nullopt;
  if (is_folder(folder / kShots)) {
    for (fs::directory_iterator it(folder / kShots, ec), end; !ec && it != end; it.increment(ec)) {
      ++(proto::watch::is_shot_name(it->path().filename().string()) ? shots : others);
    }
    if (ec) return std::nullopt;
  }
  return "\n  {\"folder\": \"" + std::string(name) + "\", \"pictures\": " + std::to_string(shots) +
         ", \"others\": " + std::to_string(others) + ", " + end_text(folder) + ", \"files\": [" + files + "]}";
}

}  // namespace

proto::Expected<CheckedJob, std::string> check_job(std::string_view text, std::string_view want,
                                                   const gal::job::ReadOptions& words) {
  CheckedJob out;
  out.sha256_bytes = sha256_of(text);
  out.sha256 = hex(out.sha256_bytes);
  if (!want.empty() && want != out.sha256) {
    return Unexpected{std::string("the job file is not the one this package was made with")};
  }
  auto job = gal::job::read_job(text, words);
  if (!job) {
    std::string all;
    for (const gal::SchemaError& e : job.error()) all += (all.empty() ? "" : "\n") + gal::describe(e);
    return Unexpected{std::move(all)};
  }
  out.job = std::move(*job);
  out.text = std::string(text);
  return out;
}

std::vector<std::string> run_logs(const fs::path& logs, const fs::path& folder) {
  std::vector<std::string> out{"eldennet.log", "launcher.log"};
  std::error_code ec, older;
  const auto began = fs::last_write_time(folder / kJobCopy, ec);
  const auto written = fs::last_write_time(logs / kOlderLog, older);
  if (is_file(logs / kOlderLog) && !ec && !older && written >= began) out.insert(out.begin(), std::string(kOlderLog));
  return out;
}

proto::Expected<JobRun, std::string> make_job_run(const fs::path& probe, const CheckedJob& checked) {
  const std::string name = gal::job::folder_of(checked.job.id);
  if (name.empty()) return Unexpected{std::string("the job has no id")};
  JobRun run;
  const fs::path home = probe / name;
  run.folder = home;
  if (is_file(home / kJobCopy)) {
    const auto kept = sha256_file(home / kJobCopy);
    if (!kept) return Unexpected{"the file of " + name + "'s first run cannot be read"};
    if (hex(kept->sha256) != checked.sha256) {
      return Unexpected{name + " already holds a run of another job file; move that folder away, or keep it and tell "
                               "us"};
    }
    for (run.again = 1; run.again <= kMaxAgain; ++run.again) {
      run.folder = home / again_folder(run.again);
      std::error_code ec;
      const bool there = fs::exists(fs::symlink_status(run.folder, ec));
      if (!there || (is_folder(run.folder) && empty_folder(run.folder))) break;
    }
    if (run.again > kMaxAgain) return Unexpected{name + " holds as many runs as it can"};
  } else {
    std::error_code ec;
    if (fs::exists(fs::symlink_status(home, ec)) && !(is_folder(home) && empty_folder(home))) {
      return Unexpected{name + " holds files that came from no job file; move that folder away"};
    }
  }
  std::error_code ec;
  fs::create_directories(run.folder, ec);
  if (ec || !put(run.folder / kJobCopy, checked.text)) {
    return Unexpected{std::string("the job's folder cannot be written")};
  }
  return run;
}

bool write_job_summary(const fs::path& probe, std::string_view id) {
  const std::string name = gal::job::folder_of(id);
  if (name.empty()) return false;
  const fs::path home = probe / name;
  const auto kept = sha256_file(home / kJobCopy);
  if (!kept) return false;
  std::string runs;
  const auto add = [&](const fs::path& folder, const std::string& label, bool first) {
    const auto text = run_text(folder, label, first);
    if (text) runs += (runs.empty() ? "" : ",") + *text;
    return text.has_value();
  };
  if (!add(home, name, true)) return false;
  for (std::uint32_t n = 1; n <= kMaxAgain; ++n) {
    const std::string again = again_folder(n);
    if (!is_file(home / again / kJobCopy)) continue;  // a run whose folder was moved away leaves a gap, not an end
    if (!add(home / again, name + "/" + again, false)) return false;
  }
  return put(home / kJobSummary, "{\"schema\": 2, \"job\": \"" + std::string(id) + "\", \"job_file_sha256\": \"" +
                                     hex(kept->sha256) + "\", \"runs\": [" + runs + "\n]}\n");
}

bool ask_pack(const fs::path& probe, std::string_view id) {
  return !gal::job::folder_of(id).empty() && put(probe / kPackWord, id);
}

bool take_pack(const fs::path& probe, std::string_view id) {
  std::string said;
  {
    std::ifstream in(probe / kPackWord, std::ios::binary);
    std::getline(in, said);
  }
  std::error_code ec;
  fs::remove(probe / kPackWord, ec);
  return !said.empty() && said == id;
}

std::string pack_name(std::string_view id, std::string_view stamp) {
  if (gal::job::folder_of(id).empty()) return {};
  std::string out = "EldenNet-" + std::string(id);
  if (stamp.size() >= 8 && stamp.substr(0, 8).find_first_not_of("0123456789") == std::string_view::npos) {
    out += "-" + std::string(stamp.substr(0, 4)) + "-" + std::string(stamp.substr(4, 2)) + "-" +
           std::string(stamp.substr(6, 2));
  }
  return out;
}

std::vector<PackFile> pack_files(const fs::path& probe, const fs::path& crashes, std::string_view id) {
  std::vector<PackFile> out;
  const std::string name = gal::job::folder_of(id);
  if (name.empty()) return out;
  for (const std::string_view beside : kPackBeside) {
    if (is_file(probe / beside)) out.push_back({probe / beside, std::string(beside)});
  }
  // The job's last run began when its copy of the job file was written: a record from before that is another run's.
  std::optional<fs::file_time_type> began;
  for (std::uint32_t n = 0; n <= kMaxAgain; ++n) {
    const fs::path copy = (n == 0 ? probe / name : probe / name / again_folder(n)) / kJobCopy;
    std::error_code ec;
    const auto at = fs::last_write_time(copy, ec);
    if (!ec && (!began || at > *began)) began = at;
  }
  if (!began) return out;
  const std::size_t logs = out.size();
  std::error_code ec;
  for (fs::directory_iterator it(crashes, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string record = it->path().filename().string();
    if (!record.starts_with("crash-") || !record.ends_with(".json") || !is_file(it->path())) continue;
    std::error_code no_time;
    const auto at = fs::last_write_time(it->path(), no_time);
    if (!no_time && at >= *began) out.push_back({it->path(), record});
  }
  std::sort(out.begin() + static_cast<std::ptrdiff_t>(logs), out.end(),
            [](const PackFile& a, const PackFile& b) { return a.name < b.name; });
  return out;
}

bool is_job_file(std::string_view path) noexcept {
  constexpr std::string_view kAgain = "again-";
  bool first = true;
  if (path.starts_with(kAgain)) {  // a later run's: the same names, but for the summary of them all
    const std::size_t end = path.find('/');
    if (end == std::string_view::npos || end == kAgain.size()) return false;
    const std::string_view n = path.substr(kAgain.size(), end - kAgain.size());
    if (n.find_first_not_of("0123456789") != std::string_view::npos) return false;
    path.remove_prefix(end + 1);
    first = false;
  }
  if (const std::size_t at = path.find('/'); at != std::string_view::npos) {
    return path.substr(0, at) == kShots && proto::watch::is_shot_name(path.substr(at + 1));
  }
  return (first && path == kJobSummary) || std::find(kOurs.begin(), kOurs.end(), path) != kOurs.end();
}

std::string job_line(const CheckedJob& checked) {
  std::uint32_t waits = 0, seconds = 0, asks = 0;
  for (const gal::job::Step& s : checked.job.steps) {
    waits += s.wait ? 1 : 0;
    seconds += s.seconds;
    asks += static_cast<std::uint32_t>(s.expect.size());
  }
  return "job ok=1 id=" + checked.job.id + " steps=" + std::to_string(checked.job.steps.size()) +
         " marks=" + std::to_string(checked.job.marks()) + " waits=" + std::to_string(waits) +
         " wait_s=" + std::to_string(seconds) + " watches=" + std::to_string(checked.job.watches.size()) +
         " small=" + std::to_string(checked.job.small_numbers.size()) + " tables=" + (checked.job.tables ? "1" : "0") +
         " names=" + std::to_string(checked.job.names.size()) +
         " ranges=" + std::to_string(checked.job.ranges.size()) +
         " sheets=" + std::to_string(checked.job.sheets.size()) + " items=" + (checked.job.items ? "1" : "0") +
         " fields=" + std::to_string(checked.job.fields.size()) + (checked.job.bodies ? " bodies=1" : "") +
         (checked.job.points ? " points=1" : "") + (checked.job.turns ? " turns=1" : "") +
         (!checked.job.markers.empty() ? " marker=" + std::to_string(checked.job.markers.size()) : "") +
         " expects=" + std::to_string(asks) + " sheet=" + (checked.job.needs_word() ? "1" : "0") +
         " sha256=" + checked.sha256;
}

}  // namespace en::launcher
