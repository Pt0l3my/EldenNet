// A job file's run (job_run.hpp): the hash, one file an id, a run that adds and never writes over, the summary.
#include <doctest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "en/launcher/job_run.hpp"
#include "en/launcher/sha256.hpp"
#include "job_files_text.hpp"

using namespace en::launcher;
namespace fs = std::filesystem;

namespace {

struct Folder {
  fs::path path;
  Folder() {
    std::random_device rd;
    path = fs::temp_directory_path() / ("en-job-" + std::to_string(rd()) + std::to_string(rd()));
    fs::create_directories(path);
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

void put(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}
std::string get(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::ostringstream s;
  s << in.rdbuf();
  return s.str();
}

CheckedJob checked(std::string_view text) {
  auto c = check_job(text, "", {true});
  REQUIRE(c.has_value());
  return std::move(*c);
}

}  // namespace

TEST_CASE("job run: the file is the one the package names, or it is refused") {
  const CheckedJob c = checked(kP50Place);
  CHECK(c.sha256.size() == 64);
  CHECK(check_job(kP50Place, c.sha256, {}).has_value());
  const std::string other = std::string(kP50Place) + "#\n";
  REQUIRE_FALSE(check_job(other, c.sha256, {}).has_value());
  CHECK(check_job(other, c.sha256, {}).error() == "the job file is not the one this package was made with");
  // The hash first, then the reader's own words, a line each.
  const auto bad = check_job("schema = 2\nid = \"A\"\n", "", {});
  REQUIRE_FALSE(bad.has_value());
  CHECK(bad.error().find("job file: schema: must be between 1 and 1\njob file: id: ") == 0);
  CHECK_FALSE(check_job(kP50Settings, "", {}).has_value());
  CHECK(check_job(kP50Settings, "", {true}).has_value());
  CHECK(job_line(c).find("job ok=1 id=p50-place steps=16 marks=11 waits=7 wait_s=175 watches=5 small=3 tables=0 "
                         "names=0 ranges=0 sheets=0 items=0 fields=0 expects=10 sheet=0 sha256=") == 0);
}

TEST_CASE("job run: a second run adds and never touches the first; another file under the id is refused") {
  Folder probe;
  const CheckedJob c = checked(kP50Place);
  const auto first = make_job_run(probe.path, c);
  REQUIRE(first.has_value());
  CHECK(first->again == 0);
  CHECK(first->folder == probe.path / "job-p50-place");
  CHECK(get(first->folder / "job.toml") == kP50Place);
  put(first->folder / "lodestar-found.json", "first");
  for (std::uint32_t n = 1; n <= 3; ++n) {
    const auto again = make_job_run(probe.path, c);
    REQUIRE(again.has_value());
    CHECK(again->again == n);
    CHECK(again->folder == probe.path / "job-p50-place" / ("again-" + std::to_string(n)));
    CHECK(get(again->folder / "job.toml") == kP50Place);
    put(again->folder / "lodestar-found.json", "run " + std::to_string(n));
  }
  CHECK(get(first->folder / "lodestar-found.json") == "first");
  const CheckedJob other = checked(std::string(kP50Place) + "# changed\n");
  const auto refused = make_job_run(probe.path, other);
  REQUIRE_FALSE(refused.has_value());
  CHECK(refused.error().find("already holds a run of another job file") != std::string::npos);
  CHECK(get(first->folder / "job.toml") == kP50Place);
  CHECK_FALSE(fs::exists(first->folder / "again-4"));
  // Another job beside it is a first run of its own.
  const auto beside = make_job_run(probe.path, checked(kP50Great));
  REQUIRE(beside.has_value());
  CHECK(beside->again == 0);
}

TEST_CASE("job run: a folder that holds something else is refused, an empty one is taken") {
  Folder probe;
  const CheckedJob c = checked(kP50Place);
  put(probe.path / "job-p50-place" / "lodestar-found.json", "x");
  CHECK_FALSE(make_job_run(probe.path, c).has_value());
  fs::remove(probe.path / "job-p50-place" / "lodestar-found.json");
  CHECK(make_job_run(probe.path, c).has_value());
}

TEST_CASE("job run: the summary says which run each file came from, and names nothing that is not ours") {
  Folder probe;
  const CheckedJob c = checked(kP50Place);
  const auto first = make_job_run(probe.path, c);
  REQUIRE(first.has_value());
  put(first->folder / "lodestar-found.json", "one");
  put(first->folder / "shots" / "shot-000012345-press.jpg", "p");
  put(first->folder / "shots" / "holiday.jpg", "p");
  put(first->folder / "my own notes.txt", "x");
  const auto again = make_job_run(probe.path, c);
  REQUIRE(again.has_value());
  put(again->folder / "lodestar-found.json", "two");
  put(again->folder / "lodestar-tape.bin", "tape");
  put(again->folder / "launcher.log",
      "LAUNCHER round left t=612256\r\nLAUNCHER status marks=9 t=614285\r\n"
      "[2026-03-09 01:02:05.040] LAUNCHER end exit_code=0xC0000374 kind=crash crash_filter=0 marks=9 t=624113\r\nLAUNCHER read step=reports_clean t=624121\r\n");
  put(again->folder / "eldennet.log",
      "ELDENNET read stage=leave marks=9 t=609693\r\n[2026-03-09 01:02:05.040] ELDENNET read stage=left why=\"done\" t=609729\r\n\r\n");
  REQUIRE(write_job_summary(probe.path, "p50-place"));
  const std::string text = get(first->folder / "job-runs.json");
  CHECK(text.find("holiday") == std::string::npos);
  CHECK(text.find("notes") == std::string::npos);
  const auto j = nlohmann::json::parse(text, nullptr, false);
  REQUIRE_FALSE(j.is_discarded());
  CHECK(j["job"] == "p50-place");
  CHECK(j["job_file_sha256"] == c.sha256);
  REQUIRE(j["runs"].size() == 2);
  CHECK(j["runs"][0]["folder"] == "job-p50-place");
  CHECK(j["runs"][0]["pictures"] == 1);
  CHECK(j["runs"][0]["others"] == 2);
  CHECK(j["runs"][0]["files"].size() == 2);
  CHECK(j["runs"][1]["folder"] == "job-p50-place/again-1");
  REQUIRE(j["runs"][1]["files"].size() == 5);
  // How each ended: the first left no log.
  CHECK(j["runs"][0]["exit_code"] == "");
  CHECK(j["runs"][0]["last_line"] == "");
  CHECK_FALSE(j["runs"][0].contains("after_leaving_ms"));
  CHECK(j["runs"][1]["exit_code"] == "0xC0000374");
  CHECK(j["runs"][1]["end"] == "crash");
  CHECK(j["runs"][1]["after_leaving_ms"] == 11857);
  CHECK(j["runs"][1]["last_line"] == "ELDENNET read stage=left why=done t=609729");
  CHECK(j["runs"][1]["files"][1]["name"] == "lodestar-found.json");
  CHECK(j["runs"][1]["files"][1]["bytes"] == 3);
  CHECK(j["runs"][0]["files"][1]["sha256"] != j["runs"][1]["files"][1]["sha256"]);
  CHECK_FALSE(write_job_summary(probe.path, "none"));
  CHECK_FALSE(write_job_summary(probe.path, "../x"));
}

TEST_CASE("job run: the word to pack a job's files is kept for that job alone, and is gone once it was asked for") {
  const Folder f;
  CHECK_FALSE(take_pack(f.path, "p70-compass"));
  CHECK(ask_pack(f.path, "p70-compass"));
  CHECK(take_pack(f.path, "p70-compass"));
  CHECK_FALSE(take_pack(f.path, "p70-compass"));
  CHECK(ask_pack(f.path, "p70-compass"));
  CHECK_FALSE(take_pack(f.path, "p70-other"));  // another job's word is no word for this one, and does not wait
  CHECK_FALSE(take_pack(f.path, "p70-compass"));
  CHECK(fs::is_empty(f.path));
  CHECK_FALSE(ask_pack(f.path, "../else"));
}

TEST_CASE("job run: the packed file is called what it is, with the day and no time of day") {
  CHECK(pack_name("p70-compass", "20261228-093001") == "EldenNet-p70-compass-2026-12-28");
  CHECK(pack_name("p70-compass", "") == "EldenNet-p70-compass");
  CHECK(pack_name("p70-compass", "2026-12-28") == "EldenNet-p70-compass");
  CHECK(pack_name("../else", "20261228-093001").empty());
}

TEST_CASE("job run: a log put aside goes with the run that wrote in it, and with no other") {
  Folder probe;
  const auto run = make_job_run(probe.path, checked(kP50Place));
  REQUIRE(run.has_value());
  const std::vector<std::string> two{"eldennet.log", "launcher.log"}, three{"eldennet.1.log", "eldennet.log", "launcher.log"};
  const fs::path logs = probe.path / "logs";
  put(logs / "eldennet.log", "new");
  CHECK(run_logs(logs, run->folder) == two);
  put(logs / "eldennet.1.log", "old");
  const auto began = fs::last_write_time(run->folder / "job.toml");
  fs::last_write_time(logs / "eldennet.1.log", began - std::chrono::hours(1));
  CHECK(run_logs(logs, run->folder) == two);
  fs::last_write_time(logs / "eldennet.1.log", began + std::chrono::minutes(5));
  CHECK(run_logs(logs, run->folder) == three);
  fs::remove(run->folder / "job.toml");  // nothing says when the run began
  CHECK(run_logs(logs, run->folder) == two);
}

TEST_CASE("job run: of the job's folder only what the round and the launcher wrote is ours to pack") {
  for (const char* ours : {"job.toml", "job-runs.json", "lodestar-found.json", "lodestar-turns.bin",
                           "lodestar-turns-2.bin", "again-1/lodestar-turns-4.bin", "launcher.log", "notes.txt",
                           "eldennet.1.log", "again-1/eldennet.1.log",
                           "answers.jsonl", "shots/shot-000003125-press.jpg", "again-1/job.toml", "again-12/eldennet.log",
                           "again-2/shots/shot-000000000-test.jpg"}) {
    CHECK_MESSAGE(is_job_file(ours), ours);
  }
  for (const char* other : {"", "backup.bin", "lodestar-turns-1.bin", "lodestar-turns-5.bin", "ER0000.sl2", "save.7z", "shots", "shots/", "shots/mine.jpg", "shots/job.toml",
                            "shots/more/shot-000003125-press.jpg", "job.toml/x", "JOB.TOML.bak", "again-1", "again-/job.toml",
                            "again-1x/job.toml", "again-1/job-runs.json", "again-1/again-2/job.toml", "again-1/backup.bin",
                            "mine/job.toml", "foes-sheet.html", "../job.toml"}) {
    CHECK_FALSE_MESSAGE(is_job_file(other), other);
  }
}

TEST_CASE("job run: beside the job's folder go the two logs and the crash records of its last run, and nothing else") {
  using namespace std::chrono_literals;
  const Folder f;
  const fs::path probe = f.path / "probe", crashes = f.path / "crashes";
  CHECK(pack_files(probe, crashes, "p70-compass").empty());
  put(probe / "start-files.log", "a");
  put(probe / "launcher-last.log", "b");
  put(probe / "pack-asked.txt", "p70-compass");
  put(probe / "job-p69-mute" / "job.toml", "another's");
  put(crashes / "crash-20261228-100000-7.json", "{}");
  auto files = pack_files(probe, crashes, "p70-compass");  // no run of this job: no record can be its own
  REQUIRE(files.size() == 2);
  CHECK(files[0].name == "start-files.log");
  CHECK(files[1].name == "launcher-last.log");
  put(probe / "job-p70-compass" / "job.toml", "x");
  put(probe / "job-p70-compass" / "again-1" / "job.toml", "x");
  put(crashes / "crash-20261228-110000-8.json", "{}");
  put(crashes / "crash-20261228-120000-9.json", "{}");
  put(crashes / "launcher-state.toml", "");
  put(crashes / "crash-20261228-120000-9.dmp", "never");
  const auto began = fs::last_write_time(probe / "job-p70-compass" / "job.toml");
  fs::last_write_time(probe / "job-p70-compass" / "again-1" / "job.toml", began + 60min);
  fs::last_write_time(crashes / "crash-20261228-100000-7.json", began - 1min);
  fs::last_write_time(crashes / "crash-20261228-110000-8.json", began + 5min);  // the first run's, sent already
  fs::last_write_time(crashes / "crash-20261228-120000-9.json", began + 65min);
  files = pack_files(probe, crashes, "p70-compass");
  REQUIRE(files.size() == 3);
  CHECK(files[2].name == "crash-20261228-120000-9.json");
  CHECK(files[2].file == crashes / "crash-20261228-120000-9.json");
}
