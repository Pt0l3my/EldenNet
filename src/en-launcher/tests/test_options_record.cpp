// The command line, the texts, the watcher's records, the spikes' tally and the pre-flight's order.
#include <doctest.h>

#include <algorithm>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "en/launcher/options.hpp"
#include "en/launcher/record.hpp"
#include "en/launcher/texts.hpp"

using namespace en::launcher;
namespace w = en::proto::watch;

namespace {
Options parse_ok(const std::vector<std::string>& args) {
  auto o = parse_options(args);
  REQUIRE_MESSAGE(o.has_value(), (o.has_value() ? std::string{} : o.error()));
  return *o;
}
std::string parse_error(const std::vector<std::string>& args) {
  auto o = parse_options(args);
  REQUIRE_FALSE(o.has_value());
  return o.error();
}
}  // namespace

TEST_CASE("options: the window's own, and an update's") {
  const auto one = parse_options(std::vector<std::string>{"--window", "--file", "a.zip", "--releases-port", "8080"});
  REQUIRE(one.has_value());
  CHECK(one->action == Action::Start);
  CHECK(one->window);
  CHECK(one->file == "a.zip");
  CHECK(one->releases_port == 8080);
  const auto two = parse_options(std::vector<std::string>{"--update-to", "a folder", "--after", "4242"});
  REQUIRE(two.has_value());
  CHECK(two->action == Action::Update);
  CHECK(two->update_to == "a folder");
  CHECK(two->after_pid == 4242);
  const auto plain = parse_options(std::vector<std::string>{});
  REQUIRE(plain.has_value());
  CHECK_FALSE((plain->window || plain->no_window || plain->file || plain->update_to || plain->after_pid != 0));
  for (const std::vector<std::string>& bad :
       {std::vector<std::string>{"--file"}, {"--releases-port", "0"}, {"--releases-port", "65536"}, {"--after", "x"},
        {"--update-to"}, {"--update-to", "a", "--backup-only"}}) {
    CAPTURE(bad.front());
    CHECK_FALSE(parse_options(bad).has_value());
  }
}

TEST_CASE("options: the defaults start the game, inject when suspended, back up") {
  const Options o = parse_ok({});
  CHECK(o.action == Action::Start);
  CHECK(o.inject_at == InjectAt::Suspended);
  CHECK_FALSE(o.no_backup);
  CHECK(o.spike == w::Spike::None);
  CHECK(o.runs == 1);
}

TEST_CASE("options: every option, in both forms, and what follows --") {
  const Options o = parse_ok({"--game",
                              "C:\\G\\fake_game.exe",
                              "--dll=x.dll",
                              "--no-backup",
                              "--also",
                              "a.dll",
                              "--also=b.dll",
                              "--inject-at",
                              "title",
                              "--title-wait",
                              "30",
                              "--appid-method",
                              "env",
                              "--remove-after=exit",
                              "--console",
                              "--no-dialogs",
                              "--yes",
                              "--no-steam-check",
                              "--gal",
                              "g",
                              "--carried",
                              "GraceUI",
                              "--steam",
                              "s",
                              "--appdata",
                              "ad",
                              "--spike",
                              "s0a",
                              "--runs",
                              "20",
                              "--run-timeout",
                              "90",
                              "--",
                              "--frames",
                              "60",
                              "--no-window"});
  CHECK(*o.game == "C:\\G\\fake_game.exe");
  CHECK(*o.dll == "x.dll");
  CHECK(o.no_backup);
  CHECK(o.also == std::vector<std::string>{"a.dll", "b.dll"});
  CHECK(o.inject_at == InjectAt::Title);
  CHECK(o.title_wait_s == 30);
  CHECK(*o.appid_method == AppidMethod::Env);
  CHECK(*o.remove_after == RemoveAfter::Exit);
  CHECK(o.console);
  CHECK(o.no_dialogs);
  CHECK(o.yes);
  CHECK(o.no_steam_check);
  CHECK(*o.gal == "g");
  CHECK(*o.carried == "GraceUI");
  CHECK(*o.steam == "s");
  CHECK(*o.appdata == "ad");
  CHECK(o.spike == w::Spike::S0a);
  CHECK(o.runs == 20);
  CHECK(o.run_timeout_s == 90);
  CHECK(o.game_args == std::vector<std::string>{"--frames", "60", "--no-window"});
}

TEST_CASE("options: Proton's forwarded command is set aside; the actions go alone") {
  const Options o = parse_ok({"C:\\games\\fake_game.exe", "-some-flag", "--no-backup"});
  CHECK(o.ignored == 2);
  CHECK(o.action == Action::Start);
  CHECK(parse_ok({"--backup-only"}).action == Action::BackupOnly);
  CHECK(parse_ok({"--cleanup"}).action == Action::Cleanup);
  CHECK(parse_ok({"--print-diagnostics"}).action == Action::Diagnostics);
  CHECK(parse_ok({"--help"}).action == Action::Help);
  const Options watch = parse_ok({"--watch", "4321", "--console"});
  CHECK(watch.action == Action::Watch);
  CHECK(watch.watch_pid == 4321);
  CHECK(parse_ok({"--spike", "s0d-crash", "--runs", "5"}).spike == w::Spike::S0dCrash);
}

TEST_CASE("options: refusals") {
  CHECK(parse_error({"--bogus"}) == "unknown option: --bogus");
  CHECK(parse_error({"--game"}) == "missing value for --game");
  CHECK(parse_error({"--game="}) == "missing value for --game");
  CHECK(parse_error({"--no-backup=1"}) == "--no-backup takes no value");
  CHECK(parse_error({"--inject-at", "later"}) == "--inject-at is suspended, window or title");
  CHECK(parse_error({"--runs", "0", "--spike", "s0a"}) == "--runs is 1 to 1000");
  CHECK(parse_error({"--runs", "3"}) == "--runs goes with --spike s0a or s0d-crash");
  CHECK(parse_error({"--runs", "3", "--spike", "s0b"}) == "--runs goes with --spike s0a or s0d-crash");
  CHECK(parse_error({"--spike", "s9"}) == "--spike is s0a, s0b, s0c, s0d, s0d-crash, s0e, s0e_alone or s4");
  CHECK(parse_error({"--spike", "s0e-alone"}) == "--spike is s0a, s0b, s0c, s0d, s0d-crash, s0e, s0e_alone or s4");
  CHECK(parse_error({"--spike", "none"}) == "--spike is s0a, s0b, s0c, s0d, s0d-crash, s0e, s0e_alone or s4");
  CHECK(parse_error({"--watch", "0"}) == "--watch takes the game's process id");
  CHECK(parse_error({"--watch", "12", "--cleanup"}).find("go alone") != std::string::npos);
  CHECK(parse_error({"--vanilla-offline", "--also", "a.dll"}).find("injects nothing") != std::string::npos);
  CHECK(parse_error({"--vanilla-offline", "--inject-at", "title"}).find("injects nothing") != std::string::npos);
  CHECK(parse_error({"--backup-only", "--spike", "s0a"}) == "--spike and game arguments go with a start");
  CHECK(parse_error({"--yes"}) == "--yes goes with --no-dialogs");
  CHECK(parse_error({"--title-wait", "601"}) == "--title-wait is 0 to 600 seconds");
  CHECK(usage_text().find("--spike") != std::string::npos);
}

TEST_CASE("options: GraceUI's observer's runs (S0-E, S4): their words, and what goes with them") {
  CHECK(parse_ok({"--spike", "s0e"}).spike == w::Spike::S0e);
  CHECK(parse_ok({"--spike", "s0e_alone", "--also", "C:\\mods\\observer.dll"}).spike == w::Spike::S0eAlone);
  CHECK(parse_ok({"--spike=s4", "--console"}).spike == w::Spike::S4);
  CHECK(parse_ok({"--spike", "s0e", "--dll", "C:\\dev\\eldennet.dll"}).dll.has_value());
  CHECK(parse_ok({"--spike", "s4", "--inject-at", "title"}).inject_at == InjectAt::Title);
  // s0e_alone loads no eldennet.dll: a --dll would be one.
  CHECK(parse_error({"--spike", "s0e_alone", "--dll", "C:\\dev\\eldennet.dll"}) ==
        "--spike s0e_alone loads no eldennet.dll: not with --dll");
  CHECK(parse_error({"--dll", "C:\\dev\\eldennet.dll", "--spike", "s0e_alone"}) ==
        "--spike s0e_alone loads no eldennet.dll: not with --dll");
  // The read-only round never joins these runs, and each is one run.
  for (const char* word : {"s0e", "s0e_alone", "s4"}) {
    CAPTURE(word);
    CHECK(parse_error({"--read", "--spike", word}) ==
          "--read goes with a start, and not with --no-backup, --vanilla-offline or --spike");
    CHECK(parse_error({"--spike", word, "--runs", "2"}) == "--runs goes with --spike s0a or s0d-crash");
    CHECK(parse_error({"--spike", word, "--vanilla-offline"}).find("injects nothing") != std::string::npos);
    CHECK(parse_error({"--spike", word, "--cleanup"}) == "--spike and game arguments go with a start");
  }
  CHECK(usage_text().find("s0e|s0e_alone|s4") != std::string::npos);
}

TEST_CASE("the spikes' rule: an observer's run passes when it did not crash") {
  RunResult ok;
  ok.outcome = RunOutcome::Banner;
  RunResult crashed = ok;
  crashed.end = EndKind::Crash;
  const std::vector<RunResult> good{ok}, bad{crashed};
  for (const w::Spike s : {w::Spike::S0e, w::Spike::S0eAlone, w::Spike::S4}) {
    CHECK(passed(s, tally(good)));
    CHECK_FALSE(passed(s, tally(bad)));
    CHECK(to_json(ok, s)["spike"] == w::to_string(s));
    CHECK(to_json(tally(good), s)["spike"] == w::to_string(s));
  }
}

TEST_CASE("options: --read brings the console, and keeps the backup, EldenNet's DLL and one plain start") {
  const Options rd = parse_ok({"--read"});
  CHECK(rd.read);
  CHECK(rd.console);
  CHECK(rd.action == Action::Start);
  CHECK(parse_ok({"--read", "--inject-at", "title", "--game", "C:\\G\\fake_game.exe"}).inject_at == InjectAt::Title);
  const std::string read_refused = "--read goes with a start, and not with --no-backup, --vanilla-offline or --spike";
  CHECK(parse_error({"--read", "--no-backup"}) == read_refused);
  CHECK(parse_error({"--read", "--vanilla-offline"}) == read_refused);
  CHECK(parse_error({"--read", "--spike", "s0b"}) == read_refused);
  CHECK(parse_error({"--read", "--backup-only"}) == read_refused);
  CHECK(parse_error({"--read=1"}) == "--read takes no value");
  CHECK_FALSE(parse_ok({}).read);
  CHECK(usage_text().find("--read") != std::string::npos);
  // The tests' pace for the round's tasks goes with --read only, and is 1 to 600 seconds.
  CHECK(parse_ok({"--read", "--read-pace-s", "5"}).read_pace_s == 5);
  CHECK(rd.read_pace_s == 0);
  CHECK(parse_error({"--read-pace-s", "5"}) == "--read-pace-s goes with --read");
  // Its milliseconds more a task go with the pace alone, and are 1 to 999.
  CHECK(parse_ok({"--read", "--read-pace-s", "8", "--read-pace-ms", "100"}).read_pace_ms == 100);
  CHECK(rd.read_pace_ms == 0);
  CHECK(parse_error({"--read", "--read-pace-ms", "100"}) == "--read-pace-ms goes with --read-pace-s");
  CHECK(parse_error({"--read", "--read-pace-s", "8", "--read-pace-ms", "0"}) ==
        "--read-pace-ms is 1 to 999 milliseconds");
  CHECK(parse_error({"--read", "--read-pace-s", "8", "--read-pace-ms", "1000"}) ==
        "--read-pace-ms is 1 to 999 milliseconds");
  // The round's plan: 0 where none is given, 0 or 1 with --read, and nothing else.
  CHECK(rd.read_plan == 0);
  CHECK_FALSE(rd.read_plan_given);
  CHECK(parse_ok({"--read", "--read-plan", "1"}).read_plan == 1);
  CHECK(parse_ok({"--read", "--read-plan", "0"}).read_plan == 0);
  CHECK(parse_ok({"--read", "--read-plan", "0"}).read_plan_given);
  CHECK(parse_ok({"--read", "--read-plan", "2"}).read_plan == 2);
  CHECK(parse_ok({"--read", "--read-plan", "3"}).read_plan == 3);
  CHECK(parse_ok({"--read", "--read-plan", "4"}).read_plan == 4);
  CHECK(parse_ok({"--read", "--read-plan", "5"}).read_plan == 5);
  CHECK(parse_ok({"--read", "--read-plan", "6"}).read_plan == 6);
  CHECK(parse_ok({"--read", "--read-plan", "7"}).read_plan == 7);
  CHECK(parse_ok({"--read", "--read-plan", "8"}).read_plan == 8);
  CHECK(parse_ok({"--read", "--read-plan", "9"}).read_plan == 9);
  CHECK(parse_ok({"--read", "--read-plan", "10"}).read_plan == 10);
  CHECK(parse_ok({"--read", "--read-plan", "11"}).read_plan == 11);
  const std::string plans = "--read-plan is 0 (the rounds up to the seventeenth), 1 (the survey), 2 (the sheet), 3 (the "
                            "stay), 4 (the tour), 5 (the states twice), 6 (the menus), 7 (the camera), 8 (the sets), "
                            "9 (the talk), 10 (the voice), 11 (the tape), 12 (the narrow tape), 13 (the "
                            "speaker's tape), 14 (the lines), 15 (the body), 16 (the reader), 17 (the events), 18 "
                            "(the families) or 19 (the foes); a package's focused jobs are files (--read-job)";
  CHECK(parse_ok({"--read", "--read-plan", "12"}).read_plan == 12);
  CHECK(parse_ok({"--read", "--read-plan", "13"}).read_plan == 13);
  CHECK(parse_ok({"--read", "--read-plan", "14"}).read_plan == 14);
  CHECK(parse_ok({"--read", "--read-plan", "15"}).read_plan == 15);
  CHECK(parse_ok({"--read", "--read-plan", "16"}).read_plan == 16);
  CHECK(parse_ok({"--read", "--read-plan", "17"}).read_plan == 17);
  CHECK(parse_ok({"--read", "--read-plan", "18"}).read_plan == 18);
  CHECK(parse_ok({"--read", "--read-plan", "19"}).read_plan == 19);
  CHECK(parse_error({"--read", "--read-plan", "20"}) == plans);  // package 50's, retired: job files now
  CHECK(parse_error({"--read", "--read-plan", "23"}) == plans);
  CHECK(parse_error({"--read", "--read-plan", "25"}) == plans);
  CHECK(parse_error({"--read", "--read-plan", "x"}) == plans);
  CHECK(parse_error({"--read-plan", "1"}) == "--read-plan goes with --read");
  CHECK(usage_text().find("--read-plan") != std::string::npos);
  CHECK(parse_error({"--read", "--read-pace-s", "0"}) == "--read-pace-s is 1 to 600 seconds");
  // --probe went with R1 (retired 2026-11-22, O106): an unknown option now, alone or beside --read.
  CHECK(parse_error({"--probe"}) == "unknown option: --probe");
  CHECK(parse_error({"--read", "--probe"}) == "unknown option: --probe");
  CHECK(usage_text().find("--probe") == std::string::npos);
}

TEST_CASE("options: a job file goes with --read and the hash its package names it by") {
  const std::string hash(64, 'a');
  const Options o = parse_ok({"--read", "--read-job", "jobs/one.toml", "--read-job-sha256", hash});
  CHECK(*o.read_job == "jobs/one.toml");
  CHECK(o.read_job_sha256 == hash);
  CHECK(o.read_plan == w::kPlanJobFile);
  CHECK_FALSE(o.allow_sheet);
  CHECK(parse_ok({"--read", "--read-job=a.toml", "--read-job-sha256=" + hash, "--allow-sheet"}).allow_sheet);
  const std::string with = "--read-job goes with --read and --read-job-sha256, and not with --read-plan";
  CHECK(parse_error({"--read-job", "a.toml", "--read-job-sha256", hash}) == with);
  CHECK(parse_error({"--read", "--read-job", "a.toml"}) == with);
  CHECK(parse_error({"--read", "--read-plan", "19", "--read-job", "a.toml", "--read-job-sha256", hash}) == with);
  CHECK(parse_error({"--read", "--read-job-sha256", hash}) == "--read-job-sha256 goes with --read-job");
  for (const std::string& bad : {std::string(63, 'a'), std::string(65, 'a'), std::string(64, 'A'), std::string(64, 'g')}) {
    CHECK(parse_error({"--read", "--read-job", "a.toml", "--read-job-sha256", bad}) ==
          "--read-job-sha256 is 64 digits, 0-9 and a-f");
  }
  CHECK(parse_error({"--read", "--read-plan", "24"}) ==
        "--read-plan 24 is a job file's: give the file with --read-job");
  CHECK(parse_error({"--read", "--allow-sheet"}) == "--allow-sheet goes with --read-job or --check-job");
  CHECK_FALSE(o.allow_write);
  CHECK(parse_ok({"--read", "--read-job=a.toml", "--read-job-sha256=" + hash, "--allow-write"}).allow_write);
  CHECK(parse_error({"--read", "--allow-write"}) == "--allow-write goes with --read-job or --check-job");
  const Options check = parse_ok({"--check-job", "a.toml", "--allow-sheet"});
  CHECK(check.action == Action::CheckJob);
  CHECK(*check.check_job == "a.toml");
  CHECK(parse_error({"--check-job", "a.toml", "--cleanup"}).find("go alone") != std::string::npos);
  const Options pack = parse_ok({"--pack-job", "p70-compass"});
  CHECK(pack.action == Action::PackJob);
  CHECK(*pack.pack_job == "p70-compass");
  CHECK(pack.console);  // it asks there
  CHECK_FALSE(pack.pack_to.has_value());
  CHECK(*parse_ok({"--pack-job", "p70-compass", "--pack-to", "a"}).pack_to == "a");
  CHECK(parse_error({"--pack-to", "a"}) == "--pack-to goes with --pack-job");
  CHECK(parse_error({"--pack-job"}) == "missing value for --pack-job");
  CHECK(parse_error({"--pack-job", "p70-compass", "--cleanup"}).find("go alone") != std::string::npos);
  CHECK(usage_text().find("--read-job FILE") != std::string::npos);
  CHECK(usage_text().find("--check-job FILE") != std::string::npos);

  // A package's list of steps goes beside a start as a player's, and with no round or spike.
  const Options steps = parse_ok({"--steps", "s.toml", "--steps-pace-s", "3"});
  CHECK(steps.steps == "s.toml");
  CHECK(steps.steps_pace_s == 3);
  CHECK_FALSE(steps.console);
  CHECK(parse_ok({"--check-steps", "s.toml"}).action == Action::CheckSteps);
  CHECK(parse_error({"--steps", "s.toml", "--read"}).rfind("--steps goes with a start", 0) == 0);
  CHECK(parse_error({"--steps", "s.toml", "--vanilla-offline"}).rfind("--steps goes with a start", 0) == 0);
  CHECK(parse_error({"--steps", "s.toml", "--spike", "s0a"}).rfind("--steps goes with a start", 0) == 0);
  CHECK(parse_error({"--steps-pace-s", "3"}) == "--steps-pace-s goes with --steps");
  CHECK(parse_ok({"--steps", "s.toml", "--steps-anew"}).steps_anew);
  CHECK(parse_error({"--steps-anew"}) == "--steps-anew goes with --steps");
  CHECK(parse_error({"--steps", "s.toml", "--steps-pace-s", "0"}) == "--steps-pace-s is 1 to 600 seconds");
  CHECK(usage_text().find("--check-steps FILE") != std::string::npos);
}

TEST_CASE("texts: the read-only round's steps follow EldenNet's answer, T1's state and the managers named") {
  using en::proto::watch::InitState;
  using en::proto::watch::ProbeRequest;
  // No answer yet, T1 still early: nothing. No answer and T1 past Settings: a DLL that does not know --read.
  CHECK_FALSE(read_step(ProbeRequest::Read, InitState::None, 0, 0, 0).has_value());
  CHECK_FALSE(read_step(ProbeRequest::Read, InitState::Settings, 0, 0, 0).has_value());
  CHECK(read_step(ProbeRequest::Read, InitState::WaitWindow, 0, 0, 0) == ReadStep::Refused);
  CHECK(read_step(ProbeRequest::Refused, InitState::Settings, 0, 0, 0) == ReadStep::Refused);
  CHECK_FALSE(read_step(ProbeRequest::Accepted, InitState::WaitWindow, 0, 0, 0).has_value());
  CHECK(read_step(ProbeRequest::Accepted, InitState::Discover, 0, 0, 0) == ReadStep::Reading);
  // The reader is up but no naming pass has reported yet: still reading.
  CHECK(read_step(ProbeRequest::Accepted, InitState::Reader, 0, 0, 0) == ReadStep::Reading);
  CHECK(read_step(ProbeRequest::Accepted, InitState::FirstReading, 7, 11, 1) == ReadStep::LoadSave);
  CHECK(read_step(ProbeRequest::Accepted, InitState::Ready, 7, 11, 1) == ReadStep::LoadSave);
  CHECK(read_step(ProbeRequest::Accepted, InitState::Ready, 0, 11, 3) == ReadStep::LoadSave);
  CHECK(read_step(ProbeRequest::Accepted, InitState::Ready, 11, 11, 4) == ReadStep::Done);
  CHECK(read_step(ProbeRequest::Accepted, InitState::Ready, 0, 0, 2) == ReadStep::LoadSave);  // nothing asked for: never done
  CHECK(read_step(ProbeRequest::Accepted, InitState::Banner, 0, 0, 0) == ReadStep::Stopped);
  CHECK(read_step(ProbeRequest::Accepted, InitState::Inert, 3, 11, 1) == ReadStep::Stopped);
  // The words and the lines: each step has its own and the counts are said. Only the two lines that send the owner
  // to the panel speak of its key; none says "press".
  std::vector<std::string> words;
  for (const ReadStep s : {ReadStep::Asked, ReadStep::Refused, ReadStep::Reading, ReadStep::LoadSave, ReadStep::Done,
                           ReadStep::Stopped, ReadStep::ReportsClean, ReadStep::ReportsRefused,
                           ReadStep::ReportsMissing}) {
    words.emplace_back(read_word(s));
    const std::string text = read_text(s, 7, 11);
    CHECK_FALSE(text.empty());
    CHECK((text.find("Pause") == std::string::npos) == (s != ReadStep::LoadSave));
    CHECK(text.find("press ") == std::string::npos);
  }
  std::sort(words.begin(), words.end());
  CHECK(std::adjacent_find(words.begin(), words.end()) == words.end());
  CHECK(read_text(ReadStep::LoadSave, 7, 11).rfind("Now load your save. 7 of 11 managers", 0) == 0);
  CHECK(read_text(ReadStep::Done, 11, 11).rfind("All 11 managers are named. If you have not loaded your save yet", 0) == 0);
  CHECK(read_text(ReadStep::ReportsClean).find("lodestar-table.toml") != std::string::npos);
  // A round without tasks of the tester's (the foes watch) names no key and no panel's button.
  for (const ReadStep s : {ReadStep::LoadSave, ReadStep::Done}) {
    const std::string text = read_text(s, 7, 11, false);
    CHECK(text.find("Pause") == std::string::npos);
    CHECK(text.find("panel") == std::string::npos);
    CHECK(text.find("press ") == std::string::npos);
    CHECK(text.find("no tasks and no time limit") != std::string::npos);
  }
  CHECK(read_text(ReadStep::LoadSave, 7, 11, false).rfind("Now load your save. 7 of 11 managers", 0) == 0);
}

TEST_CASE("texts: the round's draft table is checked for what a table may hold") {
  const std::string table =
      "[provenance]\nmethod = \"own-derivation\"\ntool = \"0.1.0-lodestar.3\"\n"
      "tool_sha256 = \"0000000000000000000000000000000000000000000000000000000000000000\"\nround = \"l5\"\n"
      "date = \"2026-01-02\"\nleads = [\"gal/leads.toml\", \"gal/recipes.toml\"]\n\n[item.task_hub]\nid = 1005\n"
      "kind = \"static\"\nrva = 0x125000\nfound_by = [\"accessor\", \"instance_class\"]\nwitnesses = [0x1015, 0x2A]\n"
      "checks = [\"placement\", \"agree\", \"witness\", \"class\"]\nstatus = \"lead\"\n\n[item.character]\nid = 3001\n"
      "kind = \"class\"\nvtables = [0x9000, 0x9100]\nfound_by = [\"class\"]\nchecks = [\"placement\"]\nstatus = \"lead\"\n";
  CHECK(table_text_clean(table));
  std::string crlf = table;
  for (std::size_t at = 0; (at = crlf.find('\n', at)) != std::string::npos; at += 2) crlf.replace(at, 1, "\r\n");
  CHECK(table_text_clean(crlf));
  CHECK_FALSE(table_text_clean(""));
  const auto with = [&](std::string_view from, std::string_view to) {
    std::string text = table;
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    return text;
  };
  CHECK_FALSE(table_text_clean(with("[item.task_hub]", "[item.TaskHub]")));          // a label of ours is lower-case
  CHECK_FALSE(table_text_clean(with("[item.task_hub]", "[class.task_hub]")));        // no other table
  CHECK_FALSE(table_text_clean(with("id = 1005", "name = 1005")));                   // no other key
  CHECK_FALSE(table_text_clean(with("\"gal/leads.toml\"", "\"C:\\\\Users\\\\x\"")));  // no path of a PC
  CHECK_FALSE(table_text_clean(with("\"gal/leads.toml\"", "\"/home/x/leads\"")));
  CHECK_FALSE(table_text_clean(with("status = \"lead\"", "status = \"a lead; see notes\"")));  // no free text
  CHECK_FALSE(table_text_clean(with("rva = 0x125000", "rva: 0x125000")));
  CHECK_FALSE(table_text_clean(with("id = 1005", "# a comment")));
  CHECK_FALSE(table_text_clean(std::string(300u << 10, 'a')));
}

TEST_CASE("texts: ARCH §4.7's wording, the ids and the exit codes") {
  CHECK(error_id(ErrorCode::E01) == "E01");
  CHECK(error_id(ErrorCode::E11) == "E11");
  CHECK(exit_code(ErrorCode::E01) == 11);
  CHECK(exit_code(ErrorCode::E08) == 18);
  CHECK(error_text(ErrorCode::E02) == "Steam is not running. Start Steam, then run the EldenNet launcher again.");
  CHECK(error_text(ErrorCode::E05, "3.14.15.0") ==
        "This game build (3.14.15.0) is not supported by this EldenNet version yet. Launch anyway? EldenNet will stay "
        "inactive until an update arrives.");
  CHECK(error_text(ErrorCode::E14, "the list is missing or damaged") ==
        "EldenNet's own files are incomplete: the list is missing or damaged. Start EldenNet.exe in the folder you "
        "unpacked and press Launch: it puts back what is missing. Launch anyway? EldenNet will stay inactive.");
  CHECK(error_action(ErrorCode::E14) == error_action(ErrorCode::E05));
  CHECK(exit_code(ErrorCode::E14) == 24);
  // Windows' 740 has a message and a way on of its own; every other number stays E09's.
  CHECK(start_failure(740) == ErrorCode::E16);
  CHECK(start_failure(2) == ErrorCode::E09);
  CHECK(start_failure(5) == ErrorCode::E09);
  CHECK(error_text(ErrorCode::E16).find("only as administrator") != std::string::npos);
  CHECK(error_action(ErrorCode::E16) == "Start as administrator");
  CHECK(error_text(ErrorCode::E16, {}, kTickToRemove).find("Neither the game nor EldenNet needs it") != std::string::npos);
  CHECK(error_action(ErrorCode::E16, kTickToRemove) == "Turn it off and start");
  CHECK(exit_code(ErrorCode::E16) == 26);
  CHECK(error_text(ErrorCode::E09, "the file is missing", 2) ==
        "The game could not be started: the file is missing (code 2).");
  CHECK(error_text(ErrorCode::E10, "CreateRemoteThread", 5) ==
        "EldenNet could not be loaded into the game: the CreateRemoteThread step failed (code 5). The game was closed "
        "again. Antivirus software sometimes blocks this step: allow the launcher in that software, then try "
        "again. Start the game without EldenNet instead?");
  CHECK(error_action(ErrorCode::E10) == "Start without EldenNet");
  CHECK(error_action(ErrorCode::E02).empty());
  CHECK(notices().size() == 4);
}

TEST_CASE("texts: a start of the player's own that brought no game says what came of it, by the file's name") {
  for (const JoinEnd e : {JoinEnd::OtherCopy, JoinEnd::AntiCheat, JoinEnd::NoGame, JoinEnd::NotStarted,
                          JoinEnd::NotReady, JoinEnd::Closed}) {
    const std::string s = join_problem(e, "start it.cmd", 5);
    CHECK(s.find("\"start it.cmd\"") != std::string::npos);
    CHECK(error_text(ErrorCode::E17, s) == s);
  }
  CHECK(join_problem(JoinEnd::NotStarted, "a.exe", 5).find("(code 5)") != std::string::npos);
  CHECK(join_problem(JoinEnd::Game, "a.exe").empty());
  CHECK(error_action(ErrorCode::E17).empty());
  CHECK(exit_code(ErrorCode::E17) == 27);
}

TEST_CASE("records: how a session ended") {
  CHECK(classify_end(0, false) == EndKind::Clean);
  CHECK(classify_end(42, false) == EndKind::Exit);
  CHECK(classify_end(0xC0000005u, false) == EndKind::Crash);
  CHECK(classify_end(0xC0000409u, false) == EndKind::Crash);
  CHECK(classify_end(0x80000003u, false) == EndKind::Crash);
  CHECK(classify_end(0x46470099u, false) == EndKind::Exit);
  CHECK(classify_end(0, true) == EndKind::Crash);
  CHECK(classify_end(kClosedByLauncher, true) == EndKind::Closed);
}

TEST_CASE("records: the status and the crash record copied from a watch block; module names made safe") {
  alignas(w::Block) unsigned char page[w::kBlockSize] = {};
  w::Block* b = ::new (page) w::Block();
  w::initialise(*b, 77);
  CHECK_FALSE(copy_crash(*b).has_value());
  b->status.init.store(static_cast<std::uint32_t>(w::InitState::Ready));
  b->status.items_resolved.store(17);
  b->status.items_total.store(17);
  b->status.snapshots.store(123);
  const DllStatus s = copy_status(*b);
  CHECK(s.init == w::InitState::Ready);
  CHECK(s.items_resolved == 17);
  CHECK(s.snapshots == 123);
  b->status.init.store(999);
  CHECK(copy_status(*b).init == w::InitState::None);

  b->crash.code = 0xC0000005u;
  b->crash.thread = static_cast<std::uint32_t>(w::ThreadKind::Game);
  b->crash.offset = 0x1234;
  b->crash.chained = 1;
  const std::wstring name = L"fake_game.exe";
  w::set_module_name(b->crash, name.c_str(), name.size());
  b->crash.state.store(static_cast<std::uint32_t>(w::CrashState::Written));
  const auto c = copy_crash(*b);
  REQUIRE(c.has_value());
  CHECK(c->code == 0xC0000005u);
  CHECK(c->thread == w::ThreadKind::Game);
  CHECK(c->chained);
  CHECK(c->offset == 0x1234);
  CHECK(c->module == "fake_game.exe");
  CHECK(c->calls.empty());
  w::add_crash_call(*b, name.c_str(), name.size(), 0x5678);
  w::add_crash_call(*b, L"", 0, 0);
  for (int i = 0; i < 40; ++i) w::add_crash_call(*b, L"b\u00f6x.dll", 7, 0x10);
  const auto led = copy_crash(*b);
  REQUIRE(led.has_value());
  REQUIRE(led->calls.size() == w::kCrashCalls);  // no more than there is room for
  CHECK(led->calls[0].module == "fake_game.exe");
  CHECK(led->calls[0].offset == 0x5678);
  CHECK(led->calls[1].module.empty());
  CHECK(led->calls[2].module == "b?x.dll");

  CHECK(safe_module_name("C:\\Users\\Someone\\mods\\x.dll") == "x.dll");
  CHECK(safe_module_name("a/b/m\xC3\xB6.dll") == "m??.dll");
  CHECK(safe_module_name(std::string(100, 'a')).size() == 64);
}

TEST_CASE("records: the JSON form holds numbers, fixed words and module names; the next start explains a crash") {
  SessionRecord r;
  r.launcher_version = "0.1.0";
  r.build = "3.14.15.0-ww";
  r.started = "20261116-101500";
  r.ended = "20261116-102000";
  r.mode = "suspended";
  r.exit_code = 0xC0000005u;
  r.kind = EndKind::Crash;
  r.crash = CrashInfo{0xC0000005u, w::ThreadKind::Game, false, 0x40, "fake_game.exe", {{"kernel32.dll", 0x99}}};
  r.modules = {"fake_game.exe", "kernel32.dll"};
  r.marks = {1000, 2000};
  CHECK(worth_keeping(r));
  const auto j = to_json(r);
  CHECK(j["kind"] == "crash");
  CHECK(j["exit_code_hex"] == "0xC0000005");
  CHECK(j["crash"]["thread"] == "game");
  REQUIRE(j["crash"]["calls"].size() == 1);
  CHECK(j["crash"]["calls"][0]["module"] == "kernel32.dll");
  CHECK(j["crash"]["calls"][0]["offset"] == 0x99);
  CHECK(j["modules"].size() == 2);
  CHECK(j["explained"] == false);
  const auto text = explanation(j);
  REQUIRE(text.has_value());
  CHECK(text->find("0xC0000005, in fake_game.exe") != std::string::npos);
  auto shown = j;
  shown["explained"] = true;
  CHECK_FALSE(explanation(shown).has_value());
  // An error that came after the game's window had closed (the player quit): kept, never shown (O115).
  CHECK(j["after_window"] == false);
  SessionRecord quit = r;
  quit.after_window = true;
  const auto quiet = to_json(quit);
  CHECK(quiet["after_window"] == true);
  CHECK(quiet["explained"] == false);
  CHECK(worth_keeping(quit));
  CHECK_FALSE(explanation(quiet).has_value());

  SessionRecord clean;
  CHECK_FALSE(worth_keeping(clean));
  clean.kind = EndKind::Closed;
  CHECK_FALSE(worth_keeping(clean));
  clean.kind = EndKind::Exit;
  clean.exit_code = 86;
  CHECK(worth_keeping(clean));
  CHECK(explanation(to_json(clean))->find("exit code 86") != std::string::npos);
  CHECK_FALSE(explanation(nlohmann::json::array()).has_value());
}

TEST_CASE("spikes: outcomes, the tally and each spike's rule") {
  CHECK(outcome_of(w::InitState::Ready) == RunOutcome::Ready);
  CHECK(outcome_of(w::InitState::Banner) == RunOutcome::Banner);
  CHECK(outcome_of(w::InitState::Discover) == RunOutcome::Timeout);
  CHECK(outcome_of(w::InitState::None) == RunOutcome::NoDll);

  std::vector<RunResult> runs(3);
  for (std::uint32_t i = 0; i < 3; ++i) {
    runs[i].run = i + 1;
    runs[i].outcome = RunOutcome::Ready;
    runs[i].end = EndKind::Closed;
  }
  Tally t = tally(runs);
  CHECK(t.runs == 3);
  CHECK(t.ready == 3);
  CHECK(passed(w::Spike::S0a, t));
  CHECK(tally_line(t).rfind("runs=3 ready=3 banner=0", 0) == 0);
  runs[1].outcome = RunOutcome::Banner;  // L1 with no crash still passes S0-A
  CHECK(passed(w::Spike::S0a, tally(runs)));
  runs[2].end = EndKind::Crash;
  CHECK_FALSE(passed(w::Spike::S0a, tally(runs)));
  runs[2].end = EndKind::Closed;
  runs[2].outcome = RunOutcome::Timeout;
  CHECK_FALSE(passed(w::Spike::S0a, tally(runs)));

  std::vector<RunResult> crashes(2);
  for (auto& r : crashes) {
    r.outcome = RunOutcome::Ready;
    r.end = EndKind::Crash;
    r.record_kept = true;
    r.crash_filter = true;
  }
  t = tally(crashes);
  CHECK(t.records == 2);
  CHECK(t.filter_records == 2);
  CHECK(passed(w::Spike::S0dCrash, t));
  crashes[1].record_kept = false;
  CHECK_FALSE(passed(w::Spike::S0dCrash, tally(crashes)));
  CHECK_FALSE(passed(w::Spike::S0a, Tally{}));
  const auto j = to_json(tally(runs), w::Spike::S0a);
  CHECK(j["spike"] == "s0a");
  CHECK(j["passed"] == false);
  CHECK(to_json(runs[0], w::Spike::S0a)["outcome"] == "ready");
  CHECK(to_json(runs[0], w::Spike::S0a)["mode"] == "unknown");
  runs[0].mode = "title";
  CHECK(to_json(runs[0], w::Spike::S0a)["mode"] == "title");
}

TEST_CASE("pre-flight: ARCH §4.3's order, Steam's check optional, the DLL's only when injecting") {
  PreflightFacts ok{true, false, false, true};
  CHECK_FALSE(preflight_failure(ok, true, true).has_value());
  PreflightFacts f = ok;
  f.steam_running = false;
  f.eac_running = true;
  f.game_running = true;
  f.dll_ours = false;
  CHECK(preflight_failure(f, true, true) == ErrorCode::E02);
  CHECK(preflight_failure(f, false, true) == ErrorCode::E04);
  f.eac_running = false;
  CHECK(preflight_failure(f, false, true) == ErrorCode::E03);
  f.game_running = false;
  CHECK(preflight_failure(f, false, true) == ErrorCode::E08);
  CHECK_FALSE(preflight_failure(f, false, false).has_value());

  const std::vector<ProcessEntry> procs = {{"System", 4, 0}, {"Fake_Game.EXE", 100, 4}};
  CHECK(running(procs, "fake_game.exe"));
  CHECK_FALSE(running(procs, "steam.exe"));
  CHECK(proxy_dlls_beside({"fake_game.exe", "DINPUT8.dll", "dxgi.dll", "other.dll"}) ==
        std::vector<std::string>{"dinput8.dll", "dxgi.dll"});
}
