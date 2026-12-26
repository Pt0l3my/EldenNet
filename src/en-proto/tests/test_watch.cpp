// The watch block (watch.hpp): its layout, the creator's part, the crash record's module name, the Marks' ring.
#include <doctest.h>

#include <memory>
#include <new>
#include <ostream>
#include <string>

#include "en/proto/watch.hpp"

using namespace en::proto::watch;

TEST_CASE("watch block: the creator constructs and initialises it, magic last; an opener checks it") {
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  CHECK_FALSE(valid(*b));
  initialise(*b, 4321);
  CHECK(valid(*b));
  CHECK(b->header.game_pid == 4321);
  CHECK(b->header.size == sizeof(Block));
  b->header.version = kVersion + 1;
  CHECK_FALSE(valid(*b));  // another layout: refused, read no further
  b->header.version = 1;
  CHECK_FALSE(valid(*b));  // the block before the read round's plan was appended: refused as well
  b->header.version = 2;
  CHECK_FALSE(valid(*b));  // and the one before the round's verdicts were
  b->header.version = 3;
  CHECK_FALSE(valid(*b));  // and the one before the moments for a picture
  b->header.version = 4;
  CHECK_FALSE(valid(*b));  // and the one before the looks' bits and the pictures' cost
  b->header.version = 5;
  CHECK_FALSE(valid(*b));  // and the one before a job file's job
  b->header.version = 6;
  CHECK_FALSE(valid(*b));  // and the one before the game's dashboard
}

TEST_CASE("watch block: a job file's job is appended, and comes out as it went in") {
  CHECK(offsetof(Block, probe_job_again) == 584);  // after the pictures' cost
  CHECK(offsetof(Block, probe_job_id) == 600);
  CHECK(kPlanJobFile == 24);
  CHECK(is_plan(kPlanJobFile));
  CHECK(is_pictured(kPlanJobFile));
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  CHECK(job_of(*b).id.empty());
  Job job{"place-2", 3, true, job_sum("the file"), {}};
  job.sha256[31] = 0xAB;
  set_job(*b, job);
  const Job back = job_of(*b);
  CHECK(back.id == "place-2");
  CHECK(back.again == 3);
  CHECK(back.sheet);
  CHECK_FALSE(back.write);
  job.sheet = false;
  job.write = true;  // the two words are told apart
  set_job(*b, job);
  CHECK_FALSE(job_of(*b).sheet);
  CHECK(job_of(*b).write);
  CHECK(back.sum == job.sum);
  CHECK(back.sha256 == job.sha256);
  set_job(*b, Job{std::string_view("0123456789012345678901234567890123456789"), 0, false, 0, {}});
  CHECK(job_of(*b).id == "0123456789012345678901234567890");  // cut to the field, its NUL kept
  CHECK(job_sum("") == 0xCBF29CE484222325ull);  // FNV-1a's own published values
  CHECK(job_sum("a") == 0xAF63DC4C8601EC8Cull);
  CHECK(job_sum("foobar") == 0x85944171F73967E8ull);
}

TEST_CASE("watch block: the game's dashboard is appended, not served and without a tab until EldenNet writes it") {
  CHECK(offsetof(Block, dash_port) == 664);  // after the job's hash
  CHECK(offsetof(Block, dash_tabs) == 668);
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  CHECK(b->dash_port.load() == 0);
  CHECK(b->dash_tabs.load() == 0);
}

TEST_CASE("watch block: the read round's plan is appended, zero until the launcher writes it") {
  CHECK(kVersion == 8);
  CHECK(offsetof(Block, probe_plan) == 464);  // after the Marks: no field moved
  CHECK(offsetof(Block, marks) == 200);
  CHECK(sizeof(Block) == 1832);
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  CHECK(b->probe_plan.load() == kPlanRounds);
  CHECK(b->header.size == 1832);
  b->probe_plan.store(kPlanSurvey);
  CHECK(valid(*b));
  CHECK(b->probe_plan.load() == 1);
  CHECK(kPlanSheet == 2);
  CHECK(kPlanStay == 3);
  CHECK(kPlanTour == 4);
  CHECK(kPlanTwice == 5);
  CHECK(kPlanMenus == 6);
  CHECK(kPlanCamera == 7);
  CHECK(kPlanSets == 8);
  CHECK(kPlanTalk == 9);
  CHECK(kPlanVoice == 10);
  CHECK(kPlanTape == 11);
  CHECK(kPlanNarrow == 12);
  CHECK(kPlanSpeaker == 13);
  CHECK(kPlanLines == 14);
  CHECK(kPlanBody == 15);
  CHECK(kPlanReader == 16);
  CHECK(kPlanEvents == 17);
  CHECK(kPlanFamilies == 18);
  CHECK(kPlanFoes == 19);
  CHECK(kPlanJobFile == 24);
  CHECK(kPlanCount == 25);
}

TEST_CASE("watch block: the plans this build runs, and those with pictures; 20 to 23 are retired") {
  for (std::uint32_t plan = 0; plan < kPlanCount + 4; ++plan) {
    CAPTURE(plan);
    CHECK(is_plan(plan) == (plan <= 19 || plan == 24));
    CHECK(is_pictured(plan) == (plan == 19 || plan == 24));
  }
}

TEST_CASE("watch block: the moments for a picture are appended, and the launcher's counts after them") {
  CHECK(offsetof(Block, probe_moments) == 472);  // after the round's verdicts: no field moved
  CHECK(offsetof(Block, probe_moment_kind) == 476);
  CHECK(offsetof(Block, probe_moment_ms) == 480);
  CHECK(offsetof(Block, shots_taken) == 488);
  CHECK(offsetof(Block, shots_state) == 516);
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  Moment m = last_moment(*b);
  CHECK(m.count == 0);
  CHECK(m.kind == kMomentNone);
  CHECK(add_moment(*b, kMomentFlag, 12'345) == 1);
  CHECK(add_moment(*b, kMomentEpisodeClose, 12'900) == 2);
  m = last_moment(*b);
  CHECK(m.count == 2);  // two since the launcher last looked: only the last is told
  CHECK(m.kind == kMomentEpisodeClose);
  CHECK(m.ms == 12'900);
  CHECK(b->shots_taken.load() == 0);
  CHECK(b->shots_state.load() == kShotsNone);
}

TEST_CASE("watch block: a moment's kind has our own label, and a number that is no kind has the plain one") {
  CHECK(moment_label(kMomentTest) == "test");
  CHECK(moment_label(kMomentFlag) == "flag");
  CHECK(moment_label(kMomentEpisodeOpen) == "episode_open");
  CHECK(moment_label(kMomentEpisodeClose) == "episode_close");
  CHECK(moment_label(kMomentHealthZero) == "health_zero");
  CHECK(moment_label(kMomentEpisode) == "episode");
  CHECK(moment_label(kMomentMenu) == "menu");
  CHECK(moment_label(kMomentLead) == "lead");
  CHECK(moment_label(kMomentAfter) == "after");
  CHECK(moment_label(kMomentSteady) == "steady");
  CHECK(moment_label(kMomentPress) == "press");
  CHECK(moment_label(kMomentNone) == "moment");
  CHECK(moment_label(kMomentNote) == "note");  // the launcher's own, past the round's kinds
  CHECK(moment_label(kMomentNote + 1) == "moment");
  CHECK(moment_label(0xFFFF'FFFFu) == "moment");
}

TEST_CASE("watch block: the calls that led to a crash are appended, sixteen at most, each whole") {
  CHECK(offsetof(Block, dash_tabs) == 668);  // before them: no field moved
  CHECK(offsetof(Block, crash_calls) == 672);
  CHECK(offsetof(Block, crash_call) == 680);
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  CHECK(b->crash_calls.load() == 0);
  add_crash_call(*b, L"game.exe", 8, 0x1234);
  add_crash_call(*b, L"", 0, 0);  // outside every module
  CHECK(b->crash_calls.load() == 2);
  CHECK(module_name(b->crash_call[0]) == "game.exe");
  CHECK(b->crash_call[0].offset == 0x1234);
  CHECK(module_name(b->crash_call[1]).empty());
  const std::wstring longer(200, L'a');
  for (std::size_t i = 0; i < 2 * kCrashCalls; ++i) add_crash_call(*b, longer.c_str(), longer.size(), i);
  CHECK(b->crash_calls.load() == kCrashCalls);
  CHECK(module_name(b->crash_call[kCrashCalls - 1]).size() == kModuleNameBytes - 1);
  CHECK(module_name(b->crash).empty());  // the record's own place is another field
}

TEST_CASE("watch block: the looks' bits and the pictures' cost are appended, and no field moved") {
  CHECK(offsetof(Block, probe_looks) == 520);  // after the launcher's counts
  CHECK(offsetof(Block, probe_look_bits) == 524);
  CHECK(offsetof(Block, shots_private) == 528);
  CHECK(offsetof(Block, shots_costs) == 532);
  CHECK(offsetof(Block, shots_cost_ms) == 536);
  CHECK(offsetof(Block, shots_copy_us) == 560);
  CHECK(offsetof(Block, shots_encode_most_us) == 576);
  CHECK(sizeof(Block) == 1832);
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  Look l = last_look(*b);
  CHECK(l.looks == 0);
  CHECK(l.bits == 0);
  set_look(*b, 7, kLookSystem);
  l = last_look(*b);
  CHECK(l.looks == 7);
  CHECK(l.bits == kLookSystem);
  CHECK((kLookSystem & kLookBlind) == 0);
  set_look(*b, 8, 0);
  CHECK(last_look(*b).looks == 8);
  CHECK(last_look(*b).bits == 0);

  ShotCost c = last_shot_cost(*b);
  CHECK(c.count == 0);
  add_shot_cost(*b, 12'345, kMomentFlag, 4'000, 21'000);
  add_shot_cost(*b, 14'400, kMomentAfter, 6'500, 18'000);
  c = last_shot_cost(*b);
  CHECK(c.count == 2);  // the last one's own figures
  CHECK(c.moment_ms == 14'400);
  CHECK(c.kind == kMomentAfter);
  CHECK(c.copy_us == 6'500);
  CHECK(c.encode_us == 18'000);
  CHECK(b->shots_copy_us.load() == 10'500);  // both summed, and the longest of each
  CHECK(b->shots_encode_us.load() == 39'000);
  CHECK(b->shots_copy_most_us.load() == 6'500);
  CHECK(b->shots_encode_most_us.load() == 21'000);
  CHECK(b->shots_private.load() == 0);
}

TEST_CASE("watch block: what the round gathered, two bits a mark, in the room the plan's word left") {
  CHECK(offsetof(Block, probe_gathered) == 468);  // in the tail the plan's alignment left
  alignas(Block) unsigned char page[kBlockSize] = {};
  Block* b = ::new (page) Block();
  initialise(*b, 1);
  CHECK(b->probe_gathered.load() == 0);
  std::uint32_t word = 0;
  CHECK(gathered_of(word, 1) == kGatherUntold);
  word = with_gathered(word, 1, kGathered);
  word = with_gathered(word, 3, kNotGathered);
  CHECK(word == 0x21);
  CHECK(gathered_of(word, 1) == kGathered);
  CHECK(gathered_of(word, 2) == kGatherUntold);
  CHECK(gathered_of(word, 3) == kNotGathered);
  word = with_gathered(word, 3, kGathered);  // a later look may mend a verdict
  CHECK(gathered_of(word, 3) == kGathered);
  word = with_gathered(word, kGatherMarks, kNotGathered);
  CHECK(gathered_of(word, kGatherMarks) == kNotGathered);
  CHECK(with_gathered(word, 0, kGathered) == word);  // no such mark: nothing changes
  CHECK(with_gathered(word, kGatherMarks + 1, kGathered) == word);
  CHECK(gathered_of(word, kGatherMarks + 1) == kGatherUntold);
  // The highest bit is no mark's: the round could not write its report.
  CHECK(kGatherMarks == 15);
  CHECK((with_gathered(0, kGatherMarks, 3) & kGatherReportFailed) == 0);
  CHECK(gathered_of(word | kGatherReportFailed, 1) == gathered_of(word, 1));
  CHECK(kGatherLeft == 1u << 30);
  CHECK((with_gathered(0, kGatherMarks, 3) & kGatherLeft) == 0);
  CHECK(gathered_of(word | kGatherLeft, kGatherMarks) == gathered_of(word, kGatherMarks));
}

TEST_CASE("watch block: a module's file name is kept as ASCII, anything else '?', cut to fit") {
  Block b{};
  const std::wstring name = L"fake_game-2.exe";
  set_module_name(b.crash, name.c_str(), name.size());
  CHECK(module_name(b.crash) == "fake_game-2.exe");
  const std::wstring odd = L"möd\\x.dll";
  set_module_name(b.crash, odd.c_str(), odd.size());
  CHECK(module_name(b.crash) == "m?d?x.dll");
  const std::wstring longer(200, L'a');
  set_module_name(b.crash, longer.c_str(), longer.size());
  CHECK(module_name(b.crash).size() == kModuleNameBytes - 1);
  set_module_name(b.crash, L"", 0);
  CHECK(module_name(b.crash).empty());
}

TEST_CASE("watch block: Marks numbered from 1 in a ring of the newest 32") {
  Block b{};
  for (std::uint64_t i = 1; i <= 40; ++i) CHECK(add_mark(b.marks, 1000 * i) == i);
  CHECK(b.marks.count.load() == 40);
  CHECK(b.marks.mono_ms[(40 - 1) % kMarkRing].load() == 40000);
  CHECK(b.marks.mono_ms[0].load() == 33000);  // mark 33 took mark 1's place
  CHECK(b.marks.mono_ms[8].load() == 9000);   // mark 9 is still there: no mark 41 yet
}

TEST_CASE("watch block: the Marks' ring changes hands once, the launcher's first, then EldenNet's") {
  SUBCASE("the launcher holds its key: EldenNet asks, the launcher hands over") {
    Block b{};
    CHECK(mark_source(b.marks) == MarkSource::None);
    launcher_holds(b.marks);
    CHECK(mark_source(b.marks) == MarkSource::Launcher);
    CHECK(add_mark(b.marks, 100) == 1);  // the launcher's Mark
    CHECK_FALSE(eldennet_asks(b.marks));  // not yet EldenNet's: the launcher must let its key go
    CHECK(mark_source(b.marks) == MarkSource::Asked);
    CHECK_FALSE(eldennet_asks(b.marks));  // asking again changes nothing
    CHECK(mark_source(b.marks) == MarkSource::Asked);
    launcher_holds(b.marks);  // a late registration does not take it back
    CHECK(mark_source(b.marks) == MarkSource::Asked);
    launcher_hands_over(b.marks);
    CHECK(mark_source(b.marks) == MarkSource::EldenNet);
    CHECK(add_mark(b.marks, 200) == 2);  // EldenNet's, numbered on
    CHECK_FALSE(eldennet_asks(b.marks));
    launcher_holds(b.marks);
    launcher_hands_over(b.marks);
    CHECK(mark_source(b.marks) == MarkSource::EldenNet);
  }
  SUBCASE("nobody holds the key: the ring is EldenNet's at once") {
    Block b{};
    CHECK(eldennet_asks(b.marks));
    CHECK(mark_source(b.marks) == MarkSource::EldenNet);
    launcher_holds(b.marks);  // a launcher that registers later stays out
    CHECK(mark_source(b.marks) == MarkSource::EldenNet);
  }
  SUBCASE("a hand-over nobody asked for changes nothing; an unknown value reads as none") {
    Block b{};
    launcher_holds(b.marks);
    launcher_hands_over(b.marks);
    CHECK(mark_source(b.marks) == MarkSource::Launcher);
    b.marks.source.store(77);
    CHECK(mark_source(b.marks) == MarkSource::None);
  }
  CHECK(std::string(to_string(MarkSource::EldenNet)) == "eldennet");
  CHECK(std::string(to_string(MarkSource::Asked)) == "asked");
}

TEST_CASE("watch block: mono milliseconds from a counter, exact and without overflow") {
  CHECK(mono_ms(0, 10'000'000) == 0);
  CHECK(mono_ms(10'000'000, 10'000'000) == 1000);
  CHECK(mono_ms(15'000, 10'000'000) == 1);
  CHECK(mono_ms(0xFFFF'FFFF'FFFF'FFFFull, 10'000'000) == 1'844'674'407'370'955ull);
  CHECK(mono_ms(5, 0) == 0);
}

TEST_CASE("watch block: names") {
  CHECK(std::string(to_string(InitState::Ready)) == "ready");
  CHECK(std::string(to_string(InitState::WaitEngine)) == "wait_engine");
  // The states of a start that reads on our own thread were appended: the earlier numbers stand.
  CHECK(static_cast<std::uint32_t>(InitState::Exit) == 15);
  CHECK(static_cast<std::uint32_t>(InitState::Reader) == 16);
  CHECK(static_cast<std::uint32_t>(InitState::FirstReading) + 1 == kInitStateCount);
  CHECK(std::string(to_string(InitState::Reader)) == "reader");
  CHECK(std::string(to_string(InitState::FirstReading)) == "first_reading");
  CHECK_FALSE(terminal(InitState::FirstReading));
  CHECK(terminal(InitState::Banner));
  CHECK_FALSE(terminal(InitState::Discover));
  CHECK(std::string(to_string(Spike::S0dCrash)) == "s0d-crash");
  CHECK(std::string(to_string(Spike::S0e)) == "s0e");
  CHECK(std::string(to_string(Spike::S0eAlone)) == "s0e_alone");
  CHECK(std::string(to_string(Spike::S4)) == "s4");
  CHECK(std::string(to_string(static_cast<Spike>(kSpikeCount))) == "unknown");
  // Appended: the words already in use keep their numbers in the block.
  CHECK(static_cast<std::uint32_t>(Spike::S0dCrash) == 5);
  CHECK(static_cast<std::uint32_t>(Spike::S0e) == 6);
  CHECK(static_cast<std::uint32_t>(Spike::S0eAlone) == 7);
  CHECK(static_cast<std::uint32_t>(Spike::S4) == 8);
  for (std::uint32_t i = 0; i < kSpikeCount; ++i) {
    const auto s = static_cast<Spike>(i);
    CHECK(observer_run(s) == (s == Spike::S0e || s == Spike::S0eAlone || s == Spike::S4));
  }
  CHECK(std::string(to_string(ThreadKind::Game)) == "game");
  CHECK(static_cast<std::uint32_t>(ThreadKind::Reader) == 4);  // appended
  CHECK(static_cast<std::uint32_t>(ProbeRequest::Read) == 5);  // appended
  CHECK(std::string(to_string(ProbeRequest::Read)) == "read");
  // R1's words are retired (O106): their numbers stay reserved, and the others keep theirs.
  CHECK(static_cast<std::uint32_t>(ProbeRequest::RetiredR1) == 1);
  CHECK(static_cast<std::uint32_t>(ProbeRequest::Accepted) == 2);
  CHECK(static_cast<std::uint32_t>(ProbeRequest::Refused) == 3);
  CHECK(static_cast<std::uint32_t>(ProbeRequest::RetiredAbsent) == 4);
  CHECK(std::string(to_string(ProbeRequest::RetiredR1)) == "retired");
  CHECK(std::string(to_string(ProbeRequest::RetiredAbsent)) == "retired");
  CHECK(std::string(to_string(ThreadKind::Reader)) == "reader");
}

TEST_CASE("watch block: a picture's name is the time and our label, and nothing else passes the rule") {
  using namespace en::proto::watch;
  CHECK(shot_name(12'345, kMomentFlag) == "shot-000012345-flag.jpg");
  CHECK(shot_name(1'234'567'890'123ull, kMomentSteady) == "shot-1234567890123-steady.jpg");
  for (std::uint32_t kind = 0; kind < kMomentKinds; ++kind) {
    const auto parts = shot_parts(shot_name(98'765, kind));
    REQUIRE(parts.has_value());
    CHECK(parts->ms == 98'765);
    CHECK(parts->kind == kind);
  }
  CHECK(shot_parts("shot-0000000000000012-after.jpg")->ms == 12);  // more noughts than we write: still ours
  CHECK(is_shot_name("shot-9999999999999999999-menu.jpg"));         // nineteen digits
  CHECK_FALSE(is_shot_name("shot-10000000000000000000-menu.jpg"));  // twenty: more than a time holds
  for (const char* name : {"shot-000012345-flag.png", "shot-12345-flag.jpg", "shot-000012345-holiday.jpg",
                           "shot-000012345-.jpg", "photo-000012345-flag.jpg", "lodestar-found.json", "",
                           "../shot-000012345-flag.jpg", "shots/shot-000012345-flag.jpg",
                           "shot-000012345-flag.jpg/", "shot-000012345-..jpg", "shot-000012345-flag.jpg ",
                           " shot-000012345-flag.jpg", "shot-000012345-flag\\x.jpg", "shot-000012345-FLAG.jpg",
                           "shot-00001234a-flag.jpg", "shot-000012345-flag.jpg.exe", "shot-000012345-flag\".jpg",
                           "shot-000012345-<b>.jpg"}) {
    CAPTURE(name);
    CHECK_FALSE(is_shot_name(name));
  }
}
