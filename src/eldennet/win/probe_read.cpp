// The read-only round (Lodestar's step L5; proposal 0005 §6.1's `instance_class`, §6.2, §10; O92, O101), in a probe
// build of eldennet.dll with `probe = { round = "read" }`. It calls nothing of the game, registers nothing with it and
// writes nothing to it. On T1, after the window and `probe.settle_s` seconds:
// 1. The finder over the live image (en-gal's lodestar.hpp, with gal/leads.toml, recipes.toml, ids.toml and
//    builds.toml): the accessor's shape and every static its sites load, the leads' classes, the groups' table.
// 2. The managers named by their instances (O92): for each of those statics, the instance it holds and that
//    instance's first word, read once through the guarded copy under the reader's plausibility rules, and the word's
//    class by the image's own type information. Again every 10 s for as long as a lead is unnamed: a manager the
//    game makes only once a save is loaded is null at the title. What is named once stays named. The image's type
//    information is read once (lodestar::Namer); a later pass reads the 217 slots and one word at each instance.
// 3. The reader's trial (lodestar_trial.hpp): T2, a thread of our own as in a v1 start (boot.cpp), reads each named
//    manager's slot and its instance's first word about ten times a second, and counts what it saw.
// 4. Every 2 s, probe\lodestar-found.json (report kind `lodestar`, schema 2: numbers, fixed words and the catalogue's
//    labels) and, when the names change, probe\lodestar-table.toml: the round's findings as a build's table, each
//    entry checked against the image and a lead until its review.
// 5. Once a save is loaded (the characters' manager has an instance), or three minutes after the trial began, the
//    searches by what an object holds (step L6's first), each read-only, on T2 within its own budget:
//    - for a lead that has a class of its name and still no static, the search of the data's slots for an object of
//      that class (en-gal's probe::SlotSearch), again every minute while it finds none; several slots that hold one
//      object are copies of one address and name it; and a count of its class's objects in the image's own data;
//    - the member search (lodestar_trial.hpp): what the objects behind the statics hold, or point at, of an unnamed
//      lead's class;
//    - the watch (lodestar_trial.hpp; from the moment the trial starts): once a second it follows the way to each
//      named manager's object, to each place the member search found an unnamed lead's object, and to the object
//      whose field rose by the clock, and counts how the first 512 bytes behave; the world's clock is also watched
//      for minutes and hours packed into bits and for a rising fraction;
//    - for the world's clock, the watch's wide ways: the object behind every static, every six seconds, for minutes
//      and hours packed into bits and for a rising fraction;
//    - the rising-counter search (probe::RisingSearch) over the data's slots that point at the heap: the play time.
//    The candidates are the data's slots whose value is an address where Windows says memory may be read (most
//    values that could be an address are not one); the searches share 4 ms of each of T2's steps.
//    What they find is in the report as counts; only a manager a slot search names enters the draft table.
//    A search follows pointers that may be stale, so its reads, and T1's one read at each instance, ask first
//    (AskFirstCopier): the pages must be committed and readable, with no guard page among them, as VirtualQuery says;
//    only then are they copied, by ReadProcessMemory on our own process. So a search raises no exception in the game
//    and lifts no guard page (WHY§111, §160), whatever a pointer holds. What it will not read is counted.
//    The trial reads as v1 will, through the settings' copy primitive.
// T1 stays as the round's reporter for the session. No file carries a name, a byte or a text of the game (O75).
#include "dll.hpp"

#if EN_PROBE

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/builds.hpp"
#include "en/gal/derive.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/ids.hpp"
#include "en/gal/job_file.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "en/gal/native_sys.hpp"
#include "en/gal/probe.hpp"
#include "en/gal/recipes.hpp"
#include "en/gal/task.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/foes_flags.hpp"
#include "en/shell/foeswatch.hpp"
#include "en/shell/jobcheck.hpp"
#include "en/shell/talkevents.hpp"
#if EN_TRIAL
#include "en/trial/loader.hpp"
#include "trials.hpp"
#endif

namespace eldennet {

namespace w = en::proto::watch;
namespace lodestar = en::gal::lodestar;
using en::core::BannerReason;
using en::shell::Line;
using en::shell::LogLevel;

namespace {

constexpr std::uint64_t kNameEveryMs = 10'000;  // between naming passes, for as long as a lead is unnamed
constexpr std::uint64_t kReportEveryMs = 2'000;
constexpr std::uint64_t kFirstReadingMs = 30'000;
constexpr std::uint64_t kSearchAfterMs = 180'000;  // the searches start then, if no save was loaded sooner
constexpr std::uint64_t kSearchAgainMs = 60'000;   // a slot search that found nothing is made again
constexpr std::size_t kMaxSlotCandidates = std::size_t{1} << 20;
// The fourteenth round's two loads (the record's note on the owner's save file): the last character of the list is in
// the save's slot 6, the usual one in slot 2. The pair search looks for the field that reads the one and then the
// other. The marks at which the game is in the first world, and in the second (the usual character's).
constexpr std::uint32_t kPairFirst = 6;
constexpr std::uint32_t kPairSecond = 2;
constexpr std::uint32_t kFirstWorldMark = 1;
constexpr std::uint32_t kSecondWorldMark = 3;
constexpr std::size_t kMaxRisingCandidates = std::size_t{1} << 14;
constexpr std::size_t kFlagHops = 8;            // objects one step on from the flags' store
constexpr std::size_t kFlagHopsDeeper = 4;      // objects one step more, from each of those
constexpr std::size_t kFlagHopsDeeperAll = 32;  // and of those in all
constexpr std::uint64_t kBackendEveryUs = 10'000'000;  // EldenNet's own reader on the flags: every ten seconds
constexpr std::uint64_t kWorldEveryUs = 1'000'000;     // and on the world's leads: once a second
// In the reader's plan (the thirty-third round) the world's frame comes ten times a second, so that a short line
// of a talk is not missed between two of them.
constexpr std::uint64_t kWorldTalkEveryUs = 100'000;
// The survey's open candidates of the eighteenth round (a character's object; our own numbers, leads): two places
// for the type, the block a character is in now and two places for the map it belongs to, and the dead bit with its
// two rivals (the byte times 8, plus the bit).
constexpr std::uint32_t kTypeAtA = 0x68, kTypeAtB = 0x40, kDesignNpcType = 5;
constexpr std::uint32_t kBlockNowAt = 0x38, kBlockHomeAtA = 0x70, kBlockHomeAtB = 0xC;
constexpr std::uint32_t kDeadBit = 0x1C6 * 8 + 0, kDeadRivalA = 0x1C6 * 8 + 1, kDeadRivalB = 0x53B * 8 + 4;
// The sheet's plan (the twentieth round). The sheet's place in the main player's object and the two words of the
// save data's object it may be behind are the fifteenth round's leads (our own numbers); where the build's layout
// binds save_data.player_data, that field is used instead.
constexpr std::uint32_t kSheetAt = 0x580, kSaveSheetWordA = 0x8, kSaveSheetWordB = 0x10;
// The twenty-first round (the stay's plan). The sheet's numbers the main player's part of health is held against:
// the twentieth round's leads for the health, the focus and the stamina, each as it is now and at its most (our
// numbers, from the sheet scan against the owner's own screen; WHY§655). The stay's marks: 1 the load, 2 the stand,
// 3 the death, 4 the stay. And the pace of the survey once the death is twenty seconds gone.
constexpr std::uint32_t kSheetAnchors[] = {0x10, 0x14, 0x1C, 0x20, 0x2C, 0x30};
constexpr std::uint32_t kStayDeathMark = 3, kStayEndMark = 4;
constexpr std::uint64_t kStaySettleUs = 20'000'000, kStaySlowUs = 10'000'000;
constexpr std::uint32_t kStayClockTicks = 20, kStayPlayRises = 20;
// The twenty-second round (the tour's plan). Its marks: 1 the load, 2 the menu open, 3 the menu closed, 4 the
// sprints' end, 5 mounted, 6 on foot, 7 the other grace, 8 back, 9 locked on, 10 released, 11 the death, 12 the
// stay's end. The scan by phases counts from the first mark (its phase is the mark less one). Its targets' groups,
// and the phases its patterns name: a state against the two quiet phases before it (the load's stand, and the
// sprints after the menu is closed); the place against the three stands at the first grace. The phase after the
// dismount is named by none: the tester opens the map in it, and the world goes soon after.
constexpr std::uint32_t kTourDeathMark = 11, kTourEndMark = 12;
constexpr std::uint32_t kTourManagers = 1, kTourPlayer = 2, kTourStatics = 3;
constexpr std::uint32_t kTourStates = 0x1FF;                              // phases 0 to 8
constexpr std::uint32_t kTourQuiet = (1u << 0) | (1u << 2);               // the stand, the sprints
constexpr std::uint32_t kTourMenu = 1u << 1, kTourMounted = 1u << 4, kTourLocked = 1u << 8;
constexpr std::uint32_t kTourThere = 1u << 6, kTourBack = 1u << 7;        // the other grace, the first again
constexpr std::uint32_t kTourPlaces = kTourQuiet | kTourThere | kTourBack;
// The twenty-third round (the states twice). Its marks: 1 the load, 2 the level gained, 3 the menu open, 4 closed,
// 5 open again, 6 mounted, 7 on foot, 8 mounted again, 9 the other grace, 10 the first, 11 the other, 12 the
// first, 13 locked on, 14 locked on again, 15 the death. A phase is its mark less one. The quiet phases every
// state is set against: after the level (1), the menu closed (3), on foot (6), and the last stand at the first
// grace (11). Every one of them is followed by ten seconds or more in which nothing is asked of the tester.
constexpr std::uint32_t kTwiceDeathMark = 15;
constexpr std::uint32_t kTwiceStates = 0x3FFF;                                            // phases 0 to 13
constexpr std::uint32_t kTwiceQuiet = (1u << 1) | (1u << 3) | (1u << 6) | (1u << 11);
constexpr std::uint32_t kTwiceMenu = (1u << 2) | (1u << 4), kTwiceMounted = (1u << 5) | (1u << 7);
constexpr std::uint32_t kTwiceLocked = (1u << 12) | (1u << 13);
constexpr std::uint32_t kTwiceThere = (1u << 8) | (1u << 10), kTwiceHere = (1u << 6) | (1u << 9) | (1u << 11);
constexpr std::uint32_t kTwicePlaces = kTwiceThere | kTwiceHere;
// The statics' objects are copied at the stands of the travels and, for the menu's state, in the menu's four phases.
constexpr std::uint32_t kTwiceWide = kTwicePlaces | kTwiceMenu | (1u << 1) | (1u << 3);
// The twenty-fourth round (the menus). Its marks: 1 the load, 2 the two levels gained, 3 the main menu open, 4
// closed, 5 the map open, 6 closed, 7 seated at the grace, 8 stood up, 9 mounted, 10 on foot, 11 mounted again,
// 12 the other grace, 13 the first, 14 locked on (and the fight), 15 the death. A phase is its mark less one. A
// state is set against every other phase from the levels' on: a menu's against the quiet ones, the mounts, the
// travel and the fight alike. The statics' objects are copied in the menus' phases, the quiet ones and the
// travel's two.
constexpr std::uint32_t kMenusStates = 0x3FFF;                                   // phases 0 to 13
constexpr std::uint32_t kMenusMenu = (1u << 2) | (1u << 4) | (1u << 6);
constexpr std::uint32_t kMenusMounted = (1u << 8) | (1u << 10);
constexpr std::uint32_t kMenusLocked = 1u << 13;
constexpr std::uint32_t kMenusQuiet = (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 9) | (1u << 12);
constexpr std::uint32_t kMenusThere = 1u << 11;
constexpr std::uint32_t kMenusAll = kMenusStates & ~1u;                           // phases 1 to 13
constexpr std::uint32_t kMenusWide = kMenusMenu | kMenusQuiet | kMenusThere;
// The twenty-fifth round (the camera). Its marks: 1 the load, 2 the main menu open, 3 the map, 4 the Equipment
// page, 5 mounted, 6 mounted again, 7 standing in the open, 8 to 11 the ends of the camera's four steps (still,
// turned, looked up and down, walked), 12 the spirit summoned, 13 the invader met. A phase is its mark less one.
// The statics' objects are not copied. A state is set against every other phase; the spirit and the invader each
// against the phases up to the camera's look (the tester summons in the phase after the walk, before its mark).
constexpr std::uint32_t kCameraMarks = 13;
constexpr std::uint32_t kCameraStates = 0x1FFF;                                  // phases 0 to 12
constexpr std::uint32_t kCameraMenu = (1u << 1) | (1u << 2) | (1u << 3);
constexpr std::uint32_t kCameraMounted = (1u << 4) | (1u << 5);
constexpr std::uint32_t kCameraSummoned = 1u << 11, kCameraInvaded = 1u << 12;
constexpr std::uint32_t kCameraBefore = 0x3FF;                                   // phases 0 to 9
// The twenty-sixth round (the sets). Its marks: 1 the load, 2 standing in the open, 3 to 6 the ends of the
// camera's four steps, 7 the spirit summoned, 8 the end of the stay beside it, 9 rested and stood up (the spirit
// gone), 10 the end of the stand after it, 11 mounted, 12 and 13 the two talks, 14 the invader met, 15 the end of
// the stay near it. A phase is its mark less one. The characters manager's whole object is copied as windows,
// once in each of eight phases: the two stands without a spirit (0, 1), the spirit's (6), the stand after it
// (8), mounted (10), the two talks (11, 12) and the invader's (13).
constexpr std::uint32_t kSetsMarks = 15;
constexpr std::uint32_t kSetsStates = 0x7FFF;                                    // phases 0 to 14
constexpr std::uint32_t kSetsQuiet = (1u << 0) | (1u << 1) | (1u << 8);          // no spirit, at the grace
constexpr std::uint32_t kSetsSummoned = 1u << 6, kSetsMounted = 1u << 10, kSetsInvaded = 1u << 13;
constexpr std::uint32_t kSetsTalk = (1u << 11) | (1u << 12);
constexpr std::uint32_t kSetsFar = kSetsQuiet | kSetsSummoned | kSetsMounted | kSetsTalk | kSetsInvaded;
constexpr std::uint32_t kSetsWindows = 4;                                        // the far windows' group
constexpr std::uint32_t kSetsWindow = 0x2000, kSetsWindowCount = 16;             // 128 KiB of the manager's object
constexpr std::uint32_t kNoGroup = 99;  // a pattern kept for its place in the report's words, tried on nothing
// The twenty-seventh round's plan ("the talk", plan 9): twelve marks, a phase each. 0 the stand in the Hold; 1 the
// talk with the first NPC, 2 the stand after it; 3 the talk with the second, 4 the stand after it; 5 the first NPC
// again with the subtitles off; 6 the spot where spirits can be called, with none; 7 the spirit there; 8 the same
// spot once it has gone; 9 outside the church; 10 the invader; 11 after the stay near it (nothing copied). The
// characters manager's whole object is copied as windows from the spirit's spot on.
constexpr std::uint32_t kTalkMarks = 12;
constexpr std::uint32_t kTalkStates = 0x7FF;                                     // phases 0 to 10
constexpr std::uint32_t kTalkOn = (1u << 1) | (1u << 3) | (1u << 5);
constexpr std::uint32_t kTalkFirst = (1u << 1) | (1u << 5);                      // the first NPC's two talks
constexpr std::uint32_t kTalkQuiet = (1u << 0) | (1u << 2) | (1u << 4);          // the stands in the Hold
constexpr std::uint32_t kTalkSummoned = 1u << 7, kTalkNoSpirit = (1u << 6) | (1u << 8);
constexpr std::uint32_t kTalkInvaded = 1u << 10, kTalkChurch = 1u << 9;
constexpr std::uint32_t kTalkFar = kTalkNoSpirit | kTalkSummoned | kTalkChurch | kTalkInvaded;
// Our own numbers for two places (2.7.2.0, the twenty-sixth round's leads): in the menus' object the number that
// stood through both talks; and, counted from the characters manager's pointer to the set of players, the two
// words that differed with a spirit out.
constexpr std::uint32_t kTalkNumberAt = 0x90;
// The twenty-eighth round's plan ("the voice", plan 10): fifteen marks. Its spans, by the marks passed: 1 the stand
// on the tester's spot; 2, 4, 6 the talks with the first NPC, the second and the first again, each between the
// tester's two marks of it, and 3, 5, 7 the stands after them; 8 and 10 the first NPC and the second with the
// subtitles off, 9 and 11 the stands after; 12 the spirit's spot with none, 13 with the spirits, 14 without again.
// The follow's looks run from the first mark to some ten seconds after the eleventh.
constexpr std::array<lodestar::FollowSeek::Talk, 5> kVoiceTalks = {{{2, 0}, {4, 1}, {6, 0}, {8, 0}, {10, 1}}};
constexpr std::uint32_t kVoiceQuiet = (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 9) | (1u << 11);
constexpr std::uint32_t kVoiceMuted = (1u << 8) | (1u << 10);  // the talks held with the subtitles off
constexpr std::uint32_t kVoiceLearnSpan = 8, kVoiceLastSpan = 11;
// The tape's plan has the voice's fifteen marks; the tape runs from the first to a little after the last.
constexpr std::uint32_t kTapeLastSpan = 15;
// The thirty-second round's plans. The lines (14): plan 13's marks without its two prompts, thirteen; the spirits'
// spot is its tenth. The body (15): four marks (by the body, its stand's end, by the living NPC, that stand's end).
constexpr std::uint32_t kLinesMarks = 13, kLinesSpot = 10;
constexpr std::uint32_t kBodyMarks = 4;
constexpr std::uint32_t kReaderMarks = 8;
// The thirty-fifth round's plan (18, the families): fifteen marks. The one that ends the talk's span is the third;
// the five holds (the NPC's menu, a page of it, the shop, the main menu, the map) end at these.
constexpr std::uint32_t kFamiliesMarks = 15;
constexpr std::uint32_t kFamiliesTalkEnd = 3;
constexpr std::uint32_t kFamiliesHoldEnds[] = {4, 6, 9, 12, 14};
// The objects behind six words of the menus' object moved with an NPC's menu in the thirty-fourth round's tape:
// the tape of the thirty-fifth round's plan reads the first 2 KiB of each at every look, as the second reader
// beside the layout's leads. (Three of the words were the layout's own rows until the round retired them.)
constexpr std::uint32_t kFamiliesBehind[] = {0x80, 0x88, 0x31E8, 0x708, 0x3C88, 0x3CA8};
// The span that begins with the stand where a spirit can be called: from it on, what stands behind the characters
// manager's stretch (the list and the summoned) is read at every look, not in its turn.
constexpr std::uint32_t kTapeHotSpan = 12;
// Nothing of the tape goes to its file before this long after its first look, nor before the main player's object
// was read: an account id met by then begins the tape again, so that its lower half is on no byte written.
constexpr std::uint64_t kTapeHoldUs = 30'000'000;
// The thirtieth round's tape: a look at every step of the reader's thread (its tick is a thirtieth of a second: a
// look "every 50 ms" would be taken at every second step, fifteen a second), and 30 ms of readings a look, those
// made at every look paid from it first.
constexpr std::uint64_t kNarrowEveryUs = 30'000;
constexpr std::uint32_t kNarrowLookUs = 30'000;
constexpr std::uint64_t kKeepAcrossUs = 1'000'000;
// Our own number (2.7.2.0, the twenty-seventh round's lead): what a subtitle's state byte reads while it is shown.
constexpr std::uint32_t kSubtitleShown = 3;
constexpr std::uint32_t kListsValueA = 0xD0, kListsValueB = 0xE8;
constexpr std::size_t kTourSheetNumbers = 512;  // the sheet's numbers told an object: they are not this round's aim

// The DLL's own bytes on its heap (alloc_count.cpp, the probe build's).
}  // namespace
std::uint64_t own_bytes() noexcept;
// The DLL's allocation watch (alloc_count.cpp): operator new's calls on a thread while that thread has armed it.
void arm_allocation_watch(bool armed) noexcept;
std::uint64_t allocations_watched() noexcept;
namespace {
constexpr std::uint32_t kSheetRideEndMark = 3;      // plan 2: the mark that ends the ride
constexpr std::uint32_t kBlockNone = 0xFFFF'FFFFu;  // what a character with no block may hold there (to be seen)
constexpr std::uint32_t kSurveyMark = 1;               // plan 1: the mark at which the tester stands in the world
constexpr std::size_t kBackendFlags = 64;              // flags it is asked for at most, the foes watch apart
// The thirty-sixth round's plan (19, the foes watch; en/gal/foes.hpp): its list of flags is the known one and the
// great foes' sheet's (foes_flags.hpp), so the reader keeps room for as many answers as the watch's tally holds.
constexpr std::size_t kFlagStates = en::gal::WorldFoes::kFlags;
static_assert(kFlagStates >= kBackendFlags && en::shell::kFoeFlagCount + 1 + en::gal::job::kMaxFlags <= kFlagStates);
constexpr std::uint64_t kFoesEveryUs = 200'000;         // a look five times a second
constexpr std::uint64_t kFoesFlagsEveryUs = 1'000'000;  // its flags once a second
constexpr std::uint64_t kFoesShareUs = 1'000'000;       // its tally is handed to T1 no more often
constexpr std::uint64_t kFoesReportEveryMs = 10'000;    // and its report is written this often
constexpr std::uint32_t kTurnBeforePos = 0x20;  // in a body's motion part: its turn, four numbers, before its feet
                                                // (round 52's tape; a lead: read only where its length is one)
constexpr std::uint64_t kSmallWaitMs = 20'000;          // the small numbers' watch waits this long for its three names
constexpr std::uint64_t kSearchShareUs = 4'000;  // of each step of the reader's thread, for all the searches together

void state(w::InitState s) {
  block::state(s);
  log(Line("init").word("state", w::to_string(s)));
}

// T2 in this round: en-gal's ReaderLoop over the trial, for the life of the process (boot.cpp's reader, likewise).
struct ReaderStart {
  en::gal::SysLayer* sys = nullptr;
  en::gal::TaskBody* body = nullptr;
};

// T2 has seen that the round left (Shell::round_left), and only sleeps from then on.
constinit std::atomic<bool> g_reader_asleep{false};

DWORD WINAPI trial_reader_main(void* arg) noexcept {
  return en::proto::ffi_guard(en::proto::Component::Task, DWORD{1}, [&]() -> DWORD {
    const ReaderStart start = *static_cast<const ReaderStart*>(arg);  // lives for the process
    en::gal::ReaderLoop loop(*start.sys, *start.body);
    for (;;) {
      // The thirty-first round's leaving: once the round has left, this thread makes no step more. It only
      // sleeps, with the watch on operator new armed, so that a call after this would be counted.
      if (Shell* sh = shell(); sh != nullptr && sh->round_left.load(std::memory_order_acquire)) {
        arm_allocation_watch(true);
        g_reader_asleep.store(true, std::memory_order_release);
        for (;;) Sleep(1000);
      }
      const std::uint64_t wait_us = loop.step();
      Sleep(static_cast<DWORD>((wait_us + 999) / 1000));
    }
  });
}

// What Windows says of the memory at an address, without reading it: memory that may be read, none (free, or only
// reserved), or memory that may not be read (a guard page, a page with no access, or a protection that is not one of
// the readable ones).
en::gal::probe::Liveness liveness(const std::optional<en::gal::probe::MemoryRegion>& r) noexcept {
  namespace probe = en::gal::probe;
  if (!r || !r->committed || r->size == 0) return probe::Liveness::NotCommitted;
  const std::uint32_t kind = r->protect & 0xFFu;
  const bool readable =
      (r->protect & (probe::kPageGuard | probe::kPageNoAccess)) == 0 &&
      (kind == probe::kPageReadOnly || kind == probe::kPageReadWrite || kind == probe::kPageWriteCopy ||
       kind == probe::kPageExecuteRead || kind == probe::kPageExecuteReadWrite || kind == probe::kPageExecuteWriteCopy);
  return readable ? probe::Liveness::Live : probe::Liveness::NoAccess;
}

// A copy that asks first. Every page of the range must be committed and readable, and none a guard page or a page
// with no access: VirtualQuery says so, and reads nothing. Only then is the range copied, by ReadProcessMemory on our
// own process, which fails quietly if the pages have changed in between. What it is asked, what it will not read
// (and why) and what failed all the same are counted.
//
// The thirty-first round's (Engine's ruling K86, WHY§1163). In the game the question costs a millisecond and the
// copy microseconds (the thirtieth round), and Windows answers for a whole region at once. So:
//  (a) always: one question a region a step. An answer is kept until the caller's next step (`begin_step`), and
//      every copy in that region in the same step uses it;
//  (b) a trial, on only where the round turns it on (`keep_across`) and only for the tape's own copies (between
//      `across_now(true)` and `across_now(false)`): an answer is used in later steps too, for `across_us` at the
//      most, only where it said committed, readable and no guard, only outside the stack table, and it is dropped
//      at the first copy that fails in its region. (A guard page read through a stale answer loses its guard:
//      the README says so.) A copy that is not the tape's asks anew where the answer is an earlier step's.
// Counted: the questions, the answers used again within a step and across steps, and the copies that failed after
// an answer of an earlier step. For one thread: the body's copier is T2's alone. A copier whose owner never
// begins a step (T1's) keeps no answer at all.
class AskFirstCopier final : public en::gal::Copier {
 public:
  static constexpr std::size_t kKept = 256;
  explicit AskFirstCopier(en::gal::NativeSys& sys) : sys_(sys) {}
  void begin_step() noexcept { ++step_; }
  void keep_across(std::uint64_t across_us) noexcept { across_us_.store(across_us, std::memory_order_release); }
  void across_now(bool on) noexcept { across_now_ = on; }
  [[nodiscard]] en::gal::CopyOutcome copy(std::uint64_t address, std::span<std::byte> dst) noexcept override {
    namespace probe = en::gal::probe;
    asked_.fetch_add(1, std::memory_order_relaxed);
    // The two halves timed apart (the thirtieth round; WHY§1147): the asking, and the copy.
    const std::uint64_t began = sys_.now_us();
    const std::uint64_t end = address + dst.size();
    std::uint64_t at = address;
    bool again = false;  // an answer of an earlier step was used
    for (int regions = 0; at < end; ++regions) {
      probe::Liveness l = probe::Liveness::NotCommitted;
      std::uint64_t next = 0;
      if (regions >= 4) {
        // More than four regions under one copy: not read (as before).
      } else if (Kept* k = kept(at, began)) {
        l = k->live;
        next = k->end;
        again = again || k->asked != step_;
      } else {
        questions_.fetch_add(1, std::memory_order_relaxed);
        const std::optional<probe::MemoryRegion> r = sys_.region_at(at);
        l = liveness(r);
        if (r && r->size != 0) {
          next = r->base + r->size;
          if (step_ != 0) {
            Kept& into = kept_[kept_next_++ % kKept];
            into = {r->base, next, sys_.now_us(), step_, step_, l, sys_.stacks().overlaps(r->base, r->size)};
          }
        }
      }
      if (l != probe::Liveness::Live || next <= at) {
        (l == probe::Liveness::NotCommitted ? gone_ : access_).fetch_add(1, std::memory_order_relaxed);
        std::fill(dst.begin(), dst.end(), std::byte{0});
        note(ask_us_, ask_most_, sys_.now_us() - began);
        return {false, 0xC0000005u};
      }
      at = next;
    }
    const std::uint64_t asked = sys_.now_us();
    note(ask_us_, ask_most_, asked - began);
    const en::gal::CopyOutcome done = sys_.copier_of(en::gal::CopyKind::Rpm).copy(address, dst);
    note(copy_us_, copy_most_, sys_.now_us() - asked);
    if (!done.copied) {
      failed_.fetch_add(1, std::memory_order_relaxed);
      if (again) failed_again_.fetch_add(1, std::memory_order_relaxed);
      for (Kept& k : kept_) {
        if (k.base < end && address < k.end) k = {};  // nothing of that answer is used again
      }
    }
    return done;
  }
  [[nodiscard]] std::uint64_t ask_us() const noexcept { return ask_us_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t copy_us() const noexcept { return copy_us_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t ask_most_us() const noexcept { return ask_most_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t copy_most_us() const noexcept { return copy_most_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t asked() const noexcept { return asked_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t questions() const noexcept { return questions_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t again_step() const noexcept { return again_step_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t again_across() const noexcept { return again_across_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t failed_again() const noexcept { return failed_again_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t refused_gone() const noexcept { return gone_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t refused_access() const noexcept { return access_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t copy_failed() const noexcept { return failed_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t refused() const noexcept { return refused_gone() + refused_access(); }

 private:
  struct Kept {
    std::uint64_t base = 0, end = 0;  // the region as Windows answered: from the page asked about to its end
    std::uint64_t at_us = 0;          // when it was asked
    std::uint32_t asked = 0;          // the step that asked
    std::uint32_t used = 0;           // the step that used it last
    en::gal::probe::Liveness live = en::gal::probe::Liveness::NotCommitted;
    bool stack = false;               // the stack table holds a part of it: never used in a later step
  };
  // The answer kept for an address, if one may be used now: of this step always; of an earlier step only under (b),
  // for the tape's copies. An answer of an earlier step counts as "across" at its first use in a step, and as the
  // step's at its further uses there.
  [[nodiscard]] Kept* kept(std::uint64_t at, std::uint64_t now) noexcept {
    if (step_ == 0) return nullptr;
    for (Kept& k : kept_) {
      if (at < k.base || at >= k.end) continue;
      if (k.asked == step_) {
        again_step_.fetch_add(1, std::memory_order_relaxed);
        return &k;
      }
      const std::uint64_t across = across_us_.load(std::memory_order_acquire);
      if (across_now_ && across != 0 && k.live == en::gal::probe::Liveness::Live && !k.stack &&
          now - k.at_us <= across) {
        (k.used == step_ ? again_step_ : again_across_).fetch_add(1, std::memory_order_relaxed);
        k.used = step_;
        return &k;
      }
      k = {};  // an earlier step's, and not to be used now: asked about anew, and its place is free
    }
    return nullptr;
  }
  static void note(std::atomic<std::uint64_t>& total, std::atomic<std::uint64_t>& most, std::uint64_t us) noexcept {
    total.fetch_add(us, std::memory_order_relaxed);
    if (us > most.load(std::memory_order_relaxed)) most.store(us, std::memory_order_relaxed);
  }
  en::gal::NativeSys& sys_;
  std::array<Kept, kKept> kept_{};
  std::size_t kept_next_ = 0;
  std::uint32_t step_ = 0;  // the owner's step; 0 until it begins one: nothing is kept
  bool across_now_ = false;  // the copies made now are the tape's
  std::atomic<std::uint64_t> across_us_{0};
  std::atomic<std::uint64_t> ask_us_{0}, copy_us_{0}, ask_most_{0}, copy_most_{0};
  std::atomic<std::uint64_t> asked_{0};
  std::atomic<std::uint64_t> questions_{0}, again_step_{0}, again_across_{0}, failed_again_{0};
  std::atomic<std::uint64_t> gone_{0};
  std::atomic<std::uint64_t> access_{0};
  std::atomic<std::uint64_t> failed_{0};
};

// The system layer as the searches see it: the game's own, with the copy that asks first. It is never asked to call
// anything.
class QuietSys final : public en::gal::SysLayer {
 public:
  explicit QuietSys(en::gal::NativeSys& sys) : sys_(sys), copier_(sys) {}
  [[nodiscard]] const AskFirstCopier& asks() const noexcept { return copier_; }
  [[nodiscard]] AskFirstCopier& asks() noexcept { return copier_; }
  [[nodiscard]] std::uint64_t module_base() const noexcept override { return sys_.module_base(); }
  [[nodiscard]] const en::gal::ByteSource& image() const noexcept override { return sys_.image(); }
  [[nodiscard]] en::proto::Expected<std::uint64_t, en::gal::SysError> call_getter(std::uint64_t,
                                                                                 std::uint64_t) noexcept override {
    return en::proto::Unexpected{en::gal::SysError::Unsupported};
  }
  [[nodiscard]] en::proto::Expected<std::uint64_t, en::gal::SysError> register_task(
      std::uint64_t, std::uint64_t, const en::gal::TaskShape&, en::gal::TaskBody&) noexcept override {
    return en::proto::Unexpected{en::gal::SysError::Unsupported};
  }
  [[nodiscard]] en::gal::Copier& copier() noexcept override { return copier_; }
  [[nodiscard]] en::gal::StackRanges& stacks() noexcept override { return sys_.stacks(); }
  void note_own_stack() noexcept override { sys_.note_own_stack(); }
  [[nodiscard]] std::uint64_t now_us() const noexcept override { return sys_.now_us(); }
  [[nodiscard]] std::uint32_t thread_id() const noexcept override { return sys_.thread_id(); }
  [[nodiscard]] std::uint64_t slot_calls(std::uint32_t) const noexcept override { return 0; }
  [[nodiscard]] std::uint64_t task_object() const noexcept override { return 0; }
  bool forget_stale_stacks(std::uint64_t address, std::uint64_t len) noexcept override {
    return sys_.forget_stale_stacks(address, len);
  }

 private:
  en::gal::NativeSys& sys_;
  AskFirstCopier copier_;
};

// The trial's body on T2: the thread named for the crash filter, then the trial, then the searches T1 has handed
// over. The searches together get kSearchShareUs of a step, each an equal part of it, so that the trial keeps its
// pace whatever they have to go through; a step in which a search's part ran out is counted. T1 makes a search and
// publishes it here; T2 only steps it.
class Body final : public en::gal::TaskBody {
 public:
  Body(en::gal::NativeSys& sys, lodestar::Trial& trial, en::gal::ReadBudget budget = {2048, 1u << 20})
      : trial_(trial), quiet_(sys), reader_(quiet_, budget) {}
  void run(const en::proto::GameThread& gt, const en::gal::FrameCtx& frame) override {
    if (!named_) {
      named_ = true;
      block::reader_thread(GetCurrentThreadId());
      reader_.bind_thread();
    }
    // The thirty-first round's leaving (WHY§1163's ruling 3 as amended; Engine's K88): once the game's window
    // has gone, T1 parks this body, and from then on a step reads nothing, so that T1 writes the last files of a
    // tape that stands still.
    if (parked_.load(std::memory_order_acquire)) {
      // (The foes watch's tally as it stands goes to T1 first: T1 waits for this step, and holds no lock.)
      if (!parked_seen_.load(std::memory_order_acquire)) share_foes(0, true);
      parked_seen_.store(true, std::memory_order_release);
      return;
    }
    const std::uint64_t step_began = quiet_.now_us();
    // The thirty-fourth round: when this thread first saw each mark, to the step, for the events' times.
    if (const std::uint32_t marks = world_marks_.load(std::memory_order_acquire);
        !events_began_ || marks != events_marks_seen_) {
      events_began_ = true;
      events_marks_seen_ = marks;
      events_mark_ms_ = frame.qpc_now_us / 1000;
    }
    quiet_.asks().begin_step();  // an answer of Windows about a region serves this step's copies (ruling 1a)
    trial_.run(gt, frame);
    reader_.begin_tick();
    // The twenty-ninth round's tape, first of all: one look about ten times a second, every copy guarded, and how
    // long the look took told to the tape. The thirty-first counts what the look asks of operator new (the DLL's
    // own heap), once the tape has made kTapeWarm looks.
    if (auto* tape = tape_.load(std::memory_order_acquire); tape != nullptr && tape->due(quiet_.now_us())) {
      const std::uint64_t began = quiet_.now_us();
      const bool warm = tape_looks_.fetch_add(1, std::memory_order_relaxed) >= kTapeWarm;
      const std::uint64_t news = allocations_watched();
      arm_allocation_watch(warm);
      quiet_.asks().across_now(true);  // ruling 1b is for the tape's copies alone
      tape->step(gt, reader_, began);
      quiet_.asks().across_now(false);
      arm_allocation_watch(false);
      if (warm) {
        const std::uint64_t made = allocations_watched() - news;
        tape_news_.fetch_add(made, std::memory_order_relaxed);
        if (made != 0) tape_news_looks_.fetch_add(1, std::memory_order_relaxed);
        tape_warm_looks_.fetch_add(1, std::memory_order_relaxed);
      }
      tape->took(quiet_.now_us() - began);
    }
    // The points that move with a body (the head's job): ten looks a second, each within its own times.
    if (auto* points = points_.load(std::memory_order_acquire); points != nullptr && points->due(quiet_.now_us())) {
      quiet_.asks().across_now(true);
      points->step(gt, reader_, quiet_.now_us());
      quiet_.asks().across_now(false);
      const lodestar::PointsSeek::Held held = points->held();
      if (foes_zero_us_ != 0 && frame.qpc_now_us >= foes_zero_us_) {
        job_signs_.points(world_marks_.load(std::memory_order_acquire), (frame.qpc_now_us - foes_zero_us_) / 1000, held.player,
                          held.talker);
      }
    }
    // The numbers that turn with the view (the compass, O280; Engine's K1214): ten looks a second, each within its time.
    if (auto* turns = turns_.load(std::memory_order_acquire); turns != nullptr && turns->due(quiet_.now_us())) {
      if (turns->wants_rows()) shops_rows(gt, *turns);
      if (turns->wants_bag(quiet_.now_us())) own_things(gt, *turns);
      quiet_.asks().across_now(true);
      turns->step(gt, reader_, quiet_.now_us());
      quiet_.asks().across_now(false);
      if (foes_zero_us_ != 0 && frame.qpc_now_us >= foes_zero_us_) {
        job_signs_.turned(world_marks_.load(std::memory_order_acquire), (frame.qpc_now_us - foes_zero_us_) / 1000, turns->stage());
      }
    }
    // The focused jobs' two (Engine's K303): the watch of small numbers, one copy of each of its objects ten times
    // a second (plan 21), and the tables' survey, a share of its walk a step (plan 20).
    if (auto* small = small_.load(std::memory_order_acquire); small != nullptr && small->due(quiet_.now_us())) {
      small->step(gt, reader_, quiet_.now_us());
    }
    if (auto* tables = tables_.load(std::memory_order_acquire)) {
      quiet_.asks().across_now(true);
      tables->step(gt, reader_, quiet_.now_us());
      quiet_.asks().across_now(false);
    }
    // The watch of listed fields (plan 6) looks first, a few small reads ten times a second: no pass of the
    // longer parts below keeps it waiting, and it takes no part's turn.
    if (auto* fields = fields_.load(std::memory_order_acquire); fields != nullptr && fields->due(quiet_.now_us())) {
      fields->step(gt, reader_, quiet_.now_us());
    }
    // The twenty-fifth round's two searches, likewise at the step's start, a few copies each: the camera's matrix
    // (a look after each position the reader read), and where some near characters are listed.
    if (auto* camera = camera_.load(std::memory_order_acquire); camera != nullptr && camera->due()) {
      camera->step(gt, reader_, quiet_.now_us());
    }
    if (auto* handles = handles_.load(std::memory_order_acquire); handles != nullptr && handles->due(quiet_.now_us())) {
      handles->step(gt, reader_, quiet_.now_us());
    }
    // The twenty-sixth round's look at the set of players, once a second, a few copies a step.
    if (auto* players = players_.load(std::memory_order_acquire); players != nullptr && players->due(quiet_.now_us())) {
      players->step(gt, reader_, quiet_.now_us());
    }
    // The twenty-seventh round's two: the talk (the menus' first bytes four times a second, and the search for the
    // line's text while a line is spoken and no longer), and the look at the manager's other lists.
    if (auto* talk = talk_.load(std::memory_order_acquire); talk != nullptr && talk->due(quiet_.now_us())) {
      talk->step(gt, reader_, quiet_.now_us());
    }
    if (auto* lists = lists_.load(std::memory_order_acquire); lists != nullptr && lists->due(quiet_.now_us())) {
      lists->step(gt, reader_, quiet_.now_us());
    }
    // The twenty-eighth round's follow: one look twice a second, whole within this step (some sixty copies).
    if (auto* follow = follow_.load(std::memory_order_acquire); follow != nullptr && follow->due(quiet_.now_us())) {
      follow->step(gt, reader_, quiet_.now_us());
    }
    auto* slots = slots_.load(std::memory_order_acquire);
    auto* members = members_.load(std::memory_order_acquire);
    auto* rising = rising_.load(std::memory_order_acquire);
    auto* watch = watch_.load(std::memory_order_acquire);
    auto* sweep = sweep_.load(std::memory_order_acquire);
    if (sweep != nullptr && !sweep->due(frame.qpc_now_us)) sweep = nullptr;  // it rests between its passes
    auto* tree = tree_.load(std::memory_order_acquire);
    if (tree != nullptr && tree->done()) tree = nullptr;  // walked once
    // The state search's pass, while one is asked for, has the searches' whole share to itself: the game must stay
    // in the state the tester put it in until the pass is through, so it is to be quick; the others wait.
    auto* state = state_.load(std::memory_order_acquire);
    // In the stay's plan the passes of the parts watch, the survey and the sheet scan leave every other step to the
    // searches that share one: in the twentieth round they took nearly every step between them, the watch made 21
    // passes in a whole session, and the clock and the play time went without their second reading.
    yield_turn_ = !yield_turn_;
    const bool yield = yield_turn_ && fair_.load(std::memory_order_acquire);
    if (state != nullptr && state->due()) {
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const std::uint32_t before = reader_.copies();
        const bool ended = state->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
        if (reader_.copies() == before && !state->due()) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* pair = pair_.load(std::memory_order_acquire); pair != nullptr && pair->due()) {
      // The pair search's look, likewise: the first and the second world.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = pair->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* parts = parts_.load(std::memory_order_acquire);
               !yield && parts != nullptr && parts->due(quiet_.now_us())) {
      // The parts watch's pass, once a second: some forty reads, and the tester's phases are short. It goes before
      // the character search's look, which may take a minute (71 s in the sixteenth round) and left the watch five
      // standing passes then.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = parts->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* chars = chars_.load(std::memory_order_acquire); chars != nullptr && chars->due()) {
      // The character search's look, next: it too reads the game in the state the tester put it in.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = chars->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* phases = phase_.load(std::memory_order_acquire);
               !yield && phases != nullptr && phases->due(quiet_.now_us())) {
      // The scan by phases' pass (plan 4), in the seconds after a mark: some sixty reads, and once a phase the
      // statics' objects (some two hundred more). It goes before the survey and the sheet scan, which are due
      // all the round long: in the twenty-second round they stood before it, one of the two was nearly always
      // due, and the scan made one pass a phase where it was to make four, none while the game's menu was open,
      // and copied less than half of the statics' objects in two of their four phases.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = phases->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* survey = survey_.load(std::memory_order_acquire);
               !yield && survey != nullptr && survey->due(quiet_.now_us())) {
      // The character survey's pass (plan 1), every two seconds: some hundred and fifty reads.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = survey->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (auto* sheet = sheet_.load(std::memory_order_acquire);
               !yield && sheet != nullptr && sheet->due(quiet_.now_us())) {
      // The sheet scan's pass (plan 2), every two seconds: a dozen reads, eight of them of 16 KiB.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const bool ended = sheet->step(gt, reader_, quiet_.now_us());
        if (ended || reader_.spent() || quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    } else if (!yield && tree != nullptr) {
      // (In the stay's plan the tree's walk leaves the yielded steps to the shared searches too, where it has its
      // part among them: in the twenty-first round it took every step the scans left, for five minutes, and the
      // watch made no pass from the 35th second to the 333rd; the stay's verdict came twenty seconds late.)
      // The tree's walk, likewise, until it is through: it is read once, and what the round compares waits for it.
      // With a share among the others it took seven minutes, and the eleventh round's session ended 47 records
      // short of it; alone it takes about one.
      const std::uint64_t start = quiet_.now_us();
      for (;;) {
        const std::uint32_t before = reader_.copies();
        const bool ended = tree->step(gt, reader_);
        if (ended || reader_.spent() || reader_.copies() == before) break;
        if (quiet_.now_us() - start >= kSearchShareUs) break;
      }
      slots = nullptr;
      members = nullptr;
      rising = nullptr;
      watch = nullptr;
      sweep = nullptr;
      tree = nullptr;
    }
    const std::uint64_t active = (slots != nullptr ? 1u : 0u) + (members != nullptr ? 1u : 0u) +
                                 (rising != nullptr ? 1u : 0u) + (watch != nullptr ? 1u : 0u) +
                                 (sweep != nullptr ? 1u : 0u) + (tree != nullptr ? 1u : 0u);
    if (active != 0) {
      const std::uint64_t part = kSearchShareUs / active;
      bool cut = false;
      // A search is stepped one read at a time until it has nothing to do just now (a call that copied nothing), or
      // its part of the step is over: a read that asks first costs about half a millisecond on the owner's PC (the
      // fifth round), so the clock is looked at after every one.
      const auto drive = [&](auto&& step) {
        const std::uint64_t start = quiet_.now_us();
        for (;;) {
          const std::uint32_t before = reader_.copies();
          const bool finished = step();
          if (finished || reader_.copies() == before || reader_.spent()) return;
          if (quiet_.now_us() - start >= part) {
            cut = true;
            return;
          }
        }
      };
      // The watch first: it has the least to read, and wants its second kept.
      if (watch != nullptr) drive([&] { return watch->step(gt, reader_, 1, frame.qpc_now_us); });
      if (slots != nullptr) drive([&] { return slots->step(gt, reader_, 1); });
      if (members != nullptr) drive([&] { return members->step(gt, reader_, 1, frame.qpc_now_us); });
      if (rising != nullptr) drive([&] { return rising->step(gt, reader_, 1, frame.qpc_now_us); });
      if (sweep != nullptr) drive([&] { return sweep->step(gt, reader_, frame.qpc_now_us); });
      if (tree != nullptr) drive([&] { return tree->step(gt, reader_); });
      search_steps_.fetch_add(1, std::memory_order_relaxed);
      if (cut) search_cut_.fetch_add(1, std::memory_order_relaxed);
    }
    // EldenNet's own reader on the flags (WHY§457): the backend's flags group alone, every ten seconds, with the
    // list of flags T1 last handed over. It reads through this thread's careful reads (asked first), outside the
    // searches' share: a call takes as long as the tree is deep for each group asked.
    if (auto* backend = backend_.load(std::memory_order_acquire)) {
      if (!backend_bound_) {
        backend_bound_ = true;
        (void)backend->first_tick(gt, false);
      }
      // At once when T1 has a new list, else every ten seconds.
      const bool fresh = flag_list_.load(std::memory_order_acquire) != nullptr;
      const bool foes = foes_on_.load(std::memory_order_acquire);
      if (foes && foes_zero_us_ == 0) foes_zero_us_ = frame.qpc_now_us;
      // The foes watch's times: milliseconds since this thread's first step of it.
      const std::uint64_t foes_ms = foes ? (frame.qpc_now_us - foes_zero_us_) / 1000 : 0;
      if (fresh || frame.qpc_now_us - backend_at_us_ >= (foes ? kFoesFlagsEveryUs : kBackendEveryUs)) {
        backend_at_us_ = frame.qpc_now_us;
        if (const FlagList* list = flag_list_.exchange(nullptr, std::memory_order_acq_rel)) {
          (void)backend->apply(
              gt, en::proto::GameCommand{en::proto::GameCommand::SetWatchFlags{list->version, list->ids}});
          flag_count_ = std::min(list->ids->size(), kFlagStates);
        }
        const en::gal::ErBackend::FlagsAlone done = backend->flags_alone(gt, snapshot_);
        backend_calls_.fetch_add(1, std::memory_order_relaxed);
        if (done.read) backend_reads_.fetch_add(1, std::memory_order_relaxed);
        // What the last call that read it said: a call after the game has let its store go reads nothing, and must
        // not take the answer back (the twelfth round's report said "not set" so).
        if (done.known) backend_known_.store(*done.known ? 1 : 0, std::memory_order_relaxed);
        if (snapshot_.flags) {
          for (std::size_t i = 0; i < flag_count_; ++i) {
            const unsigned state = (snapshot_.flags->valid[i] ? 1u : 0u) | (snapshot_.flags->bits[i] ? 2u : 0u);
            flag_state_[i].store(static_cast<std::uint8_t>(state), std::memory_order_relaxed);
          }
          flag_version_.store(snapshot_.flags->watch_version, std::memory_order_release);
          if (foes && done.read && flag_count_ > 1) {
            // The foes watch's flags: the list's, after the known one, as this reading answered them.
            std::array<std::uint8_t, en::gal::WorldFoes::kFlags> states{};
            const std::size_t n = std::min(flag_count_ - 1, states.size());
            for (std::size_t i = 0; i < n; ++i) {
              states[i] = static_cast<std::uint8_t>((snapshot_.flags->valid[i + 1] ? 1u : 0u) |
                                                    (snapshot_.flags->bits[i + 1] ? 2u : 0u));
            }
            foes_watch_.flags(std::span<const std::uint8_t>(states.data(), n), foes_self_, foes_ms, *foes_local_);
            foes_picture();
            // A watched flag's change is a moment for the launcher's picture (K264).
            if (const std::uint32_t kind = foes_moments_.flags(foes_watch_.happened(), foes_ms, *foes_local_);
                kind != w::kMomentNone) {
              block::probe_moment(kind, foes_ms);
            }
            share_foes(frame.qpc_now_us, false);
          }
        }
      } else if (frame.qpc_now_us - world_at_us_ >=
                 (foes ? kFoesEveryUs
                       : world_fast_.load(std::memory_order_acquire) ? kWorldTalkEveryUs : kWorldEveryUs)) {
        // EldenNet's own reader on the world's leads (WHY§567 to §569): the game's state's slot, the main player
        // with its health and position, and the near list, through the build's layout, once a second.
        // In the survey's plan every other frame also reads the near list's characters' other fields, through the
        // layout: one copy of each at the layout's size, every two seconds, as the survey's own passes.
        world_at_us_ = frame.qpc_now_us;
        // (The foes watch reads the fields in every frame: its look needs the near characters of the same frame.)
        world_fields_now_ = foes || (world_fields_.load(std::memory_order_acquire) && !world_fields_now_);
        backend->set_summons(world_summons_.load(std::memory_order_acquire),
                             world_summons_near_.load(std::memory_order_acquire));
        backend->set_menu_leads(world_menu_leads_.load(std::memory_order_acquire));
        backend->set_walk(world_walk_.load(std::memory_order_acquire));
        auto* const leads_watch = layout_watch_.load(std::memory_order_acquire);
        const bool leads = world_fields_now_ && leads_watch != nullptr && leads_watch->wants_leads();
        backend->set_near_leads(leads);
        // The frame's own cost (Engine's K163): its time by this thread's clock, and the bytes and copies of its reads.
        const std::uint64_t frame_began = quiet_.now_us();
        const en::gal::ErBackend::WorldAlone alone = backend->world_alone(gt, world_fields_now_);
        const std::uint64_t frame_took = quiet_.now_us() - frame_began;
        world_local_.frame_us += frame_took;
        world_local_.frame_most_us = std::max(world_local_.frame_most_us, frame_took);
        world_local_.frame_bytes += backend->reader().bytes();
        world_local_.frame_bytes_most = std::max<std::uint64_t>(world_local_.frame_bytes_most, backend->reader().bytes());
        world_local_.frame_copies += backend->reader().copies();
        layout_near_n_ = std::min<std::size_t>(alone.near_one_n, layout_near_.size());
        for (std::size_t i = 0; i < layout_near_n_; ++i) {
          layout_near_[i] = {alone.near_ones[i].handle, alone.near_ones[i].param};
        }
        // Of each of them, where a job asks for character.felled_by, whom it names (package 51; Engine's K351).
        if (auto* watch = layout_watch_.load(std::memory_order_acquire);
            watch != nullptr && world_fields_now_ && watch->wants_felled()) {
          using One = en::gal::ErBackend::WorldAlone::NearOne;
          using What = en::gal::LayoutValue;
          std::size_t n = 0;
          for (std::size_t i = 0; i < layout_near_n_; ++i) {
            const One& one = alone.near_ones[i];
            if (one.felled == One::kNotRead) continue;
            const std::uint8_t who = one.felled == One::kByNoOne ? What::kNoOne
                                     : one.felled == One::kBySelf ? What::kSelf
                                     : one.felled == One::kByNear ? What::kNear
                                                                  : What::kAnother;
            layout_felled_[n++] = {one.handle, one.param, one.entity, one.dead, who, one.felled_kind};
          }
          watch->felled(frame.qpc_now_us, std::span(layout_felled_.data(), n));
        }
        // And of each, where a job asks for them, round 48's two leads (package 60) and round 51's.
        if (leads) {
          for (std::size_t i = 0; i < layout_near_n_; ++i) {
            const auto& one = alone.near_ones[i];
            layout_leads_[i] = {one.handle, one.param, one.entity, one.dead, one.animation, one.noticed,
                                one.switched_on};
          }
          leads_watch->leads(frame.qpc_now_us, std::span(layout_leads_.data(), layout_near_n_));
        }
        // And the characters that a job asks for by their handles, near or not (package 61).
        if (leads_watch != nullptr && leads_watch->wants_bodies()) {
          if (const auto* rows = bodies_of_.load(std::memory_order_acquire); rows != nullptr && !bodies_sought_) {
            backend->seek_bodies(*rows);
            bodies_sought_ = true;
          }
          const std::uint64_t bodies_began = quiet_.now_us();
          backend->bodies_look(gt, alone, bodies_seen_);
          leads_watch->bodies(frame.qpc_now_us, bodies_seen_, backend->odd_slots(), quiet_.now_us() - bodies_began);
        }
        if (foes) {
          // The thirty-sixth round: the foes watch's look, over this frame's near characters, and its tally. The
          // look's cost is told with the frame's.
          std::array<std::uint64_t, en::gal::FoesLook::kWatched> ask{};
          const std::size_t asked = foes_watch_.open_handles(ask);
          const std::uint64_t look_began = quiet_.now_us();
          backend->foes_look(gt, alone, std::span<const std::uint64_t>(ask.data(), asked), *foes_look_);
          const std::uint64_t look_took = quiet_.now_us() - look_began;
          world_local_.frame_us += look_took;
          world_local_.frame_most_us = std::max(world_local_.frame_most_us, frame_took + look_took);
          world_local_.frame_bytes += backend->reader().bytes();
          world_local_.frame_bytes_most =
              std::max<std::uint64_t>(world_local_.frame_bytes_most, backend->reader().bytes());
          world_local_.frame_copies += backend->reader().copies();
          foes_local_->look_us += look_took;
          foes_local_->look_most_us = std::max(foes_local_->look_most_us, look_took);
          foes_local_->look_bytes += backend->reader().bytes();
          foes_local_->look_bytes_most =
              std::max<std::uint64_t>(foes_local_->look_bytes_most, backend->reader().bytes());
          foes_local_->look_copies += backend->reader().copies();
          foes_self_ = en::shell::FoesWatch::Self{};
          if (alone.hp) {
            foes_self_.hp_read = true;
            foes_self_.hp = alone.hp->cur;
          }
          foes_self_.block = alone.self_block.value_or(0);
          if (alone.clock) {
            foes_self_.clock = true;
            foes_self_.hour = alone.clock->h;
            foes_self_.minute = alone.clock->m;
          }
          foes_watch_.look(*foes_look_, foes_self_, foes_ms, *foes_local_);
          // The round's moments (K264): what this look brought, the main player's health and the menus beside
          // them (the three kept leads and the open kinds, as this frame read them), each a picture asked of the
          // launcher. One moment a look is told; the tally keeps every one.
          en::shell::FoesMoments::Menus menus;
          menus.asked = alone.menu_leads.asked;
          menus.failed = alone.menu_leads.failed;
          static_assert(std::tuple_size_v<decltype(menus.leads)> == en::gal::roles::kMenuLeadCount);
          for (std::size_t i = 0; i < menus.leads.size(); ++i) menus.leads[i] = alone.menu_leads.values[i];
          menus.open_kinds = alone.open_kinds;
          menus.subtitle_bit = foes_subtitle_bit_.load(std::memory_order_relaxed);
          menus.system_bit = foes_system_bit_.load(std::memory_order_relaxed);
          // A moment's reference: the nearest characters of this frame's list, each by the game's two numbers
          // for it, its distance and its on-screen and dead bits. No handle, no address.
          en::shell::FoesMoments::Scene scene;
          {
            std::array<en::shell::FoesMoments::Near, en::gal::ErBackend::WorldAlone::kNearOnes> all{};
            const std::size_t n = std::min<std::size_t>(alone.near_one_n, all.size());
            for (std::size_t i = 0; i < n; ++i) {
              const auto& one = alone.near_ones[i];
              all[i] = {one.entity, one.param, one.distance, one.on_screen, one.dead};
            }
            scene = en::shell::FoesMoments::scene_of(std::span(all.data(), n));
          }
          foes_picture();
          // A focused job's presses (K303, 4): each is a moment of its own, and a picture where a save is loaded.
          foes_moments_.presses(world_marks_.load(std::memory_order_acquire));
          // And what the tables' survey is asked to look up: the kinds of the characters near, and the line spoken.
          if (auto* tables = tables_.load(std::memory_order_acquire)) {
            auto* stores = stores_.load(std::memory_order_acquire);
            for (std::uint32_t i = 0; i < alone.near_one_n; ++i) {
              tables->want_param(alone.near_ones[i].param);
              if (stores != nullptr) stores->want_kind(alone.near_ones[i].param);
            }
            if (alone.talk.line) {
              tables->want_text(*alone.talk.line);
              tables->want_line(*alone.talk.line);
            }
            // Where the player stood at a press, for the sheets' search: at the first look after it that reads it.
            if (const std::uint32_t press = world_marks_.load(std::memory_order_acquire);
                press != place_press_ && alone.map_pos && alone.map_id.value_or(0) != 0 && alone.map_id != 0xFFFF'FFFFu) {
              place_press_ = press;
              tables->want_place(press, *alone.map_id, *alone.map_pos);
            }
            // And, for its names' search, the number of a name beside a bar that names a character near: a word the
            // look has already copied, and taken text out of.
            const std::int32_t beside = job_bar_name_.load(std::memory_order_acquire);
            const std::uint32_t to = job_bars_to_.load(std::memory_order_acquire);
            const std::uint32_t from = job_bars_from_.load(std::memory_order_relaxed);
            for (std::uint32_t i = 0; beside >= 0 && i < foes_look_->hit_n; ++i) {
              const auto& hit = foes_look_->hits[i];
              const std::uint32_t bit = 1u << beside;
              if (hit.behind >= 0 || hit.at < from || hit.at >= to || (hit.words_have & ~hit.words_out & bit) == 0) continue;
              tables->want_bar(hit.words[static_cast<std::size_t>(beside)], hit.param);
              if (stores != nullptr) stores->want_bar(static_cast<std::int32_t>(hit.words[static_cast<std::size_t>(beside)]), hit.param);
            }
          }
          {
            // The record's line number reads nothing, or all ones, while no line is spoken.
            const std::uint32_t line = alone.talk.line.value_or(0);
            job_signs_.look(world_marks_.load(std::memory_order_acquire), foes_ms, line != 0 && line != 0xFFFF'FFFFu,
                            foes_look_->bars != 0, foes_watch_.struck());
          }
          const std::uint32_t kind =
              foes_moments_.look(foes_watch_.happened(), foes_self_, scene, menus, foes_ms, *foes_local_);
          // What the look read goes first (K279): the launcher takes no picture while the menus' number has the
          // system page's bit, and deletes one it took since the look before. A layout that names no such bit
          // cannot say when the page is up: then every look says it is, and no picture is taken at all.
          block::probe_look(++foes_looks_told_,
                            menus.system_bit == 0 ? w::kLookSystem | w::kLookBlind
                                                  : foes_moments_.system_page() ? w::kLookSystem : 0);
          if (kind != w::kMomentNone) block::probe_moment(kind, foes_ms);
          share_foes(frame.qpc_now_us, false);
        }
        // The thirty-fourth round: Augur's own step over a snapshot of this frame, on this thread, before the
        // frame is published. It allocates, here and nowhere else: the present thread never runs it. Its time is
        // told beside the frame's.
        // The marks are read once for this frame, so that the events and the frame's own counts fall in the same
        // span; a mark that came since this step began is first seen here.
        const std::uint32_t frame_marks = world_marks_.load(std::memory_order_acquire);
        if (frame_marks != events_marks_seen_) {
          events_marks_seen_ = frame_marks;
          events_mark_ms_ = frame.qpc_now_us / 1000;
        }
        if (en::shell::TalkEvents* events = events_.load(std::memory_order_acquire)) {
          const std::uint64_t events_began = quiet_.now_us();
          events->frame(alone, frame.qpc_now_us / 1000, frame_marks, events_mark_ms_, world_local_.events);
          const std::uint64_t events_took = quiet_.now_us() - events_began;
          world_local_.events.augur_us += events_took;
          world_local_.events.augur_most_us = std::max(world_local_.events.augur_most_us, events_took);
        }
        world_frame(alone, frame_marks);
        // The talk's words by EldenNet's own reader (a job's talk_words), once a press has said that the world stands.
        if (auto* words = words_.load(std::memory_order_acquire); words != nullptr && foes && frame_marks != 0) {
          words->look(gt, *backend, alone.talk.line.value_or(0));
        }
#if EN_TRIAL
        if (Trials* trials = trials_.load(std::memory_order_acquire); trials != nullptr && foes) {
          trials->look(gt, *backend, alone,
                       {frame_marks, static_cast<std::uint32_t>(frame.qpc_now_us / 1000 - events_mark_ms_),
                        foes_moments_.system_page(), quiet_.now_us()});
        }
#endif
      }
#if EN_TRIAL
      // How long each line of a talk stands: a look at each step, not only with the world's five a second.
      if (Trials* trials = trials_.load(std::memory_order_acquire); trials != nullptr) {
        trials->hear(gt, *backend, world_marks_.load(std::memory_order_acquire), quiet_.now_us());
      }
#endif
      // A job's fields through the build's table, twenty times a second, beside the frames.
      if (auto* watch = layout_watch_.load(std::memory_order_acquire); watch != nullptr && watch->due(frame.qpc_now_us)) {
        const std::span<en::gal::LayoutValue> values(layout_values_.data(), watch->asks().size());
        const std::uint64_t look_began = quiet_.now_us();
        backend->layout_look(gt, watch->asks(), std::span(layout_near_.data(), layout_near_n_), values);
        watch->look(frame.qpc_now_us, values, quiet_.now_us() - look_began);
      }
      // And a tables job's names through EldenNet's own reader, once it has proved the two stores (package 52).
      if (auto* stores = stores_.load(std::memory_order_acquire); stores != nullptr && stores->due(frame.qpc_now_us)) {
        store_proofs_ = backend->stores_proof(gt, store_proofs_);
        stores->ticked(frame.qpc_now_us, store_proofs_);
        if (const auto ask = stores->next()) {
          stores->answer(ask->row, ask->item ? backend->item_name(gt, static_cast<en::proto::ItemKind>(ask->kind),
                                                                  static_cast<std::uint32_t>(ask->number))
                                   : ask->bar ? backend->number_name(gt, ask->number)
                                              : backend->kind_name(gt, ask->kind));
        }
      }
      // And where the player stands, by the same reader (K439, K478): at each press, and twice a second.
      if (auto* stores = stores_.load(std::memory_order_acquire); stores != nullptr) {
        const std::uint32_t presses = world_marks_.load(std::memory_order_acquire);
        if (stores->place_due(frame.qpc_now_us, presses)) stores->place(frame.qpc_now_us, presses, backend->place_look(gt));
        // A job of items (package 56): the gear twice a second and at each press, and the sheet's list of goods at each
        // press and every five seconds. Every number met is looked up by the reader (above) and by the walker.
        if (const auto* items = job_items_.load(std::memory_order_acquire);
            items != nullptr && (frame.qpc_now_us >= items_due_us_ || presses != items_presses_)) {
          const bool pressed = presses != items_presses_;
          items_presses_ = presses;
          items_due_us_ = frame.qpc_now_us + 500'000;
          const en::gal::GearSeen gear = backend->gear_look(gt);
          stores->gear(presses, gear);
          if (items->list.len != 0 && gear.sheet != 0 && (pressed || frame.qpc_now_us >= goods_due_us_)) {
            goods_due_us_ = frame.qpc_now_us + 5'000'000;
            if (backend->goods_look(gt, gear.sheet, items->list, goods_seen_) && stores->goods(presses, goods_seen_)) {
              job_signs_.look(presses, (frame.qpc_now_us - foes_zero_us_) / 1000, false, false, false, true);
            }
          }
          if (auto* tables = tables_.load(std::memory_order_acquire)) {
            for (std::size_t i = 0; i < gear.n; ++i) {
              const auto& one = gear.ones[i];
              tables->want_item(one.kind, en::proto::item_name_id(one.kind, one.number));
            }
            for (const en::gal::GoodsSeen& one : goods_seen_) {
              if (one.bits == en::gal::GoodsList::kKindGoods) tables->want_item(en::proto::ItemKind::Goods, one.number);
            }
          }
        }
      }
    }
    // This step's time at work, by our own clock, added to the thread's sum.
    busy_us_ += quiet_.now_us() - step_began;
    busy_ms_.store(busy_us_ / 1000, std::memory_order_relaxed);
    steps_.fetch_add(1, std::memory_order_release);
  }

  // Steps T2 has finished: a search T1 took back two steps ago is no longer in T2's hands.
  [[nodiscard]] std::uint64_t steps() const noexcept { return steps_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint64_t search_steps() const noexcept { return search_steps_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t search_cut() const noexcept { return search_cut_.load(std::memory_order_relaxed); }

  void set_slots(en::gal::probe::SlotSearch* search) noexcept { slots_.store(search, std::memory_order_release); }
  void set_members(lodestar::MemberSearch* search) noexcept { members_.store(search, std::memory_order_release); }
  void set_rising(en::gal::probe::RisingSearch* search) noexcept { rising_.store(search, std::memory_order_release); }
  void set_watch(lodestar::Watch* watch) noexcept { watch_.store(watch, std::memory_order_release); }
  void set_sweep(lodestar::Sweep* sweep) noexcept { sweep_.store(sweep, std::memory_order_release); }
  void set_tree(lodestar::TreeRead* tree) noexcept { tree_.store(tree, std::memory_order_release); }
  void set_state(lodestar::StateSearch* state) noexcept { state_.store(state, std::memory_order_release); }
  void set_chars(lodestar::CharSearch* chars) noexcept { chars_.store(chars, std::memory_order_release); }
  void set_pair(lodestar::PairSearch* pair) noexcept { pair_.store(pair, std::memory_order_release); }
  void set_parts(lodestar::PartsWatch* parts) noexcept { parts_.store(parts, std::memory_order_release); }
  void set_survey(lodestar::CharSurvey* survey) noexcept { survey_.store(survey, std::memory_order_release); }
  void set_sheet(lodestar::SheetScan* sheet) noexcept { sheet_.store(sheet, std::memory_order_release); }
  void set_phase(lodestar::PhaseScan* phase) noexcept { phase_.store(phase, std::memory_order_release); }
  void set_fields(lodestar::FieldWatch* fields) noexcept { fields_.store(fields, std::memory_order_release); }
  void set_camera(lodestar::CameraSeek* camera) noexcept { camera_.store(camera, std::memory_order_release); }
  void set_handles(lodestar::HandleSeek* handles) noexcept { handles_.store(handles, std::memory_order_release); }
  void set_camera_watch(lodestar::CameraWatch* watch) noexcept { camera_watch_.store(watch, std::memory_order_release); }
  void set_players(lodestar::SetSeek* players) noexcept { players_.store(players, std::memory_order_release); }
  void set_lists(lodestar::ListsSeek* lists) noexcept { lists_.store(lists, std::memory_order_release); }
  void set_talk(lodestar::TalkSeek* talk) noexcept { talk_.store(talk, std::memory_order_release); }
  void set_follow(lodestar::FollowSeek* follow) noexcept { follow_.store(follow, std::memory_order_release); }
  void set_tape(lodestar::TapeSeek* tape) noexcept { tape_.store(tape, std::memory_order_release); }
  void set_tables(lodestar::TablesSeek* tables) noexcept { tables_.store(tables, std::memory_order_release); }
  void set_small(lodestar::SmallWatch* small) noexcept { small_.store(small, std::memory_order_release); }
  void set_points(lodestar::PointsSeek* points) noexcept { points_.store(points, std::memory_order_release); }
  // The shops' rows for a search that asks for them, by EldenNet's own reader: some of them a look, until it has them all.
  void shops_rows(const en::proto::GameThread& gt, lodestar::TurnSeek& turns) {
    auto* const backend = backend_.load(std::memory_order_acquire);
    if (backend == nullptr || !backend_bound_) return;
    const en::gal::PhaseA read = backend->shops_alone(gt, shop_rows_);
    if (read == en::gal::PhaseA::Running) return;
    std::vector<lodestar::TurnSeek::Row> rows;
    if (read == en::gal::PhaseA::Passed) {
      rows.reserve(shop_rows_.size());
      for (const auto& one : shop_rows_) rows.push_back({one.row, one.thing});
    }
    std::vector<en::gal::ErBackend::ShopRow>().swap(shop_rows_);
    turns.rows(std::move(rows));
  }
  // What the player carries, for a search that asks for it, by EldenNet's own reader: whole, once a second.
  void own_things(const en::proto::GameThread& gt, lodestar::TurnSeek& turns) {
    auto* const backend = backend_.load(std::memory_order_acquire);
    if (backend == nullptr || !backend_bound_) return;
    const bool read = backend->bag_look(gt, bag_);
    turns.carried(read ? &bag_ : nullptr, quiet_.now_us());
  }
  void set_turns(lodestar::TurnSeek* turns) noexcept { turns_.store(turns, std::memory_order_release); }
  void set_words(lodestar::WordsProof* words) noexcept { words_.store(words, std::memory_order_release); }
#if EN_TRIAL
  void set_trials(Trials* trials) noexcept { trials_.store(trials, std::memory_order_release); }
#endif
  void set_layout_watch(lodestar::LayoutWatch* watch) noexcept { layout_watch_.store(watch, std::memory_order_release); }
  // The npc rows that the job's look goes after; the list lives for the process, and the layout watch is set after it.
  void set_bodies_of(const std::vector<std::uint32_t>& rows) noexcept { bodies_of_.store(&rows, std::memory_order_release); }
  // The summoned spirits through the layout and the subtitles' two states so far, for T1 (copies, under the lock
  // T2 only ever tries): kinds never seen are left out.
  [[nodiscard]] lodestar::SummonsFound summons_read() const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    lodestar::SummonsFound out = summons_shared_;
    for (auto* kinds : {&out.groups, &out.counts, &out.head_kinds, &out.slot_kinds}) {
      std::erase_if(*kinds, [](const lodestar::KindTold& k) { return k.sightings == 0; });
    }
    return out;
  }
  [[nodiscard]] std::array<std::vector<lodestar::KindTold>, 2> subtitles_read() const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    std::array<std::vector<lodestar::KindTold>, 2> out = {subtitle_shared_[0], subtitle_shared_[1]};
    for (auto& kinds : out) std::erase_if(kinds, [](const lodestar::KindTold& k) { return k.sightings == 0; });
    return out;
  }
  // The ride state's values so far, for T1 (a copy, under the lock T2 only ever tries).
  [[nodiscard]] std::vector<lodestar::KindTold> rides_read() const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    return rides_shared_;
  }
  // The near characters' types so far, for T1 (a copy, under the lock T2 only ever tries).
  [[nodiscard]] std::vector<lodestar::KindTold> kinds_read() const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    return kinds_shared_;
  }
  // The time this thread has spent at work in its steps so far, in milliseconds, by our own clock (each step from
  // its begin to its end): for the engine's count of what the reader costs (S10.3.a). No thread time is asked of
  // Windows: that would be one import more.
  [[nodiscard]] std::uint64_t busy_ms() const noexcept { return busy_ms_.load(std::memory_order_relaxed); }
  // EldenNet's own reader: built by T1 over this thread's careful reads, stepped here. A list of flags is handed
  // over by its address; T1 keeps every list it ever handed over.
  struct FlagList {
    std::uint32_t version = 0;
    std::shared_ptr<const std::vector<std::uint32_t>> ids;
  };
  struct FlagsRead {
    std::uint64_t calls = 0;
    std::uint64_t reads = 0;
    int known = -1;             // the known flag at the last call: 1 set, 0 not set, -1 not read
    std::uint32_t version = 0;  // the list the states belong to
    std::array<std::uint8_t, kFlagStates> states{};  // bit 0: valid; bit 1: set
  };
  // The tester's next mark, from T1: the world reader's frames are counted by the marks so far.
  void world_mark() noexcept { world_marks_.fetch_add(1, std::memory_order_release); }
  // Whether the world reader's frames also read the list's characters' other fields (the survey's plan).
  void set_world_fields(bool on) noexcept { world_fields_.store(on, std::memory_order_release); }
  void set_world_close(bool on) noexcept { world_close_.store(on, std::memory_order_release); }
  // The world's frame ten times a second (the thirty-third round on), so that a short line of a talk is not
  // missed between two frames.
  void set_world_fast(bool on) noexcept { world_fast_.store(on, std::memory_order_release); }
  // The summoned spirits' list through the layout: read only in the plan that asks for it.
  void set_world_summons(bool on, bool joined = false) noexcept {
    world_summons_.store(on, std::memory_order_release);
    world_summons_near_.store(joined, std::memory_order_release);
  }
  // The leads for the menus by family, through the layout: read only in the plan that asks for them.
  void set_world_menu_leads(bool on) noexcept { world_menu_leads_.store(on, std::memory_order_release); }
  // How many of the near list's elements the backend walks (the narrow tape's plan asks for all it may).
  void set_world_walk(std::uint32_t entries) noexcept { world_walk_.store(entries, std::memory_order_release); }
  // The thirty-sixth round's (the foes watch): before the thread runs. The tally and the look live for the
  // process; the look is the backend's (foes_look), over the frame's near characters, five times a second.
  void set_foes() {
    foes_local_ = std::make_unique<en::gal::WorldFoes>();
    foes_shared_ = std::make_unique<en::gal::WorldFoes>();
    foes_look_ = std::make_unique<en::gal::FoesLook>();
    foes_on_.store(true, std::memory_order_release);
  }
  // A job file's round: how long each step's questions stay open, before the thread runs.
  void set_job(const std::array<std::uint32_t, en::shell::kJobSpans>& late_ms) noexcept { job_signs_.late(late_ms); }
  [[nodiscard]] const en::shell::JobSigns& job_signs() const noexcept { return job_signs_; }
  // Where the HUD's object holds a foe's bars, by the layout: a place that names a character there is a bar.
  // `name_after`: the bytes from a bar's handle to the number of its name; the look keeps the words from 0x40 bytes
  // before a handle to 0x40 after it.
  void set_job_bars(std::uint32_t from, std::uint32_t to, std::optional<std::int64_t> name_after) noexcept {
    if (name_after && *name_after >= -0x40 && *name_after < 0x40 && *name_after % 4 == 0) {
      job_bar_name_.store(static_cast<std::int32_t>((*name_after + 0x40) / 4), std::memory_order_relaxed);
    }
    job_bars_from_.store(from, std::memory_order_relaxed);
    job_bars_to_.store(to, std::memory_order_release);
  }
  // The open kinds' bit for a talk's subtitle, by the layout's own table: a change of it alone is no moment.
  void set_foes_subtitle_bit(std::uint32_t bit) noexcept { foes_subtitle_bit_.store(bit, std::memory_order_relaxed); }
  void set_foes_system_bit(std::uint32_t bit) noexcept { foes_system_bit_.store(bit, std::memory_order_relaxed); }
  // The foes watch's tally so far, for T1 (a copy, under the lock T2 only ever tries, but for its last step).
  void foes_read(en::gal::WorldFoes& out) const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    if (foes_shared_) out = *foes_shared_;
  }
  // The thirty-fourth round's: the round's own Augur, which lives for the process and is stepped by this body's
  // thread alone. (The offer to talk is the backend's own reading since: Item::SpeechA and Item::SpeechB.)
  void set_events(en::shell::TalkEvents* events) noexcept { events_.store(events, std::memory_order_release); }
  // The thirty-first round's. `keep_across` before the thread runs, or from T2 itself: the copier is T2's alone.
  static constexpr std::uint64_t kTapeWarm = 300;  // looks: ten seconds at the narrow tape's pace
  void keep_across(std::uint64_t across_us) noexcept { quiet_.asks().keep_across(across_us); }
  void park() noexcept { parked_.store(true, std::memory_order_release); }
  [[nodiscard]] bool parked_seen() const noexcept { return parked_seen_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint64_t tape_news() const noexcept { return tape_news_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t tape_news_looks() const noexcept {
    return tape_news_looks_.load(std::memory_order_relaxed);
  }
  [[nodiscard]] std::uint64_t tape_warm_looks() const noexcept {
    return tape_warm_looks_.load(std::memory_order_relaxed);
  }
  // Whether the scans with a step to themselves leave every other step to the searches that share one.
  void set_fair(bool on) noexcept { fair_.store(on, std::memory_order_release); }
  // What the world reader's frames gave so far, for T1 (a copy, under the lock T2 only ever tries).
  [[nodiscard]] lodestar::WorldRead world_read() const {
    const std::lock_guard<std::mutex> lock(world_mutex_);
    return world_shared_;
  }
  [[nodiscard]] en::gal::SysLayer& careful_sys() noexcept { return quiet_; }
  void set_stores(lodestar::StoresWatch* stores) noexcept { stores_.store(stores, std::memory_order_release); }
  void set_items(const en::gal::job::JobFile::Items* items) noexcept { job_items_.store(items, std::memory_order_release); }
  // For the sheets' search of a tables job, on this thread: the states of a group of event flags (ErBackend::flag_group).
  int flag_group(const en::proto::GameThread& gt, std::uint32_t group, std::span<std::byte, 125> states) {
    auto* backend = backend_.load(std::memory_order_acquire);
    return backend != nullptr ? backend->flag_group(gt, group, states) : -1;
  }
  void set_backend(en::gal::ErBackend* backend) noexcept { backend_.store(backend, std::memory_order_release); }
  void set_flag_list(const FlagList* list) noexcept { flag_list_.store(list, std::memory_order_release); }
  [[nodiscard]] FlagsRead flags_read() const noexcept {
    FlagsRead out;
    out.calls = backend_calls_.load(std::memory_order_relaxed);
    out.reads = backend_reads_.load(std::memory_order_relaxed);
    out.known = backend_known_.load(std::memory_order_relaxed);
    out.version = flag_version_.load(std::memory_order_acquire);
    for (std::size_t i = 0; i < kFlagStates; ++i) out.states[i] = flag_state_[i].load(std::memory_order_relaxed);
    return out;
  }
  [[nodiscard]] const en::gal::GuardedReader& reader() const noexcept { return reader_; }
  [[nodiscard]] const AskFirstCopier& asks() const noexcept { return quiet_.asks(); }

 private:
  lodestar::Trial& trial_;
  QuietSys quiet_;
  en::gal::GuardedReader reader_;  // the searches', over QuietSys; the trial has its own, over the game's
  std::atomic<en::gal::probe::SlotSearch*> slots_{nullptr};
  std::atomic<lodestar::MemberSearch*> members_{nullptr};
  std::atomic<en::gal::probe::RisingSearch*> rising_{nullptr};
  std::atomic<lodestar::Watch*> watch_{nullptr};
  std::atomic<lodestar::Sweep*> sweep_{nullptr};
  std::atomic<lodestar::TreeRead*> tree_{nullptr};
  std::atomic<lodestar::StateSearch*> state_{nullptr};
  std::atomic<lodestar::CharSearch*> chars_{nullptr};
  std::atomic<lodestar::PairSearch*> pair_{nullptr};
  std::atomic<lodestar::PartsWatch*> parts_{nullptr};
  std::atomic<lodestar::CharSurvey*> survey_{nullptr};
  std::atomic<lodestar::SheetScan*> sheet_{nullptr};
  std::atomic<lodestar::PhaseScan*> phase_{nullptr};
  std::atomic<lodestar::FieldWatch*> fields_{nullptr};
  std::atomic<lodestar::CameraSeek*> camera_{nullptr};
  std::atomic<lodestar::HandleSeek*> handles_{nullptr};
  std::atomic<lodestar::CameraWatch*> camera_watch_{nullptr};
  std::atomic<lodestar::SetSeek*> players_{nullptr};
  std::atomic<lodestar::ListsSeek*> lists_{nullptr};
  std::atomic<lodestar::TalkSeek*> talk_{nullptr};
  std::atomic<lodestar::FollowSeek*> follow_{nullptr};
  std::atomic<lodestar::TapeSeek*> tape_{nullptr};
  std::atomic<lodestar::TablesSeek*> tables_{nullptr};
  std::atomic<lodestar::SmallWatch*> small_{nullptr};
  std::atomic<lodestar::PointsSeek*> points_{nullptr};
  std::atomic<lodestar::TurnSeek*> turns_{nullptr};
  std::vector<en::gal::ErBackend::ShopRow> shop_rows_;  // as far as they are read, for a search that wants them
  en::gal::BagSeen bag_;                                // likewise what the player carries, as it was read last
  std::atomic<lodestar::WordsProof*> words_{nullptr};
#if EN_TRIAL
  std::atomic<Trials*> trials_{nullptr};
#endif
  std::atomic<lodestar::LayoutWatch*> layout_watch_{nullptr};
  std::array<en::gal::LayoutValue, lodestar::LayoutWatch::kMaxFields> layout_values_{};
  std::array<en::gal::LayoutNear, en::gal::ErBackend::WorldAlone::kNearOnes> layout_near_{};  // the last frame's
  std::array<en::gal::LayoutFelled, en::gal::ErBackend::WorldAlone::kNearOnes> layout_felled_{};
  std::array<en::gal::LayoutNearLead, en::gal::ErBackend::WorldAlone::kNearOnes> layout_leads_{};
  en::gal::BodiesSeen bodies_seen_;
  std::atomic<const std::vector<std::uint32_t>*> bodies_of_{nullptr};  // the npc rows that the job names, for good
  bool bodies_sought_ = false;  // the backend has them
  std::size_t layout_near_n_ = 0;
  std::atomic<std::uint64_t> busy_ms_{0};
  std::uint64_t busy_us_ = 0;
  std::atomic<en::gal::ErBackend*> backend_{nullptr};
  std::atomic<lodestar::StoresWatch*> stores_{nullptr};  // a tables job's: the names EldenNet's own reader looks up
  std::atomic<const en::gal::job::JobFile::Items*> job_items_{nullptr};  // and an items job's tables and list (package 56)
  std::uint64_t items_due_us_ = 0, goods_due_us_ = 0;
  std::uint32_t items_presses_ = 0;
  std::vector<en::gal::GoodsSeen> goods_seen_;
  en::gal::StoreProofs store_proofs_{{en::gal::StoreProofs::kLater, 0, 0}, {en::gal::StoreProofs::kLater, 0, 0}};
  std::atomic<const FlagList*> flag_list_{nullptr};
  en::proto::WorldSnapshot snapshot_;  // the backend's, of which only the flags are filled
  bool backend_bound_ = false;
  std::uint64_t backend_at_us_ = 0;

  // Whether the job names this npc row ([seek] bodies_of).
  [[nodiscard]] bool named(std::uint32_t row) const noexcept {
    const auto* rows = bodies_of_.load(std::memory_order_acquire);
    return rows != nullptr && std::find(rows->begin(), rows->end(), row) != rows->end();
  }

  // One frame of the world reader, counted by the marks so far. Nothing is allocated here: the lists were sized
  // when the body was made. The position stays on this thread: only whether it moved is kept.
  void world_frame(const en::gal::ErBackend::WorldAlone& a, std::uint32_t marks) {
    lodestar::WorldRead& w = world_local_;
    const std::size_t span = std::min<std::size_t>(marks, lodestar::WorldRead::kSpans - 1);
    w.lacks = a.lacks;
    ++w.calls;
    ++w.calls_by[span];
    w.player_by[span] += a.player ? 1 : 0;
    w.hp_zero_by[span] += a.hp && a.hp->cur == 0 ? 1 : 0;
    // The clock and the play time against the frame's before: whether the minute stepped on, and the time rose.
    if (a.clock) {
      ++w.clock_frames;
      if (world_clock_prev_) {
        const unsigned before = world_clock_prev_->h * 60u + world_clock_prev_->m;
        const unsigned now = a.clock->h * 60u + a.clock->m;
        ++(now == before ? w.clock_same : now == (before + 1) % 1440 ? w.clock_steps : w.clock_jumps);
      }
    }
    world_clock_prev_ = a.clock;
    if (a.play_time) {
      ++w.play_frames;
      if (world_play_prev_) {
        w.play_rose += *a.play_time > *world_play_prev_ ? 1 : 0;
        w.play_fell += *a.play_time < *world_play_prev_ ? 1 : 0;
      }
    }
    world_play_prev_ = a.play_time;
    // The sheet through the layout: the level and the name's length stay on this thread; only that they were
    // there, and whether they changed, is counted.
    if (a.sheet) {
      ++w.sheet_frames;
      if (a.level) {
        ++w.level_frames;
        if (world_level_prev_ && *world_level_prev_ != *a.level) {
          ++w.level_changes;
          ++w.level_changes_by[span];
        }
        world_level_prev_ = a.level;
      }
      if (a.name_units) {
        // The talk's search passes over text as long as the name: no place's lengths are to tell it.
        if (auto* talk = talk_.load(std::memory_order_acquire)) talk->pass_over(*a.name_units);
        ++w.name_frames;
        if (world_name_prev_ && *world_name_prev_ != *a.name_units) ++w.name_changes;
        w.name_letters = *a.name_units;
        world_name_prev_ = a.name_units;
      }
    }
    // The focus and the stamina through the layout: the values stay on this thread.
    if (a.fp) {
      ++w.fp_frames;
      w.fp_over += a.fp->max == 0 || a.fp->cur > a.fp->max ? 1 : 0;
      if (world_fp_prev_ && *world_fp_prev_ != a.fp->cur) ++w.fp_changes_by[span];
      w.fp_low_by[span] += a.fp->cur < a.fp->max ? 1 : 0;
      world_fp_prev_ = a.fp->cur;
      if (world_fp_most_prev_ && *world_fp_most_prev_ != a.fp->max) ++w.fp_most_changes_by[span];
      world_fp_most_prev_ = a.fp->max;
    }
    if (a.stamina) {
      ++w.stamina_frames;
      w.stamina_over += a.stamina->max == 0 || a.stamina->cur > a.stamina->max ? 1 : 0;
      if (world_stamina_prev_ && *world_stamina_prev_ != a.stamina->cur) ++w.stamina_changes_by[span];
      w.stamina_low_by[span] += a.stamina->cur < a.stamina->max ? 1 : 0;
      world_stamina_prev_ = a.stamina->cur;
      if (world_stamina_most_prev_ && *world_stamina_most_prev_ != a.stamina->max) ++w.stamina_most_changes_by[span];
      world_stamina_most_prev_ = a.stamina->max;
    }
    // The count of deaths against the health's own falls to nothing.
    if (a.deaths) {
      ++w.deaths_frames;
      if (world_deaths_prev_ && *a.deaths != *world_deaths_prev_) {
        ++(*a.deaths == *world_deaths_prev_ + 1 ? w.deaths_rose : w.deaths_other);
      }
      world_deaths_prev_ = a.deaths;
    }
    if (a.hp) {
      if (a.hp->cur == 0 && world_hp_prev_ && *world_hp_prev_ != 0) ++w.hp_falls;
      world_hp_prev_ = a.hp->cur;
      if (world_hp_most_prev_ && *world_hp_most_prev_ != a.hp->max) ++w.hp_most_changes_by[span];
      world_hp_most_prev_ = a.hp->max;
    }
    // The main player's lock through the layout: whether it reads a handle, and in the frames that read the near
    // characters' fields whether that handle is one of theirs.
    if (a.lock_read) {
      ++w.lock_frames;
      w.lock_set_by[span] += a.lock_set ? 1 : 0;
      if (a.fields && a.lock_set) {
        ++w.lock_fields_by[span];
        w.lock_near_by[span] += a.lock_near ? 1 : 0;
      }
    }
    // Which kinds of menus are up, through the layout (the twenty-fifth round).
    if (a.open_kinds) {
      ++w.open_frames;
      w.open_set_by[span] += *a.open_kinds != 0 ? 1 : 0;
    }
    // The subtitles' two states through the layout (the twenty-eighth round): states of the game's own, by value.
    if (a.subtitle_talk) subtitle_[0].note(*a.subtitle_talk, span);
    if (a.subtitle_event) subtitle_[1].note(*a.subtitle_event, span);
    // The summoned spirits through the layout (the twenty-eighth round): counts by span. Where each one stands
    // is compared with the main player's place here and goes no further.
    if (a.summons) {
      const en::gal::ErBackend::WorldAlone::SummonsRead& s = *a.summons;
      lodestar::SummonsFound& f = summons_local_;
      ++f.frames;
      ++f.frames_by[span];
      f.list_by[span] += s.list ? 1 : 0;
      f.not_chr_by[span] += s.not_chr != 0 ? 1 : 0;
      f.refused_by[span] += s.failed ? 1 : 0;
      if (s.groups) summon_kinds_[0].note(*s.groups, span);
      if (s.count) summon_kinds_[1].note(*s.count, span);
      std::uint32_t in_slots = 0;
      bool head = false;
      for (std::uint32_t i = 0; i < s.n; ++i) {
        const en::gal::ErBackend::WorldAlone::SummonOne& one = s.ones[i];
        head = head || one.head;
        in_slots += one.head ? 0 : 1;
        if (one.has_type) summon_kinds_[one.head ? 2 : 3].note(one.type, span);
        if (!one.pos || !a.pos) continue;
        const float dx = (*one.pos)[0] - (*a.pos)[0], dy = (*one.pos)[1] - (*a.pos)[1], dz = (*one.pos)[2] - (*a.pos)[2];
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (one.head) {
          ++(d2 <= 900.0f ? f.head_near_by : f.head_far_by)[span];
        } else {
          ++(d2 <= 900.0f ? f.near_by : f.far_by)[span];
        }
      }
      f.head_by[span] += head ? 1 : 0;
      f.slots_by[span] += in_slots != 0 ? 1 : 0;
      f.most_by[span] = std::max(f.most_by[span], in_slots);
      // The same reading for the tape (the twenty-ninth round), with the listed characters' handles: the second,
      // plain reading is the tape's own copy of the manager's bytes, compared with this one afterwards.
      if (auto* tape = tape_.load(std::memory_order_acquire)) {
        lodestar::TapeSeek::Summons now;
        now.list = s.list;
        now.head = head;
        now.groups = s.groups.value_or(0);
        now.count = s.count.value_or(0);
        for (std::uint32_t i = 0; i < s.n && now.listed < now.handles.size(); ++i) {
          if (!s.ones[i].head) now.handles[now.listed++] = s.ones[i].handle;
        }
        tape->summons(now);
      }
    }
    // The game's talk record as the backend read it through the layout (the thirty-third round): each pair of line
    // number and speaker has a row, in the order the pairs first came, and the speaker's own numbers come from
    // the near list where it holds that handle.
    if (a.talk.asked) {
      ++w.talk_asked;
      w.talk_failed += a.talk.failed ? 1 : 0;
      if (a.talk.way && a.talk.speaker && a.talk.line) {
        ++w.talk_way;
        ++w.talk_way_by[span];
        std::uint32_t at = 0xFFFF'FFFFu;
        for (std::uint32_t i = 0; i < w.lines.size() && at == 0xFFFF'FFFFu; ++i) {
          lodestar::WorldLine& l = w.lines[i];
          if (l.looks == 0) {
            l.line = *a.talk.line;
            l.speaker = *a.talk.speaker;
            l.first_span = static_cast<std::uint32_t>(span);
            l.last_same = true;
          }
          if (l.line == *a.talk.line && l.speaker == *a.talk.speaker) at = i;
        }
        if (at == 0xFFFF'FFFFu) {
          ++w.talk_more;
        } else {
          lodestar::WorldLine& l = w.lines[at];
          ++l.looks;
          l.last_span = static_cast<std::uint32_t>(span);
          l.came += at != world_line_at_ ? 1 : 0;
          if (!a.talk.last_speaker || *a.talk.last_speaker != l.speaker) l.last_same = false;
          for (std::uint32_t i = 0; i < a.near_one_n; ++i) {
            const auto& one = a.near_ones[i];
            if (one.handle != l.speaker) continue;
            if (one.entity != 0) l.entity = one.entity;
            if (one.param != 0) l.param = one.param;
          }
        }
        world_line_at_ = at;
      }
    }
    // The near characters' types, in a frame that read their fields: each value's sightings by span; and the ones
    // whose type is not the commonest so far handed to the search for where the game lists them.
    if (a.fields) {
      // The near characters' ids and addresses for the follow's comparison (the twenty-eighth round), likewise.
      if (auto* follow = follow_.load(std::memory_order_acquire)) {
        std::array<lodestar::FollowSeek::Near, lodestar::FollowSeek::kMaxNear> nears{};
        std::size_t near_n = 0;
        for (std::uint32_t i = 0; i < a.near_one_n && near_n < nears.size(); ++i) {
          nears[near_n++] = {a.near_ones[i].handle, a.near_ones[i].at, a.near_ones[i].entity, a.near_ones[i].param};
        }
        follow->nearby(std::span<const lodestar::FollowSeek::Near>(nears.data(), near_n));
      }
      if (auto* tape = tape_.load(std::memory_order_acquire)) {
        std::array<lodestar::TapeSeek::Near, lodestar::TapeSeek::kMaxNear> nears{};
        std::size_t near_n = 0;
        for (std::uint32_t i = 0; i < a.near_one_n && near_n < nears.size(); ++i) {
          const auto& one = a.near_ones[i];
          nears[near_n++] = {one.handle, one.at, one.entity, one.param, one.distance,
                             static_cast<std::uint8_t>((one.on_screen ? 1u : 0u) | (one.dead ? 2u : 0u) |
                                                       (one.summoned ? 4u : 0u) | (named(one.param) ? 16u : 0u))};
        }
        // And those that the job's look found and the near list leaves out (round 71: an invader).
        for (std::size_t i = 0; i < bodies_seen_.n && near_n < nears.size(); ++i) {
          const en::gal::BodySeen& one = bodies_seen_.ones[i];
          const bool after = one.how == en::gal::BodySeen::kSought || one.how == en::gal::BodySeen::kLocked;
          const auto told = nears.begin() + static_cast<std::ptrdiff_t>(near_n);
          if (!after || one.near_too || one.at == 0 ||
              std::any_of(nears.begin(), told, [&](const auto& o) { return o.handle == one.handle; })) {
            continue;
          }
          nears[near_n++] = {one.handle, one.at, one.entity, one.kind, one.distance,
                             static_cast<std::uint8_t>(8u | (one.dead ? 2u : 0u) |
                                                       (named(one.kind) || one.how == en::gal::BodySeen::kLocked ? 16u : 0u))};
        }
        tape->nearby(std::span<const lodestar::TapeSeek::Near>(nears.data(), near_n));
      }
      if (auto* points = points_.load(std::memory_order_acquire)) {
        std::array<lodestar::PointsSeek::Near, lodestar::PointsSeek::kMaxNear> nears{};
        std::size_t near_n = 0;
        for (std::uint32_t i = 0; i < a.near_one_n && near_n < nears.size(); ++i) {
          const auto& one = a.near_ones[i];
          nears[near_n++] = {one.handle, one.at, one.entity, one.param, one.distance, one.dead && !one.lives};
        }
        points->nearby(std::span<const lodestar::PointsSeek::Near>(nears.data(), near_n));
      }
      // The characters within three metres, one by one (the thirty-second round; Engine's K119, B): the first
      // four different ones of the span, each by its handle, with counts of the frames it stood there.
      if (world_close_.load(std::memory_order_acquire)) {
        for (std::uint32_t i = 0; i < a.near_one_n; ++i) {
          const auto& one = a.near_ones[i];
          // A distance below zero is the game's own for the character at hand (the one it offers a talk or
          // another act with; the thirtieth round): it counts as within, and is counted apart.
          const bool at_hand = one.distance < 0.0f;
          if (one.handle == 0 || (!at_hand && one.distance > 3.0f)) continue;
          lodestar::WorldClose* row = nullptr;
          for (std::size_t c = 0; c < lodestar::WorldRead::kClose && row == nullptr; ++c) {
            lodestar::WorldClose& at = w.close_by[span * lodestar::WorldRead::kClose + c];
            if (at.handle == 0) {
              at.handle = one.handle;
              at.nearest_cm = 0xFFFF'FFFFu;
            }
            if (at.handle == one.handle) row = &at;
          }
          if (row == nullptr && at_hand) {
            // The character at hand always has a row: where all four are taken, it takes the one of the
            // character seen least that was never at hand itself, and that one's sightings count as without a row.
            for (std::size_t c = 0; c < lodestar::WorldRead::kClose; ++c) {
              lodestar::WorldClose& at = w.close_by[span * lodestar::WorldRead::kClose + c];
              if (at.at_hand == 0 && (row == nullptr || at.looks < row->looks)) row = &at;
            }
            if (row != nullptr) {
              w.close_more_by[span] += row->looks;
              *row = lodestar::WorldClose{};
              row->handle = one.handle;
              row->nearest_cm = 0xFFFF'FFFFu;
            }
          }
          if (row == nullptr) {
            ++w.close_more_by[span];
            continue;
          }
          if (one.entity != 0) row->entity = one.entity;
          if (one.param != 0) row->param = one.param;
          ++row->looks;
          row->dead += one.dead ? 1 : 0;
          row->on_screen += one.on_screen ? 1 : 0;
          row->at_hand += at_hand ? 1 : 0;
          if (!at_hand) {
            row->nearest_cm = std::min(row->nearest_cm, static_cast<std::uint32_t>(one.distance * 100.0f));
          }
        }
      }
      // The near characters' ids for the talk's comparison (the twenty-seventh round): they stay in the round.
      if (auto* talk = talk_.load(std::memory_order_acquire)) {
        std::array<lodestar::TalkSeek::Near, lodestar::TalkSeek::kMaxNear> nears{};
        std::size_t near_n = 0;
        for (std::uint32_t i = 0; i < a.near_one_n && near_n < nears.size(); ++i) {
          nears[near_n++] = {a.near_ones[i].handle, a.near_ones[i].entity, a.near_ones[i].param};
        }
        talk->nearby(std::span<const lodestar::TalkSeek::Near>(nears.data(), near_n), quiet_.now_us());
      }
      for (std::uint32_t i = 0; i < a.near_one_n; ++i) {
        if (!a.near_ones[i].has_type) continue;
        std::size_t at = 0;
        while (at < kind_n_ && kinds_[at].value != a.near_ones[i].type) ++at;
        if (at == kind_n_) {
          if (kind_n_ == kinds_.size()) continue;
          kinds_[kind_n_++].value = a.near_ones[i].type;
        }
        ++kinds_[at].sightings;
        ++kinds_[at].by[span];
      }
      std::size_t commonest = 0;
      for (std::size_t i = 1; i < kind_n_; ++i) {
        if (kinds_[i].sightings > kinds_[commonest].sightings) commonest = i;
      }
      std::array<lodestar::HandleSeek::Wanted, lodestar::HandleSeek::kMaxWanted> wanted{};
      std::size_t wanted_n = 0;
      for (std::uint32_t i = 0; kind_n_ != 0 && i < a.near_one_n && wanted_n < wanted.size(); ++i) {
        if (a.near_ones[i].has_type && a.near_ones[i].type != kinds_[commonest].value) {
          wanted[wanted_n++] = {a.near_ones[i].handle, a.near_ones[i].at};
        }
      }
      w.odd_kind_by[span] += wanted_n != 0 ? 1 : 0;
      if (auto* handles = handles_.load(std::memory_order_acquire)) {
        handles->wanted(std::span<const lodestar::HandleSeek::Wanted>(wanted.data(), wanted_n));
      }
    }
    // The count of loading screens and the ride state through the layout (the twenty-fourth round): the values
    // stay on this thread.
    if (a.load_counter) {
      ++w.load_frames;
      if (world_load_prev_ && *world_load_prev_ != *a.load_counter) {
        ++(*a.load_counter == *world_load_prev_ + 1 ? w.load_rose_by : w.load_other_by)[span];
      }
      world_load_prev_ = a.load_counter;
    }
    if (a.ride) {
      ++w.ride_frames;
      w.ride_set_by[span] += *a.ride != 0 ? 1 : 0;
      const auto end = world_ride_values_.begin() + w.ride_values;
      if (w.ride_values < world_ride_values_.size() && std::find(world_ride_values_.begin(), end, *a.ride) == end) {
        world_ride_values_[w.ride_values++] = *a.ride;
      }
      // Its values by span (the twenty-sixth round; the owner allowed the numbers): a state of the game's own.
      std::size_t at = 0;
      while (at < ride_n_ && rides_[at].value != *a.ride) ++at;
      if (at == ride_n_ && ride_n_ < rides_.size()) rides_[ride_n_++].value = *a.ride;
      if (at < ride_n_) {
        ++rides_[at].sightings;
        ++rides_[at].by[span];
      }
    }
    w.state_frames += a.state ? 1 : 0;
    w.slot_frames += a.save_slot && *a.save_slot >= 0 ? 1 : 0;
    w.player_frames += a.player ? 1 : 0;
    if (a.hp) {
      ++w.hp_frames;
      w.hp_over += a.hp->max == 0 || a.hp->cur > a.hp->max ? 1 : 0;
    }
    w.list_frames += a.list ? 1 : 0;
    w.near_most = std::max(w.near_most, a.near_all);
    w.near_read += a.near_read;
    w.near_chr += a.near_chr;
    w.near_distance += a.near_distance;
    w.near_rising += a.near_rising;
    if (a.pos) {
      // The camera's search has the positions of the camera's four steps alone (the spans after the seventh mark
      // up to the eleventh): it reads nothing before or after them.
      if (auto* camera = camera_.load(std::memory_order_acquire); camera != nullptr && span >= 7 && span <= 10) {
        camera->position(*a.pos, quiet_.now_us());
      }
      // The camera as the reader read it through the layout (the twenty-sixth round), with this frame's position.
      if (auto* watch = camera_watch_.load(std::memory_order_acquire); watch != nullptr && a.camera) {
        watch->look(a.camera->matrix, a.camera->fov, a.camera->aspect, *a.pos);
      }
      ++w.pos_frames;
      if (world_prev_ok_ && world_prev_span_ == span) {
        ++w.pos_frames_by[span];
        const float dx = (*a.pos)[0] - world_prev_[0], dz = (*a.pos)[2] - world_prev_[2];
        if (std::fabs(dx) > 0.01f || std::fabs(dz) > 0.01f) ++w.pos_moved_by[span];
      }
      world_prev_ = *a.pos;
      world_prev_span_ = span;
    }
    world_prev_ok_ = a.pos.has_value();
    w.fields_bound = a.fields_bound;
    if (a.fields) {
      ++w.fields_frames;
      w.chr_self += a.near_self;
      w.chr_object += a.near_object;
      w.chr_handle += a.near_handle;
      w.chr_param += a.near_param;
      w.chr_kin += a.near_kin;
      w.chr_entity += a.near_entity;
      w.chr_dead += a.near_dead;
      w.chr_on_screen += a.near_on_screen;
      w.handles_shared += a.near_handles < a.near_handle ? 1 : 0;
      w.objects_most = std::max(w.objects_most, a.near_object);
      w.handles_most = std::max(w.handles_most, a.near_handles);
      w.kinds_most = std::max(w.kinds_most, a.near_kinds);
      w.entities_most = std::max(w.entities_most, a.near_entities);
      w.teams_most = std::max(w.teams_most, a.near_teams);
      w.team_group_most = std::max(w.team_group_most, a.near_team_most);
      if (a.self_object) {
        ++w.self_frames;
        w.self_handle_frames += a.self_handle ? 1 : 0;
        w.self_param_frames += a.self_param ? 1 : 0;
        w.self_dead_frames += a.self_dead ? 1 : 0;
        w.self_team_alone_frames += a.self_team_alone ? 1 : 0;
        // The twentieth round: the main player's type, its block (kept on this thread: only whether it changed is
        // told), and its dead bit by the tester's marks and against a health that reads nothing.
        w.self_type_none_frames += a.self_type_none ? 1 : 0;
        ++w.self_frames_by[span];
        w.self_dead_by[span] += a.self_dead ? 1 : 0;
        if (a.self_block) {
          ++w.self_block_frames;
          if (world_block_prev_ && *world_block_prev_ != *a.self_block) ++w.self_block_changes_by[span];
          world_block_prev_ = a.self_block;
        }
        if (a.hp && a.hp->cur == 0) {
          ++w.zero_fields_frames;
          w.dead_at_zero += a.self_dead ? 1 : 0;
        }
      }
      w.chr_block += a.near_block;
      w.chr_block_self += a.near_block_self;
      w.chr_type_main += a.near_type_most;
      w.types_most = std::max(w.types_most, a.near_types);
      w.chr_object_by[span] += a.near_object;
      w.chr_dead_by[span] += a.near_dead;
      w.chr_on_screen_by[span] += a.near_on_screen;
    }
    // The span's first frame: what the reader read just after the tester's mark (at the title's mark, the title).
    if (world_at_set_[span] == 0) {
      lodestar::WorldAt& at = w.at_marks[span];
      at = lodestar::WorldAt{};
      at.mark = static_cast<std::uint32_t>(span);
      at.there = a.state;
      at.loaded = a.save_slot && *a.save_slot >= 0;
      at.slot = at.loaded ? static_cast<std::uint32_t>(*a.save_slot) : 0;
      at.player = a.player;
      at.has_hp = a.hp.has_value();
      at.hp = a.hp ? a.hp->cur : 0;
      at.max_hp = a.hp ? a.hp->max : 0;
      at.near_all = a.near_all;
      world_at_set_[span] = 1;
    }
    const std::unique_lock<std::mutex> lock(world_mutex_, std::try_to_lock);
    if (!lock.owns_lock()) return;  // T1 is copying the last one: the next frame publishes
    world_shared_.events = w.events;  // fixed rows: nothing is allocated
    world_shared_.lacks = w.lacks;
    world_shared_.calls = w.calls;
    world_shared_.state_frames = w.state_frames;
    world_shared_.slot_frames = w.slot_frames;
    world_shared_.player_frames = w.player_frames;
    world_shared_.hp_frames = w.hp_frames;
    world_shared_.hp_over = w.hp_over;
    world_shared_.pos_frames = w.pos_frames;
    world_shared_.list_frames = w.list_frames;
    world_shared_.near_most = w.near_most;
    world_shared_.near_read = w.near_read;
    world_shared_.near_chr = w.near_chr;
    world_shared_.near_distance = w.near_distance;
    world_shared_.near_rising = w.near_rising;
    std::copy(w.pos_frames_by.begin(), w.pos_frames_by.end(), world_shared_.pos_frames_by.begin());
    std::copy(w.pos_moved_by.begin(), w.pos_moved_by.end(), world_shared_.pos_moved_by.begin());
    std::copy(w.at_marks.begin(), w.at_marks.end(), world_shared_.at_marks.begin());
    world_shared_.fields_bound = w.fields_bound;
    world_shared_.fields_frames = w.fields_frames;
    world_shared_.chr_self = w.chr_self;
    world_shared_.chr_object = w.chr_object;
    world_shared_.chr_handle = w.chr_handle;
    world_shared_.chr_param = w.chr_param;
    world_shared_.chr_kin = w.chr_kin;
    world_shared_.chr_entity = w.chr_entity;
    world_shared_.chr_dead = w.chr_dead;
    world_shared_.chr_on_screen = w.chr_on_screen;
    world_shared_.handles_shared = w.handles_shared;
    world_shared_.objects_most = w.objects_most;
    world_shared_.handles_most = w.handles_most;
    world_shared_.kinds_most = w.kinds_most;
    world_shared_.entities_most = w.entities_most;
    world_shared_.teams_most = w.teams_most;
    world_shared_.team_group_most = w.team_group_most;
    world_shared_.self_frames = w.self_frames;
    world_shared_.self_handle_frames = w.self_handle_frames;
    world_shared_.self_param_frames = w.self_param_frames;
    world_shared_.self_dead_frames = w.self_dead_frames;
    world_shared_.self_team_alone_frames = w.self_team_alone_frames;
    std::copy(w.chr_object_by.begin(), w.chr_object_by.end(), world_shared_.chr_object_by.begin());
    std::copy(w.chr_dead_by.begin(), w.chr_dead_by.end(), world_shared_.chr_dead_by.begin());
    std::copy(w.chr_on_screen_by.begin(), w.chr_on_screen_by.end(), world_shared_.chr_on_screen_by.begin());
    std::copy(w.close_by.begin(), w.close_by.end(), world_shared_.close_by.begin());
    std::copy(w.close_more_by.begin(), w.close_more_by.end(), world_shared_.close_more_by.begin());
    world_shared_.frame_us = w.frame_us;
    world_shared_.frame_most_us = w.frame_most_us;
    world_shared_.frame_bytes = w.frame_bytes;
    world_shared_.frame_bytes_most = w.frame_bytes_most;
    world_shared_.frame_copies = w.frame_copies;
    world_shared_.talk_asked = w.talk_asked;
    world_shared_.talk_way = w.talk_way;
    world_shared_.talk_failed = w.talk_failed;
    world_shared_.talk_more = w.talk_more;
    std::copy(w.talk_way_by.begin(), w.talk_way_by.end(), world_shared_.talk_way_by.begin());
    std::copy(w.lines.begin(), w.lines.end(), world_shared_.lines.begin());
    world_shared_.chr_block = w.chr_block;
    world_shared_.chr_block_self = w.chr_block_self;
    world_shared_.chr_type_main = w.chr_type_main;
    world_shared_.types_most = w.types_most;
    world_shared_.self_type_none_frames = w.self_type_none_frames;
    world_shared_.self_block_frames = w.self_block_frames;
    world_shared_.zero_fields_frames = w.zero_fields_frames;
    world_shared_.dead_at_zero = w.dead_at_zero;
    world_shared_.clock_frames = w.clock_frames;
    world_shared_.clock_steps = w.clock_steps;
    world_shared_.clock_same = w.clock_same;
    world_shared_.clock_jumps = w.clock_jumps;
    world_shared_.play_frames = w.play_frames;
    world_shared_.play_rose = w.play_rose;
    world_shared_.play_fell = w.play_fell;
    world_shared_.sheet_frames = w.sheet_frames;
    world_shared_.level_frames = w.level_frames;
    world_shared_.level_changes = w.level_changes;
    world_shared_.name_frames = w.name_frames;
    world_shared_.name_changes = w.name_changes;
    world_shared_.name_letters = w.name_letters;
    world_shared_.fp_frames = w.fp_frames;
    world_shared_.fp_over = w.fp_over;
    world_shared_.stamina_frames = w.stamina_frames;
    world_shared_.stamina_over = w.stamina_over;
    world_shared_.deaths_frames = w.deaths_frames;
    world_shared_.deaths_rose = w.deaths_rose;
    world_shared_.deaths_other = w.deaths_other;
    world_shared_.hp_falls = w.hp_falls;
    world_shared_.lock_frames = w.lock_frames;
    world_shared_.load_frames = w.load_frames;
    world_shared_.ride_frames = w.ride_frames;
    world_shared_.ride_values = w.ride_values;
    world_shared_.open_frames = w.open_frames;
    {
      const lodestar::SummonsFound& f = summons_local_;
      lodestar::SummonsFound& to = summons_shared_;
      to.frames = f.frames;
      for (const auto by : {&lodestar::SummonsFound::frames_by, &lodestar::SummonsFound::list_by,
                            &lodestar::SummonsFound::head_by, &lodestar::SummonsFound::slots_by,
                            &lodestar::SummonsFound::most_by, &lodestar::SummonsFound::not_chr_by,
                            &lodestar::SummonsFound::refused_by,
                            &lodestar::SummonsFound::near_by, &lodestar::SummonsFound::far_by,
                            &lodestar::SummonsFound::head_near_by, &lodestar::SummonsFound::head_far_by}) {
        std::copy((f.*by).begin(), (f.*by).end(), (to.*by).begin());
      }
      summon_kinds_[0].copy_to(to.groups);
      summon_kinds_[1].copy_to(to.counts);
      summon_kinds_[2].copy_to(to.head_kinds);
      summon_kinds_[3].copy_to(to.slot_kinds);
      subtitle_[0].copy_to(subtitle_shared_[0]);
      subtitle_[1].copy_to(subtitle_shared_[1]);
    }
    for (std::size_t i = 0; i < kinds_.size(); ++i) {
      kinds_shared_[i].value = kinds_[i].value;
      kinds_shared_[i].sightings = i < kind_n_ ? kinds_[i].sightings : 0;
      std::copy(kinds_[i].by.begin(), kinds_[i].by.end(), kinds_shared_[i].sightings_by.begin());
      rides_shared_[i].value = rides_[i].value;
      rides_shared_[i].sightings = i < ride_n_ ? rides_[i].sightings : 0;
      std::copy(rides_[i].by.begin(), rides_[i].by.end(), rides_shared_[i].sightings_by.begin());
    }
    for (const auto by : {&lodestar::WorldRead::self_frames_by, &lodestar::WorldRead::self_dead_by,
                          &lodestar::WorldRead::self_block_changes_by, &lodestar::WorldRead::calls_by,
                          &lodestar::WorldRead::player_by, &lodestar::WorldRead::hp_zero_by,
                            &lodestar::WorldRead::fp_changes_by, &lodestar::WorldRead::stamina_changes_by,
                            &lodestar::WorldRead::level_changes_by, &lodestar::WorldRead::hp_most_changes_by,
                            &lodestar::WorldRead::fp_most_changes_by, &lodestar::WorldRead::stamina_most_changes_by,
                            &lodestar::WorldRead::lock_set_by, &lodestar::WorldRead::lock_fields_by,
                            &lodestar::WorldRead::lock_near_by, &lodestar::WorldRead::fp_low_by,
                            &lodestar::WorldRead::stamina_low_by, &lodestar::WorldRead::load_rose_by,
                            &lodestar::WorldRead::load_other_by, &lodestar::WorldRead::ride_set_by,
                            &lodestar::WorldRead::open_set_by, &lodestar::WorldRead::odd_kind_by}) {
      std::copy((w.*by).begin(), (w.*by).end(), (world_shared_.*by).begin());
    }
  }
  static std::vector<lodestar::KindTold> sized_kinds() {
    std::vector<lodestar::KindTold> kinds(8);
    for (lodestar::KindTold& k : kinds) k.sightings_by.assign(lodestar::WorldRead::kSpans, 0);
    return kinds;
  }
  static lodestar::WorldRead sized_world() {
    lodestar::WorldRead w;
    w.pos_frames_by.assign(lodestar::WorldRead::kSpans, 0);
    w.pos_moved_by.assign(lodestar::WorldRead::kSpans, 0);
    w.at_marks.assign(lodestar::WorldRead::kSpans, lodestar::WorldAt{});
    w.chr_object_by.assign(lodestar::WorldRead::kSpans, 0);
    w.chr_dead_by.assign(lodestar::WorldRead::kSpans, 0);
    w.chr_on_screen_by.assign(lodestar::WorldRead::kSpans, 0);
    w.close_by.assign(lodestar::WorldRead::kSpans * lodestar::WorldRead::kClose, lodestar::WorldClose{});
    w.close_more_by.assign(lodestar::WorldRead::kSpans, 0);
    w.talk_way_by.assign(lodestar::WorldRead::kSpans, 0);
    w.lines.assign(lodestar::WorldRead::kLines, lodestar::WorldLine{});
    for (const auto by : {&lodestar::WorldRead::self_frames_by, &lodestar::WorldRead::self_dead_by,
                          &lodestar::WorldRead::self_block_changes_by, &lodestar::WorldRead::calls_by,
                          &lodestar::WorldRead::player_by, &lodestar::WorldRead::hp_zero_by,
                            &lodestar::WorldRead::fp_changes_by, &lodestar::WorldRead::stamina_changes_by,
                            &lodestar::WorldRead::level_changes_by, &lodestar::WorldRead::hp_most_changes_by,
                            &lodestar::WorldRead::fp_most_changes_by, &lodestar::WorldRead::stamina_most_changes_by,
                            &lodestar::WorldRead::lock_set_by, &lodestar::WorldRead::lock_fields_by,
                            &lodestar::WorldRead::lock_near_by, &lodestar::WorldRead::fp_low_by,
                            &lodestar::WorldRead::stamina_low_by, &lodestar::WorldRead::load_rose_by,
                            &lodestar::WorldRead::load_other_by, &lodestar::WorldRead::ride_set_by,
                            &lodestar::WorldRead::open_set_by, &lodestar::WorldRead::odd_kind_by}) {
      (w.*by).assign(lodestar::WorldRead::kSpans, 0);
    }
    return w;
  }
  std::uint64_t world_at_us_ = 0;
  std::atomic<bool> world_fields_{false};
  std::atomic<bool> world_close_{false};  // the characters within three metres are told one by one
  std::atomic<bool> world_fast_{false};  // the world's frame comes ten times a second (the talk's rounds)
  std::uint32_t world_line_at_ = 0xFFFF'FFFFu;  // the row of the pair the frame before read (none)
  std::atomic<bool> world_summons_{false}, world_summons_near_{false};
  std::atomic<bool> world_menu_leads_{false};
  std::atomic<std::uint32_t> world_walk_{en::gal::kWalkEntries};
  std::atomic<en::shell::TalkEvents*> events_{nullptr};
  bool events_began_ = false;             // this thread's: a step has run
  std::uint32_t events_marks_seen_ = 0;   // this thread's: the marks at the last step
  std::uint64_t events_mark_ms_ = 0;      // this thread's: when it first saw the last of them
  std::atomic<bool> parked_{false}, parked_seen_{false};
  std::atomic<std::uint64_t> tape_looks_{0}, tape_warm_looks_{0}, tape_news_{0}, tape_news_looks_{0};
  std::atomic<bool> fair_{false};
  bool yield_turn_ = false;
  std::optional<std::uint32_t> world_level_prev_, world_name_prev_;  // this thread's alone, never told
  std::optional<std::uint32_t> world_fp_prev_, world_stamina_prev_, world_deaths_prev_, world_hp_prev_;
  std::optional<std::uint32_t> world_fp_most_prev_, world_stamina_most_prev_, world_hp_most_prev_;
  std::optional<std::uint32_t> world_load_prev_;
  struct KindSlot {
    std::uint32_t value = 0, sightings = 0;
    std::array<std::uint32_t, lodestar::WorldRead::kSpans> by{};
  };
  // A few values of a state of the game's own, each with its sightings by span (this thread's), and their copy
  // into a list sized beforehand (under world_mutex_). A ninth value is not kept.
  struct KindSet {
    std::array<KindSlot, 8> slots{};
    std::size_t n = 0;
    void note(std::uint32_t value, std::size_t span) noexcept {
      std::size_t at = 0;
      while (at < n && slots[at].value != value) ++at;
      if (at == n) {
        if (n == slots.size()) return;
        slots[n++].value = value;
      }
      ++slots[at].sightings;
      ++slots[at].by[span];
    }
    void copy_to(std::vector<lodestar::KindTold>& to) const noexcept {
      for (std::size_t i = 0; i < slots.size() && i < to.size(); ++i) {
        to[i].value = slots[i].value;
        to[i].sightings = i < n ? slots[i].sightings : 0;
        std::copy(slots[i].by.begin(), slots[i].by.end(), to[i].sightings_by.begin());
      }
    }
  };
  static lodestar::SummonsFound sized_summons() {
    lodestar::SummonsFound f;
    for (const auto by : {&lodestar::SummonsFound::frames_by, &lodestar::SummonsFound::list_by,
                          &lodestar::SummonsFound::head_by, &lodestar::SummonsFound::slots_by,
                          &lodestar::SummonsFound::most_by, &lodestar::SummonsFound::not_chr_by,
                            &lodestar::SummonsFound::refused_by,
                          &lodestar::SummonsFound::near_by, &lodestar::SummonsFound::far_by,
                          &lodestar::SummonsFound::head_near_by, &lodestar::SummonsFound::head_far_by}) {
      (f.*by).assign(lodestar::WorldRead::kSpans, 0);
    }
    f.groups = f.counts = f.head_kinds = f.slot_kinds = sized_kinds();
    return f;
  }
  std::array<KindSet, 2> subtitle_{};      // the talk's subtitle, the event's
  std::array<KindSet, 4> summon_kinds_{};  // the two counts, the start's types, the slots' types
  lodestar::SummonsFound summons_local_ = sized_summons();   // this thread's (its kinds are in summon_kinds_)
  lodestar::SummonsFound summons_shared_ = sized_summons();  // under world_mutex_
  std::array<std::vector<lodestar::KindTold>, 2> subtitle_shared_ = {sized_kinds(), sized_kinds()};  // likewise
  std::array<KindSlot, 8> kinds_{};
  std::size_t kind_n_ = 0;
  std::array<KindSlot, 8> rides_{};
  std::size_t ride_n_ = 0;
  std::vector<lodestar::KindTold> rides_shared_ = sized_kinds();  // under world_mutex_
  std::vector<lodestar::KindTold> kinds_shared_ = sized_kinds();  // under world_mutex_
  std::array<std::uint32_t, 8> world_ride_values_{};
  bool world_fields_now_ = false;                     // this thread's: the last frame read the fields
  std::optional<en::proto::Clock> world_clock_prev_;  // this thread's: the frame's before
  std::optional<std::uint64_t> world_play_prev_;
  std::optional<std::uint32_t> world_block_prev_;     // the main player's block as last read (never told)
  std::atomic<std::uint32_t> world_marks_{0};
  std::uint32_t place_press_ = 0;  // T2's: the last press whose place the tables' search was told
  lodestar::WorldRead world_local_ = sized_world();   // this thread's
  lodestar::WorldRead world_shared_ = sized_world();  // under world_mutex_
  mutable std::mutex world_mutex_;
  std::array<std::uint8_t, lodestar::WorldRead::kSpans> world_at_set_{};  // 1: the span's first frame is kept
  std::array<float, 3> world_prev_{};
  std::size_t world_prev_span_ = 0;
  bool world_prev_ok_ = false;
  std::size_t flag_count_ = 0;
  std::atomic<std::uint64_t> backend_calls_{0};
  std::atomic<std::uint64_t> backend_reads_{0};
  std::atomic<int> backend_known_{-1};
  std::atomic<std::uint32_t> flag_version_{0};
  std::array<std::atomic<std::uint8_t>, kFlagStates> flag_state_{};
  // The foes watch (the thirty-sixth round): the tally's maker and its own copy are this thread's; the shared copy
  // is under world_mutex_.
  // Hands the tally to T1: at most once in kFoesShareUs, and only where the lock is free; `last`: now, waiting.
  void share_foes(std::uint64_t now_us, bool last) {
    if (!foes_local_ || !foes_shared_) return;
    if (!last && now_us - foes_shared_at_us_ < kFoesShareUs) return;
    std::unique_lock<std::mutex> lock(world_mutex_, std::defer_lock);
    if (last) {
      lock.lock();
    } else if (!lock.try_lock()) {
      return;
    }
    *foes_shared_ = *foes_local_;
    foes_shared_at_us_ = now_us;
  }
  std::atomic<bool> foes_on_{false};
  en::shell::JobSigns job_signs_;                       // a job file's round: the spans that met a line, a foe's bar
  std::atomic<std::uint32_t> job_bars_from_{0}, job_bars_to_{0};  // the bars' bytes in the HUD's object (0, 0: unknown)
  std::atomic<std::int32_t> job_bar_name_{-1};  // which of a look's words beside a bar's handle is its name's number
  std::atomic<std::uint32_t> foes_subtitle_bit_{0};  // the open kinds' bit for a talk's subtitle, by the layout's table
  std::atomic<std::uint32_t> foes_system_bit_{0};    // and for the main menu's system page (K279)
  std::uint32_t foes_looks_told_ = 0;                // the looks told to the launcher (the reader thread's)
  // The launcher's last picture, into its moment's row (the reader thread's, as the tally is).
  void foes_picture() {
    const w::ShotCost c = block::shot_cost();
    foes_moments_.picture({block::shots_on(), c.count, c.moment_ms, c.kind, c.copy_us, c.encode_us}, *foes_local_);
  }
  en::shell::FoesMoments foes_moments_;
  en::shell::FoesWatch foes_watch_;
  en::shell::FoesWatch::Self foes_self_;  // the last frame's
  std::unique_ptr<en::gal::WorldFoes> foes_local_, foes_shared_;
  std::unique_ptr<en::gal::FoesLook> foes_look_;
  std::uint64_t foes_zero_us_ = 0;
  std::uint64_t foes_shared_at_us_ = 0;
  std::atomic<std::uint64_t> steps_{0};
  std::atomic<std::uint64_t> search_steps_{0};
  std::atomic<std::uint64_t> search_cut_{0};
  bool named_ = false;
};

std::string today() {
  SYSTEMTIME t{};
  GetLocalTime(&t);  // the day, as the PC has it: a date and nothing else
  char text[16] = {};
  std::snprintf(text, sizeof text, "%04u-%02u-%02u", static_cast<unsigned>(t.wYear), static_cast<unsigned>(t.wMonth),
                static_cast<unsigned>(t.wDay));
  return text;
}

class Round {
 public:
  explicit Round(Shell& s) : s_(s), folder_(s.paths.data + L"\\probe"), ask_first_(*s.sys) {}

  void run(const en::gal::Gated& gated) {
    gated_ = &gated;
    (void)make_dirs(folder_);
    // The round's plan, as the launcher wrote it with its request: which tasks its panel lists, and so what the
    // tester's marks mean. A plan this build does not know is a refusal: nothing is read.
    plan_ = block::probe_plan();
    log(Line("read").word("stage", "plan").num("plan", plan_).flag("known", w::is_plan(plan_)),
        w::is_plan(plan_) ? LogLevel::Info : LogLevel::Error);
    if (!w::is_plan(plan_)) return stop("plan");
    // A job file's round: the file itself, by the one reader, before anything is read of the game (JOB-FILES.md, 5).
    // From here on the round's files lie in the run's own folder inside the probe's (K303, 7).
    if (plan_ == w::kPlanJobFile && !load_job()) return stop("job");
    state(w::InitState::Discover);
    log(Line("read").word("stage", "settle").num("s", s_.settings.probe.settle_s));
    Sleep(s_.settings.probe.settle_s * 1000);

    // ---- gal/'s files: what to look for, how, and under which ids ----
    const std::optional<std::string> leads_text = read_text(s_.paths.gal + L"\\leads.toml", 64u << 10);
    const std::optional<std::string> recipes_text = read_text(s_.paths.gal + L"\\recipes.toml", 256u << 10);
    const std::optional<std::string> ids_text = read_text(s_.paths.gal + L"\\ids.toml", 256u << 10);
    const std::optional<std::string> builds_text = read_text(s_.paths.gal + L"\\builds.toml", 256u << 10);
    if (!leads_text || !recipes_text || !ids_text || !builds_text) return stop("read_files");
    auto leads = en::gal::derive::parse_leads(*leads_text, "leads.toml");
    auto recipes = en::gal::parse_recipes(*recipes_text, {});
    auto ids = en::gal::parse_ids(*ids_text);
    auto builds = en::gal::parse_builds(*builds_text);
    if (!leads || !recipes || !ids || !builds) {
      log(Line("read").word("stage", "files").flag("leads", leads.has_value()).flag("recipes", recipes.has_value())
              .flag("ids", ids.has_value()).flag("builds", builds.has_value()), LogLevel::Error);
      return stop("read_files");
    }
    leads_ = std::move(*leads);
    ids_ = std::move(*ids);
    image_ = &gated.image;

    // ---- 1. The finder, over the image as the game runs it ----
    const std::uint64_t t0 = since_ms();
    found_ = lodestar::find(*image_, s_.sys->image(), 0, leads_, *recipes, &*builds, &ids_);
    const lodestar::AccessorFound& a = found_.accessor;
    log(Line("read").word("stage", "found").flag("known_build", found_.image.known_build).flag("recipe", a.recipe)
            .num("hits", a.hits).num("accepted", a.accepted).num("statics", a.statics_found)
            .num("class_objects", a.class_objects).num("classes", found_.classes.size()).num("ms", since_ms() - t0));
    for (const lodestar::VariantFound& v : a.variants) {
      log(Line("read").word("stage", "variant").num("hits", v.hits).num("accepted", v.accepted)
              .num("statics", v.statics_found).num("known", v.known).num("agreeing", v.agreeing)
              .num("new", v.statics_found - v.known).num("shared", v.shared_class_objects));
    }

    // ---- 2. The managers, by their instances: the first pass ----
    namer_ = new lodestar::Namer(*image_, s_.sys->image(), leads_, ids_);  // lives for the process
    name_pass();
    provenance_ = en::gal::TableProvenance{std::string(kVersionLabel), std::string(64, '0'), "l5", today(),
                                           {"gal/leads.toml", "gal/recipes.toml"}};
    write(true);
    block::install_filter();  // the window is up: the game's C runtime's filter is in, ours goes over it (WHY§172)

    // ---- 3. The reader's trial, on T2 ----
    state(w::InitState::Reader);
    trial_ = new lodestar::Trial(*s_.sys, s_.sys->module_base());  // lives for the process
    // The characters' manager exists only with a save loaded: its instance tells the trial's readings' stage.
    trial_->set_stage(en::gal::roles::info(en::gal::roles::Item::Characters).id);
    add_named();
    // The tape's plan copies far more a step than any other (the owner's words of 2026-12-06, O211): its own budget.
    body_ = tape_plan() || job_ ? new Body(*s_.sys, *trial_, en::gal::ReadBudget{131072, 96u << 20})
                                  : new Body(*s_.sys, *trial_);
    body_->set_world_fields(plan_ != w::kPlanRounds);
    // A job that watches those near has the summoned among them: the game's own list never holds one.
    const bool near_watched = job_ && std::any_of(job_->watches.begin(), job_->watches.end(), [](const auto& watch) {
      return watch.object == en::gal::job::Object::Near || watch.object == en::gal::job::Object::NearParts;
    });
    body_->set_world_summons(voice_plan() || near_watched, near_watched);
    if (narrow_plan() || foes_plan()) body_->set_world_walk(en::gal::kWalkMost);
    if (foes_plan()) body_->set_foes();
    if (job_) body_->set_job(en::shell::job_late_ms(*job_));
#if EN_TRIAL
    // A job of the trials (O268): the file that writes, from beside this DLL. Without it nothing is tried, and the
    // round goes on as one that reads.
    if (job_ && job_->writes()) {
      const en::trial::Loaded file = en::trial::load(s_.paths.dll_dir);
      log(Line("read").word("stage", "trials").flag("loaded", file.api != nullptr).word("why", file.why),
          file.api != nullptr ? LogLevel::Info : LogLevel::Error);
      if (file.api != nullptr) {
        trials_ = new Trials(*file.api, *job_, s_.paths.dll_dir + L"\\eldennet-devkit.exe",
                             reader_game(s_));  // lives for the process
        body_->set_trials(trials_);
      }
    }
#endif
    // The thirty-first round's trial (Engine's ruling K86, 1b): Windows' answer about a region is used for up to a
    // second, on this thread's copies alone.
    if (speaker_plan() || foes_plan()) body_->keep_across(kKeepAcrossUs);
    if (lines_plan()) body_->set_world_close(true);
    body_->set_fair(watch_like());
    began_us_ = s_.sys->now_us();
    own_start_ = own_bytes();
    // The watch: what the named managers' objects hold, by how their first bytes behave. It asks before each read,
    // as the searches do, and asks Windows what stands behind a word that could be an address (nothing is read).
    // Not in the foes watch's plan, which may run for hours: the watch, and the sweep and the tree its ways start,
    // are not what that round is after, and their lists would grow with the evening.
    if (!foes_plan()) {
      en::gal::NativeSys* sys = s_.sys;
      watch_ = new lodestar::Watch(  // lives for the process
          s_.sys->module_base(), image_->size_of_image, namer_->primary_tables(), [sys](std::uint64_t at) {
            return liveness(sys->region_at(at)) == en::gal::probe::Liveness::Live;
          });
      add_ways();
      body_->set_watch(watch_);
    }
    auto* body = body_;
    auto* start = new ReaderStart{s_.sys, body};
    // Made suspended, so that the stack table is made again with its stack in it and without T1's (boot.cpp; WHY§190).
    const HANDLE reader = CreateThread(nullptr, 0, &trial_reader_main, start, CREATE_SUSPENDED, nullptr);
    const std::size_t stacks = reader != nullptr ? s_.sys->rescan_stacks() : 0;
    const bool started = reader != nullptr && ResumeThread(reader) != static_cast<DWORD>(-1);
    if (reader != nullptr) CloseHandle(reader);
    log(Line("reader").flag("started", started).num("stacks", stacks).word("round", "read"));
    if (!started) return stop("reader");

    state(w::InitState::FirstReading);
    const std::uint64_t asked = since_ms();
    while (trial_->readings() == 0) {
      if (since_ms() - asked >= kFirstReadingMs) {
        log(Line("first_reading").word("state", "none").word("why", "no_reading"), LogLevel::Error);
        push_banner(s_, BannerReason::Inert, "no_reading");
        block::ready_ms(static_cast<std::uint32_t>(since_ms()));
        state(w::InitState::Inert);
        return report_loop();
      }
      Sleep(50);
    }
    log(Line("first_reading").word("state", "running").num("ms", since_ms() - asked));
    trial_at_ms_ = since_ms();
    // The state search (WHY§460: the game state's static, by a field that reads -1 at the title and the save's slot
    // in the world): over the data's slots that point at live memory now, at the title. Its first pass is asked for
    // at once; the later ones at the tester's marks (in the world, at the title again, in the world again).
    // Both are the rounds' up to the seventeenth (plan 0); the survey's plan has neither.
    if (plan_ == w::kPlanRounds) {
      en::gal::probe::HeapSlots slots = live_slots(kMaxSlotCandidates);
      state_ = new lodestar::StateSearch(s_.sys->module_base(), std::move(slots.slots), &s_.sys->image());
      state_->ask();
      body_->set_state(state_);
      log(Line("read").word("stage", "state").num("candidates", state_->found().candidates));
      make_chars();
    }
    block::ready_ms(static_cast<std::uint32_t>(since_ms()));
    state(w::InitState::Ready);
    report_loop();
  }

 private:
  // The job's file, as the launcher put it into the run's folder: held to the sum the launcher named it by, and read
  // by the reader the launcher read it with. Refused here means that nothing is read. From here on the round's files
  // go into that folder. The log says which file it was; of a refusal the count of problems and no word of the file.
  bool load_job() {
    w::Job told = block::probe_job();
#if !EN_TRIAL
    told.write = false;  // this eldennet.dll changes nothing in the game: a job of the trials is refused here
#endif
    const std::string name = en::gal::job::folder_of(told.id);
    std::optional<std::string> text;
    if (!name.empty()) {
      folder_ += L"\\" + std::wstring(name.begin(), name.end());
      if (told.again != 0) folder_ += L"\\again-" + std::to_wstring(told.again);
      text = read_text(folder_ + L"\\job.toml", en::gal::job::kMaxFileBytes);
    }
    en::shell::JobCopy copy = en::shell::take_job(text, told);
    job_ = std::move(copy.job);
    // The file's SHA-256 by its first eight digits: a longer run of digits is what the log's own rule takes out.
    std::string hash;
    for (const std::uint8_t b : std::span(told.sha256).first(4)) {
      hash += "0123456789abcdef"[b >> 4];
      hash += "0123456789abcdef"[b & 15];
    }
    log(Line("read").word("stage", "job").flag("read", job_.has_value()).word("why", copy.why).num("problems", copy.problems)
            .num("again", told.again).num("marks", job_ ? job_->marks() : 0)
            .num("watches", job_ ? job_->watches.size() : 0).flag("sheet", told.sheet).word("sha", hash),
        job_ ? LogLevel::Info : LogLevel::Error);
    return job_.has_value();
  }

  void stop(const char* detail) {
    log(Line("read").word("stage", "stopped").word("why", detail), LogLevel::Error);
    push_banner(s_, BannerReason::DiscoveryFailed, detail);
    block::ready_ms(static_cast<std::uint32_t>(since_ms()));
    state(w::InitState::Banner);
  }

  // One naming pass, folded into what the round holds. The one read outside the image is the instance's first word:
  // 8 bytes, through the crash-guarded copy, under the reader's plausibility rules (never a thread's stack).
  void name_pass() {
    const std::uint64_t t = since_ms();
    const lodestar::ReadWord word = [this](std::uint64_t address) { return read_word(address); };
    const lodestar::InstancesFound pass = namer_->pass(s_.sys->image(), found_.accessor, word);
    lodestar::merge(held_, pass);
    last_pass_ms_ = since_ms();
    // For the launcher's console: how many of the managers asked for are named, and in how many passes.
    block::items(static_cast<std::uint32_t>(held_.named), static_cast<std::uint32_t>(held_.managers.size()),
                 held_.passes);
    log(Line("read").word("stage", "named").num("pass", held_.passes).num("tried", pass.tried).num("null", pass.null)
            .num("unread", pass.unread).num("in_image", pass.in_image).num("unclassed", pass.unclassed)
            .num("classed", pass.classed)
            .num("named", held_.named).num("ambiguous", held_.ambiguous).num("of", held_.managers.size())
            .num("unlisted", held_.unlisted).num("ms", last_pass_ms_ - t));
    for (const lodestar::OtherLead& o : pass.others) {
      if (o.held != 0) log(Line("read").word("stage", "other_lead").num("pass", held_.passes).num("held", o.held));
    }
  }

  void add_named() {
    if (trial_ == nullptr) return;
    for (const lodestar::ManagerFound& m : held_.managers) (void)trial_->add(m);
  }

  // One 8-byte read on T1, under the reader's plausibility rules and by the copy that asks first; nothing when it
  // is refused or the memory cannot be read.
  std::optional<std::uint64_t> read_word(std::uint64_t address) {
    if (en::gal::implausible(address, 8, 8, s_.sys->stacks())) return std::nullopt;
    std::array<std::byte, 8> v{};
    if (!ask_first_.copy(address, v).copied) return std::nullopt;
    std::uint64_t out = 0;
    std::memcpy(&out, v.data(), 8);
    return out;
  }

  // The data's slots whose value is an address where memory may be read just now, as Windows says without reading
  // it: the searches' candidates. One region is remembered, since neighbouring values often share one.
  en::gal::probe::HeapSlots live_slots(std::size_t max) {
    namespace probe = en::gal::probe;
    std::uint64_t from = 0, to = 0;
    probe::Liveness kind = probe::Liveness::NotCommitted;
    const probe::LiveFn live = [&](std::uint64_t v) {
      if (v >= from && v < to) return kind;
      const std::optional<probe::MemoryRegion> r = s_.sys->region_at(v);
      const probe::Liveness l = liveness(r);
      if (r && r->size != 0) {
        from = r->base;
        to = r->base + r->size;
        kind = l;
      }
      return l;
    };
    return probe::heap_slots(*s_.sys, *image_, max, &live);
  }

  [[nodiscard]] bool named_at(std::uint32_t rva) const {
    return std::any_of(held_.managers.begin(), held_.managers.end(), [&](const lodestar::ManagerFound& m) {
      return m.status == en::gal::derive::Status::Derived && m.rva == rva;
    });
  }

  // The searches by what an object holds: started once, when a save is loaded or kSearchAfterMs after the trial began.
  void start_searches() {
    searching_ = true;
    // The foes watch (plan 19) has none of the searches: its reader is the backend alone.
    if (foes_plan()) {
      log(Line("read").word("stage", "searches").flag("foes", true).num("ms", since_ms()));
      return;
    }
    const std::uint64_t base = s_.sys->module_base();
    const std::vector<lodestar::StaticFound> statics = lodestar::all_statics(found_.accessor);
    // The clock: the object behind every static, of any of the accessor's shapes, watched for minutes and hours
    // packed into bits and for a rising fraction (the watch's wide ways), every six seconds.
    std::vector<std::uint32_t> every;
    std::size_t wide = 0;
    for (const lodestar::StaticFound& st : statics) {
      every.push_back(st.rva);
      lodestar::Watch::Way way{"static", 0, st.rva, 0, false, 0, true};
      way.wide = true;
      way.every_us = 3'000'000;  // a game minute is about three seconds (the seventh round): a step a reading
      wide += watch_ != nullptr && watch_->add(way) ? 1 : 0;
    }
    // The play time: every slot of the data that points at memory that may be read.
    en::gal::probe::HeapSlots slots = live_slots(kMaxSlotCandidates);
    search_.pointer_like = slots.pointer_like;
    search_.live = slots.slots.size();
    search_.not_committed = slots.not_committed;
    search_.no_access = slots.no_access;
    rising_ = new en::gal::probe::RisingSearch(std::move(slots), 0x100, kMaxRisingCandidates);
    body_->set_rising(rising_);
    // The members: what the objects behind the statics hold or point at, for every lead not named yet and every
    // lead the catalogue does not hold.
    std::vector<lodestar::Namer::LeadTable> tables;
    for (lodestar::Namer::LeadTable& t : namer_->lead_tables()) {
      const bool named = t.id != 0 && std::any_of(held_.managers.begin(), held_.managers.end(),
                                                  [&](const lodestar::ManagerFound& m) {
                                                    return m.id == t.id && m.status == en::gal::derive::Status::Derived;
                                                  });
      if (!named) tables.push_back(std::move(t));
    }
    const std::size_t member_tables = tables.size();
    if (!tables.empty()) {
      members_ = new lodestar::MemberSearch(std::move(every), std::move(tables), base, image_->size_of_image);
      body_->set_members(members_);
    }
    log(Line("read").word("stage", "searches").num("wide_ways", wide)
            .num("pointer_like", search_.pointer_like).num("live", search_.live)
            .num("not_committed", search_.not_committed).num("no_access", search_.no_access)
            .num("rising_candidates", rising_->candidates()).num("member_tables", member_tables)
            .num("ms", since_ms()));
  }

  // EldenNet's own reader on the flags (WHY§457): discovery through the build's layout as it stands (the table and
  // the flags' fields; a partial pass, on a thread of our own: it calls nothing in the game), and the backend built
  // on it over T2's careful reads. Once, when the searches start.
  // The character search (WHY§460's second step): made once the characters manager's static and the two character
  // classes' tables of methods are known, which is at the title; its first look is asked for at once, the later
  // ones at the tester's marks, with the state search's.
  void make_chars() {
    if (chars_ != nullptr || body_ == nullptr) return;
    const std::uint32_t manager = en::gal::roles::info(en::gal::roles::Item::Characters).id;
    const auto held = std::find_if(held_.managers.begin(), held_.managers.end(), [&](const lodestar::ManagerFound& m) {
      return m.id == manager && m.status == en::gal::derive::Status::Derived;
    });
    if (held == held_.managers.end()) return;
    const auto tables = [&](std::string_view label) {  // the catalogue's label of the class
      for (const lodestar::ClassFound& c : found_.classes) {
        const en::gal::IdEntry* id = ids_.find(c.label, true);
        if (id != nullptr && id->label == label && c.status == en::gal::derive::Status::Derived) return c.vtables;
      }
      return std::vector<std::uint32_t>{};
    };
    lodestar::CharSearch::Options o;
    o.base = s_.sys->module_base();
    o.image_size = s_.sys->image().size();
    o.manager_slot = held->rva;
    o.character_vtables = tables("character");
    o.player_vtables = tables("player_character");
    o.main_player_word = main_player_word_;
    o.list_word = list_word_;
    o.image = &s_.sys->image();
    if (o.character_vtables.empty() || o.player_vtables.empty()) return;
    const std::size_t classes = o.character_vtables.size(), players = o.player_vtables.size();
    chars_ = new lodestar::CharSearch(std::move(o));  // lives for the process
    // No look yet: the thirteenth round's first look, asked for as the manager was first named, ran through the
    // loading and saw the manager being filled. A look is asked for when the tester says the game is in the world.
    chars_manager_ = held->rva;
    body_->set_chars(chars_);
    log(Line("read").word("stage", "chars").num("classes", classes).num("player_classes", players)
            .num("mark", marks_seen_));
  }

  // The pair search: over the data's slots in use now, in the first world.
  void make_pair() {
    if (pair_ != nullptr || body_ == nullptr) return;
    en::gal::probe::HeapSlots slots = live_slots(kMaxSlotCandidates);
    pair_ = new lodestar::PairSearch(std::move(slots.slots), kPairFirst, kPairSecond,
                                     &s_.sys->image());  // lives for the process
    pair_->ask();
    body_->set_pair(pair_);
    log(Line("read").word("stage", "pair").num("candidates", pair_->found().candidates).num("first", kPairFirst)
            .num("second", kPairSecond));
  }

  // The parts watch, once the character search's look in the second world is through: it gives where in the manager
  // the main player's address stands, and which of the player's addresses is the holder of its parts (the one whose
  // target begins with the most addresses of classed objects).
  // The character survey (plan 1), from the build's layout: the characters manager's item, the main player's word,
  // the near list and its element, and the way to a character's health. Made at the tester's first mark, or as soon
  // after it as discovery is through; whatever the layout lacks is said, and the survey is then not made.
  void make_survey() {
    if (survey_ != nullptr || survey_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    survey_tried_ = true;
    namespace roles = en::gal::roles;
    const en::gal::roles::Bound& b = discovery_->bound();
    const std::uint32_t manager = roles::info(roles::Item::Characters).id;
    const auto held = std::find_if(held_.managers.begin(), held_.managers.end(), [&](const lodestar::ManagerFound& m) {
      return m.id == manager && m.status == en::gal::derive::Status::Derived;
    });
    lodestar::CharSurvey::Options o;
    for (const lodestar::ClassFound& c : found_.classes) {
      const en::gal::IdEntry* id = ids_.find(c.label, true);
      if (id != nullptr && id->label == "character" && c.status == en::gal::derive::Status::Derived) {
        o.character_vtables = c.vtables;
      }
    }
    const en::gal::FieldLayout* main = b.field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* list = b.field(roles::Fld::ByDistance);
    const en::gal::FieldLayout* chr = b.field(roles::Fld::NearChr);
    const en::gal::FieldLayout* parts = b.field(roles::Fld::ChrParts);
    const en::gal::FieldLayout* vitals = b.field(roles::Fld::PartsVitals);
    const en::gal::FieldLayout* hp = b.field(roles::Fld::Hp);
    const std::uint32_t stride = b.stride_of(roles::Cls::NearEntry);
    const bool no_list = list == nullptr || chr == nullptr || stride == 0;
    const std::uint32_t lacks = (held == held_.managers.end() ? 1u : 0u) | (o.character_vtables.empty() ? 2u : 0u) |
                                (main == nullptr ? 4u : 0u) | (no_list ? 8u : 0u);
    if (lacks != 0) {
      log(Line("read").word("stage", "survey").flag("made", false).num("lacks", lacks), LogLevel::Warn);
      return;
    }
    o.base = s_.sys->module_base();
    o.image_size = s_.sys->image().size();
    o.manager_slot = held->rva;
    o.main_player_word = main->off;
    o.list_word = list->off;
    o.stride = stride;
    o.chr_at = chr->off;
    // The health, where the layout has the way to it; without it the survey sees no death.
    const bool health = parts != nullptr && vitals != nullptr && hp != nullptr;
    o.parts_at = health ? parts->off : 0;
    o.vitals_at = health ? vitals->off : 0;
    o.hp_at = health ? hp->off : 0;
    o.image = &s_.sys->image();
    // What the eighteenth round's survey left open, as checks of its own candidates (our numbers; WHY§605). The
    // type: the main player's reads nothing by the design, and a character of the world's the design's number for
    // one (NPC§1.4). The block: where a character is now against the map it belongs to. The dead bit's two rivals.
    using Check = lodestar::SurveyCheck;
    const auto check = [&](std::uint32_t kind, std::uint32_t a, std::uint32_t b) {
      Check c;
      c.kind = kind;
      c.a = a;
      c.b = b;
      o.checks.push_back(c);
    };
    for (const std::uint32_t type_at : {kTypeAtA, kTypeAtB}) {
      check(Check::kIs, type_at, 0);
      check(Check::kIs, type_at, kDesignNpcType);
      check(Check::kChanged, type_at, 0);
    }
    check(Check::kBlock, kBlockNowAt, 0);
    check(Check::kIs, kBlockNowAt, kBlockNone);
    check(Check::kChanged, kBlockNowAt, 0);
    check(Check::kWithPlayer, kBlockNowAt, kBlockNowAt);
    for (const std::uint32_t home_at : {kBlockHomeAtA, kBlockHomeAtB}) {
      check(Check::kBlock, home_at, 0);
      check(Check::kChanged, home_at, 0);
      check(Check::kEqual, kBlockNowAt, home_at);
      check(Check::kWithPlayer, home_at, kBlockNowAt);
    }
    check(Check::kEqual, kBlockHomeAtA, kBlockHomeAtB);
    check(Check::kBitsEqual, kDeadBit, kDeadRivalA);
    check(Check::kBitsEqual, kDeadBit, kDeadRivalB);
    if (watch_like()) {
      // The twenty-first round: which of the three bits is set while a character's health reads nothing, for the
      // main player and for the others apart (the twentieth round saw the world's characters' bit stay clear at
      // the main player's own death; WHY§656). And how many characters hold a sheet as the main player does
      // (the owner's wish for a level of every character, O124).
      check(Check::kBitAtZero, kDeadBit, 0);
      check(Check::kBitAtZero, kDeadRivalA, 0);
      check(Check::kBitAtZero, kDeadRivalB, 0);
      o.sheet_at = kSheetAt;
    }
    if (scan_like()) {
      // The twenty-second round: the focus and the stamina of the characters near, by their shape, where the
      // layout has all four places (the owner's word of 2026-11-28 for the reading, O151).
      const en::gal::FieldLayout* fp = b.field(roles::Fld::Fp);
      const en::gal::FieldLayout* fp_most = b.field(roles::Fld::MaxFp);
      const en::gal::FieldLayout* st = b.field(roles::Fld::Stamina);
      const en::gal::FieldLayout* st_most = b.field(roles::Fld::MaxStamina);
      if (health && fp != nullptr && fp_most != nullptr && st != nullptr && st_most != nullptr) {
        o.pairs = true;
        o.fp_at = fp->off;
        o.max_fp_at = fp_most->off;
        o.stamina_at = st->off;
        o.max_stamina_at = st_most->off;
      }
    }
    const std::size_t classes = o.character_vtables.size();
    survey_ = new lodestar::CharSurvey(std::move(o));  // lives for the process
    // Marks that came before discovery was through are phases gone by.
    for (std::uint32_t m = kSurveyMark; m < marks_seen_; ++m) survey_->mark(s_.sys->now_us());
    body_->set_survey(survey_);
    log(Line("read").word("stage", "survey").flag("made", true).num("classes", classes).flag("health", health)
            .num("mark", marks_seen_));
  }

  // The sheet scan (plan 2), from the first mark on: the save data's object by its static, and the sheet by the
  // layout's own field of the save data where it binds one, else by the round's lead in the main player's object.
  void make_sheet() {
    if (sheet_ != nullptr || sheet_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    sheet_tried_ = true;
    namespace roles = en::gal::roles;
    const auto save = discovery_->address(roles::Item::SaveData);
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* own = discovery_->bound().field(roles::Fld::SavePlayerData);
    const std::uint64_t base = s_.sys->module_base();
    const std::uint32_t lacks = (save ? 0u : 1u) | (chars && main != nullptr ? 0u : 2u);
    if (lacks == 3 || (!save && own != nullptr)) {
      log(Line("read").word("stage", "sheet").flag("made", false).num("lacks", lacks), LogLevel::Warn);
      return;
    }
    lodestar::SheetScan::Options o;
    o.base = base;
    o.image_size = s_.sys->image().size();
    o.image = &s_.sys->image();
    o.save_slot = save ? static_cast<std::uint32_t>(*save - base) : 0;
    if (chars && main != nullptr) {
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = main->off;
    }
    if (own != nullptr) {
      o.save_sheet_word = own->off;
      o.save_first_word = own->off;
      o.save_second_word = own->off;
    } else {
      o.sheet_at = kSheetAt;
      o.save_first_word = kSaveSheetWordA;
      o.save_second_word = kSaveSheetWordB;
    }
    // The stay's plan: the main player's part of health is held against the sheet's health, focus and stamina
    // (the owner's wish of 2026-11-27 for the focus and the stamina of a character), where the layout has the way
    // to the part.
    const en::gal::FieldLayout* parts = discovery_->bound().field(roles::Fld::ChrParts);
    const en::gal::FieldLayout* vitals = discovery_->bound().field(roles::Fld::PartsVitals);
    const bool beside = watch_like() && chars && main != nullptr && parts != nullptr && vitals != nullptr;
    if (beside) {
      o.parts_at = parts->off;
      o.vitals_at = vitals->off;
      for (const std::uint32_t anchor : kSheetAnchors) o.anchors[o.anchor_count++] = anchor;
    }
    sheet_ = new lodestar::SheetScan(o);  // lives for the process
    for (std::uint32_t m = kSurveyMark; m < marks_seen_; ++m) sheet_->mark(s_.sys->now_us());
    body_->set_sheet(sheet_);
    log(Line("read").word("stage", "sheet").flag("made", true).num("lacks", lacks).flag("by_layout", own != nullptr)
            .flag("part_beside", beside).num("mark", marks_seen_));
  }

  // Leads, each of one round's tape until a second confirms it (the thirtieth and thirty-first rounds'): where in
  // the lead statics' objects the prompt's two fields and the character at hand stand; behind which pointer of the
  // talk's static the game's talk record lies, and in it the speaker's handle, the last speaker's, the number that
  // goes up by one a line and the fade; in the characters' table, the first record's handle and a record's length;
  // in the speaker's part 10, three bytes that move with each line and whom it speaks to; in part 16, what the
  // body does. Our own readings of the owner's game; no layout row until the game has said each twice.
  static constexpr std::uint32_t kPromptAt = 0x2C, kPromptShown = 0x5C, kHandAt = 0x148;
  static constexpr std::uint32_t kTalkRecordVia = 0x40, kTalkSpeaker = 0x4C0, kTalkLast = 0x4C8, kTalkLine = 0x4D0,
                                 kTalkFade = 0x4E0;
  static constexpr std::uint32_t kTableHandle = 0xA8, kTableRecord = 0x90, kTableKept = 8;
  static constexpr std::uint32_t kSpeakPart = 10, kSpeakBytes = 0x18, kSpeakTo = 0x28, kBodyPart = 16, kBodyDoes = 0x90;

  // The watch of listed fields (plan 6, the twenty-fourth round). Ten times a second, with their values and the
  // time of each change: the menus' object's three fields that fitted "the main menu is open" in the twenty-third
  // round; and, with the times and no value, the loading object's two counts. Once a second, as counts only:
  // seven fields of the main player's object that fitted "mounted" or the lock, and the bit seen once at its own
  // death. Our own numbers for the places; nothing of a value of the character's is kept or told.
  void make_fields() {
    if (fields_ != nullptr || fields_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    fields_tried_ = true;
    namespace roles = en::gal::roles;
    using Watch = lodestar::FieldWatch;
    const std::uint64_t base = s_.sys->module_base();
    Watch::Options o;
    o.image = &s_.sys->image();
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const auto statics_of = [&](roles::Item item, std::initializer_list<std::uint32_t> offsets, bool values) {
      const auto at = discovery_->address(item);
      if (!at || *at < base) return;
      for (const std::uint32_t off : offsets) {
        o.fields.push_back({Watch::kStatic, roles::info(item).id, static_cast<std::uint32_t>(*at - base), off, 32, true,
                            values, true});
      }
    };
    const bool voice = voice_plan();
    const bool camera_plan = plan_ == w::kPlanCamera || plan_ == w::kPlanSets || plan_ == w::kPlanTalk || voice;
    if (voice) {
      // The twenty-eighth round: the open kinds and the four bytes of state beside them (the subtitles' two among
      // them), with the times of their changes; the count of loading screens. Nothing of the main player's.
      statics_of(roles::Item::Menus, {0x1C, kTalkNumberAt}, true);
      statics_of(roles::Item::Loading, {0x44}, false);
      if (lines_plan()) {
        // The thirty-second round (Engine's K119, A; leads of the thirty-first's tape, WHY-drafts sent then): ten
        // times a second, with their values and the times of their changes, the fields that said who speaks, which
        // line and to whom. Behind one pointer of the talk's static: the speaker's handle in two halves, the last
        // speaker's, and the number that went up by one a line. In two of the lead statics' own objects: the prompt's
        // two fields and the character at hand. And the first two handles of the characters' table.
        const auto lead_fields = [&](std::string_view label, std::uint32_t via, std::initializer_list<std::uint32_t> offs) {
          const en::gal::ItemEntry* item = discovery_->layout().find_item(label);
          if (item == nullptr || item->kind != en::gal::IdKind::Static || item->rva % 8 != 0) {
            log(Line("read").word("stage", "watch_lead").word("label", label).flag("placed", false));
            return;
          }
          for (const std::uint32_t off : offs) {
            Watch::Field f{Watch::kStatic, item->id, static_cast<std::uint32_t>(item->rva), off, 32, true, true, true};
            f.via = via;
            o.fields.push_back(f);
          }
        };
        lead_fields("talk_world", kTalkRecordVia, {kTalkSpeaker, kTalkSpeaker + 4, kTalkLast, kTalkLast + 4, kTalkLine});
        lead_fields("speech_a", Watch::kNoVia, {kPromptAt, kPromptShown});
        lead_fields("speech_b", Watch::kNoVia, {kHandAt, kHandAt + 4});
        lead_fields("handle_a", Watch::kNoVia, {kTableHandle, kTableHandle + kTableRecord});
      }
    } else if (plan_ == w::kPlanTalk) {
      // The twenty-seventh round: the talk's number beside the open kinds (the owner allowed its values).
      statics_of(roles::Item::Menus, {0x1C, kTalkNumberAt, 0xAC}, true);
      statics_of(roles::Item::Loading, {0x44}, false);
    } else if (camera_plan) {
      // The twenty-fifth round: the menus' open kinds and the main menu's own state; the count; and the ride
      // state's lead with the two fields that fitted both mounts beside it, and the one that proved wrong.
      statics_of(roles::Item::Menus, {0x1C, 0xAC}, true);
      statics_of(roles::Item::Loading, {0x44}, false);
    } else {
      statics_of(roles::Item::Menus, {0x1C, 0xA4, 0xAC}, true);
      statics_of(roles::Item::Loading, {0x44, 0xD0}, false);
    }
    if (!voice && chars && *chars >= base && main != nullptr) {
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = main->off;
      const std::initializer_list<std::uint32_t> menus_round = {0x790u, 0x7C8u, 0x71Cu, 0x760u, 0x7B8u, 0x88u, 0xC8u};
      const std::initializer_list<std::uint32_t> camera_round = {0x7C8u, 0x7B8u, 0x71Cu, 0x790u};
      for (const std::uint32_t off : camera_plan ? camera_round : menus_round) {
        o.fields.push_back({Watch::kPlayer, 0, 0, off, 32, false, false, false});
      }
      o.fields.push_back({Watch::kPlayer, 0, 0, 0x538, 28, false, false, false});  // bit 4 of the byte at 0x53B
    }
    const std::size_t fields = o.fields.size();
    if (fields == 0) return;
    fields_ = new lodestar::FieldWatch(std::move(o));  // lives for the process
    body_->set_fields(fields_);
    log(Line("read").word("stage", "field_watch").flag("made", true).num("fields", fields)
            .flag("player", !voice && chars && main != nullptr));
  }

  // The twenty-eighth round's two parts (plan 10), made at the first mark. The talk's watch, with its search for
  // text also through the two talks held with the subtitles off and its longer read at a cut run. And the follow:
  // the named objects' first 4 KiB, the main player's object (2 KiB) and each of its parts (1 KiB), twice a
  // second, sorted by the menus' first bytes and by the tester's marks.
  void make_voice() {
    if (seeks_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    seeks_tried_ = true;
    // The narrow tape's plan has neither the talk's search nor the follow: their copies are the tape's now.
    if (narrow_plan()) {
      log(Line("read").word("stage", "voice").flag("talk", false).flag("follow", false).flag("narrow", true));
      return;
    }
    namespace roles = en::gal::roles;
    const std::uint64_t base = s_.sys->module_base();
    const auto menus = discovery_->address(roles::Item::Menus);
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* kinds = discovery_->bound().field(roles::Fld::OpenKinds);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* parts = discovery_->bound().field(roles::Fld::ChrParts);
    if (!menus || *menus < base || kinds == nullptr) {
      log(Line("read").word("stage", "voice").flag("talk", false).flag("follow", false), LogLevel::Warn);
      return;
    }
    // The open kinds' bits by the layout's own names for them: the subtitle's, and the hold's beside it.
    std::uint32_t subtitle_bit = 0, held_bit = 0;
    if (const en::gal::BitsTable* names = discovery_->layout().find_bits(kinds->bits_table)) {
      for (const auto& [bit, name] : names->values) {
        if (name == "subtitle") subtitle_bit = bit;
        if (name == "held") held_bit = bit;
      }
    }
    lodestar::TalkSeek::Options t;
    t.image = &s_.sys->image();
    t.image_base = base;
    t.image_size = s_.sys->image().size();
    t.menus_slot = static_cast<std::uint32_t>(*menus - base);
    t.kinds_at = kinds->off;
    t.number_at = kTalkNumberAt;
    t.line_bit = subtitle_bit;
    t.search_spans = kVoiceMuted;
    t.long_reads = true;
    talk_ = new lodestar::TalkSeek(t);  // lives for the process
    body_->set_talk(talk_);
    std::size_t targets = 0;
    if (chars && *chars >= base && main != nullptr) {
      lodestar::FollowSeek::Options o;
      o.image = &s_.sys->image();
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = main->off;
      o.parts_at = parts != nullptr ? parts->off : 0;
      o.menus_slot = t.menus_slot;
      o.kinds_at = kinds->off;
      o.sign_bits = subtitle_bit | held_bit;
      const en::gal::FieldLayout* sub_talk = discovery_->bound().field(roles::Fld::SubtitleTalk);
      const en::gal::FieldLayout* sub_event = discovery_->bound().field(roles::Fld::SubtitleEvent);
      o.subtitle_at = {sub_talk != nullptr ? sub_talk->off : 0, sub_event != nullptr ? sub_event->off : 0};
      o.subtitle_shown = kSubtitleShown;
      using Follow = lodestar::FollowSeek;
      for (const lodestar::ManagerFound& m : held_.managers) {
        if (m.status != en::gal::derive::Status::Derived || o.targets.size() >= Follow::kMaxTargets) continue;
        o.targets.push_back({Follow::kStatic, m.id, m.rva, 0, 0x1000});
      }
      for (const roles::Item item : {roles::Item::WorldClock, roles::Item::SaveData, roles::Item::GameState}) {
        const auto at = discovery_->address(item);
        if (!at || o.targets.size() >= Follow::kMaxTargets) continue;
        const auto rva = static_cast<std::uint32_t>(*at - base);
        if (named_at(rva)) continue;
        o.targets.push_back({Follow::kStatic, roles::info(item).id, rva, 0, 0x1000});
      }
      if (o.targets.size() < Follow::kMaxTargets) o.targets.push_back({Follow::kPlayer, 0, 0, 0, 0x800});
      for (std::uint32_t i = 0; parts != nullptr && i < Follow::kMaxParts && o.targets.size() < Follow::kMaxTargets; ++i) {
        o.targets.push_back({Follow::kPart, 0, 0, i, 0x400});
      }
      o.talks.assign(kVoiceTalks.begin(), kVoiceTalks.end());
      o.quiet_spans = kVoiceQuiet;
      o.first_span = 1;
      o.last_span = kVoiceLastSpan;
      o.learn_span = kVoiceLearnSpan;
      targets = o.targets.size();
      follow_ = new lodestar::FollowSeek(std::move(o));  // lives for the process
      body_->set_follow(follow_);
    }
    log(Line("read").word("stage", "voice").flag("talk", true).flag("subtitle_bit", subtitle_bit != 0)
            .flag("held_bit", held_bit != 0).flag("follow", follow_ != nullptr).num("targets", targets));
  }

  // The twenty-ninth round's tape (plan 11; the owner's words of 2026-12-06, O211): beside the voice's whole round,
  // a tape of what changed, with its values. Its targets: the menus' object and the four leads found offline (16 KiB
  // each, their pointers followed, two steps behind the menus' and the talk's), the stretch of the characters manager
  // around the layout's summon fields (the plain bytes for the spirits' second reading), the main player's object
  // and its parts, and every other static the round saw, whatever it held then (4 KiB, one step).
  // The tape is made when the save is loaded, so that its first passes are over before the first press; it reads
  // the roots of 512 or more and the stretch at every look and the rest in turn, as many at a look as the measured
  // cost of a reading allows (TapeSeek). Each root's share is for what its pointers lead to at its first reading,
  // and as much again for what comes later; the roots of 512 or more, and the stretch, are the ones followed to the
  // tape's end.
  // No tape where the layout has no way to the character's name: the name is taken out of every copy, or no copy
  // is made (fail closed).
  void make_tape() {
    if (tape_ != nullptr || tape_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    tape_tried_ = true;
    namespace roles = en::gal::roles;
    using Tape = lodestar::TapeSeek;
    const std::uint64_t base = s_.sys->module_base();
    const std::uint64_t size = s_.sys->image().size();
    const auto save = discovery_->address(roles::Item::SaveData);
    const en::gal::FieldLayout* sheet = discovery_->bound().field(roles::Fld::SavePlayerData);
    const en::gal::FieldLayout* name = discovery_->bound().field(roles::Fld::Name);
    if (!save || *save < base || sheet == nullptr || name == nullptr || name->size < 4) {
      log(Line("read").word("stage", "tape").flag("made", false).word("why", "name"), LogLevel::Warn);
      return;
    }
    Tape::Options o;
    o.image = &s_.sys->image();
    o.image_base = base;
    o.image_size = size;
    o.save_slot = static_cast<std::uint32_t>(*save - base);
    o.sheet_word = sheet->off;
    o.name_at = name->off;
    o.name_units = name->size / 2;
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* parts = discovery_->bound().field(roles::Fld::ChrParts);
    const bool player = chars && *chars >= base && main != nullptr;
    if (player) {
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = main->off;
      o.parts_at = parts != nullptr ? parts->off : 0;
    }
    std::vector<std::uint32_t> taken;
    const auto root = [&](std::uint32_t id, std::uint64_t rva, std::uint32_t span, std::uint32_t depth,
                          std::uint32_t share) {
      if (rva == 0 || rva + 8 > size || o.roots.size() >= Tape::kMaxRoots) return false;
      const auto r = static_cast<std::uint32_t>(rva);
      if (std::find(taken.begin(), taken.end(), r) != taken.end()) return false;
      taken.push_back(r);
      o.roots.push_back({Tape::kStatic, id, r, 0, 0, span, depth, share});
      return true;
    };
    if (narrow_plan() || job_) {
      if (job_) job_roots(o, player, root);
      narrow_roots(o, player, root);
      o.first_span = 0;
      o.last_span = job_            ? job_->marks()
                    : body_plan()   ? kBodyMarks
                    : reader_plan() ? reader_marks()
                    : lines_plan()  ? kLinesMarks
                                    : kTapeLastSpan;
      o.hold_us = kTapeHoldUs;
      o.every_us = kNarrowEveryUs;
      o.look_us = kNarrowLookUs;
      o.pay_always = true;
      o.spare_pointers = true;
      o.clock = [](void* self) { return static_cast<en::gal::NativeSys*>(self)->now_us(); };
      o.clock_self = s_.sys;
      const std::size_t roots = o.roots.size(), keeps = o.keep.size();
      std::uint32_t hot = 0;
      for (const Tape::Root& r : o.roots) hot += r.hot != 0 ? 1 : 0;
      tape_ = new Tape(std::move(o));  // lives for the process
      body_->set_tape(tape_);
      log(Line("read").word("stage", "tape").flag("made", true).flag("narrow", true).num("roots", roots)
              .num("hot", hot).num("named", keeps));
      return;
    }
    if (const auto menus = discovery_->address(roles::Item::Menus); menus && *menus >= base) {
      (void)root(roles::info(roles::Item::Menus).id, *menus - base, 0x4000, 2, 4096);
    }
    // The four leads by the catalogue's labels, from the layout's items. One that the layout lacks, or whose place
    // does not lie in the image, is a line in the log and nothing more (Engine's condition, 2026-12-06).
    struct Lead {
      std::string_view label;
      std::uint32_t depth, share;
    };
    std::uint32_t leads = 0;
    for (const Lead& lead : {Lead{"talk_world", 2, 4096}, Lead{"sound_world", 1, 1024}, Lead{"sound", 1, 1024},
                             Lead{"lips", 1, 1024}}) {
      const en::gal::ItemEntry* item = discovery_->layout().find_item(lead.label);
      const bool ok = item != nullptr && item->kind == en::gal::IdKind::Static && item->rva % 8 == 0 &&
                      root(item->id, item->rva, 0x4000, lead.depth, lead.share);
      leads += ok ? 1 : 0;
      if (!ok) log(Line("read").word("stage", "tape_lead").word("label", lead.label).flag("placed", false));
    }
    // The characters manager's stretch around the summon fields: 0x100 bytes before the lowest of them to 0x100
    // after, the list behind it and the characters the list holds.
    if (player) {
      std::uint32_t low = 0xFFFF'FFFFu;
      for (const roles::Fld f : {roles::Fld::SummonList, roles::Fld::SummonGroups, roles::Fld::SummonCount}) {
        if (const en::gal::FieldLayout* at = discovery_->bound().field(f)) low = std::min(low, at->off);
      }
      if (low != 0xFFFF'FFFFu && o.roots.size() < Tape::kMaxRoots) {
        const std::uint32_t from = (low & ~0xFFu) >= 0x100 ? (low & ~0xFFu) - 0x100 : 0;
        o.roots.push_back({Tape::kStretch, roles::info(roles::Item::Characters).id, o.manager_slot, 0, from, 0x300, 2, 64});
      }
      o.roots.push_back({Tape::kPlayer, 0, 0, 0, 0, 0x2000, 1, 1024});
      for (std::uint32_t i = 0; parts != nullptr && i < Tape::kMaxParts && o.roots.size() < Tape::kMaxRoots; ++i) {
        o.roots.push_back({Tape::kPart, 0, 0, i, 0, 0x1000, 1, i == 0 ? 512u : 128u});
      }
    }
    // The named managers, then the other items, then every other static that holds an object of a known class.
    for (const lodestar::ManagerFound& m : held_.managers) {
      if (m.status == en::gal::derive::Status::Derived) (void)root(m.id, m.rva, 0x1000, 1, 64);
    }
    for (const roles::Item item : {roles::Item::WorldClock, roles::Item::SaveData, roles::Item::GameState}) {
      if (const auto at = discovery_->address(item); at && *at >= base) {
        (void)root(roles::info(item).id, *at - base, 0x1000, 1, 64);
      }
    }
    // Every other static the round saw, whatever it held when the round named: a slot that is empty at the title
    // may hold the talk's object in the world, and the tape reads the slot again at each of its turns.
    std::uint32_t others = 0;
    for (const lodestar::NewStatic& n : held_.held) {
      if (root(0, n.rva, 0x1000, 1, n.holds == lodestar::Holds::Classed ? 32u : 16u)) ++others;
    }
    // From its making, which is when the save is loaded: the first passes over every target, and the beginning
    // again where they meet the account id, are over before the tester's first press. From the spirits' task on
    // (kTapeHotSpan), what stands behind the manager's stretch is read at every look.
    o.first_span = 0;
    o.last_span = kTapeLastSpan;
    o.hot_span = kTapeHotSpan;
    o.hold_us = kTapeHoldUs;
    const std::size_t roots = o.roots.size();
    tape_ = new Tape(std::move(o));  // lives for the process
    body_->set_tape(tape_);
    log(Line("read").word("stage", "tape").flag("made", true).num("roots", roots).num("leads", leads)
            .num("others", others));
  }

  // A job file's watches as the tape's roots, named before the narrow tape's, so that where both name one object the
  // job's root is the one read; in the file's order, each compared over every step (`changed`). A
  // label the layout does not place has no root: a line here, and the steps that ask about it are not gathered.
  template <class RootFn>
  void job_roots(lodestar::TapeSeek::Options& o, bool player, const RootFn& root) {
    namespace job = en::gal::job;
    namespace roles = en::gal::roles;
    using Tape = lodestar::TapeSeek;
    const std::uint32_t hot = Tape::kHotAlways;
    const std::uint64_t base = s_.sys->module_base();
    const auto rva_of = [&](roles::Item item) -> std::uint32_t {
      const auto at = discovery_->address(item);
      return at && *at >= base ? static_cast<std::uint32_t>(*at - base) : 0;
    };
    // How a body moves is kept at every look for as long as it goes on: its heading twice, its place, and the number of
    // what it does. (Any other word that changes at nearly every look is told at every tenth alone from then on.)
    const auto bound = [&](roles::Fld f) { return discovery_->bound().field(f); };
    const auto keep_moves = [&](std::uint32_t part, std::uint32_t span) {
      const auto at = static_cast<std::uint32_t>(o.roots.size() - 1);
      const auto keep = [&](roles::Fld holder, roles::Fld f, std::uint32_t least) {
        const en::gal::FieldLayout *in = bound(holder), *word = bound(f);
        if (in == nullptr || word == nullptr || in->off != part * 8) return;
        const std::uint32_t size = std::max<std::uint32_t>(word->size, least);
        if (word->off + size <= span) o.keep.push_back({at, word->off, size});
      };
      keep(roles::Fld::PartsMotion, roles::Fld::Turns, 0x20);
      keep(roles::Fld::PartsMotion, roles::Fld::Pos, 12);
      keep(roles::Fld::PartsAnimation, roles::Fld::AnimationNumber, 4);
    };
    job_watch_roots_.assign(job_->watches.size(), {});
    for (std::size_t i = 0; i < job_->watches.size(); ++i) {
      const job::Watch& watch = job_->watches[i];
      const std::size_t begin = o.roots.size();
      const auto stretches = [&](roles::Item item) {
        const std::uint32_t rva = rva_of(item);
        for (std::uint32_t at = 0; rva != 0 && at < watch.span && o.roots.size() < Tape::kMaxRoots; at += Tape::kMaxSpan) {
          o.roots.push_back({Tape::kStretch, roles::info(item).id, rva, 0, watch.from + at,
                             std::min<std::uint32_t>(watch.span - at, Tape::kMaxSpan), 0, 0, hot});
        }
      };
      const auto behind = [&](roles::Item item, std::uint32_t rva, std::uint32_t word) {
        if (rva == 0 || o.roots.size() >= Tape::kMaxRoots) return false;
        o.roots.push_back({Tape::kBehind, roles::info(item).id, rva, 0, word, watch.span, 0, 0, hot});
        return true;
      };
      const std::uint32_t depth = watch.behind ? 1 : 0;
      const std::uint32_t share = !watch.behind ? 0
                                  : watch.part ? job::kPartBehind : job::rule_of(watch.object).behind;
      switch (watch.object) {
        case job::Object::Menus: stretches(roles::Item::Menus); break;
        case job::Object::Hud: stretches(roles::Item::Hud); break;
        case job::Object::Loading: stretches(roles::Item::Loading); break;
        case job::Object::GameState: stretches(roles::Item::GameState); break;
        case job::Object::WorldClock: stretches(roles::Item::WorldClock); break;
        case job::Object::TalkRecord:
          if (behind(roles::Item::TalkWorld, rva_of(roles::Item::TalkWorld), kTalkRecordVia)) {
            const auto at = static_cast<std::uint32_t>(begin);
            o.keep.push_back({at, kTalkSpeaker, 8});
            o.keep.push_back({at, kTalkLast, 8});
            o.keep.push_back({at, kTalkLine, 4});
            o.keep.push_back({at, kTalkFade, 4});
          }
          break;
        case job::Object::SaveData:
          (void)root(roles::info(roles::Item::SaveData).id, o.save_slot, watch.span, 2, 4096);
          break;
        case job::Object::Sheet:
          (void)behind(roles::Item::SaveData, o.save_slot, o.sheet_word);
          break;
        case job::Object::Player:
          if (player && o.roots.size() < Tape::kMaxRoots) {
            o.roots.push_back({Tape::kPlayer, 0, 0, 0, 0, watch.span, depth, share, depth != 0 ? Tape::kHotSelf : hot});
          }
          break;
        case job::Object::Parts:
          for (std::uint32_t p = 0; player && o.parts_at != 0 && p < Tape::kMaxParts; ++p) {
            // One part alone is read with what stands behind it at every look; every part, with that in turn.
            const bool alone = std::any_of(job_->watches.begin(), job_->watches.end(), [&](const job::Watch& other) {
              return other.object == job::Object::Parts && other.part == std::optional<std::uint32_t>(p);
            });
            if (watch.part ? *watch.part != p : alone) continue;
            if (o.roots.size() < Tape::kMaxRoots) {
              o.roots.push_back({Tape::kPart, 0, 0, p, 0, watch.span, depth, share,
                                 depth != 0 && !watch.part ? Tape::kHotSelf : hot});
              keep_moves(p, watch.span);
            }
          }
          break;
        case job::Object::NearParts:  // of the nearest characters, each in its slot (and what one pointer leads to)
          static_assert(job::kNearFollowed == Tape::kNearSlots);
          for (std::uint32_t slot = 0; o.parts_at != 0 && slot < Tape::kNearSlots; ++slot) {
            for (std::uint32_t p = 0; p < Tape::kMaxParts && o.roots.size() < Tape::kMaxRoots; ++p) {
              // As with the player's: one part alone at every look with what stands behind it; every part, with
              // that in turn, leaves out one that is named alone.
              const bool alone = std::any_of(job_->watches.begin(), job_->watches.end(), [&](const job::Watch& other) {
                return other.object == job::Object::NearParts && other.part == std::optional<std::uint32_t>(p);
              });
              if (watch.part ? *watch.part != p : alone) continue;
              o.roots.push_back({Tape::kNearPart, 0, 0, slot, p, watch.span, depth, share,
                                 depth != 0 && !watch.part ? Tape::kHotSelf : hot});
              keep_moves(p, watch.span);
            }
          }
          break;
        case job::Object::Near:  // the nearest characters themselves
          for (std::uint32_t slot = 0; player && slot < Tape::kNearSlots && o.roots.size() < Tape::kMaxRoots; ++slot) {
            o.roots.push_back({Tape::kNearOne, 0, 0, slot, 0, watch.span, depth, share,
                               depth != 0 ? Tape::kHotSelf : hot});
          }
          break;
      }
      for (std::size_t r = begin; r < o.roots.size(); ++r) {
        job_watch_roots_[i].push_back(static_cast<std::uint32_t>(o.compare.size()));
        o.compare.push_back(static_cast<std::uint32_t>(r));
      }
      log(Line("read").word("stage", "job_watch").num("n", i + 1).word("object", job::rule_of(watch.object).label)
              .num("from", watch.from).num("span", watch.span).flag("behind", watch.behind)
              .num("roots", o.roots.size() - begin));
    }
    o.late_ms = en::shell::job_late_ms(*job_);
  }

  // A named manager's static, by the round's own naming (its instance's class), for what looks before the backend is
  // made: at the title. One the naming does not reach (its accessor's sites do not load it) by the build's table:
  // package 50's first job never read the text's store, and its second never the HUD's object, for want of this.
  [[nodiscard]] std::uint32_t named_static(en::gal::roles::Item item) const {
    const std::uint32_t id = en::gal::roles::info(item).id;
    for (const lodestar::ManagerFound& m : held_.managers) {
      if (m.id == id && m.status == en::gal::derive::Status::Derived) return m.rva;
    }
    if (layout_ == nullptr) return 0;
    const auto at = layout_->address(item);
    const std::uint64_t base = s_.sys->module_base();
    return at && *at >= base ? static_cast<std::uint32_t>(*at - base) : 0;
  }

  // The focused jobs' two readers that begin at the title (K303), each made once, when its statics are named; at
  // the first mark at the latest, with those that are.
  void make_job_seeks() {
    if (body_ == nullptr || !job_ || held_.passes == 0) return;
    using Item = en::gal::roles::Item;
    const bool late = marks_seen_ != 0;
    discover_layout();  // once: the statics that the naming does not reach
    if (job_->tables && tables_ == nullptr) {
      const std::uint32_t text = named_static(Item::Messages), params = named_static(Item::ParamStore);
      if (((text != 0 && params != 0) || late) && (text != 0 || params != 0)) {
        lodestar::TablesSeek::Options o;
        o.image = &s_.sys->image();
        o.image_base = s_.sys->module_base();
        o.image_size = s_.sys->image().size();
        o.text_rva = text;
        o.params_rva = params;
        o.names = job_->names;
        o.ranges = job_->ranges;
        o.sheets = job_->sheets;
        if (job_->items) o.items = job_->items->tables;
        o.flags = [body = body_](const en::proto::GameThread& gt, std::uint32_t group, std::span<std::byte, 125> states) {
          return body->flag_group(gt, group, states);
        };
        tables_ = new lodestar::TablesSeek(std::move(o));  // lives for the process
        tables_->again();
        body_->set_tables(tables_);
        stores_ = new lodestar::StoresWatch();  // likewise
        body_->set_stores(stores_);
        if (job_->items) body_->set_items(&*job_->items);
        log(Line("read").word("stage", "tables").flag("text", text != 0).flag("params", params != 0)
                .num("names", job_->names.size()).num("ranges", job_->ranges.size()).num("sheets", job_->sheets.size())
                .num("marks", marks_seen_));
      }
    }
    if (!job_->uses.empty() && !uses_told_ && image_ != nullptr) tell_uses();
    if (job_->points && points_ == nullptr && !points_tried_ && discovery_ != nullptr) make_points();
    // (The first as soon as it can be; each search for a marker after it at the first of its own presses.)
    if ((job_->turns || !job_->markers.empty()) && turns_tried_ == 0 && discovery_ != nullptr) make_turns(0);
    for (std::size_t i = turns_tried_; i != 0 && i < job_->markers.size() && marks_seen_ >= job_->markers[i].from; ++i) make_turns(i);
    if (job_->talk_words && words_ == nullptr) {
      words_ = new lodestar::WordsProof();  // lives for the process
      body_->set_words(words_);
    }
    if (!job_->small_numbers.empty() && small_ == nullptr) {
      lodestar::SmallWatch::Options o;
      o.image = &s_.sys->image();
      bool any = false;
      for (const en::gal::job::Object object : job_->small_numbers) {
        const Item item = object == en::gal::job::Object::Menus ? Item::Menus
                          : object == en::gal::job::Object::Hud ? Item::Hud
                                                                : Item::Loading;
        const std::uint32_t rva = named_static(item);
        any = any || rva != 0;
        if (rva == 0 && !late && since_ms() - trial_at_ms_ < kSmallWaitMs) return;  // it may come yet
        o.objects.push_back({rva, en::gal::job::rule_of(object).small_span});
      }
      if (!any) return;
      const std::size_t n = o.objects.size();
      small_ = new lodestar::SmallWatch(std::move(o));  // lives for the process
      for (std::uint32_t m = 0; m < marks_seen_; ++m) small_->mark();
      body_->set_small(small_);
      log(Line("read").word("stage", "small").num("objects", n).num("marks", marks_seen_));
    }
  }

  // The points that move with a body (the head's job; Engine's K915), made once the build's table is bound. Without a
  // way to the character's sheet or to a body's feet it is not made (fail closed), and the log says so.
  void make_points() {
    points_tried_ = true;
    namespace roles = en::gal::roles;
    const auto field = [&](roles::Fld f) { return discovery_->bound().field(f); };
    const std::uint64_t base = s_.sys->module_base();
    const auto save = discovery_->address(roles::Item::SaveData), chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout *sheet = field(roles::Fld::SavePlayerData), *player = field(roles::Fld::MainPlayer),
                               *parts = field(roles::Fld::ChrParts), *motion = field(roles::Fld::PartsMotion),
                               *pos = field(roles::Fld::Pos), *part = field(roles::Fld::PartsAnimation),
                               *number = field(roles::Fld::AnimationNumber);
    const bool made = save && *save >= base && chars && *chars >= base && sheet != nullptr && player != nullptr &&
                      parts != nullptr && motion != nullptr && pos != nullptr;
    if (made) {
      lodestar::PointsSeek::Options o;
      o.image = &s_.sys->image();
      o.image_base = base;
      o.image_size = s_.sys->image().size();
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = player->off;
      o.parts_at = parts->off;
      o.motion_at = motion->off;
      o.pos_at = pos->off;
      if (pos->off >= kTurnBeforePos) o.turn_at = pos->off - kTurnBeforePos;
      if (part != nullptr && number != nullptr) {
        o.animation_at = part->off;
        o.number_at = number->off;
      }
      o.save_slot = static_cast<std::uint32_t>(*save - base);
      o.sheet_word = sheet->off;
      if (job_->points_from != 0) {
        o.only_word = job_->points_from;
        o.reach = lodestar::PointsSeek::kWideReach;
        o.highest = lodestar::PointsSeek::kWideHighest;
      }
      o.only_kinds = job_->points_of;
      o.clock = [](void* self) { return static_cast<en::gal::NativeSys*>(self)->now_us(); };
      o.clock_self = s_.sys;
      points_ = new lodestar::PointsSeek(std::move(o));  // lives for the process
      for (std::uint32_t m = 0; m < marks_seen_; ++m) points_->mark();
      body_->set_points(points_);
    }
    log(Line("read").word("stage", "points").flag("made", made).num("marks", marks_seen_).num("from", job_->points_from)
            .num("of", job_->points_of.size()),
        made ? LogLevel::Info : LogLevel::Warn);
  }

  // Which of the game's functions use the places a job names (lodestar.hpp's uses()): into the log alone, a line for each
  // function and one for each place it reaches. Read once, on this thread; nothing is run and nothing is hooked.
  void tell_uses() {
    static constexpr std::array<std::string_view, 4> kHow{"reads", "writes", "changes", "address"};
    static constexpr std::array<std::string_view, lodestar::Function::kKinds> kKind{"together", "sets", "part"};
    if (uses_ == nullptr) {
      const std::uint64_t began = s_.sys->now_us();
      std::optional<lodestar::PartByte> part;
      if (job_->part) part = lodestar::PartByte{(*job_->part)[0], (*job_->part)[1]};
      uses_ = new lodestar::UsesFound(lodestar::uses(*image_, s_.sys->image(), ".text", job_->uses, part));  // for the process
      Line all("read");
      all.word("stage", "uses").num("places", job_->uses.size());
      for (std::size_t k = 0; k < kKind.size(); ++k) all.num(kKind[k], uses_->met[k]);
      log(all.num("told", uses_->functions.size()).num("ms", (s_.sys->now_us() - began) / 1000));
      if (part) {
        const lodestar::SettersFound& p = uses_->part;
        log(Line("read").word("stage", "part").hex("place", part->part).hex("byte", part->byte).num("takers", p.takers)
                .num("handed", p.handed).num("tables", p.tables).num("indirect", p.indirect).num("setters", p.setters.size())
                .num("more", p.more));
        for (const lodestar::Setter& o : p.setters) {  // (64 at most: the log has room for 512)
          log(Line("read").word("stage", "setter").hex("fn", o.at).num("bytes", o.length).hex("whole", o.whole).word("how", kHow[o.how])
                  .num("depth", o.depth).num("table", o.from_table ? 1 : 0).hex("from", o.from));
        }
      }
      return;
    }
    // Some lines at a look: the log has room for 512 that wait to be written, and drops what comes when it is full.
    for (int lines = 0; lines < kUsesLines && uses_next_ < uses_->functions.size(); ++lines) {
      const lodestar::Function& f = uses_->functions[uses_next_];
      const std::size_t row = uses_row_++;
      if (row == 0) {
        log(Line("read").word("stage", "user").hex("fn", f.at).word("kind", kKind[f.kind]).num("fragment", f.fragment ? 1 : 0).hex("whole", f.whole)
                .num("bytes", f.length).num("uses", f.uses.size()).num("more", f.more).num("calls", f.calls)
                .num("callers", f.callers.size()));
      } else if (row <= f.uses.size()) {
        const lodestar::Use& u = f.uses[row - 1];
        log(Line("read").word("stage", "use").hex("fn", f.at).hex("place", u.offset).word("how", kHow[u.how]).num("size", u.size));
      } else {
        log(Line("read").word("stage", "caller").hex("fn", f.at).hex("from", f.callers[row - 1 - f.uses.size()]));
      }
      if (uses_row_ <= f.uses.size() + f.callers.size()) continue;
      ++uses_next_;
      uses_row_ = 0;
    }
    if (uses_next_ < uses_->functions.size()) return;
    uses_told_ = true;
    log(Line("read").word("stage", "uses_told").num("told", uses_next_));
  }

  // The numbers that turn with the view (the compass, O280; Engine's K1214), made once the build's table is bound. Without
  // the heading's place, or the way to the character's sheet, it is not made (fail closed), and the log says so. For a
  // list's marker (Engine's K1321) it goes behind the menus' object alone, and needs no heading. A job's second marker
  // (Engine's K1433: a shop's cells, then the number of pieces) has a search and a file of its own, and ends the first's.
  void make_turns(std::size_t which) {
    turns_tried_ = which + 1;
    namespace roles = en::gal::roles;
    const bool marker = !job_->markers.empty() && !job_->turns;  // (beside the view's search: a switch's, after it)
    const std::uint64_t base = s_.sys->module_base();
    const auto save = discovery_->address(roles::Item::SaveData), hud = discovery_->address(roles::Item::Hud),
               menus = discovery_->address(roles::Item::Menus);
    const en::gal::FieldLayout *sheet = discovery_->bound().field(roles::Fld::SavePlayerData),
                               *heading = discovery_->bound().field(roles::Fld::CompassHeading);
    bool way = true;
    const bool made = save && *save >= base && sheet != nullptr && image_ != nullptr &&
                      (marker ? menus && *menus >= base : hud && *hud >= base && heading != nullptr);
    if (made) {
      lodestar::TurnSeek::Options o;
      o.image = &s_.sys->image();
      o.image_base = base;
      o.image_size = s_.sys->image().size();
      for (const en::gal::Section& part : image_->sections) {
        if ((part.characteristics & en::gal::kSectionWrite) == 0 || (part.characteristics & en::gal::kSectionExecute) != 0) continue;
        o.data.push_back({part.rva, part.mapped_size()});
      }
      const std::uint32_t desk = menus && *menus >= base ? static_cast<std::uint32_t>(*menus - base) : 0;
      if (marker) {
        o.roots = {desk, 0};
        o.root_spans = {o.root_spans[1], 0};
        o.marker = {job_->markers[which].from, job_->markers[which].at};
        o.keys = job_->markers[which].keys;
        if (job_->markers[which].window) {
          // The way from the menus' object to the window a talk opened last, as the layout has it.
          const en::gal::FieldLayout *windows = discovery_->bound().field(roles::Fld::MenuWindows),
                                     *window = discovery_->bound().field(roles::Fld::WindowAt);
          if (windows != nullptr && window != nullptr && windows->off < o.root_spans[0]) {
            o.way = {windows->off, window->off};
            o.way_n = 2;
          }
        }
        if (job_->markers[which].top) {
          for (const roles::Fld f : {roles::Fld::MenuTop, roles::Fld::MenuTopHolder}) {
            const en::gal::FieldLayout* const top = discovery_->bound().field(f);
            if (top != nullptr && top->off < o.root_spans[0]) o.tops[o.tops_n++] = top->off;
          }
          // Rounds 73 to 76 walked a quarter of a million objects in some 5 s, and met that limit each time.
          o.objects = lodestar::TurnSeek::kMaxObjectsPlace;
          o.kept = lodestar::TurnSeek::kMaxKeptTops;
        }
        o.shops = job_->markers[which].shops && o.way_n != 0;
        o.own = job_->markers[which].own && o.way_n != 0;
        way = o.way_n != 0 || o.tops_n != 0 || !(job_->markers[which].window || job_->markers[which].top);
        o.stage_from = static_cast<std::uint32_t>(which) * en::gal::job::kTurnStages;
      } else {
        o.roots = {static_cast<std::uint32_t>(*hud - base), desk};
        o.heading_at = heading->off;
        o.place = job_->place;
        if (!job_->markers.empty()) o.after = {job_->markers[0].from, job_->markers[0].at};
        if (o.place[0] != 0) {
          // Every object met is looked into: round 69 read a fifth of a million of them in 18 s.
          o.objects = lodestar::TurnSeek::kMaxObjectsPlace;
          o.walk_most_us = 180'000'000;
        }
      }
      o.save_slot = static_cast<std::uint32_t>(*save - base);
      o.sheet_word = sheet->off;
      o.clock = [](void* self) { return static_cast<en::gal::NativeSys*>(self)->now_us(); };
      o.clock_self = s_.sys;
      if (turns_ != nullptr) tell_turns();
      turns_ = new lodestar::TurnSeek(std::move(o));  // lives for the process: the reader's thread may be in the one before
      for (std::uint32_t m = 0; m < marks_seen_; ++m) turns_->mark();
      turnings_[which].seek = turns_;
      body_->set_turns(turns_);
    }
    log(Line("read").word("stage", marker ? "marker" : "turns").num("search", which + 1).flag("made", made)
            .flag("menus", menus.has_value()).flag("way", way).num("marks", marks_seen_),
        made && way ? LogLevel::Info : LogLevel::Warn);
  }

  // The report has the counts of the last search alone: those of one that the next one ends go into the log.
  void tell_turns() {
    const lodestar::TurnsFound f = turns_->found();
    turns_missed_ = turns_missed_ || f.missed;
    log(Line("read").word("stage", "marker_ended").num("search", turns_tried_ - 1).num("reached", f.stage).flag("missed", f.missed)
            .num("followed", f.followed).num("holders", f.holders).num("stirs", f.stirs).num("looks", f.looks).num("bytes", f.bytes)
            .flag("full", f.full),
        f.missed || f.full ? LogLevel::Warn : LogLevel::Info);
  }

  // The thirtieth round's tape (plan 12, "the narrow tape"; the owner's words of 2026-12-07, Engine's K81 and K82).
  // Round 29's tape read sixteen thousand targets in turn, each once in some twenty seconds, because a copy in the
  // loaded world costs by the copy and not by the byte (WHY§1147). This one reads few things, whole, at every look
  // (twenty looks a second where the copies allow it):
  //   the stretch of the characters manager with the summon fields, the list behind it and what the list holds;
  //   the view behind the camera's pointer (the matrix and the field of view);
  //   the main player's parts 16 and 18, and what stands behind part 18's pointers at 0x40 and 0xA0 (round 29's
  //     leads for speech: fields there read one more in each talk, the muted ones too);
  //   the five lead statics of round 29 (speech_a to speech_e), 4 KiB each, and what stands behind 0x30 of the
  //     first and 0x148 of the second;
  //   the four nearest characters (their first bytes, with the on-screen bit) and each one's motion part (its
  //     position); of the nearest, its parts 16 and 18 as well.
  // The menus' object, the talk's lead and the main player's object are read themselves at every look, and what
  // stands behind them in turn. Everything else of round 29's roots is read in turn with the time that is left,
  // the object alone, nothing behind it.
  // The fields the layout names as numbers or pointers in those roots are named to the tape (ruling b, ii): the
  // rule takes no text out of them.
  template <class RootFn>
  void narrow_roots(lodestar::TapeSeek::Options& o, bool player, const RootFn& root) {
    namespace roles = en::gal::roles;
    using Tape = lodestar::TapeSeek;
    const std::uint64_t base = s_.sys->module_base();
    const std::uint32_t hot = Tape::kHotAlways;
    const auto field = [&](roles::Fld f) { return discovery_->bound().field(f); };
    const auto keep = [&](std::size_t at, const en::gal::FieldLayout* f, std::uint32_t from, std::uint32_t least) {
      if (f == nullptr || f->off < from) return;
      o.keep.push_back({static_cast<std::uint32_t>(at), f->off - from, std::max<std::uint32_t>(f->size, least)});
    };
    const auto hot_last = [&] { o.roots.back().hot = hot; };
    std::uint32_t families_behind = 0;
    if (const auto menus = discovery_->address(roles::Item::Menus); menus && *menus >= base) {
      (void)root(roles::info(roles::Item::Menus).id, *menus - base, 0x4000, 1, 512);
      // The thirty-fifth round: the objects behind six words of the menus' object, each at every look, so that
      // the tape reads each family of menu beside the layout's leads. (The HUD's object: after the leads, below.)
      std::uint32_t behind = 0;
      for (const std::uint32_t word : kFamiliesBehind) {
        if (!families_plan() || o.roots.size() >= Tape::kMaxRoots) break;
        o.roots.push_back({Tape::kBehind, roles::info(roles::Item::Menus).id, static_cast<std::uint32_t>(*menus - base), 0,
                           word, 0x800, 0, 0, hot});
        ++behind;
      }
      families_behind = behind;
    }
    const en::gal::FieldLayout* motion = field(roles::Fld::PartsMotion);
    const std::uint32_t motion_part = motion != nullptr ? motion->off / 8 : 0xFFFF'FFFFu;
    std::uint32_t leads = 0;
    const auto lead = [&](std::string_view label, std::uint32_t span, std::uint32_t depth, std::uint32_t share,
                          bool every) -> const en::gal::ItemEntry* {
      const en::gal::ItemEntry* item = discovery_->layout().find_item(label);
      const bool ok = item != nullptr && item->kind == en::gal::IdKind::Static && item->rva % 8 == 0 &&
                      root(item->id, item->rva, span, depth, share);
      leads += ok ? 1 : 0;
      if (!ok) {
        log(Line("read").word("stage", "tape_lead").word("label", label).flag("placed", false));
        return nullptr;
      }
      if (every) hot_last();
      return item;
    };
    const en::gal::ItemEntry* talk_item = lead("talk_world", 0x4000, 1, 512, false);
    // The thirty-second round's: the talk record behind one pointer of it, at every look, its fields named so that
    // neither rule takes a reading of them away.
    // The thirty-third round on: the talk record is the backend's own reading, by the catalogue's item
    // (Item::TalkWorld, placed by the build's table); the round only asks for the world's frame ten times a second.
    if (reader_plan()) {
      body_->set_world_fast(true);
      log(Line("read").word("stage", "talk_static").flag("placed", discovery_->address(roles::Item::TalkWorld).has_value()));
    }
    // The thirty-fourth round: the talk as events. The round's own Augur, with the shipped rules and the probe's
    // rule for a line, stepped by the reader's thread over each of its frames. The offer to talk is the backend's
    // own reading, by the catalogue's items (Item::SpeechA, Item::SpeechB, placed by the build's table).
    if (events_plan()) {
      const bool offer_a = discovery_->address(roles::Item::SpeechA).has_value();
      const bool offer_b = discovery_->address(roles::Item::SpeechB).has_value();
      if (events_ == nullptr) events_ = new en::shell::TalkEvents();  // lives for the process
      body_->set_events(events_);
      log(Line("read").word("stage", "events").num("rules", events_->rules()).flag("line_rule", events_->line_rule())
              .flag("offer_a", offer_a).flag("offer_b", offer_b));
    }
    // The thirty-fifth round: the leads for the menus by family, read by the backend through the layout at each of
    // the reader's frames, and the talk's second end (the offer's return) told beside Augur's events.
    if (families_plan()) {
      body_->set_world_menu_leads(true);
      events_->tell_free(true);
      std::uint32_t bound = 0;
      for (std::size_t i = 0; i < roles::kMenuLeadCount; ++i) {
        const auto f = static_cast<roles::Fld>(static_cast<std::size_t>(roles::Fld::MenuUp) + i);
        bound += discovery_->bound().field(f) != nullptr ? 1 : 0;
      }
      log(Line("read").word("stage", "families").num("leads_bound", bound).num("leads", roles::kMenuLeadCount));
    }
    if (lines_plan() && talk_item != nullptr) {
      o.roots.push_back({Tape::kBehind, talk_item->id, static_cast<std::uint32_t>(talk_item->rva), 0, kTalkRecordVia,
                         0x800, 0, 0, hot});
      const std::uint32_t at = static_cast<std::uint32_t>(o.roots.size() - 1);
      o.keep.push_back({at, kTalkSpeaker, 8});
      o.keep.push_back({at, kTalkLast, 8});
      o.keep.push_back({at, kTalkLine, 4});
      o.keep.push_back({at, kTalkFade, 4});
    }
    // The stretch, with the list and the listed, and the layout's three fields in it named.
    if (player) {
      std::uint32_t low = 0xFFFF'FFFFu;
      for (const roles::Fld f : {roles::Fld::SummonList, roles::Fld::SummonGroups, roles::Fld::SummonCount}) {
        if (const en::gal::FieldLayout* at = field(f)) low = std::min(low, at->off);
      }
      if (low != 0xFFFF'FFFFu) {
        const std::uint32_t from = (low & ~0xFFu) >= 0x100 ? (low & ~0xFFu) - 0x100 : 0;
        // The thirty-first round follows the list a step further: the thirtieth's tape did not reach the nodes
        // that hold the summoned characters' handles.
        o.roots.push_back({Tape::kStretch, roles::info(roles::Item::Characters).id, o.manager_slot, 0, from, 0x300,
                           speaker_plan() ? 3u : 2u, speaker_plan() ? 256u : 64u, hot});
        keep(o.roots.size() - 1, field(roles::Fld::SummonList), from, 8);
        keep(o.roots.size() - 1, field(roles::Fld::SummonGroups), from, 4);
        keep(o.roots.size() - 1, field(roles::Fld::SummonCount), from, 4);
      }
    }
    // The view behind the camera's pointer.
    const auto camera = discovery_->address(roles::Item::Camera);
    if (const en::gal::FieldLayout* view = field(roles::Fld::View); camera && *camera >= base && view != nullptr) {
      o.roots.push_back({Tape::kBehind, roles::info(roles::Item::Camera).id,
                         static_cast<std::uint32_t>(*camera - base), 0, view->off, 0x100, 0, 0, hot});
      keep(o.roots.size() - 1, field(roles::Fld::ViewMatrix), 0, 64);
      keep(o.roots.size() - 1, field(roles::Fld::ViewFov), 0, 4);
    }
    if (player) {
      o.roots.push_back({Tape::kPlayer, 0, 0, 0, 0, 0x2000, 1, 512, 0});
      if (o.parts_at != 0) {
        o.roots.push_back({Tape::kPart, 0, 0, 16, 0, 0x1000, 0, 0, hot});
        o.roots.push_back({Tape::kPart, 0, 0, 18, 0, 0x1000, 0, 0, hot});
        o.roots.push_back({Tape::kPartBehind, 0, 0, 18, 0x40, 0x800, 0, 0, hot});
        o.roots.push_back({Tape::kPartBehind, 0, 0, 18, 0xA0, 0x800, 0, 0, hot});
        // The part with the main player's position, its first bytes: where the player stands, at every look.
        if (motion_part < Tape::kMaxParts && motion_part != 16 && motion_part != 18) {
          o.roots.push_back({Tape::kPart, 0, 0, motion_part, 0, 0x100, 0, 0, hot});
          keep(o.roots.size() - 1, field(roles::Fld::Pos), 0, 12);
        }
      }
    }
    // The five lead statics, and what stands behind a pointer of the first two.
    // The thirty-first round names the fields the thirtieth found in them (WHY§1157, WHY§1158), so that neither the
    // noise rule nor the text rule takes a reading of them away, and takes the character at hand from the second.
    constexpr std::uint32_t kStoreBytes = 0xEC4, kStoreBlocks = 0xF08, kStoreNext = 0xF18;
    for (const std::string_view label : {"speech_a", "speech_b", "speech_c", "speech_d", "speech_e"}) {
      const en::gal::ItemEntry* item = lead(label, 0x1000, 0, 0, true);
      const std::uint32_t at = static_cast<std::uint32_t>(o.roots.size() - 1);
      if (item != nullptr && speaker_plan()) {
        if (label == "speech_a") {
          o.keep.push_back({at, kPromptAt, 4});
          o.keep.push_back({at, kPromptShown, 4});
        } else if (label == "speech_b") {
          o.keep.push_back({at, kHandAt, 8});
          o.hand_rva = static_cast<std::uint32_t>(item->rva);
          o.hand_offset = kHandAt;
        } else if (label == "speech_d") {
          o.keep.push_back({at, kStoreBytes, 4});
          o.keep.push_back({at, kStoreBlocks, 4});
          o.keep.push_back({at, kStoreNext, 8});
        }
      }
      // The thirty-second round drops the older root behind the character at hand: it read the character first,
      // so the hand slot's wider root stood as its alias outside the talks (the thirty-first round's fault).
      const std::uint32_t behind = label == "speech_a" ? 0x30u : label == "speech_b" && !lines_plan() ? kHandAt : 0u;
      if (item != nullptr && behind != 0 && o.roots.size() < Tape::kMaxRoots) {
        o.roots.push_back({Tape::kBehind, item->id, static_cast<std::uint32_t>(item->rva), 0, behind, 0x800, 0, 0, hot});
      }
    }
    // The thirty-fifth round: the HUD's object at every look, its first 4 KiB. After the leads, so that a lead
    // whose static is the HUD's own keeps its root (a root is one static's): that root is then read at every look
    // instead, and stands for the HUD's.
    if (families_plan()) {
      bool hud_root = false;
      if (const auto hud = discovery_->address(roles::Item::Hud); hud && *hud >= base) {
        const auto rva = static_cast<std::uint32_t>(*hud - base);
        if (root(roles::info(roles::Item::Hud).id, rva, 0x1000, 0, 0)) {
          hot_last();
          hud_root = true;
        } else {
          for (Tape::Root& r : o.roots) {
            if (r.kind == Tape::kStatic && r.rva == rva) {
              r.hot = hot;
              hud_root = true;
            }
          }
        }
      }
      log(Line("read").word("stage", "tape_families").num("behind", families_behind).flag("hud", hud_root));
    }
    // The thirty-first round's: the static whose object held a summoned character's handle while it stood (the
    // thirtieth round's tape, read in turn then), now at every look with what its pointers lead to.
    if (speaker_plan()) {
      const en::gal::ItemEntry* table = lead("handle_a", 0x1000, 1, 64, true);
      // The thirty-second round names the first records' handles in it (the thirty-first's lead).
      for (std::uint32_t n = 0; lines_plan() && table != nullptr && n < kTableKept; ++n) {
        o.keep.push_back({static_cast<std::uint32_t>(o.roots.size() - 1), kTableHandle + n * kTableRecord, 8});
      }
    }
    // And the character at hand, held through the talk (the thirtieth round read the other NPC instead: WHY§1160):
    // 8 KiB of it with what its pointers lead to, and every part of it, the first KiB each, 4 KiB of parts 16 and 18.
    if (speaker_plan() && player && o.parts_at != 0 && o.hand_rva != 0) {
      const std::uint32_t slot = static_cast<std::uint32_t>(Tape::kHandSlot);
      o.roots.push_back({Tape::kNearOne, 0, 0, slot, 0, 0x2000, 1, 32, hot});
      keep(o.roots.size() - 1, field(roles::Fld::ChrHandle), 0, 8);
      if (const en::gal::FieldLayout* screen = field(roles::Fld::ChrOnScreen)) {
        o.keep.push_back({static_cast<std::uint32_t>(o.roots.size() - 1), screen->off & ~3u, 4});
      }
      for (std::uint32_t i = 0; i < Tape::kMaxParts && o.roots.size() < Tape::kMaxRoots; ++i) {
        const std::uint32_t span = i == motion_part ? 0x100u : (i == 16 || i == 18) ? 0x1000u : 0x400u;
        o.roots.push_back({Tape::kNearPart, 0, 0, slot, i, span, 0, 0, hot});
        if (i == motion_part) keep(o.roots.size() - 1, field(roles::Fld::Pos), 0, 12);
        // The thirty-second round names the speaker's part 10 (the bytes that move with each line; whom it speaks
        // to) and, in part 16, what the body does.
        const std::uint32_t at = static_cast<std::uint32_t>(o.roots.size() - 1);
        if (lines_plan() && i == kSpeakPart && i != motion_part) {
          o.keep.push_back({at, kSpeakBytes, 4});
          o.keep.push_back({at, kSpeakTo, 8});
        }
        if (lines_plan() && i == kBodyPart && i != motion_part) o.keep.push_back({at, kBodyDoes, 8});
      }
    }
    // The nearest characters: each one's first bytes, its motion part and its parts 16 and 18 (the main player's
    // moved with the talks; the one spoken to has a slot, since the two nearest always have one).
    // Where the job's own watch has one of them, that root stands for it, at the greater extent of the two: a second
    // root of the same object would be the first one's alias.
    const auto near_root = [&](std::uint32_t kind, std::uint32_t slot, std::uint32_t part, std::uint32_t span) {
      for (std::size_t r = 0; r < o.roots.size(); ++r) {
        Tape::Root& have = o.roots[r];
        if (have.kind != kind || have.part != slot || have.offset != part) continue;
        have.span = std::max(have.span, span);
        return r;
      }
      o.roots.push_back({kind, 0, 0, slot, part, span, 0, 0, hot});
      return o.roots.size() - 1;
    };
    for (std::uint32_t slot = 0; player && o.parts_at != 0 && slot < Tape::kNearSlots; ++slot) {
      const std::size_t one = near_root(Tape::kNearOne, slot, 0, 0x400);
      keep(one, field(roles::Fld::ChrHandle), 0, 8);
      if (const en::gal::FieldLayout* screen = field(roles::Fld::ChrOnScreen)) {
        o.keep.push_back({static_cast<std::uint32_t>(one), screen->off & ~3u, 4});
      }
      if (motion_part < Tape::kMaxParts) {
        keep(near_root(Tape::kNearPart, slot, motion_part, 0x100), field(roles::Fld::Pos), 0, 12);
      }
      (void)near_root(Tape::kNearPart, slot, 16, 0x400);
      (void)near_root(Tape::kNearPart, slot, 18, 0x400);
    }
    // Everything else of round 29's roots, the object alone, in turn: the other three leads, the main player's
    // other parts, the named managers, the other items and every other static the round saw.
    for (const std::string_view label : {"sound_world", "sound", "lips"}) (void)lead(label, 0x1000, 0, 0, false);
    for (std::uint32_t i = 0; player && o.parts_at != 0 && i < Tape::kMaxParts && o.roots.size() < Tape::kMaxRoots; ++i) {
      if (i != 16 && i != 18 && i != motion_part) o.roots.push_back({Tape::kPart, 0, 0, i, 0, 0x1000, 0, 0, 0});
    }
    for (const lodestar::ManagerFound& m : held_.managers) {
      if (m.status == en::gal::derive::Status::Derived) (void)root(m.id, m.rva, 0x1000, 0, 0);
    }
    for (const roles::Item item : {roles::Item::WorldClock, roles::Item::SaveData, roles::Item::GameState}) {
      if (const auto at = discovery_->address(item); at && *at >= base) {
        (void)root(roles::info(item).id, *at - base, 0x1000, 0, 0);
      }
    }
    for (const lodestar::NewStatic& n : held_.held) (void)root(0, n.rva, 0x1000, 0, 0);
    log(Line("read").word("stage", "tape_narrow").num("leads", leads).num("named", o.keep.size()));
  }

  // The marks the tape has not had yet, each with its time, each once: the tape is made at the save's loading or
  // at the first mark, whichever the round reaches first.
  void tape_marks() {
    for (; tape_ != nullptr && tape_marks_ < marks_seen_; ++tape_marks_) tape_->mark(marks_kept_[tape_marks_]);
  }

  // The files a round writes as it goes, lodestar-tape.bin, a head's job's lodestar-points.bin and the compass's
  // lodestar-turns.bin in probe\: each
  // made anew with the round's first bytes and appended to after. Bytes a file refused are kept and tried again with
  // the next.
  struct Written {
    const wchar_t* name;
    const char* label;
    std::vector<std::byte> waiting;  // not yet in the file
    bool made = false;               // the file was made
    std::uint64_t failures = 0;      // the writes it refused
  };
  void write_tape() {
    if (tape_ != nullptr) write_more(tape_written_, tape_->drain());
    if (points_ != nullptr) write_more(points_written_, points_->drain());
    for (Turning& t : turnings_) {
      if (t.seek != nullptr) write_more(t.written, t.seek->drain());
    }
  }
  void write_more(Written& to, const std::vector<std::byte>& more) {
    if (more.empty() && to.waiting.empty()) return;
    to.waiting.insert(to.waiting.end(), more.begin(), more.end());
    const std::wstring path = folder_ + L"\\" + to.name;
    HANDLE f = CreateFileW(path.c_str(), to.made ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           to.made ? OPEN_EXISTING : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    std::size_t done = 0;
    if (f != INVALID_HANDLE_VALUE) {
      to.made = true;
      while (done < to.waiting.size()) {
        const DWORD want = static_cast<DWORD>(std::min<std::size_t>(to.waiting.size() - done, std::size_t{1} << 20));
        DWORD wrote = 0;
        if (!WriteFile(f, to.waiting.data() + done, want, &wrote, nullptr) || wrote == 0) break;
        done += wrote;
      }
      CloseHandle(f);
    }
    to.waiting.erase(to.waiting.begin(), to.waiting.begin() + static_cast<std::ptrdiff_t>(done));
    if (!to.waiting.empty() && to.failures++ % 30 == 0) {
      log(Line("read").word(to.label, "lost").num("failures", to.failures).num("waiting", to.waiting.size()),
          LogLevel::Error);
    }
  }

  // The twenty-fifth round's two searches (plan 7), made at the first mark: for the camera's matrix, in the
  // camera's object and what it points to; and for where the game lists the near characters whose type is not the
  // commonest, in the characters manager's object and what it points to.
  void make_seeks() {
    if (seeks_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    seeks_tried_ = true;
    namespace roles = en::gal::roles;
    const std::uint64_t base = s_.sys->module_base();
    const auto camera = discovery_->address(roles::Item::Camera);
    const auto chars = discovery_->address(roles::Item::Characters);
    if (camera && *camera >= base) {
      camera_ = new lodestar::CameraSeek(  // lives for the process
          lodestar::CameraSeek::Options{&s_.sys->image(), static_cast<std::uint32_t>(*camera - base)});
      body_->set_camera(camera_);
    }
    if (chars && *chars >= base) {
      handles_ = new lodestar::HandleSeek(  // lives for the process
          lodestar::HandleSeek::Options{&s_.sys->image(), static_cast<std::uint32_t>(*chars - base)});
      body_->set_handles(handles_);
    }
    log(Line("read").word("stage", "seeks").flag("camera", camera_ != nullptr).flag("handles", handles_ != nullptr));
  }

  // The twenty-sixth round's two parts (plan 8), made at the first mark: the camera as the reader reads it through
  // the layout, counted as the twenty-fifth round's search counted its candidates (no reads of its own); and the
  // look at the set of players behind the characters manager's pointer, by the layout's own offsets.
  void make_sets() {
    if (seeks_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    seeks_tried_ = true;
    namespace roles = en::gal::roles;
    const std::uint64_t base = s_.sys->module_base();
    camera_watch_ = new lodestar::CameraWatch();  // lives for the process
    body_->set_camera_watch(camera_watch_);
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* set = discovery_->bound().field(roles::Fld::PlayerSet);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* handle = discovery_->bound().field(roles::Fld::ChrHandle);
    const en::gal::FieldLayout* type = discovery_->bound().field(roles::Fld::ChrType);
    if (chars && *chars >= base && set != nullptr && main != nullptr && handle != nullptr && type != nullptr) {
      lodestar::SetSeek::Options o;
      o.image = &s_.sys->image();
      o.image_base = base;
      o.image_size = s_.sys->image().size();
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.set_word = set->off;
      o.main_player_word = main->off;
      o.handle_at = handle->off;
      o.type_at = type->off;
      players_ = new lodestar::SetSeek(o);  // lives for the process
      body_->set_players(players_);
      if (plan_ == w::kPlanTalk) {
        // The words after the pointer to the set, up to 256 bytes of them, each looked at as the set is; two of
        // them told by their values.
        lodestar::ListsSeek::Options l;
        l.image = o.image;
        l.image_base = o.image_base;
        l.image_size = o.image_size;
        l.manager_slot = o.manager_slot;
        l.first_word = set->off + 8;
        l.main_player_word = main->off;
        l.handle_at = handle->off;
        l.type_at = type->off;
        l.value_words = {set->off + kListsValueA, set->off + kListsValueB};
        lists_ = new lodestar::ListsSeek(l);  // lives for the process
        body_->set_lists(lists_);
      }
    }
    if (plan_ == w::kPlanTalk) {
      // The talk: the menus' open kinds by the layout, their line's bit by the layout's own table of names, and
      // the talk's number beside them. With no such bit named, no text is searched for.
      const auto menus = discovery_->address(roles::Item::Menus);
      const en::gal::FieldLayout* kinds = discovery_->bound().field(roles::Fld::OpenKinds);
      if (menus && *menus >= base && kinds != nullptr) {
        lodestar::TalkSeek::Options t;
        t.image = &s_.sys->image();
        t.image_base = base;
        t.image_size = s_.sys->image().size();
        t.menus_slot = static_cast<std::uint32_t>(*menus - base);
        t.kinds_at = kinds->off;
        t.number_at = kTalkNumberAt;
        if (const en::gal::BitsTable* names = discovery_->layout().find_bits(kinds->bits_table)) {
          for (const auto& [bit, name] : names->values) {
            if (name == "subtitle") t.line_bit = bit;
          }
        }
        talk_ = new lodestar::TalkSeek(t);  // lives for the process
        body_->set_talk(talk_);
        log(Line("read").word("stage", "talk").flag("made", true).flag("line_bit", t.line_bit != 0));
      }
    }
    log(Line("read").word("stage", "sets").flag("camera", true).flag("players", players_ != nullptr)
            .flag("lists", lists_ != nullptr).flag("talk", talk_ != nullptr));
  }

  // The scan by phases (plan 4), from the first mark on. Its targets: the named managers' objects and the build's
  // own statics' (their first 4 KiB), the main player's object (2 KiB) and each of its parts (1 KiB), in the
  // phases the states are set in; and every static's object (8 KiB), once in each of the four phases the place is
  // told by. Its patterns, in the order of the report's words for them.
  void make_phase() {
    if (phase_ != nullptr || phase_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    phase_tried_ = true;
    namespace roles = en::gal::roles;
    using Scan = lodestar::PhaseScan;
    const std::uint64_t base = s_.sys->module_base();
    const auto chars = discovery_->address(roles::Item::Characters);
    const en::gal::FieldLayout* main = discovery_->bound().field(roles::Fld::MainPlayer);
    const en::gal::FieldLayout* parts = discovery_->bound().field(roles::Fld::ChrParts);
    Scan::Options o;
    o.base = base;
    o.image_size = s_.sys->image().size();
    o.image = &s_.sys->image();
    // The twenty-third round's plan copies in more phases, and the statics' objects several times a phase in
    // their first 4 KiB (8 KiB reached far into their neighbours, and one copy a moment told nothing apart), at
    // the travels' stands and in the menu's phases.
    const bool menus = plan_ == w::kPlanMenus;
    const bool talk = plan_ == w::kPlanTalk;
    const bool sets = plan_ == w::kPlanSets;
    const bool camera = plan_ == w::kPlanCamera || sets || talk;  // no static's object but the named ones
    const bool twice = plan_ == w::kPlanTwice || menus;  // the statics' objects in every pass, 4 KiB each
    const std::uint32_t states = talk    ? kTalkStates
                                 : sets  ? kSetsStates
                                 : camera ? kCameraStates
                                 : menus ? kMenusStates
                                 : twice ? kTwiceStates
                                         : kTourStates;
    const std::uint32_t places = menus ? kMenusWide : twice ? kTwiceWide : kTourPlaces;
    const std::uint32_t place_span = twice ? 0x1000u : 0x2000u;
    std::uint32_t managers = 0, statics = 0;
    for (const lodestar::ManagerFound& m : held_.managers) {
      if (m.status != en::gal::derive::Status::Derived) continue;
      o.targets.push_back({Scan::kStatic, m.id, m.rva, 0, kTourManagers, 0x1000, states, false});
      ++managers;
    }
    for (const roles::Item item : {roles::Item::WorldClock, roles::Item::SaveData, roles::Item::GameState}) {
      const auto at = discovery_->address(item);
      if (!at) continue;
      const auto rva = static_cast<std::uint32_t>(*at - base);
      if (named_at(rva)) continue;
      o.targets.push_back({Scan::kStatic, roles::info(item).id, rva, 0, kTourManagers, 0x1000, states, false});
      ++managers;
    }
    if (chars && main != nullptr) {
      o.manager_slot = static_cast<std::uint32_t>(*chars - base);
      o.main_player_word = main->off;
      o.parts_at = parts != nullptr ? parts->off : 0;
      o.targets.push_back({Scan::kPlayer, 0, 0, 0, kTourPlayer, 0x800, states, false});
      for (std::uint32_t i = 0; parts != nullptr && i < Scan::kMaxParts; ++i) {
        o.targets.push_back({Scan::kPart, 0, 0, i, kTourPlayer, 0x400, states, false});
      }
    }
    // Every static's object for the place: the build's own statics first (the catalogue's items that the layout
    // or a recipe places, the field area's among them where it is found), then the accessor's.
    std::vector<std::uint32_t> placed;
    for (std::size_t i = 0; !camera && i < roles::kItemCount; ++i) {
      const auto item = static_cast<roles::Item>(i);
      const roles::ItemInfo& info = roles::info(item);
      const auto at = info.kind == roles::ItemKind::Function ? std::nullopt : discovery_->address(item);
      if (!at || *at < base) continue;
      const auto rva = static_cast<std::uint32_t>(*at - base);
      if (std::find(placed.begin(), placed.end(), rva) != placed.end()) continue;
      placed.push_back(rva);
      o.targets.push_back({Scan::kStatic, info.id, rva, 0, kTourStatics, place_span, places, !twice});
      ++statics;
    }
    for (const lodestar::StaticFound& st : lodestar::all_statics(found_.accessor)) {
      if (camera || o.targets.size() >= Scan::kMaxTargets) break;
      if (std::find(placed.begin(), placed.end(), st.rva) != placed.end()) continue;
      o.targets.push_back({Scan::kStatic, 0, st.rva, 0, kTourStatics, place_span, places, !twice});
      ++statics;
    }
    Scan::Pattern menu{Scan::kLevel, kTourManagers, kTourMenu, kTourQuiet, {}};
    Scan::Pattern mounted{Scan::kLevel, kTourPlayer, kTourMounted, kTourQuiet, {}};
    Scan::Pattern locked{Scan::kLevel, kTourPlayer, kTourLocked, kTourQuiet | kTourBack, {}};
    // The loading screens so far: none in the sprints, one at the other grace, two back at the first.
    Scan::Pattern loadings{Scan::kCount, kTourManagers, (1u << 2) | kTourThere | kTourBack, 0, {}};
    loadings.count[6] = 1;
    loadings.count[7] = 2;
    Scan::Pattern place{Scan::kLevel, kTourStatics, kTourThere, kTourQuiet | kTourBack, {}, true};
    if (twice) {
      // Each state twice, against the four quiet phases; the loading screens none to four over the five stands
      // of the travels; the place: the other grace twice against the first three times.
      menu = Scan::Pattern{Scan::kLevel, kTourManagers, kTwiceMenu, kTwiceQuiet, {}};
      mounted = Scan::Pattern{Scan::kLevel, kTourPlayer, kTwiceMounted, kTwiceQuiet, {}};
      locked = Scan::Pattern{Scan::kLevel, kTourPlayer, kTwiceLocked, kTwiceQuiet, {}};
      loadings = Scan::Pattern{Scan::kCount, kTourManagers, kTwicePlaces, 0, {}};
      loadings.count[8] = 1;
      loadings.count[9] = 2;
      loadings.count[10] = 3;
      loadings.count[11] = 4;
      place = Scan::Pattern{Scan::kLevel, kTourStatics, kTwiceThere, kTwiceHere, {}, true};
    }
    if (menus) {
      // A state against every other phase from the levels' on. "A menu is open" is one value in the three menus'
      // phases; in the statics' objects against the phases they are copied in. The loading screens: none at the
      // last stand on foot, one at the other grace, two back at the first. The place is not this round's: its
      // pattern keeps its place in the report's words and is tried on nothing.
      menu = Scan::Pattern{Scan::kLevel, kTourManagers, kMenusMenu, kMenusAll & ~kMenusMenu, {}};
      mounted = Scan::Pattern{Scan::kLevel, kTourPlayer, kMenusMounted, kMenusAll & ~kMenusMounted, {}};
      locked = Scan::Pattern{Scan::kLevel, kTourPlayer, kMenusLocked, kMenusAll & ~kMenusLocked, {}};
      loadings = Scan::Pattern{Scan::kCount, kTourManagers, (1u << 9) | (1u << 11) | (1u << 12), 0, {}};
      loadings.count[11] = 1;
      loadings.count[12] = 2;
      place = Scan::Pattern{Scan::kLevel, kNoGroup, kMenusThere, kMenusQuiet, {}, true};
    }
    if ((sets || talk) && chars) {
      // The characters manager's whole object, as windows, once in each of eight phases (the sets), or of the
      // five from the spirit's spot on (the talk).
      for (std::uint32_t i = 0; i < kSetsWindowCount && o.targets.size() < Scan::kMaxTargets; ++i) {
        Scan::Target t{Scan::kStatic, roles::info(roles::Item::Characters).id, static_cast<std::uint32_t>(*chars - base),
                       0, kSetsWindows, kSetsWindow, talk ? kTalkFar : kSetsFar, true};
        t.skip = i * kSetsWindow;
        o.targets.push_back(t);
      }
    }
    if (camera) {
      // A menu up (any of the three) and mounted, each against every other phase before the spirit; the patterns
      // this round has no use for keep their places in the report's words and are tried on nothing.
      menu = Scan::Pattern{Scan::kLevel, kTourManagers, kCameraMenu, kCameraBefore & ~kCameraMenu, {}};
      mounted = Scan::Pattern{Scan::kLevel, kTourPlayer, kCameraMounted, kCameraStates & ~kCameraMounted, {}};
      locked.group = kNoGroup;
      loadings.group = kNoGroup;
      place.group = kNoGroup;
    }
    Scan::Pattern mounted_managers = mounted, locked_managers = locked;
    mounted_managers.group = kTourManagers;
    locked_managers.group = camera ? kNoGroup : kTourManagers;
    o.patterns = {menu, mounted, locked, loadings, place, mounted_managers, locked_managers};
    if (camera) {
      // The spirit summoned, and the invader met: what the named objects (the characters manager's among them)
      // hold then and at no time before.
      Scan::Pattern none = locked;
      none.group = kNoGroup;
      o.patterns.push_back(none);  // the menu among the statics
      o.patterns.push_back(none);  // the loading screens among the statics
      if (sets) {
        // In the manager's whole object: a spirit there against the stands without one at the same grace; the
        // invader there against every phase copied before it. In the named objects: both talks against the
        // quiet stands and the mount. Mounted, in the player's object, against every phase but the one in which
        // the tester gets on.
        o.patterns[0].group = kNoGroup;
        o.patterns[1] = Scan::Pattern{Scan::kLevel, kTourPlayer, kSetsMounted, kSetsStates & ~kSetsMounted & ~(1u << 9), {}};
        o.patterns[5] = o.patterns[1];
        o.patterns[5].group = kTourManagers;
        o.patterns.push_back(Scan::Pattern{Scan::kLevel, kSetsWindows, kSetsSummoned, kSetsQuiet, {}});
        o.patterns.push_back(Scan::Pattern{Scan::kLevel, kSetsWindows, kSetsInvaded, kSetsFar & ~kSetsInvaded, {}});
        o.patterns.push_back(Scan::Pattern{Scan::kLevel, kTourManagers, kSetsTalk, kSetsQuiet | kSetsMounted, {}});
      } else if (talk) {
        // The spirit and the invader, each against the copies taken at its own spot without it: in the manager's
        // whole object, and in the player's object and its parts. A talk against the stands in the Hold and the
        // other places' stands: in the named objects, and in the player's object and its parts. And who is
        // spoken to: the first NPC's two talks against the stands and the talk with the second, as a number.
        for (Scan::Pattern& p : o.patterns) p.group = kNoGroup;
        Scan::Pattern summoned{Scan::kLevel, kSetsWindows, kTalkSummoned, kTalkNoSpirit, {}};
        Scan::Pattern invaded{Scan::kLevel, kSetsWindows, kTalkInvaded, kTalkFar & ~kTalkInvaded, {}};
        Scan::Pattern talking{Scan::kLevel, kTourManagers, kTalkOn, kTalkQuiet | kTalkNoSpirit | kTalkChurch, {}};
        Scan::Pattern first{Scan::kLevel, kTourManagers, kTalkFirst, 1u << 3, {}, true};
        for (Scan::Pattern* p : {&summoned, &invaded, &talking, &first}) p->also = kTourPlayer;
        o.patterns.push_back(summoned);
        o.patterns.push_back(invaded);
        o.patterns.push_back(talking);
        o.patterns.push_back(first);
      } else {
        o.patterns.push_back(Scan::Pattern{Scan::kLevel, kTourManagers, kCameraSummoned, kCameraBefore, {}});
        o.patterns.push_back(Scan::Pattern{Scan::kLevel, kTourManagers, kCameraInvaded, kCameraBefore, {}});
      }
    }
    if (twice) {
      // The twenty-second round found neither the menu's state nor a count of loading screens in the named
      // objects: this round looks for both in every static's object as well.
      Scan::Pattern menu_statics = menu, loadings_statics = loadings;
      menu_statics.group = kTourStatics;
      loadings_statics.group = kTourStatics;
      if (menus) menu_statics.off = kMenusWide & ~kMenusMenu;  // the phases the statics' objects are copied in
      o.patterns.push_back(menu_statics);
      o.patterns.push_back(loadings_statics);
    }
    const std::size_t targets = o.targets.size();
    phase_ = new lodestar::PhaseScan(std::move(o));  // lives for the process
    body_->set_phase(phase_);
    log(Line("read").word("stage", "phase_scan").flag("made", true).num("targets", targets)
            .num("managers", managers).num("statics", statics).flag("player", chars && main != nullptr)
            .num("mark", marks_seen_));
  }

  // The parts watch in the sheet's plan, from the first mark to the third: the stand and the ride or run (its
  // walk). It is the second reading of the position beside the reader's, in one run (WHY§614). It ends with the
  // ride: the tester's death makes a new main player, at which the watch starts over and would forget the ride.
  void make_parts_for_sheet() {
    if (parts_ != nullptr || parts_tried_ || body_ == nullptr || discovery_ == nullptr) return;
    namespace roles = en::gal::roles;
    const auto chars = discovery_->address(roles::Item::Characters);
    if (main_player_word_ == 0 || parts_holder_at_ == 0 || !chars) return;
    parts_tried_ = true;
    lodestar::PartsWatch::Options o;
    o.player_word = main_player_word_;
    o.holder_at = parts_holder_at_;
    o.base = s_.sys->module_base();
    o.image_size = s_.sys->image().size();
    o.manager_slot = static_cast<std::uint32_t>(*chars - s_.sys->module_base());
    o.image = &s_.sys->image();
    o.still_a = 0;
    o.walk = 1;
    o.hit = 4;      // phases it never comes to
    o.heal = 4;
    o.still_b = 5;
    parts_ = new lodestar::PartsWatch(o);  // lives for the process
    for (std::uint32_t m = kSurveyMark; m < marks_seen_; ++m) parts_->mark(s_.sys->now_us());
    body_->set_parts(parts_);
    log(Line("read").word("stage", "parts").flag("made", true).num("player_word", o.player_word)
            .num("holder_at", o.holder_at).flag("by_layout", true).num("mark", marks_seen_));
  }

  // What each task of the sheet's plan gathered, for the launcher's panel (the owner's wish, 2026-11-24): judged
  // from the reader's own frames once the task's mark has come, and again at every report, so that a verdict may
  // still mend. The spans are the marks so far: 1 the stand, 2 the ride, 3 the death, 4 the last stand.
  void judge() {
    std::uint32_t word = 0;
    const auto by = [](const std::vector<std::uint32_t>& v, std::size_t span) {
      return span < v.size() ? v[span] : 0u;
    };
    const auto say = [&](std::uint32_t mark, bool ok) {
      word = w::with_gathered(word, mark, ok ? w::kGathered : w::kNotGathered);
    };
    if (plan_ == w::kPlanStay && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The stay's plan (the twenty-first round). Its spans are the marks so far: 1 the stand, 2 the death, 3 the
      // stay.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      std::array<std::uint32_t, 3> passes{};
      if (sheet_ != nullptr) {
        const lodestar::SheetFound sheet = sheet_->found();
        for (std::size_t i = 0; i < passes.size() && i < sheet.phase_passes.size(); ++i) passes[i] = sheet.phase_passes[i];
      }
      // The load: at its mark a save was loaded and the main player was there.
      if (marks_seen_ >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);
      // The stand: the main player was there and kept still, and the sheet scan made two passes or more.
      if (marks_seen_ >= 2) {
        say(2, by(f.player_by, 1) >= 5 && by(f.pos_frames_by, 1) >= 5 && by(f.pos_moved_by, 1) == 0 && passes[0] >= 2);
      }
      // The death: the main player's health read nothing in some frame up to its mark, and it is back with health.
      if (marks_seen_ >= kStayDeathMark && by(f.calls_by, kStayDeathMark) != 0) {
        std::uint32_t zero = 0;
        for (std::size_t span = 0; span < kStayDeathMark; ++span) zero += by(f.hp_zero_by, span);
        say(kStayDeathMark, zero != 0 && at(kStayDeathMark).player && at(kStayDeathMark).has_hp &&
                                at(kStayDeathMark).hp != 0);
      }
      // The stay: the main player was in the world for half of it or more, the sheet scan went on, and the report
      // as last written holds the watch's own reading of the clock's minutes and of the play time's rise.
      if (marks_seen_ >= kStayEndMark) {
        const std::uint32_t calls = by(f.calls_by, 3);
        say(kStayEndMark, calls >= 8 && by(f.player_by, 3) * 2 >= calls && passes[2] >= 3 && stay_clock_ && stay_play_);
      }
    }
    if (plan_ == w::kPlanTour && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The tour's plan (the twenty-second round). A state the tester confirms is read in the seconds after its
      // mark, so its verdict is given once the next mark has come, and not before: a verdict that turned from
      // "Not gathered" to "Got it" after its task's end confused the tester in the twenty-first round.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::PhaseFound scan = phase_ != nullptr ? phase_->found() : lodestar::PhaseFound{};
      const auto copies = [&](std::size_t phase) { return by(scan.copies_by, phase); };
      const auto once = [&](std::size_t phase) { return by(scan.once_by, phase); };
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      if (m >= 3) say(2, copies(1) != 0);                                           // the menu open
      if (m >= 4) say(3, copies(2) != 0);                                           // the menu closed
      // The sprints and the spell: the reader's focus or stamina changed in a frame of the span.
      // (One frame is enough: away from a fight the game spends no stamina on a sprint or a roll, so a tester at
      // a quiet grace changes the focus alone, by a spell or a skill, once or twice. The twenty-second round asked
      // for three frames and said "Not gathered" of a task that was done.)
      if (m >= 4) say(4, f.fp_frames != 0 && by(f.fp_changes_by, 3) + by(f.stamina_changes_by, 3) >= 1);
      if (m >= 6) say(5, copies(4) != 0);                                           // mounted
      if (m >= 7) say(6, by(f.player_by, 6) != 0);                                  // on foot again
      if (m >= 8) say(7, copies(6) != 0 && once(6) != 0);                           // the other grace
      if (m >= 9) say(8, copies(7) != 0 && once(7) != 0);                           // back at the first
      if (m >= 10) say(9, copies(8) != 0);                                          // locked on
      if (m >= 11) say(10, by(f.calls_by, 10) != 0);                                // released
      // The death: the main player's health read nothing in some frame up to its mark, and it is back with health.
      if (m >= kTourDeathMark && by(f.calls_by, kTourDeathMark) != 0) {
        std::uint32_t zero = 0;
        for (std::size_t span = 0; span < kTourDeathMark; ++span) zero += by(f.hp_zero_by, span);
        say(kTourDeathMark, zero != 0 && at(kTourDeathMark).player && at(kTourDeathMark).has_hp &&
                                at(kTourDeathMark).hp != 0);
      }
      // The stay: as the stay's plan's, on what the report as last written holds of the watch's own readings.
      if (m >= kTourEndMark) {
        const std::uint32_t calls = by(f.calls_by, kTourEndMark - 1);
        say(kTourEndMark, calls >= 8 && by(f.player_by, kTourEndMark - 1) * 2 >= calls && stay_clock_ && stay_play_);
      }
    }
    if ((plan_ == w::kPlanTwice || plan_ == w::kPlanMenus) && body_ != nullptr && backend_ != nullptr &&
        marks_seen_ != 0) {
      // The states twice (the twenty-third round) and the menus (the twenty-fourth): fifteen marks each, the
      // load, the level, twelve states and the death. A state's verdict: the scan by phases made its copies in
      // the state's phase; given once the next mark has come, and then it stays.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::PhaseFound scan = phase_ != nullptr ? phase_->found() : lodestar::PhaseFound{};
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      // The level gained: the reader's level was another in a frame of the span before the mark.
      if (m >= 2 && by(f.calls_by, 2) != 0) say(2, f.level_frames != 0 && by(f.level_changes_by, 1) != 0);
      for (std::uint32_t mark = 3; mark < kTwiceDeathMark; ++mark) {
        if (m > mark) say(mark, by(scan.copies_by, mark - 1) != 0);
      }
      if (m >= kTwiceDeathMark && by(f.calls_by, kTwiceDeathMark) != 0) {
        std::uint32_t zero = 0;
        for (std::size_t span = 0; span < kTwiceDeathMark; ++span) zero += by(f.hp_zero_by, span);
        say(kTwiceDeathMark, zero != 0 && at(kTwiceDeathMark).player && at(kTwiceDeathMark).has_hp &&
                                 at(kTwiceDeathMark).hp != 0);
      }
    }
    if (plan_ == w::kPlanCamera && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The camera (the twenty-fifth round): thirteen marks. A state's verdict comes once the next mark has come,
      // and then it stays; the last one's once the reader has looked a dozen times after it.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::CameraFound seen = camera_ != nullptr ? camera_->found() : lodestar::CameraFound{};
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      // The three menus: the reader read the open kinds as something in a frame after the mark.
      for (std::uint32_t mark = 2; mark <= 4; ++mark) {
        if (m > mark) say(mark, f.open_frames != 0 && by(f.open_set_by, mark) != 0);
      }
      // The two mounts: the reader read the ride state as something in a frame after the mark.
      for (std::uint32_t mark = 5; mark <= 6; ++mark) {
        if (m > mark) say(mark, f.ride_frames != 0 && by(f.ride_set_by, mark) != 0);
      }
      if (m >= 7 && by(f.calls_by, 7) != 0) say(7, at(7).player);  // standing in the open
      // The camera's four steps, each told at its own end: a candidate for the matrix was looked at in its span.
      for (std::uint32_t mark = 8; mark <= 11; ++mark) {
        if (m < mark) continue;
        bool looked = false;
        for (const lodestar::CameraTold& c : seen.candidates) looked = looked || by(c.looks_by, mark - 1) != 0;
        say(mark, looked);
      }
      // The spirit and the invader: a near character of a type that is not the commonest, in a frame after the mark.
      if (m > 12) say(12, by(f.odd_kind_by, 12) != 0);
      if (m >= kCameraMarks && by(f.calls_by, kCameraMarks) >= 12) say(kCameraMarks, by(f.odd_kind_by, kCameraMarks) != 0);
    }
    if (plan_ == w::kPlanSets && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The sets (the twenty-sixth round): fifteen marks. Each verdict is on its own span, which ends with a
      // mark (Engine, WHY§915): nothing is told of what came after.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::PhaseFound scan = phase_ != nullptr ? phase_->found() : lodestar::PhaseFound{};
      const lodestar::CameraReadFound cam =
          camera_watch_ != nullptr ? camera_watch_->found() : lodestar::CameraReadFound{};
      const lodestar::SetFound set = players_ != nullptr ? players_->found() : lodestar::SetFound{};
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      if (m >= 2 && by(f.calls_by, 2) != 0) say(2, at(2).player);                 // standing in the open
      // The camera's four steps, each told at its own end: the reader read the camera in its span.
      for (std::uint32_t mark = 3; mark <= 6; ++mark) {
        if (m >= mark) say(mark, by(cam.told.looks_by, mark - 1) != 0);
      }
      // The spirit, told at the end of the stay beside it: the scan copied in its phase, the manager's whole
      // object among it. The stand after the rest, likewise.
      if (m >= 8) say(7, by(scan.copies_by, 6) != 0);
      if (m >= 8) say(8, by(scan.once_by, 6) != 0);
      if (m >= 10) say(9, by(scan.copies_by, 8) != 0);
      if (m >= 10) say(10, by(scan.once_by, 8) != 0);
      // The mount: the reader read the ride state as something after the mark. The two talks: the scan copied.
      if (m >= 12) say(11, f.ride_frames != 0 && by(f.ride_set_by, 11) != 0);
      if (m >= 13) say(12, by(scan.copies_by, 11) != 0);
      if (m >= 14) say(13, by(scan.copies_by, 12) != 0);
      // The invader, told at the end of the stay near it: the manager's whole object copied in its phase, and the
      // set of players looked at in its span.
      if (m >= kSetsMarks) say(14, by(scan.once_by, 13) != 0);
      if (m >= kSetsMarks) say(kSetsMarks, by(set.looks_by, 14) != 0);
    }
    if (plan_ == w::kPlanTalk && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The talk (the twenty-seventh round): twelve marks. Each verdict is on its own span, which ends with a
      // mark (WHY§915); a state's is given once the next mark has come.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::PhaseFound scan = phase_ != nullptr ? phase_->found() : lodestar::PhaseFound{};
      const lodestar::TalkFound told = talk_ != nullptr ? talk_->found() : lodestar::TalkFound{};
      const lodestar::ListsFound lists = lists_ != nullptr ? lists_->found() : lodestar::ListsFound{};
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      // A talk: the scan copied in its phase, and the talk's watch saw the line's bit or the talk's number in its
      // span. The stand after a talk: the scan copied in its phase.
      const auto talked = [&](std::uint32_t phase) {
        return by(scan.copies_by, phase) != 0 && (by(told.line_by, phase + 1) != 0 || by(told.number_by, phase + 1) != 0);
      };
      if (m >= 3) say(2, talked(1));
      if (m >= 4) say(3, by(scan.copies_by, 2) != 0);
      if (m >= 5) say(4, talked(3));
      if (m >= 6) say(5, by(scan.copies_by, 4) != 0);
      if (m >= 7) say(6, talked(5));
      // The spirit's spot without it, with it and without it again; outside the church; the invader: the
      // manager's whole object was copied in the phase.
      for (std::uint32_t mark = 7; mark <= 11; ++mark) {
        if (m >= mark + 1) say(mark, by(scan.once_by, mark - 1) != 0);
      }
      // The stay near the invader, told at its end: the manager's other lists were looked at in its span.
      if (m >= kTalkMarks) say(kTalkMarks, by(lists.passes_by, kTalkMarks - 1) != 0);
    }
    if (voice_plan() && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      // The voice (the twenty-eighth round): fifteen marks. Each verdict is on its own span, given once the next
      // mark has come. A talk (the span between its two marks): the follow took looks in it and the talk's watch
      // looked. The stand after a talk: a look of the follow's was folded in as a stand. The spirit's spot, three
      // times: the reader copied the list of the summoned through the layout in the span.
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      const lodestar::FollowFound follow = follow_ != nullptr ? follow_->found() : lodestar::FollowFound{};
      const lodestar::TalkFound told = talk_ != nullptr ? talk_->found() : lodestar::TalkFound{};
      const lodestar::SummonsFound summons = body_->summons_read();
      const std::uint32_t m = marks_seen_;
      if (m >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);  // the load
      const lodestar::TapeFound taped = tape_ != nullptr ? tape_->found() : lodestar::TapeFound{};
      // The body's run (plan 15): each of its three later marks ends a span, good when the tape took looks in it.
      for (std::uint32_t mark = 2; body_plan() && mark <= kBodyMarks && m >= mark; ++mark) {
        say(mark, by(taped.looks_by, mark - 1) != 0);
      }
      // The lines (plan 14): the talks' eight marks as the narrow tape's, then the spirits' three spans and the end.
      // The reader (plan 16): each later mark ends a span, good when the tape took looks in it and, where the span
      // was a talk's (the marks that end one are 3, 5 and 7), the backend reached the talk record through the layout.
      for (std::uint32_t mark = 2; reader_plan() && !families_plan() && mark <= kReaderMarks && m >= mark; ++mark) {
        const bool talk = mark == 3 || mark == 5 || mark == 7;
        say(mark, by(taped.looks_by, mark - 1) != 0 && (!talk || by(f.talk_way_by, mark - 1) != 0));
      }
      // The families (plan 18): each later mark ends a span, good when the tape took looks in it; the talk's span
      // also when the backend reached the talk record through the layout, and a hold's span also when the reader
      // had the leads for the menus read in it.
      const auto leads_in = [&](std::uint32_t span) {
        const lodestar::WorldMenuLeads& menus = f.events.menus;
        for (std::uint32_t i = 0; i < menus.n; ++i) {
          if (menus.rows[i].span == span && menus.rows[i].lead + 1u < lodestar::WorldMenuLeads::kLeads) return true;
        }
        return false;
      };
      for (std::uint32_t mark = 2; families_plan() && mark <= kFamiliesMarks && m >= mark; ++mark) {
        const bool hold = std::find(std::begin(kFamiliesHoldEnds), std::end(kFamiliesHoldEnds), mark) !=
                          std::end(kFamiliesHoldEnds);
        say(mark, by(taped.looks_by, mark - 1) != 0 && (mark != kFamiliesTalkEnd || by(f.talk_way_by, mark - 1) != 0) &&
                      (!hold || leads_in(mark - 1)));
      }
      const bool tasks_short = body_plan() || reader_plan();
      const std::uint32_t spot = lines_plan() ? kLinesSpot : 12;
      for (std::uint32_t mark = 2; !tasks_short && mark < spot; ++mark) {
        if (m < mark + 1) break;
        if (narrow_plan()) {
          // The narrow tape (the thirtieth round) has no follow and no talk's watch: a span is good when the tape
          // took looks in it.
          say(mark, by(taped.looks_by, mark) != 0);
          continue;
        }
        const bool talk = ((kVoiceQuiet >> mark) & 1u) == 0;
        say(mark, talk ? by(follow.looks_by, mark) != 0 && by(told.looks_by, mark) != 0 : by(follow.quiet_by, mark) != 0);
      }
      if (!tasks_short) {
        if (m >= spot + 1) say(spot, by(summons.list_by, spot) != 0);
        if (m >= spot + 2) say(spot + 1, by(summons.list_by, spot + 1) != 0);
        if (m >= spot + 3) {
          say(spot + 2, by(summons.list_by, spot + 2) != 0);
          say(spot + 3, by(summons.frames_by, spot + 2) != 0);
        }
      }
    }
    if (plan_ == w::kPlanSheet && body_ != nullptr && backend_ != nullptr && marks_seen_ != 0) {
      const lodestar::WorldRead f = body_->world_read();
      const auto at = [&](std::size_t span) { return span < f.at_marks.size() ? f.at_marks[span] : lodestar::WorldAt{}; };
      // The load: at its mark a save was loaded and the main player was there.
      if (marks_seen_ >= 1 && by(f.calls_by, 1) != 0) say(1, at(1).loaded && at(1).player);
      // The stand: the main player was there, and its position kept still.
      if (marks_seen_ >= 2) say(2, by(f.player_by, 1) >= 5 && by(f.pos_frames_by, 1) >= 5 && by(f.pos_moved_by, 1) == 0);
      // The ride: the position moved in a third of its seconds or more, and the block changed once at least.
      if (marks_seen_ >= 3) {
        const std::uint32_t moved = by(f.pos_moved_by, 2);
        say(3, moved >= 5 && moved * 3 >= by(f.calls_by, 2) && by(f.self_block_changes_by, 2) >= 1);
      }
      // The death: the main player's health read nothing in some frame up to its mark, and it is back with health.
      if (marks_seen_ >= 4 && by(f.calls_by, 4) != 0) {
        std::uint32_t zero = 0;
        for (std::size_t span = 0; span <= 3; ++span) zero += by(f.hp_zero_by, span);
        say(4, zero != 0 && at(4).player && at(4).has_hp && at(4).hp != 0);
      }
      // The last stand: the main player was there, and the sheet scan made two passes or more in it.
      if (marks_seen_ >= 5) {
        std::uint32_t passes = 0;
        if (sheet_ != nullptr) {
          const lodestar::SheetFound sheet = sheet_->found();
          passes = sheet.phase_passes.size() > 3 ? sheet.phase_passes[3] : 0;
        }
        say(5, by(f.player_by, 4) >= 5 && passes >= 2);
      }
    }
    if (job_ && marks_seen_ != 0) {
      // A job file's own questions (jobcheck.hpp).
      const lodestar::TapeFound taped = tape_ != nullptr ? tape_->found() : lodestar::TapeFound{};
      std::vector<std::uint32_t> moved(job_watch_roots_.size(), 0);
      for (std::size_t i = 0; i < moved.size(); ++i) {
        for (const std::uint32_t r : job_watch_roots_[i]) moved[i] |= by(taped.moved, r);
      }
      en::shell::JobFacts facts;
      facts.marks = marks_seen_;
      facts.looks_by = taped.looks_by;
      facts.lines = body_ != nullptr ? body_->job_signs().lines() : 0;
      facts.bars = body_ != nullptr ? body_->job_signs().bars() : 0;
      facts.blows = body_ != nullptr ? body_->job_signs().blows() : 0;
      facts.fewer = body_ != nullptr ? body_->job_signs().fewer() : 0;
      facts.players = body_ != nullptr ? body_->job_signs().players() : 0;
      facts.talkers = body_ != nullptr ? body_->job_signs().talkers() : 0;
      if (body_ != nullptr) facts.stages = body_->job_signs().stages();
      if (left_us_ == 0 && marks_seen_ <= en::shell::kJobSpans && !marks_kept_.empty() &&
          (s_.sys->now_us() - marks_kept_.back()) / 1000 <= en::shell::job_late_ms(*job_)[marks_seen_ - 1]) {
        facts.open = 1u << (marks_seen_ - 1);
      }
      facts.moved = moved;
      const lodestar::LayoutFound read = layout_watch_ != nullptr ? layout_watch_->found() : lodestar::LayoutFound{};
      std::vector<std::uint32_t> fields(job_->fields.size(), 0);
      for (std::size_t i = 0; layout_watch_ != nullptr && i < fields.size(); ++i) fields[i] = layout_watch_->moved(i);
      facts.fields = fields;
      facts.fields_by = read.looks_by;
#if EN_TRIAL
      if (trials_ != nullptr) facts.idle = trials_->found().idle();
#endif
      word = en::shell::job_verdicts(*job_, facts);
      // The survey's own result, which is no step's: told on the log at each of its passes.
      if (tables_ != nullptr) {
        const lodestar::TablesFound t = tables_->found();
        if (t.passes != tables_said_) {
          tables_said_ = t.passes;
          log(Line("read").word("stage", "tables").num("pass", t.passes).num("text", t.text.tables).num("params", t.params.tables));
        }
      }
    }
    // Whatever the tasks gathered: a report the round could not write at its last try holds none of it.
    if (report_failed_) word |= w::kGatherReportFailed;
    if (word == gathered_said_) return;
    gathered_said_ = word;
    block::probe_gathered(word);
    log(Line("read").word("stage", "gathered").num("word", word).num("mark", marks_seen_));
  }

  // The stay's plan: what the report just written holds of the watch's own readings, the second beside the
  // reader's (WHY§614): a run of bits where the layout has the clock's minute, stepping as minutes do; and a whole
  // number where the layout has the play time, rising at a steady pace. The verdict on the stay rests on what was
  // written, not on what was read (the twentieth round's lesson).
  void stay_written() {
    if (!watch_like() || discovery_ == nullptr) return;
    namespace roles = en::gal::roles;
    bool clock = false, play = false;
    std::uint32_t ticks = 0, rises = 0;
    if (found_.watch) {
      const en::gal::FieldLayout* minute = discovery_->bound().field(roles::Fld::Minute);
      const en::gal::FieldLayout* time = discovery_->bound().field(roles::Fld::PlayTime);
      const std::uint32_t clock_id = roles::info(roles::Item::WorldClock).id;
      const std::uint32_t save_id = roles::info(roles::Item::SaveData).id;
      for (const lodestar::WatchObject& o : found_.watch->objects) {
        if (o.id == clock_id && minute != nullptr) {
          const std::uint64_t bit = std::uint64_t{minute->off} * 8 + minute->shift;
          for (const lodestar::BitHit& h : o.bits) {
            if (std::uint64_t{h.offset} * 8 + h.bit == bit) ticks = std::max(ticks, h.ticks);
          }
        }
        if (o.id == save_id && time != nullptr) {
          for (const lodestar::RiseHit& h : o.rises) {
            if (h.offset == time->off && h.whole) rises = std::max(rises, h.rises);
          }
        }
      }
      clock = ticks >= kStayClockTicks;
      play = rises >= kStayPlayRises;
    }
    if (clock == stay_clock_ && play == stay_play_) return;
    stay_clock_ = clock;
    stay_play_ = play;
    log(Line("read").word("stage", "stay_written").flag("clock", clock).num("clock_ticks", ticks).flag("play", play)
            .num("play_rises", rises));
    judge();
  }

  // The parts watch from the build's layout alone (the main player's word and the holder's place), at the second
  // world's mark: the tester's standing task is then the watch's from its start.
  void make_parts_by_layout() {
    if (parts_ != nullptr || parts_tried_ || body_ == nullptr) return;
    if (main_player_word_ == 0 || parts_holder_at_ == 0 || chars_manager_ == 0) return;
    parts_tried_ = true;
    lodestar::PartsWatch::Options o;
    o.player_word = main_player_word_;
    o.holder_at = parts_holder_at_;
    o.base = s_.sys->module_base();
    o.image_size = s_.sys->image().size();
    o.manager_slot = chars_manager_;
    o.image = &s_.sys->image();
    parts_ = new lodestar::PartsWatch(o);  // lives for the process
    body_->set_parts(parts_);
    log(Line("read").word("stage", "parts").flag("made", true).num("player_word", o.player_word)
            .num("holder_at", o.holder_at).flag("by_layout", true).num("mark", marks_seen_));
  }

  void make_parts(const lodestar::CharFound& chars) {
    if (parts_ != nullptr || parts_tried_ || body_ == nullptr) return;
    const lodestar::CharLook* look = nullptr;
    for (const lodestar::CharLook& l : chars.looks) {
      if (l.mark == kSecondWorldMark && l.through) look = &l;
    }
    if (look == nullptr) return;
    parts_tried_ = true;
    lodestar::PartsWatch::Options o;
    // The main player's word: the layout's, where the look saw an object of the player's class there; else the one
    // word that held such an object, where there was one object only. (A world may hold several objects of the
    // player's class: the fourteenth round's look met eight.)
    bool player = false;
    for (const lodestar::CharPointer& c : look->pointers) {
      if (c.player && main_player_word_ != 0 && c.offset == main_player_word_) {
        o.player_word = c.offset;
        player = true;
      }
    }
    for (const lodestar::CharPointer& c : look->pointers) {
      if (c.player && !player && look->players == 1) {
        o.player_word = c.offset;
        player = true;
      }
    }
    std::uint32_t most = 0;
    for (const lodestar::CharMember& m : look->members) {
      if (m.classed > most) {
        most = m.classed;
        o.holder_at = m.offset;
      }
    }
    if (!player || most < 6) {
      log(Line("read").word("stage", "parts").flag("made", false).num("players", look->players).num("classed", most),
          LogLevel::Warn);
      return;
    }
    o.base = s_.sys->module_base();
    o.image_size = s_.sys->image().size();
    o.manager_slot = chars_manager_;
    o.image = &s_.sys->image();
    parts_ = new lodestar::PartsWatch(o);  // lives for the process
    // Marks that came while the look ran are phases gone by.
    for (std::uint32_t m = kSecondWorldMark; m < marks_seen_; ++m) parts_->mark(s_.sys->now_us());
    body_->set_parts(parts_);
    log(Line("read").word("stage", "parts").flag("made", true).num("player_word", o.player_word)
            .num("holder_at", o.holder_at).num("classed", most).num("mark", marks_seen_));
  }

  // The build's table, taken once: by a focused job as soon as the round has named (at the title), by every other plan
  // when its backend is made. It reads gal/'s files and the image, and nothing of the game's memory besides.
  void discover_layout() {
    if (layout_tried_) return;
    layout_tried_ = true;
    const auto text = [&](const std::string& name) {
      std::wstring wide(name.begin(), name.end());  // gal/'s names are ASCII
      for (wchar_t& c : wide) {
        if (c == L'/') c = L'\\';
      }
      return read_text(s_.paths.gal + L"\\" + wide, 256u << 10);
    };
    const std::optional<std::string> layout = text(gated_->profile.entry().layout);
    const std::optional<std::string> recipes = text("recipes.toml");
    std::optional<std::string> patterns = text("patterns.toml");
    if (!patterns) patterns = "schema = 1\n";
    if (!layout) {
      log(Line("read").word("stage", "backend").flag("layout", false), LogLevel::Warn);
      return;
    }
    en::gal::DiscoveryOptions options;
    if (recipes) options.recipes = *recipes;
    if (const std::optional<std::string> ids = text("ids.toml")) options.ids = *ids;
    options.frame = en::gal::FrameProvider::OwnThread;
    options.mode = en::gal::LayoutMode::Dev;
    options.partial = true;
    const std::uint64_t t0 = since_ms();
    auto found = en::gal::discover(*s_.sys, *gated_, *patterns, *layout, options);
    if (!found) {
      log(Line("read").word("stage", "backend").flag("discovered", false).num("problems", found.error().size()),
          LogLevel::Warn);
      return;
    }
    tell_imports();
    layout_ = new en::gal::Discovery(std::move(*found));  // lives for the process
    layout_ms_ = since_ms() - t0;
  }

  // By which of Windows' functions the game may ask for the keyboard beside DirectInput: whether each of five stands in
  // its import tables, yes or no, in one line of the log (Engine's K1396). "no" is no proof: a program can look a
  // function up itself.
  void tell_imports() {
    static constexpr std::array<std::string_view, 5> kAsked = {"GetKeyState", "GetAsyncKeyState", "GetKeyboardState",
                                                                "RegisterRawInputDevices", "GetRawInputData"};
    const auto in = en::gal::find_imports(gated_->image, s_.sys->image(), kAsked);
    Line line("read");
    line.word("stage", "imports").flag("read", in.has_value());
    if (in) {
      const auto has = [&](unsigned i) { return (in->found >> i & 1u) != 0; };
      line.num("modules", in->modules).num("functions", in->functions).num("unread", in->unread)
          .flag("key_state", has(0)).flag("async_key_state", has(1)).flag("keyboard_state", has(2))
          .flag("raw_register", has(3)).flag("raw_data", has(4));
    }
    log(line, LogLevel::Info);
  }

  void prepare_backend() {
    backend_tried_ = true;
    lodestar::BackendFound b;
    discover_layout();
    if (layout_ == nullptr) {
      backend_found_ = b;
      return;
    }
    const std::uint64_t t0 = since_ms();
    discovery_ = layout_;
    if (chars_ != nullptr) {
      // The save data's static, from the build's table: the character search reads its object's addresses too.
      if (const auto save = discovery_->address(en::gal::roles::Item::SaveData)) {
        chars_->set_save_slot(static_cast<std::uint32_t>(*save - s_.sys->module_base()));
      }
    }
    const en::gal::DiscoveryReport& r = discovery_->report();
    b.discovered = true;
    b.flags_group = discovery_->has(en::proto::Group::Flags);
    b.ready = r.ready;
    for (const en::gal::ItemResult& item : r.items) b.items += item.status == en::gal::ItemStatus::Resolved ? 1 : 0;
    b.table_items = r.table_items;
    b.table_refused = r.table_refused;
    // The main player's word in the characters manager, where the build's layout has it: the character search and
    // the parts watch take the main player from there.
    if (const en::gal::FieldLayout* main = discovery_->bound().field(en::gal::roles::Fld::MainPlayer)) {
      main_player_word_ = main->off;
      if (chars_ != nullptr) chars_->set_main_player_word(main->off);
    }
    // And a list's place there (`characters.by_distance`): the character search judges the run at it first.
    // And the holder of a character's parts (`character.parts`): with both, the parts watch starts at the second
    // world's mark, without waiting for the character search's look.
    if (const en::gal::FieldLayout* parts = discovery_->bound().field(en::gal::roles::Fld::ChrParts)) {
      parts_holder_at_ = parts->off;
    }
    if (const en::gal::FieldLayout* list = discovery_->bound().field(en::gal::roles::Fld::ByDistance)) {
      list_word_ = list->off;
      if (chars_ != nullptr) chars_->set_list_word(list->off);
    }
    if (const en::gal::FieldLayout* holder = discovery_->bound().field(en::gal::roles::Fld::HolderBase)) {
      holder_offset_ = holder->off;
    }
    if (const en::gal::FieldLayout* value = discovery_->bound().field(en::gal::roles::Fld::NodeValue)) {
      index_field_ = value->off;
    }
    if (b.flags_group && body_ != nullptr) {
      en::gal::BackendOptions o;
      o.budget = en::gal::ReadBudget{8192, 4u << 20};
      backend_ = new en::gal::ErBackend(body_->careful_sys(), *discovery_, o);  // lives for the process
      if (foes_plan()) {
        // The foes watch's menus (K264): the three kept leads at each frame, and the open kinds' bit for a
        // talk's subtitle by the layout's own name for it, so that a change of that bit alone asks no picture.
        // And the bits of the pages that show the Tarnished's name, the main menu's system page (K279) and the
        // character's status page (package 50's pictures): no picture under either.
        std::uint32_t subtitle_bit = 0, system_bit = 0, status_bit = 0, bound = 0;
        if (const en::gal::FieldLayout* kinds = discovery_->bound().field(en::gal::roles::Fld::OpenKinds)) {
          if (const en::gal::BitsTable* names = discovery_->layout().find_bits(kinds->bits_table)) {
            for (const auto& [bit, name] : names->values) {
              if (name == "subtitle") subtitle_bit = bit;
              if (name == "system") system_bit = bit;
              if (name == "status") status_bit = bit;
            }
          }
        }
        for (std::size_t i = 0; i < en::gal::roles::kMenuLeadCount; ++i) {
          const auto f = static_cast<en::gal::roles::Fld>(static_cast<std::size_t>(en::gal::roles::Fld::MenuUp) + i);
          bound += discovery_->bound().field(f) != nullptr ? 1 : 0;
        }
        body_->set_foes_subtitle_bit(subtitle_bit);
        // (A table that lacks one of the two cannot say when a name is up: then no picture is taken at all.)
        body_->set_foes_system_bit(system_bit != 0 && status_bit != 0 ? system_bit | status_bit : 0);
        if (const en::gal::FieldLayout* bars = discovery_->bound().field(en::gal::roles::Fld::BossBars)) {
          std::optional<std::int64_t> name_after;
          const en::gal::FieldLayout* handle = discovery_->bound().field(en::gal::roles::Fld::BarHandle);
          const en::gal::FieldLayout* name = discovery_->bound().field(en::gal::roles::Fld::BarNameId);
          if (handle != nullptr && name != nullptr) name_after = std::int64_t{name->off} - std::int64_t{handle->off};
          body_->set_job_bars(bars->off, bars->off + bars->size, name_after);
        } else if (job_) {
          log(Line("read").word("stage", "job_bars").flag("placed", false));
        }
        body_->set_world_menu_leads(true);
        log(Line("read").word("stage", "foes_menus").num("leads_bound", bound)
                .num("leads", en::gal::roles::kMenuLeadCount).flag("subtitle_bit", subtitle_bit != 0)
                .flag("system_bit", system_bit != 0).flag("status_bit", status_bit != 0)
                .flag("pictures", block::shots().read));
      }
      if (job_ && !job_->fields.empty()) {
        // The job's fields, read by the backend through the table (layout_look.hpp).
        std::uint32_t placed = 0;
        for (const en::gal::LayoutAsk& ask : job_->fields) {
          placed += discovery_->bound().field(ask.field) != nullptr ? 1 : 0;
        }
        layout_watch_ = new lodestar::LayoutWatch(job_->fields, en::shell::job_late_ms(*job_), job_->bodies);  // for the process
        for (std::uint32_t m = 0; m < marks_seen_; ++m) layout_watch_->mark();
        if (!job_->bodies_of.empty()) body_->set_bodies_of(job_->bodies_of);
        body_->set_layout_watch(layout_watch_);
        log(Line("read").word("stage", "job_fields").num("fields", job_->fields.size()).num("placed", placed)
                .num("marks", marks_seen_).flag("bodies", job_->bodies).num("bodies_of", job_->bodies_of.size())
                .flag("sets", discovery_->layout().chr_sets().has_value()));
      }
      body_->set_backend(backend_);
    }
    backend_found_ = b;
    log(Line("read").word("stage", "backend").flag("discovered", true).flag("flags_group", b.flags_group)
            .flag("ready", b.ready).num("items", b.items).num("table", b.table_items)
            .num("table_refused", b.table_refused).num("ms", since_ms() - t0 + layout_ms_));
  }

  // The flags the backend is asked for, and how its answers compare: the flag that is set in every playthrough,
  // then each flag a marked flip of the holder's stretch was joined to (its number from the record's key and the
  // bit's place), with what the sweep saw the bit become.
  void compare_backend() {
    if (!backend_found_) return;
    lodestar::BackendFound b = *backend_found_;
    if (backend_ == nullptr || body_ == nullptr) {
      found_.backend = b;
      return;
    }
    std::vector<std::uint32_t> ids = {en::gal::kFlagKnownSet};
    std::vector<bool> expected = {true};
    if (foes_plan()) {
      // The foes watch: the great foes' sheet's flags after the known one. Nothing is expected of them: the
      // watch's own section tells them, and this one tells the known flag alone.
      for (const en::gal::FoeFlagTold& f : watched_flags()) {
        if (ids.size() >= kFlagStates) break;
        ids.push_back(f.id);
        expected.push_back(false);
      }
    }
    if (found_.tree && found_.tree->key_field != 0 && found_.sweep && holder_offset_) {
      // What each bit of the holder's stretch became, by its last flip around a mark.
      std::map<std::pair<std::uint32_t, std::uint32_t>, bool> became;
      for (const lodestar::SweepTarget& t : found_.sweep->targets) {
        if (t.deeper || t.offset != *holder_offset_) continue;
        for (const lodestar::MarkFlip& m : t.mark_flips) became[{m.flip.offset, m.flip.bit}] = m.flip.set;
      }
      for (const lodestar::TreeJoin& j : found_.tree->joins) {
        if (j.target != *holder_offset_ || j.match != lodestar::TreeMatch::Index || !j.reached) continue;
        if (ids.size() >= kBackendFlags) break;
        const std::uint64_t group = j.values[found_.tree->key_field / 4];
        const std::uint32_t place = (j.flip % lodestar::TreeRead::kBlock) * 8 + (7 - j.bit);
        const std::uint64_t id = group * en::gal::kFlagDivisor + place;
        const auto was = became.find({j.flip, j.bit});
        if (id > 0xFFFFFFFFull || was == became.end()) continue;
        if (std::find(ids.begin(), ids.end(), static_cast<std::uint32_t>(id)) != ids.end()) continue;
        ids.push_back(static_cast<std::uint32_t>(id));
        expected.push_back(was->second);
      }
    }
    if (ids != flag_ids_) {
      // A new list: handed to T2 by its address, and kept for the process.
      flag_ids_ = ids;
      auto* list = new Body::FlagList{++flag_version_, std::make_shared<const std::vector<std::uint32_t>>(ids)};
      body_->set_flag_list(list);
      log(Line("read").word("stage", "backend_flags").num("flags", ids.size()).num("version", flag_version_));
    }
    flag_expected_ = expected;
    const Body::FlagsRead read = body_->flags_read();
    b.calls = read.calls;
    b.reads = read.reads;
    b.known_read = read.known >= 0;
    b.known_set = read.known == 1;
    b.tripped = !backend_->book().live(en::proto::Group::Flags);
    b.reader_faults = backend_->reader().faults(en::gal::FaultKind::Copy);
    if (read.version == flag_version_ && read.version != 0) {
      // The answers to the list as it stands now: kept until a later list is answered.
      backend_flags_.clear();
      for (std::size_t i = 0; i < flag_ids_.size() && i < (foes_plan() ? 1 : kBackendFlags); ++i) {
        lodestar::BackendFlag f;
        f.flag = flag_ids_[i];
        f.known = i == 0;
        f.expected = flag_expected_[i];
        f.valid = (read.states[i] & 1u) != 0;
        f.set = (read.states[i] & 2u) != 0;
        backend_flags_.push_back(f);
      }
    }
    b.flags = backend_flags_;
    found_.backend = b;
  }

  // The slot search for one lead that has a class of its name and no static yet: made here, stepped on T2, read back
  // here when it has checked every candidate. One at a time; a lead whose search found nothing is tried again later.
  void slot_searches() {
    // A search taken back from T2 is freed once T2 has finished two more steps: it cannot be inside it any more.
    if (retired_ != nullptr) {
      if (body_->steps() < retired_step_ + 2) return;
      delete retired_;
      delete retired_set_;
      retired_ = nullptr;
      retired_set_ = nullptr;
    }
    const std::uint64_t base = s_.sys->module_base();
    if (slot_search_ != nullptr) {
      if (slot_search_->checked() < slot_search_->candidates()) return;  // T2 is still at it
      body_->set_slots(nullptr);
      const auto found = slot_search_->found();
      const auto objects = slot_search_->found_objects();
      lodestar::SlotSearchResult result;
      result.slots.assign(found.begin(), found.end());
      result.objects = static_cast<std::uint32_t>(std::set<std::uint64_t>(objects.begin(), objects.end()).size());
      result.candidates = static_cast<std::uint32_t>(slot_search_->candidates());
      result.checked = static_cast<std::uint32_t>(slot_search_->checked());
      result.unreadable = static_cast<std::uint32_t>(slot_search_->unreadable());
      if (!objects.empty()) {
        // The object behind the first slot found: its table of methods, read once here.
        const std::optional<std::uint64_t> word = read_word(objects[0]);
        if (word && *word >= base && *word - base < image_->size_of_image) {
          result.vtable = static_cast<std::uint32_t>(*word - base);
        }
      }
      lodestar::set_by_search(held_, slot_id_, result);
      std::uint64_t most_refs = 0;
      if (!result.slots.empty()) {
        // The code's references to each slot found: where they hold one object, the one the code uses is the
        // manager's, and its references are its witnesses. The image's code is read once for all of them.
        std::vector<std::uint32_t> sorted = result.slots;
        std::sort(sorted.begin(), sorted.end());
        if (sorted.size() > 16) sorted.resize(16);
        const std::vector<lodestar::References> refs =
            lodestar::references(*image_, s_.sys->image(), ".text", sorted, lodestar::kMaxSiteWitnesses);
        std::vector<std::uint32_t> counts;
        std::vector<std::vector<std::uint32_t>> places;
        for (const lodestar::References& r : refs) {
          counts.push_back(static_cast<std::uint32_t>(std::min<std::uint64_t>(r.count, 0xFFFFFFFFu)));
          places.push_back(r.places);
          most_refs = std::max(most_refs, r.count);
        }
        lodestar::set_search_refs(held_, slot_id_, counts, places);
      }
      log(Line("read").word("stage", "search").num("id", slot_id_).num("candidates", result.candidates)
              .num("checked", result.checked).num("found", slot_search_->found_total()).num("objects", result.objects)
              .num("unreadable", result.unreadable).num("most_refs", most_refs).num("named", held_.named));
      block::items(static_cast<std::uint32_t>(held_.named), static_cast<std::uint32_t>(held_.managers.size()),
                   held_.passes);
      add_named();
      // T2 may be inside its last step of it: it is freed two of T2's steps from now (above).
      retired_ = slot_search_;
      retired_set_ = slot_set_;
      retired_step_ = body_->steps();
      slot_search_ = nullptr;
      slot_set_ = nullptr;
      searched_at_[slot_id_] = since_ms();
      return;
    }
    for (const lodestar::ManagerFound& m : held_.managers) {
      // Named, or the search has found its class behind slots already (two objects: that is for the review).
      // And no lead is searched for more than three times: what three searches did not find, a fourth will not.
      if (m.status == en::gal::derive::Status::Derived || m.search_found != 0 || m.search_runs >= 3) continue;
      const auto last = searched_at_.find(m.id);
      if (last != searched_at_.end() && since_ms() - last->second < kSearchAgainMs) continue;
      const std::vector<std::uint32_t> tables = namer_->vtables(m.id);
      if (tables.empty()) continue;  // no class of its name: nothing to look for
      if (last == searched_at_.end()) {
        // Before its first search: objects of its class in the image's own data (a read of the image, no more).
        std::uint64_t count = 0;
        std::uint32_t first = 0;
        for (const std::uint32_t t : tables) {
          const en::gal::probe::Holding h = en::gal::probe::slots_holding(*s_.sys, *image_, base + t, 1);
          if (count == 0 && !h.slots.empty()) first = h.slots.front();
          count += h.count;
        }
        lodestar::set_in_data(held_, m.id, static_cast<std::uint32_t>(count), first);
        log(Line("read").word("stage", "in_data").num("id", m.id).num("tables", tables.size()).num("found", count));
      }
      slot_set_ = new en::gal::VtableSet();  // the search keeps a reference to it: freed with it
      std::vector<std::uint64_t> absolute;
      for (const std::uint32_t t : tables) absolute.push_back(base + t);
      slot_set_->assign(std::move(absolute));
      slot_id_ = m.id;
      slot_search_ = new en::gal::probe::SlotSearch(live_slots(kMaxSlotCandidates), *slot_set_);
      body_->set_slots(slot_search_);
      return;
    }
  }

  // The watch's ways, as the round finds what to watch: each named manager's object; each place the member search
  // found an unnamed lead's object at (the world's clock among them, watched for a clock); and the object behind the
  // slot whose field rose by the clock in nearly every pass (the play time's).
  void add_ways() {
    using Way = lodestar::Watch::Way;
    const std::uint32_t clock_id = en::gal::roles::info(en::gal::roles::Item::WorldClock).id;
    const std::uint32_t flags_id = en::gal::roles::info(en::gal::roles::Item::EventFlags).id;
    for (const lodestar::ManagerFound& m : held_.managers) {
      if (m.status != en::gal::derive::Status::Derived) continue;
      Way way{m.label, m.id, m.rva, 0, false, m.vtable, true};
      way.every_us = 2'000'000;  // every two seconds: the reads are wanted elsewhere (the sixth round)
      if (watch_->add(way)) said_ways_ = false;
    }
    // The stay's plan: the world's clock and the save data's object by the build's own statics, each once a
    // second, as the second reading of the clock and of the play time beside the reader's (WHY§614, §657). The
    // watch tells of them what it tells of any object: runs of bits that go round as minutes do, and numbers that
    // rise at a steady pace.
    if (watch_like() && !stay_ways_ && discovery_ != nullptr) {
      namespace roles = en::gal::roles;
      std::uint32_t added = 0, lacking = 0;
      for (const roles::Item item : {roles::Item::WorldClock, roles::Item::SaveData}) {
        const auto at = discovery_->address(item);
        if (!at) {
          ++lacking;
          continue;
        }
        const roles::ItemInfo info = roles::info(item);
        const auto rva = static_cast<std::uint32_t>(*at - s_.sys->module_base());
        if (named_at(rva)) continue;  // watched already, under its manager's label
        // (Both as a clock's way: only such a way is watched for runs of bits and for numbers that rise.)
        Way way{std::string(info.label), info.id, rva, 0, false, 0, true};
        if (watch_->add(way)) {
          said_ways_ = false;
          ++added;
        }
      }
      stay_ways_ = true;
      log(Line("read").word("stage", "stay_ways").num("added", added).num("lacking", lacking));
    }
    if (members_ != nullptr) {
      std::size_t taken = 0;
      for (const lodestar::MemberHit& h : members_->found().hits) {
        // A pointer to the lead's object is a way; an object "inside" another has proved a neighbour in memory.
        if (h.embedded || ++taken > 4) continue;
        // The clock's: 16 KiB of the object and of the manager that points at it, since the first 512 bytes of
        // neither change in play (the fifth round).
        Way to{h.label, h.id, h.rva, h.offset, true, h.vtable, true};
        Way holder{"holder", 0, h.rva, 0, false, 0, true};
        to.every_us = 2'000'000;
        holder.every_us = 2'000'000;
        if (h.id == clock_id) {
          to.span = lodestar::Watch::kMaxSpan;
          holder.span = lodestar::Watch::kMaxSpan;
        }
        if (watch_->add(to)) said_ways_ = false;
        if (watch_->add(holder)) said_ways_ = false;
      }
    }
    // One step on from the flags' store: the objects its first words point at (the watch says which words are
    // addresses of live memory), each watched as the store is, and each the start of a stretch the sweep goes
    // through for bits that flip once. Then one step more: what those objects' first words point at.
    const auto sweep_target = [&](const lodestar::Sweep::Target& target) {
      if (sweep_ == nullptr) sweep_ = new lodestar::Sweep(s_.sys->module_base());  // lives for the process
      if (sweep_->add(target)) said_ways_ = false;
      body_->set_sweep(sweep_);
    };
    if (!flag_hops_ && body_ != nullptr) {
      for (const lodestar::WatchObject& o : watch_->found().objects) {
        if (o.id != flags_id || o.offset != 0 || o.deref || o.readings < 3) continue;
        flag_hops_ = true;
        std::size_t hops = 0;
        for (const lodestar::WatchWord& word : o.words) {
          if (word.kind != lodestar::WordKind::Heap || word.offset == 0) continue;
          if (++hops > kFlagHops) break;
          Way hop{o.label, o.id, o.rva, word.offset, true, 0, false};
          hop.every_us = 3'000'000;
          if (watch_->add(hop)) said_ways_ = false;
          sweep_target(lodestar::Sweep::Target{o.label, o.id, o.rva, word.offset, false, 0,
                                               lodestar::Sweep::kMaxPieces});
        }
      }
    } else if (flag_hops_ && !flag_hops2_) {
      std::vector<lodestar::WatchObject> first;
      bool ready = true;
      for (lodestar::WatchObject& o : watch_->found().objects) {
        if (o.id != flags_id || !o.deref || o.deeper) continue;
        if (o.readings + o.empty + o.unreadable < 3) ready = false;
        first.push_back(std::move(o));
      }
      if (ready) {
        flag_hops2_ = true;
        // The tree beside the flags (our notes' lead; the seventh round saw its records): the first of those
        // objects whose first three words are all addresses of live memory is taken for its head, and walked once.
        for (const lodestar::WatchObject& o : first) {
          if (tree_ != nullptr || o.readings < 3) continue;
          std::size_t links = 0;
          for (const lodestar::WatchWord& word : o.words) {
            if (word.offset <= 16 && word.kind == lodestar::WordKind::Heap) ++links;
          }
          if (links != 3) continue;
          // Lives for the process.
          tree_ = new lodestar::TreeRead(s_.sys->module_base(), image_->size_of_image, o.rva, o.offset);
          body_->set_tree(tree_);
          log(Line("read").word("stage", "tree").num("offset", o.offset).num("watch_passes", watch_->found().passes));
        }
        std::size_t deeper = 0;
        for (const lodestar::WatchObject& o : first) {
          std::size_t hops = 0;
          for (const lodestar::WatchWord& word : o.words) {
            if (word.kind != lodestar::WordKind::Heap) continue;
            if (++hops > kFlagHopsDeeper || ++deeper > kFlagHopsDeeperAll) break;
            Way hop{o.label, o.id, o.rva, o.offset, true, 0, false};
            hop.every_us = 10'000'000;
            hop.deeper = true;
            hop.via = word.offset;
            if (watch_->add(hop)) said_ways_ = false;
            sweep_target(lodestar::Sweep::Target{o.label, o.id, o.rva, o.offset, true, word.offset, 16});
          }
        }
      }
    }
    if (rising_ != nullptr && !play_time_way_) {
      const auto hits = rising_->hits();
      // The play time's field does what a play time does: it rose in ten passes at least and did anything else in
      // no more than a tenth as many; and it is the only field that did. (The rule used to ask for three times the
      // next field's rises: in the seventh session another field rose nearly as often, and the right one was
      // refused.)
      const auto steady = [](const en::gal::probe::RisingSearch::Hit& h) {
        return h.rose >= 10 && std::uint64_t{h.other} * 10 <= h.rose;
      };
      if (!hits.empty() && steady(hits[0]) && (hits.size() < 2 || !steady(hits[1]))) {
        // Where that object is a named manager's it is watched already, under the manager's label.
        play_time_way_ = true;
        said_ways_ = false;
        (void)watch_->add(Way{"play_time", 0, hits[0].slot, 0, false, 0, false});
        // The slot is the save data's static, by what its object holds (proposal 0005 6.1's invariant): unless a
        // lead's manager sits there already. The code's references to it are its sites and witnesses.
        const en::gal::roles::ItemInfo save = en::gal::roles::info(en::gal::roles::Item::SaveData);
        if (!named_at(hits[0].slot)) {
          lodestar::InvariantFound& v = invariant(save.id, save.label, hits[0].slot, hits[0].offset);
          log(Line("read").word("stage", "invariant").num("id", save.id).num("sites", v.sites));
        }
      }
    }
    // The invariant's counts follow the rising search for as long as its field stays the first.
    const std::uint32_t save_id = en::gal::roles::info(en::gal::roles::Item::SaveData).id;
    for (lodestar::InvariantFound& v : found_.invariants) {
      if (v.id != save_id || rising_ == nullptr) continue;
      const auto hits = rising_->hits();
      if (!hits.empty() && hits[0].slot == v.rva && hits[0].offset == v.offset) {
        v.rose = hits[0].rose;
        v.passes = hits[0].rose + hits[0].still + hits[0].other;  // the times it was compared
      }
    }
    // The world's clock, by what its object holds: of the statics' objects (the watch's wide ways), one in which a
    // run of six bits went round as minutes do, twice at least, with hours beside it that stepped as often (the
    // seventh round found it so, and by the hours the owner let pass). Where two statics' objects show the same
    // word, the one that shows it nearest its start is the clock's; whether they are one piece of memory is said.
    {
      const lodestar::WatchObject* best = nullptr;
      const lodestar::WatchObject* other = nullptr;
      const lodestar::WatchFound seen = watch_->found();
      for (const lodestar::WatchObject& o : seen.objects) {
        if (!o.wide || o.bits.empty() || o.bits[0].wraps < 2 || !o.bits[0].has_hour || o.bits[0].ticks < 30) continue;
        if (best == nullptr || o.bits[0].offset < best->bits[0].offset) {
          other = best;
          best = &o;
        } else if (other == nullptr) {
          other = &o;
        }
      }
      const std::uint32_t clock = en::gal::roles::info(en::gal::roles::Item::WorldClock).id;
      // Not where a lead's class has named the clock's manager already, nor at a static another manager holds.
      const bool named =
          std::any_of(held_.managers.begin(), held_.managers.end(), [&](const lodestar::ManagerFound& m) {
            return m.id == clock && m.status == en::gal::derive::Status::Derived;
          });
      if (best != nullptr && !named && !named_at(best->rva)) {
        // Told when the clock is found, and once more when the second static's object shows it too: the two are looked
        // at in turn, so the second may go round for the second time some looks after the first.
        const bool fresh = std::none_of(found_.invariants.begin(), found_.invariants.end(),
                                        [&](const lodestar::InvariantFound& v) { return v.id == clock; }) ||
                           (other != nullptr && !clock_second_);
        clock_second_ = clock_second_ || other != nullptr;
        lodestar::InvariantFound& v =
            invariant(clock, en::gal::roles::info(en::gal::roles::Item::WorldClock).label, best->rva,
                      best->bits[0].offset);
        v.rose = best->bits[0].ticks;
        v.passes = best->bits[0].ticks + best->bits[0].jumps;
        if (fresh) {
          const bool same = other != nullptr && best->address != 0 &&
                            best->address + best->bits[0].offset == other->address + other->bits[0].offset;
          log(Line("read").word("stage", "invariant").num("id", clock).num("sites", v.sites)
                  .num("offset", v.offset).num("bit", best->bits[0].bit).num("hour_bit", best->bits[0].hour_bit)
                  .flag("second_static", other != nullptr).flag("same_memory", same));
        }
      }
    }
    // The rising search has done its work once its first field has risen in a dozen passes: the watch follows that
    // field from then on, and the search's reads go to the others.
    if (rising_ != nullptr && !rising_stopped_ && play_time_way_ && body_ != nullptr) {
      const auto hits = rising_->hits();
      if (!hits.empty() && hits[0].rose >= 12) {
        rising_stopped_ = true;
        body_->set_rising(nullptr);  // the search itself stays, for the report
        log(Line("read").word("stage", "rising_done").num("rose", hits[0].rose).num("passes", rising_->passes()));
      }
    }
    if (!said_ways_) {
      said_ways_ = true;
      log(Line("read").word("stage", "watch").num("ways", watch_->ways()).flag("play_time", play_time_way_)
              .flag("flag_hops", flag_hops_).flag("flag_hops_deeper", flag_hops2_)
              .num("sweep_targets", sweep_ != nullptr ? sweep_->targets() : 0));
    }
  }

  // The static found by what its object holds, under a catalogue id: made with the code's references to it as its
  // sites and witnesses, or the one already there (its static and offset brought up to date).
  lodestar::InvariantFound& invariant(std::uint32_t id, std::string_view label, std::uint32_t rva,
                                      std::uint32_t offset) {
    for (lodestar::InvariantFound& v : found_.invariants) {
      if (v.id != id) continue;
      if (v.rva == rva) {
        v.offset = offset;
        return v;
      }
      v = lodestar::InvariantFound{};  // another static now: its references are found afresh
      v.id = id;
      return fill_invariant(v, label, rva, offset);
    }
    found_.invariants.emplace_back();
    found_.invariants.back().id = id;
    return fill_invariant(found_.invariants.back(), label, rva, offset);
  }
  lodestar::InvariantFound& fill_invariant(lodestar::InvariantFound& v, std::string_view label, std::uint32_t rva,
                                           std::uint32_t offset) {
    const std::vector<std::uint32_t> slot = {rva};
    const std::vector<lodestar::References> refs =
        lodestar::references(*image_, s_.sys->image(), ".text", slot, lodestar::kMaxSiteWitnesses);
    v.label = std::string(label);
    v.rva = rva;
    v.offset = offset;
    v.sites = static_cast<std::uint32_t>(std::min<std::uint64_t>(refs[0].count, 0xFFFFFFFFu));
    v.witnesses = refs[0].places;
    return v;
  }

  // What tells one watched object from another: its way.
  using WayKey = std::array<std::uint32_t, 5>;
  static WayKey way_key(const lodestar::WatchObject& o) {
    return WayKey{o.rva, o.offset, (o.deref ? 1u : 0u) | (o.deeper ? 2u : 0u) | (o.wide ? 4u : 0u), o.via, o.id};
  }

  // The report, and the table when the names changed (or `table` asks).
  void write(bool table) {
    found_.instances = held_;
    if (trial_ != nullptr) found_.trial = trial_->found();
    if (rising_ != nullptr) {
      lodestar::RisingFound r;
      r.candidates = rising_->candidates();
      r.passes = rising_->passes();
      r.unreadable = rising_->unreadable();
      r.risen = rising_->risen();
      for (const en::gal::probe::RisingSearch::Hit& h : rising_->hits()) {
        r.hits.push_back(lodestar::RisingHit{h.slot, h.offset, h.rose, h.still, h.other});
      }
      found_.rising = std::move(r);
    }
    if (searching_ && body_ != nullptr) {
      const AskFirstCopier& asks = body_->asks();
      search_.asked = asks.asked();
      search_.refused_gone = asks.refused_gone();
      search_.refused_access = asks.refused_access();
      search_.copy_failed = asks.copy_failed();
      search_.steps = body_->search_steps();
      search_.steps_cut = body_->search_cut();
      found_.search = search_;
    }
    if (members_ != nullptr) found_.members = members_->found();
    if (watch_ != nullptr) {
      add_ways();
      found_.watch = watch_->found();
      // An object whose words were once left out stays without them: the report only grows.
      for (lodestar::WatchObject& o : found_.watch->objects) {
        if (std::find(left_out_.begin(), left_out_.end(), way_key(o)) == left_out_.end()) continue;
        o.words.clear();
        o.words_left_out = true;
      }
    }
    if (sweep_ != nullptr) found_.sweep = sweep_->found();
    if (tree_ != nullptr) {
      if (tree_->done() && !tree_->settled()) {
        // Which of the records' words are addresses: asked of Windows, here on T1, once; nothing is read.
        en::gal::NativeSys* sys = s_.sys;
        tree_->settle([sys](std::uint64_t at) {
          return liveness(sys->region_at(at)) == en::gal::probe::Liveness::Live;
        });
        const lodestar::TreeFound walked = tree_->found({});
        log(Line("read").word("stage", "tree_done").num("records", walked.records).num("off_shape", walked.off_shape)
                .num("unreadable", walked.unreadable).flag("capped", walked.capped).num("order", walked.order)
                .num("watch_passes", watch_ != nullptr ? watch_->found().passes : 0));
      }
      // The flips to join with its records: those seen around the marks in the first-step stretches still read.
      std::vector<lodestar::TreeRead::Flip> flips;
      if (found_.sweep) {
        std::vector<const lodestar::SweepTarget*> stretches;
        for (const lodestar::SweepTarget& t : found_.sweep->targets) stretches.push_back(&t);
        std::stable_sort(stretches.begin(), stretches.end(),
                         [](const auto* a, const auto* b) { return a->offset < b->offset; });
        for (const lodestar::SweepTarget* stretch : stretches) {
          const lodestar::SweepTarget& t = *stretch;
          if (t.deeper || t.retired) continue;
          // Only the holder's stretch holds flags (the layout says which it is): the others' joins are chance.
          if (holder_offset_ && t.offset != *holder_offset_) continue;
          for (const lodestar::MarkFlip& m : t.mark_flips) {
            flips.push_back(lodestar::TreeRead::Flip{m.mark, t.offset, m.flip.offset, m.flip.bit, t.address});
          }
        }
      }
      found_.tree = tree_->found(flips, index_field_);
      // Where the store keeps the flags' divisor (1,000) and a block's size (125), if it keeps them: its first 256
      // bytes read once here on T1, asked first; only the offsets of those two numbers are kept. EldenNet's own
      // reader checks the divisor before it trusts the tree.
      if (!store_looked_ && tree_->done()) {
        store_looked_ = true;
        std::array<std::byte, 8> slot{};
        if (ask_first_.copy(s_.sys->module_base() + found_.tree->rva, slot).copied) {
          std::uint64_t store = 0;
          std::memcpy(&store, slot.data(), 8);
          std::array<std::byte, 256> bytes{};
          if (store != 0 && ask_first_.copy(store, bytes).copied) {
            for (std::uint32_t at = 0; at + 4 <= bytes.size(); at += 4) {
              std::uint32_t v = 0;
              std::memcpy(&v, bytes.data() + at, 4);
              if (v == 1000) divisor_at_.push_back(at);
              if (v == lodestar::TreeRead::kBlock) block_at_.push_back(at);
            }
          }
        }
        log(Line("read").word("stage", "store").num("divisor_places", divisor_at_.size())
                .num("block_places", block_at_.size()));
      }
      found_.tree->divisor_at = divisor_at_;
      found_.tree->block_at = block_at_;
    }
    compare_backend();
    if (state_ != nullptr) {
      // A first pass made while a save was loaded is no pass at the title.
      if (state_->passes() == 0 && trial_ != nullptr && trial_->found().world_readings != 0) state_dirty_ = true;
      lodestar::StateFound f = state_->found();
      f.title_clean = !state_dirty_;
      // Each look as it ends: its time, and whether the tester had moved the game on before it was through.
      for (; state_looks_said_ < f.passes && state_looks_said_ < f.looks.size(); ++state_looks_said_) {
        const lodestar::StateLook& l = f.looks[state_looks_said_];
        log(Line("read").word("stage", "state_look").num("n", state_looks_said_ + 1).num("took_ms", l.took_ms)
                .flag("overrun", l.overrun));
      }
      if (f.passes >= lodestar::StateSearch::kPasses && !state_said_) {
        // The hits' slots, with the code's references to each; one slot alone is the game state's static, by what
        // its object holds (the invariant recipe), unless a lead's class has named it or a manager sits there.
        state_said_ = true;
        std::vector<std::uint32_t> slots;
        for (const lodestar::StateHit& h : f.hits) {
          if (std::find(slots.begin(), slots.end(), h.rva) == slots.end()) slots.push_back(h.rva);
        }
        if (!slots.empty()) {
          const std::vector<lodestar::References> refs =
              lodestar::references(*image_, s_.sys->image(), ".text", slots, lodestar::kMaxSiteWitnesses);
          for (std::size_t i = 0; i < slots.size() && i < refs.size(); ++i) {
            state_sites_[slots[i]] = static_cast<std::uint32_t>(std::min<std::uint64_t>(refs[i].count, 0xFFFFFFFFu));
          }
        }
        const en::gal::roles::ItemInfo game = en::gal::roles::info(en::gal::roles::Item::GameState);
        const bool named =
            std::any_of(held_.managers.begin(), held_.managers.end(), [&](const lodestar::ManagerFound& m) {
              return m.id == game.id && m.status == en::gal::derive::Status::Derived;
            });
        // Which hit names the slot. Where two saves were loaded (the tester's first character, then the usual one),
        // the field that read two numbers is the save's slot, if one field in one slot alone did. Where the same
        // save was loaded twice, only a search that hit one slot in all can tell.
        const lodestar::StateHit* pick = nullptr;
        if (f.slots_differ == 1 && f.fields_differ == 1) {
          for (const lodestar::StateHit& h : f.hits) {
            if (h.value != h.again && pick == nullptr) pick = &h;
          }
        } else if (f.slots_differ == 0 && f.slots_hit == 1 && !f.hits.empty()) {
          pick = &f.hits[0];
        }
        // The state search names nothing any more: its one candidate, with two characters loaded, read numbers
        // that are not their slots (the owner's save file). The pair search, which knows the slots, names the slot.
        const bool names = false;
        (void)game;
        log(Line("read").word("stage", "state_done").num("slots", f.slots_hit).num("differ", f.slots_differ)
                .num("fields_differ", f.fields_differ).num("hits", f.hits.size())
                .flag("title_clean", f.title_clean).flag("overrun", f.overrun).flag("named", named)
                .flag("names", names).num("offset", pick != nullptr ? pick->offset : 0)
                .num("value", pick != nullptr ? pick->value : 0).num("again", pick != nullptr ? pick->again : 0)
                .num("sites", pick != nullptr ? state_sites_[pick->rva] : 0));
      }
      for (lodestar::StateHit& h : f.hits) {
        const auto sites = state_sites_.find(h.rva);
        if (sites != state_sites_.end()) h.sites = sites->second;
      }
      found_.state = std::move(f);
    }
    if (chars_ == nullptr && plan_ == w::kPlanRounds) make_chars();
    if (chars_ != nullptr) {
      lodestar::CharFound f = chars_->found();
      for (; chars_looks_said_ < f.looks.size(); ++chars_looks_said_) {
        const lodestar::CharLook& l = f.looks[chars_looks_said_];
        log(Line("read").word("stage", "chars_look").num("n", chars_looks_said_ + 1).num("mark", l.mark)
                .num("took_ms", l.took_ms).num("reads", l.reads).flag("overrun", l.overrun).flag("cut", l.cut)
                .num("manager_bytes", l.manager_bytes).num("characters", l.characters).num("players", l.players)
                .num("lists", l.lists.size()).num("sets", l.sets.size()).num("members", l.members_total));
      }
      make_parts(f);
      found_.chars = std::move(f);
    }
    if (pair_ != nullptr) {
      lodestar::PairFound f = pair_->found();
      if (f.passes >= lodestar::PairSearch::kPasses && !pair_said_) {
        // The hits' slots, with the code's references to each. One 32-bit field alone that read the first
        // character's slot and then the second's is the save's slot, and its slot the game's state's static, by
        // what its object holds (the invariant recipe), unless something is named there already.
        pair_said_ = true;
        std::vector<std::uint32_t> slots;
        for (const lodestar::PairHit& h : f.hits) {
          if (std::find(slots.begin(), slots.end(), h.rva) == slots.end()) slots.push_back(h.rva);
        }
        if (!slots.empty()) {
          const std::vector<lodestar::References> refs =
              lodestar::references(*image_, s_.sys->image(), ".text", slots, lodestar::kMaxSiteWitnesses);
          for (std::size_t i = 0; i < slots.size() && i < refs.size(); ++i) {
            pair_sites_[slots[i]] = static_cast<std::uint32_t>(std::min<std::uint64_t>(refs[i].count, 0xFFFFFFFFu));
          }
        }
        const en::gal::roles::ItemInfo game = en::gal::roles::info(en::gal::roles::Item::GameState);
        // Which of the hits' objects is of the class the game state's lead names (the leads' [statics]): each
        // object's first word, one guarded read, against the image's own type information. The fifteenth round
        // had 17 such fields behind 13 slots; the class tells the game's state among them.
        pair_leads_ = namer_ != nullptr ? namer_->static_lead_tables(game.label) : 0;
        std::size_t lead_hits = 0, lead_at = 0;
        for (std::size_t i = 0; i < f.hits.size() && pair_leads_ != 0; ++i) {
          const lodestar::PairHit& h = f.hits[i];
          if (h.width != 4) continue;
          std::array<std::byte, 8> slot{};
          std::uint64_t object = 0;
          if (s_.sys->image().read(h.rva, slot)) std::memcpy(&object, slot.data(), 8);
          const std::optional<std::uint64_t> first = object != 0 ? read_word(object) : std::nullopt;
          const std::uint64_t base = s_.sys->module_base();
          if (!first || *first < base || *first - base > 0xFFFFFFFFull) continue;
          if (namer_->static_lead_class(game.label, static_cast<std::uint32_t>(*first - base)) == 0) continue;
          pair_lead_.insert({h.rva, h.offset});
          if (lead_hits++ == 0) lead_at = i;
        }
        // One 32-bit field alone names the slot; so does the one field in an object of the lead's class.
        const std::size_t pick = lead_hits == 1 ? lead_at : 0;
        const bool names = (f.word_hits == 1 || lead_hits == 1) && !f.overrun && !f.hits.empty() &&
                           f.hits[pick].width == 4 && !named_at(f.hits[pick].rva);
        if (names) {
          lodestar::InvariantFound& v = invariant(game.id, game.label, f.hits[pick].rva, f.hits[pick].offset);
          v.rose = 2;  // the two worlds, each read as its character's slot
          v.passes = 2;
        }
        log(Line("read").word("stage", "pair_done").num("word_hits", f.word_hits).num("byte_hits", f.byte_hits)
                .flag("overrun", f.overrun).flag("names", names).num("leads", pair_leads_)
                .num("lead_hits", lead_hits)
                .num("offset", f.hits.empty() ? 0 : f.hits[pick].offset)
                .num("sites", f.hits.empty() ? 0 : pair_sites_[f.hits[pick].rva]));
      }
      f.leads = pair_leads_;
      for (lodestar::PairHit& h : f.hits) {
        const auto sites = pair_sites_.find(h.rva);
        if (sites != pair_sites_.end()) h.sites = sites->second;
        h.lead = pair_lead_.count({h.rva, h.offset}) != 0;
      }
      found_.pair = std::move(f);
    }
    if (parts_ != nullptr) {
      lodestar::PartsFound f = parts_->found();
      if (f.phase != parts_phase_said_) {
        parts_phase_said_ = f.phase;
        log(Line("read").word("stage", "parts_phase").num("phase", f.phase).num("passes", f.passes)
                .num("absent", f.absent).num("parts", f.parts.size()).num("moves", f.moves_total)
                .num("falls", f.falls_total));
      }
      found_.parts = std::move(f);
    }
    if (plan_ != w::kPlanRounds && !voice_plan() && !job_ && survey_ == nullptr &&
        marks_seen_ >= kSurveyMark) {
      make_survey();
    }
    if (scan_like() && phase_ == nullptr && marks_seen_ >= kSurveyMark) {
      // Discovery was not through at the first mark: the marks gone by are the scan's phases gone by.
      make_phase();
      for (std::uint32_t m = 0; phase_ != nullptr && m < marks_seen_; ++m) phase_->mark(marks_kept_[m]);
    }
    if (phase_ != nullptr) found_.phases = phase_->found();
    if (plan_ == w::kPlanMenus && fields_ == nullptr && marks_seen_ >= kSurveyMark) {
      make_fields();
      for (std::uint32_t m = 0; fields_ != nullptr && m < marks_seen_; ++m) fields_->mark(marks_kept_[m]);
    }
    // The camera's plan: the watch from the title screen on, as soon as discovery is through (what the menus'
    // number reads at the title, Engine's question); the two searches from the first mark.
    if ((plan_ == w::kPlanCamera || plan_ == w::kPlanSets || plan_ == w::kPlanTalk || voice_plan()) &&
        fields_ == nullptr) {
      make_fields();
      for (std::uint32_t m = 0; fields_ != nullptr && m < marks_seen_; ++m) fields_->mark(marks_kept_[m]);
    }
    if (voice_plan() && !seeks_tried_ && marks_seen_ >= kSurveyMark) {
      // Discovery was not through at the first mark: the marks gone by are handed on with their times.
      make_voice();
      if (tape_plan()) make_tape();
      for (std::uint32_t m = 0; m < marks_seen_; ++m) {
        if (talk_ != nullptr) talk_->mark();
        if (follow_ != nullptr) follow_->mark(marks_kept_[m]);
      }
      tape_marks();
    }
    if (plan_ == w::kPlanCamera && !seeks_tried_ && marks_seen_ >= kSurveyMark) {
      make_seeks();
      for (std::uint32_t m = 0; m < marks_seen_; ++m) {
        if (camera_ != nullptr) camera_->mark();
        if (handles_ != nullptr) handles_->mark();
      }
    }
    if ((plan_ == w::kPlanSets || plan_ == w::kPlanTalk) && !seeks_tried_ && marks_seen_ >= kSurveyMark) {
      make_sets();
      for (std::uint32_t m = 0; m < marks_seen_; ++m) {
        if (camera_watch_ != nullptr) camera_watch_->mark();
        if (players_ != nullptr) players_->mark();
        if (lists_ != nullptr) lists_->mark();
        if (talk_ != nullptr) talk_->mark();
      }
    }
    if (camera_watch_ != nullptr) found_.camera_read = camera_watch_->found();
    if (players_ != nullptr) found_.player_set = players_->found();
    if (lists_ != nullptr) found_.lists = lists_->found();
    if (talk_ != nullptr) found_.talk = talk_->found();
    if (follow_ != nullptr) found_.follow = follow_->found();
    if (tape_ != nullptr) found_.tape = tape_->found();
    if (tables_ != nullptr) found_.tables = tables_->found();
    if (small_ != nullptr) found_.small = small_->found();
    if (points_ != nullptr) found_.points = points_->found();
    if (turns_ != nullptr) {
      found_.turns = turns_->found();
      found_.turns->missed = found_.turns->missed || turns_missed_;
    }
    if (words_ != nullptr) found_.words = words_->found();
#if EN_TRIAL
    if (trials_ != nullptr) found_.trials = trials_->found();
#endif
    if (layout_watch_ != nullptr) found_.layout = layout_watch_->found();
    if (stores_ != nullptr) found_.stores = stores_->found();
    if (voice_plan() && body_ != nullptr) {
      // The summoned spirits and the subtitles' two states, as the reader read them through the layout.
      lodestar::SummonsFound summons = body_->summons_read();
      if (summons.frames != 0) found_.summons = std::move(summons);
      auto states = body_->subtitles_read();
      found_.subtitle_talk = std::move(states[0]);
      found_.subtitle_event = std::move(states[1]);
    }
    if ((plan_ == w::kPlanSets || plan_ == w::kPlanTalk) && body_ != nullptr) {
      found_.ride_states.clear();
      for (lodestar::KindTold& k : body_->rides_read()) {
        if (k.sightings != 0) found_.ride_states.push_back(std::move(k));
      }
    }
    if ((plan_ == w::kPlanTalk || voice_plan()) && body_ != nullptr) {
      // The near characters' types by value again (the twenty-sixth round's report left them out).
      found_.kinds.clear();
      for (lodestar::KindTold& k : body_->kinds_read()) {
        if (k.sightings != 0) found_.kinds.push_back(std::move(k));
      }
    }
    if (fields_ != nullptr) found_.fields = fields_->found();
    if (camera_ != nullptr) found_.camera = camera_->found();
    if (handles_ != nullptr && body_ != nullptr) {
      found_.handles = handles_->found();
      found_.kinds.clear();
      for (lodestar::KindTold& k : body_->kinds_read()) {
        if (k.sightings != 0) found_.kinds.push_back(std::move(k));
      }
    }
    if (sheet_like() && marks_seen_ >= kSurveyMark) {
      if (sheet_ == nullptr) make_sheet();
      if (plan_ == w::kPlanSheet && parts_ == nullptr && marks_seen_ < kSheetRideEndMark) make_parts_for_sheet();
    }
    // The stay's plan: twenty seconds after the death's mark the survey has what it is after, and is slowed, so
    // that the reader's time goes to the sheet scan and the watch.
    if (plan_ == w::kPlanStay && !stay_slowed_ && survey_ != nullptr && marks_kept_.size() >= kStayDeathMark &&
        s_.sys->now_us() - marks_kept_[kStayDeathMark - 1] >= kStaySettleUs) {
      stay_slowed_ = true;
      survey_->set_every(kStaySlowUs);
      log(Line("read").word("stage", "stay_slowed").num("survey_every_ms", kStaySlowUs / 1000));
    }
    if (sheet_ != nullptr) {
      lodestar::SheetFound f = sheet_->found();
      if (f.phase != sheet_phase_said_) {
        sheet_phase_said_ = f.phase;
        log(Line("read").word("stage", "sheet_phase").num("phase", f.phase).num("passes", f.passes)
                .num("absent", f.absent)
                .num("save_numbers", f.objects.empty() ? 0 : f.objects[0].fields_total)
                .num("sheet_numbers", f.objects.size() < 2 ? 0 : f.objects[1].fields_total));
      }
      found_.sheet = std::move(f);
    }
    judge();
    if (survey_ != nullptr) {
      lodestar::SurveyFound f = survey_->found();
      if (f.phase != survey_phase_said_ || (f.deaths != survey_deaths_said_)) {
        survey_phase_said_ = f.phase;
        survey_deaths_said_ = f.deaths;
        log(Line("read").word("stage", "survey_phase").num("phase", f.phase).num("passes", f.passes)
                .num("absent", f.absent).num("tracked", f.tracked).num("listed", f.most_listed)
                .num("deaths", f.deaths).num("fields", f.fields_total).num("dead_bits", f.dead_total)
                .num("screen_bits", f.screen_total));
      }
      found_.survey = std::move(f);
    }
    if (backend_ != nullptr && body_ != nullptr) {
      // EldenNet's own reader on the world's leads: the spans the tester's marks have opened so far.
      lodestar::WorldRead f = body_->world_read();
      const std::size_t spans = std::min<std::size_t>(std::size_t{marks_seen_} + 1, lodestar::WorldRead::kSpans);
      f.pos_frames_by.resize(spans);
      f.pos_moved_by.resize(spans);
      f.at_marks.resize(spans);
      f.chr_object_by.resize(spans);
      f.chr_dead_by.resize(spans);
      f.chr_on_screen_by.resize(spans);
      if (lines_plan()) {
        f.close_by.resize(spans * lodestar::WorldRead::kClose);
        f.close_more_by.resize(spans);
      } else {
        f.close_by.clear();
        f.close_more_by.clear();
      }
      f.talk_way_by.resize(spans);
      for (const auto by : {&lodestar::WorldRead::self_frames_by, &lodestar::WorldRead::self_dead_by,
                            &lodestar::WorldRead::self_block_changes_by, &lodestar::WorldRead::calls_by,
                            &lodestar::WorldRead::player_by, &lodestar::WorldRead::hp_zero_by,
                            &lodestar::WorldRead::fp_changes_by, &lodestar::WorldRead::stamina_changes_by,
                            &lodestar::WorldRead::level_changes_by, &lodestar::WorldRead::hp_most_changes_by,
                            &lodestar::WorldRead::fp_most_changes_by, &lodestar::WorldRead::stamina_most_changes_by,
                            &lodestar::WorldRead::lock_set_by, &lodestar::WorldRead::lock_fields_by,
                            &lodestar::WorldRead::lock_near_by, &lodestar::WorldRead::fp_low_by,
                            &lodestar::WorldRead::stamina_low_by, &lodestar::WorldRead::load_rose_by,
                            &lodestar::WorldRead::load_other_by, &lodestar::WorldRead::ride_set_by,
                            &lodestar::WorldRead::open_set_by, &lodestar::WorldRead::odd_kind_by}) {
        (f.*by).resize(spans);
      }
      if (f.calls != 0 && !world_said_) {
        world_said_ = true;
        log(Line("read").word("stage", "world").num("lacks", f.lacks).num("fields_bound", f.fields_bound));
      }
      if (f.calls != 0) found_.world = std::move(f);
    }
    // A report the writer refuses (too large, most likely: a long round's watch) is written again smaller, a step
    // at a time: the watched object with the most words loses them (and says so), then the next, the flags' objects
    // last (theirs are what this round is after); with no words left, the sweep's flips go, the longest list
    // first; then the watch, then the sweep. The sixth round dropped every object's words at once.
    const std::uint32_t flags_id = en::gal::roles::info(en::gal::roles::Item::EventFlags).id;
    if (scan_like() && found_.sheet) {
      for (lodestar::SheetObject& o : found_.sheet->objects) {
        if (o.fields.size() > kTourSheetNumbers) {
          o.fields.resize(kTourSheetNumbers);
          o.cut = true;
        }
      }
    }
    if ((scan_like() || voice_plan() || foes_plan()) && body_ != nullptr) {
      // What the round itself costs (the engine's question, with the owner's word of 2026-11-28, O151): nothing of
      // it is read from the game's memory. (GraceUI's question of the game's window is the launcher's to answer,
      // from outside the game: its log has the line.)
      const std::uint64_t own = own_bytes();
      own_most_ = std::max(own_most_, own);
      lodestar::CostFound cost;
      const auto mb = [](std::uint64_t bytes) { return static_cast<std::uint32_t>((bytes + (1u << 19)) >> 20); };
      cost.own_mb_start = mb(own_start_);
      cost.own_mb_most = mb(own_most_);
      cost.own_mb_end = mb(own);
      cost.reader_busy_ms = body_->busy_ms();
      cost.session_s = (s_.sys->now_us() - began_us_) / 1'000'000;
      cost.asked = body_->asks().asked();
      cost.ask_us = body_->asks().ask_us();
      cost.copy_us = body_->asks().copy_us();
      cost.ask_most_us = body_->asks().ask_most_us();
      cost.copy_most_us = body_->asks().copy_most_us();
      cost.questions = body_->asks().questions();
      cost.again_step = body_->asks().again_step();
      cost.again_across = body_->asks().again_across();
      cost.failed_again = body_->asks().failed_again();
      cost.tape_warm_looks = body_->tape_warm_looks();
      cost.tape_news = body_->tape_news();
      cost.tape_news_looks = body_->tape_news_looks();
      cost.left = left_us_ != 0;
      cost.left_ms = left_us_ != 0 ? (s_.sys->now_us() - left_us_) / 1000 : 0;
      found_.cost = cost;
    }
    if (foes_plan() && body_ != nullptr) {
      // The foes watch's tally as the reader last handed it over, and the flags it watches, in the tally's order.
      auto tally = std::make_shared<en::gal::WorldFoes>();
      body_->foes_read(*tally);
      if (found_.foe_flags.empty()) found_.foe_flags = watched_flags();
      const std::uint64_t told = (std::uint64_t{tally->place_n} << 40) ^ (std::uint64_t{tally->episode_n} << 20) ^
                                 tally->change_n ^ (std::uint64_t{tally->moment_n} << 52);
      if (tally->on && told != foes_said_) {
        foes_said_ = told;
        std::uint64_t moments = 0, moments_told = 0;
        for (const std::uint32_t n : tally->moments_by) moments += n;
        for (const std::uint32_t n : tally->moments_told) moments_told += n;
        log(Line("read").word("stage", "foes").num("looks", tally->looks).num("looks_read", tally->looks_read)
                .num("places", tally->place_n).num("episodes", tally->episode_n).num("changes", tally->change_n)
                .num("dropped", tally->episodes_dropped + tally->places_dropped + tally->changes_dropped)
                .num("moments", moments).num("moments_told", moments_told).num("menu_states", tally->menu_state_n));
      }
      // The launcher's own counts of its pictures, as the block holds them now.
      const block::Shots shots = block::shots();
      tally->pictures.read = shots.read;
      tally->pictures.state = shots.state;
      tally->pictures.taken = shots.taken;
      tally->pictures.rate = shots.rate;
      tally->pictures.cap = shots.cap;
      tally->pictures.away = shots.away;
      tally->pictures.failed = shots.failed;
      tally->pictures.covered = shots.covered;
      tally->pictures.kib = shots.kib;
      tally->pictures.system_page = shots.system_page;
      tally->pictures.timed = shots.timed;
      tally->pictures.copy_us = shots.copy_us;
      tally->pictures.encode_us = shots.encode_us;
      tally->pictures.copy_most_us = shots.copy_most_us;
      tally->pictures.encode_most_us = shots.encode_most_us;
      found_.foes = std::move(tally);
    }
    auto text = lodestar::write_report(found_);
    for (int smaller = 0; !text && smaller < 400; ++smaller) {
      if (refusals_++ < 4) {
        // The place it was refused at, by the report's own keys ("layout_reads.layout_stands"), its item left out.
        const std::string_view where = text.error().where;
        log(Line("read").word("report", "refused").num("try", static_cast<std::uint64_t>(smaller))
                .word("at", where.empty() ? "all" : where.substr(0, where.find('[')))
                .flag("too_large", text.error().problem.find("larger") != std::string::npos),
            LogLevel::Error);
      }
      if (found_.foes && !found_.foes_words_cut && !found_.watch && !found_.sweep && !found_.tree) {
        // The foes watch: the words around each place go, and the report says so.
        found_.foes_words_cut = true;
        log(Line("read").word("report", "foes_words_cut"), LogLevel::Warn);
        text = lodestar::write_report(found_);
        continue;
      }
      // The tour's plan is not after the sheet's numbers: they go first, down to 64 an object; and what it is
      // after goes last of all, when everything else is gone: the longest list of the scan by phases' fits, half
      // at a time (the owner, 2026-11-28: "make sure the limit is high enough to capture everything we need").
      if (scan_like() && found_.sheet) {
        lodestar::SheetObject* big = nullptr;
        for (lodestar::SheetObject& o : found_.sheet->objects) {
          if (o.fields.size() > 64 && (big == nullptr || o.fields.size() > big->fields.size())) big = &o;
        }
        if (big != nullptr) {
          big->fields.resize(64);
          big->cut = true;
          log(Line("read").word("report", "sheet_cut").num("which", big->which).num("numbers", big->fields.size()),
              LogLevel::Warn);
          text = lodestar::write_report(found_);
          continue;
        }
      }
      lodestar::PhasePatternFound* fits = nullptr;
      if (found_.phases) {
        for (lodestar::PhasePatternFound& p : found_.phases->patterns) {
          if (p.hits.size() > 64 && (fits == nullptr || p.hits.size() > fits->hits.size())) fits = &p;
        }
      }
      // The sheet scan's numbers go last of all, half of the longer list at a time from its far end (the round is
      // after them), and the list says that it was cut.
      lodestar::SheetObject* cut = nullptr;
      if (found_.sheet) {
        for (lodestar::SheetObject& o : found_.sheet->objects) {
          if (o.fields.size() > 64 && (cut == nullptr || o.fields.size() > cut->fields.size())) cut = &o;
        }
      }
      if (!found_.watch && !found_.sweep && !found_.tree && !found_.backend && !found_.state && cut == nullptr) {
        if (fits == nullptr) break;
        fits->hits.resize(fits->hits.size() / 2);
        fits->cut = true;
        log(Line("read").word("report", "fits_cut").num("pattern", fits->pattern).num("fits", fits->hits.size()),
            LogLevel::Warn);
        text = lodestar::write_report(found_);
        continue;
      }
      lodestar::WatchObject* most = nullptr;
      if (found_.watch) {
        // (Where the watch is a second reading, the clock's and the save data's words are kept as the flags' are.)
        const std::uint32_t clock_id = en::gal::roles::info(en::gal::roles::Item::WorldClock).id;
        const std::uint32_t save_id = en::gal::roles::info(en::gal::roles::Item::SaveData).id;
        const auto kept = [&](const lodestar::WatchObject& o) {
          return o.id == flags_id || (watch_like() && (o.id == clock_id || o.id == save_id));
        };
        const auto ahead = [&](const lodestar::WatchObject& a, const lodestar::WatchObject& b) {
          if (kept(a) != kept(b)) return kept(b);
          return a.words.size() > b.words.size();
        };
        for (lodestar::WatchObject& o : found_.watch->objects) {
          if (!o.words.empty() && (most == nullptr || ahead(o, *most))) most = &o;
        }
      }
      lodestar::SweepTarget* longest = nullptr;
      if (found_.sweep) {
        for (lodestar::SweepTarget& t : found_.sweep->targets) {
          if (!t.flips.empty() && (longest == nullptr || t.flips.size() > longest->flips.size())) longest = &t;
        }
      }
      // With no words left: the object with the most runs of bits listed loses them (its rises and their jumps
      // stay).
      lodestar::WatchObject* fullest = nullptr;
      if (found_.watch && most == nullptr) {
        for (lodestar::WatchObject& o : found_.watch->objects) {
          const std::size_t runs = o.bits.size() + o.hours.size();
          if (runs != 0 && (fullest == nullptr || runs > fullest->bits.size() + fullest->hours.size())) fullest = &o;
        }
      }
      if (most != nullptr) {
        log(Line("read").word("report", "smaller").num("rva", most->rva).num("offset", most->offset)
                .num("via", most->via).num("words", most->words.size()));
        left_out_.push_back(way_key(*most));
        most->words.clear();
        most->words_left_out = true;
      } else if (fullest != nullptr) {
        fullest->bits.clear();
        fullest->hours.clear();
        std::erase_if(fullest->jumps, [](const lodestar::JumpEvent& e) { return e.as == lodestar::JumpAs::Hour; });
      } else if (longest != nullptr) {
        longest->flips.clear();
      } else if (found_.watch) {
        found_.watch.reset();
      } else if (found_.sweep) {
        found_.sweep.reset();
      } else if (found_.tree) {
        found_.tree.reset();
      } else if (found_.backend) {
        found_.backend.reset();
      } else if (found_.state) {
        found_.state.reset();
      } else {
        cut->fields.resize(cut->fields.size() / 2);
        cut->cut = true;
        log(Line("read").word("report", "sheet_cut").num("which", cut->which).num("numbers", cut->fields.size()),
            LogLevel::Warn);
      }
      text = lodestar::write_report(found_);
    }
    // A report that could not be written, however small it was made, or that the file refused: said in the log
    // (every thirtieth time, a minute apart) and to the launcher's panel, for the files then stand still while the
    // round goes on (the twentieth round's two runs).
    const bool wrote = text.has_value() && write_text(folder_ + L"\\lodestar-found.json", *text);
    if (!wrote) {
      if (report_failures_++ % 30 == 0) {
        log(Line("read").word("report", "lost").num("failures", report_failures_).flag("written", text.has_value()),
            LogLevel::Error);
      }
    } else if (report_failed_) {
      log(Line("read").word("report", "back").num("failures", report_failures_));
    }
    if (report_failed_ != !wrote) {
      report_failed_ = !wrote;
      judge();
    }
    if (wrote) stay_written();
    const std::uint64_t placed = held_.named + found_.invariants.size();
    if (!table && placed == tabled_) return;
    tabled_ = placed;
    const lodestar::DraftTable draft = lodestar::draft_table(found_, ids_, provenance_, *image_, s_.sys->image());
    (void)write_text(folder_ + L"\\lodestar-table.toml", draft.text);
    log(Line("read").word("stage", "table").num("entries", draft.entries).num("left_out", draft.left_out)
            .num("witnesses_dropped", draft.witnesses_dropped));
  }

  // The thirty-first round's leaving (WHY§1163's ruling 3 as Engine amended it, K88 and K89). The game's
  // window counts as gone when it has stood and two looks a tenth of a second apart find none (a minimised or a
  // covered window still stands, and so does a loading screen).
  [[nodiscard]] bool window_gone() {
    if (main_window()) {
      window_stood_ = true;
      gone_looks_ = 0;
      return false;
    }
    return window_stood_ && ++gone_looks_ >= 2;
  }

  // The round leaves before the game ends: the reader reads nothing more, the tape's last bytes and the last report
  // are written, the log has its last line, and from then on nothing of EldenNet's touches a heap, a file or a
  // lock: T2 only sleeps, T10 only sleeps, T11 closes the log and only sleeps, and this thread sleeps here.
  // Nothing is freed on the way (ARCH §1.7). The block's word says that the round left (kGatherLeft), and the
  // bit comes off again if a call of operator new is counted on T1 or T2 after it.
  [[noreturn]] void leave() {
    left_us_ = s_.sys->now_us();
    log(Line("read").word("stage", "leave").num("marks", marks_seen_));
    bool parked = body_ == nullptr;
    if (body_ != nullptr) {
      body_->park();
      for (int i = 0; i < 400 && !parked; ++i) {
        parked = body_->parked_seen();
        if (!parked) Sleep(5);
      }
    }
#if EN_TRIAL
    if (trials_ != nullptr) trials_->leave();  // everything of ours goes back
#endif
    write_tape();
    write(false);
    if (words_ != nullptr) {
      const lodestar::WordsFound w = words_->found();
      log(Line("read").word("stage", "talk_words").num("state", w.state).num("sheet_miss", w.sheet_miss)
              .num("text_miss", w.text_miss).num("table", w.table).num("lines", w.lines).num("read", w.read)
              .num("no_text", w.no_text).num("wordless", w.wordless).num("unread", w.unread));
    }
    log(Line("read").word("stage", "left").flag("reader_parked", parked).num("tape_waiting", tape_written_.waiting.size())
            .num("points_waiting", points_written_.waiting.size())
            .num("ms", (s_.sys->now_us() - left_us_) / 1000));
    s_.round_left.store(true, std::memory_order_release);
    arm_allocation_watch(true);
    for (int i = 0; i < 200 && !g_reader_asleep.load(std::memory_order_acquire); ++i) Sleep(5);
    Sleep(120);  // T11 looks at its ring every 50 ms: the last lines are written and the log is closed by now
    const std::uint64_t news = allocations_watched();
    block::probe_gathered(gathered_said_ | w::kGatherLeft);
    for (bool stirred = false;;) {
      Sleep(333);
      if (!stirred && allocations_watched() != news) {
        stirred = true;
        block::probe_gathered(gathered_said_);
      }
    }
  }

  // T1 as the round's reporter, for the session: the naming again while a lead is unnamed, the files every 2 s, and a
  // line of the trial's counts every 10 s.
  [[noreturn]] void report_loop() {
    std::uint64_t said = 0;
    std::uint64_t wrote = since_ms();
    for (;;) {
      if (speaker_plan() || foes_plan()) {
        // Plan 13 looks for the game's window ten times a second, and leaves once it has stood and is gone.
        for (int i = 0; i < 5; ++i) {
          Sleep(100);
          if (window_gone()) leave();
        }
      } else {
        Sleep(500);
      }
      write_tape();  // the tape's new bytes, twice a second
#if EN_TRIAL
      if (trials_ != nullptr && trials_->struck()) {
        log(Line("read").word("stage", "trial_stopped").word("by", "key").num("mark", marks_seen_), LogLevel::Warn);
      }
      if (trials_ != nullptr && trials_->ask(since_ms())) {
        const Trials::Silence said = trials_->silence();
        log(Line("read").word("stage", "silence").word("how", said.how).word("why", said.why.empty() ? "none" : said.why).num("starts", said.starts)
                .num("told", said.told).num("open_ms", said.open_ms).num("ms", said.took_ms).num("most_kb", said.most_kb).num("cpu_ms", said.cpu_ms),
            said.how == "failed" ? LogLevel::Warn : LogLevel::Info);
      }
#endif
      // The searches' hand-overs twice a second; the naming, the files and the lines at their own paces.
      if (trial_ != nullptr && body_ != nullptr) {
        if (!searching_ && (trial_->found().world_readings != 0 || since_ms() - trial_at_ms_ >= kSearchAfterMs)) {
          start_searches();
        }
        if (searching_ && !backend_tried_) prepare_backend();
        if (searching_ && !foes_plan()) slot_searches();
        // The tape's plan: the tape from the moment the save is loaded and the round has named once (the statics
        // it follows), with the marks gone by; at the first mark at the latest (below).
        if (job_) make_job_seeks();
        if ((tape_plan() || taped_job()) && tape_ == nullptr && !tape_tried_ && trial_->found().world_readings != 0 &&
            held_.passes != 0) {
          make_tape();
          tape_marks();
        }
      }
      // The tester's marks (the launcher's panel: a task confirmed as done): the sweep keeps what flipped around
      // each, and starts its next pass at once.
      // A mark that comes before the sweep has a target is kept and handed on when it has, so that the marks keep
      // their numbers.
      // (The foes watch has no marks: its two tasks confirm nothing, and a mark from anywhere else starts nothing.
      // A focused job has them, though it has the foes watch's reading too.)
      for (const std::uint32_t n = plan_ == w::kPlanFoes ? marks_seen_ : block::marks(); marks_seen_ < n;) {
        ++marks_seen_;
        marks_kept_.push_back(s_.sys->now_us());
        if (plan_ == w::kPlanRounds) {
          if (state_ != nullptr) state_->ask();  // the tester says the game is in the next state
          if (marks_seen_ == kFirstWorldMark) make_pair();
          if (marks_seen_ == kSecondWorldMark) {
            if (pair_ != nullptr) pair_->ask();
            if (chars_ == nullptr) make_chars();
            if (chars_ != nullptr) chars_->ask(marks_seen_);
          }
          if (parts_ != nullptr) parts_->mark(marks_kept_.back());  // the tester's next phase
          // The second world's mark opens the parts watch's first phase (the standing task), where the layout can
          // start it; the marks after it move it on.
          if (marks_seen_ == kSecondWorldMark) make_parts_by_layout();
        } else if (job_) {
          // A focused job has none of the older plans' parts: its presses go to its own readers. The tables' survey
          // makes a second pass at the first press, in the world.
          if (small_ != nullptr) small_->mark();
          if (points_ != nullptr) points_->mark();
          if (turns_ != nullptr) turns_->mark();
          if (layout_watch_ != nullptr) layout_watch_->mark();
          make_job_seeks();  // (one made now has the marks gone by, this one among them)
          if (tables_ != nullptr && marks_seen_ == 1) tables_->again();
          if (taped_job()) make_tape();
          tape_marks();
        } else {
          // The survey's plan: its first mark (the tester stands in the world) starts the survey, in its standing
          // phase; each mark after it moves the survey on. The sheet's plan has the survey too, and beside it the
          // sheet scan and the parts watch, from the same mark.
          if (survey_ != nullptr) survey_->mark(marks_kept_.back());
          if (marks_seen_ == kSurveyMark && !voice_plan()) make_survey();
          if (sheet_like()) {
            if (sheet_ != nullptr) sheet_->mark(marks_kept_.back());
            if (marks_seen_ == kSurveyMark) make_sheet();
          }
          if (scan_like()) {
            if (marks_seen_ == kSurveyMark) make_phase();
            if (phase_ != nullptr) phase_->mark(marks_kept_.back());
          }
          if (plan_ == w::kPlanMenus || plan_ == w::kPlanCamera || plan_ == w::kPlanSets || plan_ == w::kPlanTalk ||
              voice_plan()) {
            if (marks_seen_ == kSurveyMark) make_fields();
            if (fields_ != nullptr) fields_->mark(marks_kept_.back());
          }
          if (voice_plan()) {
            if (marks_seen_ == kSurveyMark) {
              make_voice();
              if (tape_plan()) make_tape();
            }
            if (talk_ != nullptr) talk_->mark();
            if (follow_ != nullptr) follow_->mark(marks_kept_.back());
            tape_marks();
          }
          if (plan_ == w::kPlanSets || plan_ == w::kPlanTalk) {
            if (marks_seen_ == kSurveyMark) make_sets();
            if (camera_watch_ != nullptr) camera_watch_->mark();
            if (players_ != nullptr) players_->mark();
            if (lists_ != nullptr) lists_->mark();
            if (talk_ != nullptr) talk_->mark();
          }
          if (plan_ == w::kPlanCamera) {
            if (marks_seen_ == kSurveyMark) make_seeks();
            if (camera_ != nullptr) camera_->mark();
            if (handles_ != nullptr) handles_->mark();
          }
          if (plan_ == w::kPlanSheet) {
            // The parts watch has the stand and the ride, and is through at the ride's end (the third mark).
            if (parts_ != nullptr && marks_seen_ < kSheetRideEndMark) parts_->mark(marks_kept_.back());
            if (parts_ != nullptr && marks_seen_ == kSheetRideEndMark && body_ != nullptr) body_->set_parts(nullptr);
            if (marks_seen_ == kSurveyMark) make_parts_for_sheet();
          }
        }
        if (body_ != nullptr) body_->world_mark();
        log(Line("read").word("stage", "mark").num("n", marks_seen_).flag("sweep", sweep_ != nullptr));
        marks_judged_ = false;
      }
      // A mark's task is judged a moment after the mark (the reader's next frame opens the span), and at every
      // report after it.
      if (!marks_judged_ && !marks_kept_.empty() && s_.sys->now_us() - marks_kept_.back() >= 1'500'000) {
        marks_judged_ = true;
        judge();
      }
      for (; sweep_ != nullptr && marks_given_ < marks_kept_.size(); ++marks_given_) {
        sweep_->mark(marks_kept_[marks_given_]);
      }
      if (since_ms() - wrote < (foes_plan() ? kFoesReportEveryMs : kReportEveryMs)) continue;
      wrote = since_ms();
      const bool unnamed = held_.named < held_.managers.size();
      if (unnamed && since_ms() - last_pass_ms_ >= kNameEveryMs) {
        name_pass();
        add_named();
      }
      write(false);
      if (trial_ != nullptr && since_ms() - said >= 10'000) {
        said = since_ms();
        const lodestar::TrialFound t = trial_->found();
        std::uint64_t same = 0, null = 0, other = 0, fault = 0, torn = 0, faults = 0;
        for (const lodestar::TrialManager& m : t.managers) {
          same += m.same;
          null += m.null;
          other += m.other;
          fault += m.fault;
          torn += m.torn;
        }
        for (const std::uint64_t f : t.faults) faults += f;
        log(Line("read").word("stage", "trial").num("passes", held_.passes).num("named", held_.named)
                .num("of", held_.managers.size()).num("managers", t.managers.size()).num("readings", t.readings)
                .num("same", same).num("null", null).num("other", other).num("fault", fault).num("torn", torn)
                .num("faults", faults).num("world", t.world_readings).num("stage_changes", t.stage_changes)
                .num("p99_us", t.reading_p99_us).num("max_us", t.reading_max_us));
        if (watch_ != nullptr && rising_ != nullptr) {
          const lodestar::WatchFound seen = watch_->found();
          log(Line("read").word("stage", "held").num("watch_passes", seen.passes).num("wide_ways", seen.wide_ways)
                  .num("watched", seen.objects.size())
                  .num("rising_passes", rising_->passes()).num("rising_hits", rising_->hits().size())
                  .num("risen", rising_->risen())
                  .num("member_passes", members_ != nullptr ? members_->found().passes : 0)
                  .num("member_hits", members_ != nullptr ? members_->found().hits.size() : 0)
                  .num("search_faults", body_->reader().faults(en::gal::FaultKind::Copy))
                  .num("asked", body_->asks().asked()).num("refused_gone", body_->asks().refused_gone())
                  .num("refused_access", body_->asks().refused_access())
                  .num("copy_failed", body_->asks().copy_failed()).num("search_steps", body_->search_steps())
                  .num("search_cut", body_->search_cut()));
          if (sweep_ != nullptr) {
            const lodestar::SweepFound swept = sweep_->found();
            std::uint64_t bytes = 0, flips = 0, changed = 0;
            for (const lodestar::SweepTarget& t : swept.targets) {
              bytes += t.bytes;
              flips += t.flips.size();
              changed += t.changed_words;
            }
            log(Line("read").word("stage", "sweep").num("passes", swept.passes).num("targets", swept.targets.size())
                    .num("kib", bytes >> 10).num("changed_words", changed).num("flips", flips));
          }
        }
      }
    }
  }

  Shell& s_;
  std::wstring folder_;
  AskFirstCopier ask_first_;  // T1's own, for its one read at each instance
  const en::gal::ImageInfo* image_ = nullptr;  // the gate's, which lives for the process
  en::gal::derive::Leads leads_;
  en::gal::Catalogue ids_;
  lodestar::Found found_;
  lodestar::InstancesFound held_;
  en::gal::TableProvenance provenance_;
  lodestar::Namer* namer_ = nullptr;
  lodestar::Trial* trial_ = nullptr;
  Body* body_ = nullptr;
  en::shell::TalkEvents* events_ = nullptr;  // the thirty-fourth round's own Augur; lives for the process
  en::gal::probe::RisingSearch* rising_ = nullptr;
  bool clock_second_ = false;  // the log has said that a second static's object shows the world's clock
  lodestar::MemberSearch* members_ = nullptr;
  lodestar::Watch* watch_ = nullptr;
  bool play_time_way_ = false;
  lodestar::Sweep* sweep_ = nullptr;
  lodestar::TreeRead* tree_ = nullptr;
  lodestar::StateSearch* state_ = nullptr;
  bool state_dirty_ = false;                        // a save was loaded before the first pass was through
  bool state_said_ = false;
  lodestar::CharSearch* chars_ = nullptr;
  std::uint32_t chars_manager_ = 0;                 // the characters manager's static
  std::uint32_t main_player_word_ = 0;              // in the manager's object, by the build's layout; 0: not there
  std::uint32_t list_word_ = 0;                     // a list's bounds there, by the build's layout; 0: not there
  std::uint32_t parts_holder_at_ = 0;               // the holder of parts in a character, by the layout; 0: not there
  lodestar::PairSearch* pair_ = nullptr;
  bool pair_said_ = false;
  std::map<std::uint32_t, std::uint32_t> pair_sites_;  // by slot: the code's references to it
  std::set<std::pair<std::uint32_t, std::uint32_t>> pair_lead_;  // slot and field: its object is of the lead's class
  std::uint32_t pair_leads_ = 0;                    // tables of methods under the game state's lead's name
  lodestar::PartsWatch* parts_ = nullptr;
  bool parts_tried_ = false;
  std::uint32_t parts_phase_said_ = 0;
  bool world_said_ = false;
  std::uint32_t plan_ = 0;                          // the round's plan (watch.hpp's kPlan*), read once at its start
  std::optional<en::gal::job::JobFile> job_;        // plan kPlanJobFile: the job, read once at the round's start
  std::vector<std::vector<std::uint32_t>> job_watch_roots_;  // by its watch: its places among the tape's compared roots
  bool stay_slowed_ = false;                        // the stay's plan: the survey was slowed after the death
  bool stay_ways_ = false;                          //   the watch has its ways to the clock and the save data
  bool stay_clock_ = false, stay_play_ = false;     //   the report as last written holds the watch's reading of each
  [[nodiscard]] bool sheet_like() const noexcept { return plan_ == w::kPlanSheet || watch_like(); }
  // The plans in which the watch has its share and its ways to the clock and the save data (the stay, the tour).
  [[nodiscard]] bool watch_like() const noexcept { return plan_ == w::kPlanStay || scan_like(); }
  // The plans with the scan by phases (the tour, the states twice).
  // The voice's round, or the tape's, which is the voice's again with the tape beside it.
  // The narrow tape's two plans: the thirtieth round's, and the thirty-first's (the speaker's), which is the same
  // tape with the character at hand held through the talk, the summon list a step further and the answers kept.
  // The thirty-second round's two plans: the next tape with the talk record in it and its fields watched (14), and
  // the same reading over two short tasks by a body the game left (15; a run of its own, on another character).
  [[nodiscard]] bool body_plan() const noexcept { return plan_ == w::kPlanBody; }
  // The thirty-third round's plan (16): plan 14's reading, with the talk record read by the backend through the
  // layout beside it, over three talks.
  // The thirty-fourth round's plan (17): the reader's plan, with the round's own Augur stepped over each of the
  // reader's frames and the offer to talk read through the layout.
  // The thirty-fifth round's plan (18): the events' plan, with the leads for the menus by family read through the
  // layout, six objects behind the menus' object and the HUD's object on the tape at every look, and the talk's
  // second end told at the offer's return.
  [[nodiscard]] bool families_plan() const noexcept { return plan_ == w::kPlanFamilies; }
  // The thirty-sixth round's plan (19, the foes watch): no tasks, no marks, no tape and none of the searches; the
  // backend's world frames five times a second with the foes' look after each, the great foes' sheet's flags once
  // a second, the report every ten seconds, and the leaving when the game's window has gone.
  // The focused jobs (plans 20 to 23, Engine's K303) have that reading whole, with tasks and marks of their own.
  [[nodiscard]] bool foes_plan() const noexcept { return plan_ == w::kPlanFoes || job_.has_value(); }
  // The jobs with a tape beside it: all but the tables' (no tape on the two stores: its samples are the walker's).
  [[nodiscard]] bool taped_job() const noexcept {
    return job_ && !job_->watches.empty();
  }
  [[nodiscard]] std::uint32_t reader_marks() const noexcept { return families_plan() ? kFamiliesMarks : kReaderMarks; }
  [[nodiscard]] bool events_plan() const noexcept { return plan_ == w::kPlanEvents || families_plan(); }
  [[nodiscard]] bool reader_plan() const noexcept { return plan_ == w::kPlanReader || events_plan(); }
  [[nodiscard]] bool lines_plan() const noexcept { return plan_ == w::kPlanLines || body_plan() || reader_plan(); }
  [[nodiscard]] bool speaker_plan() const noexcept { return plan_ == w::kPlanSpeaker || lines_plan(); }
  [[nodiscard]] bool narrow_plan() const noexcept { return plan_ == w::kPlanNarrow || speaker_plan(); }
  [[nodiscard]] bool tape_plan() const noexcept { return plan_ == w::kPlanTape || narrow_plan(); }
  [[nodiscard]] bool voice_plan() const noexcept { return plan_ == w::kPlanVoice || tape_plan(); }
  // The flags the foes watch asks for, in the order of its tally: the round's own, then the job file's.
  [[nodiscard]] std::vector<en::gal::FoeFlagTold> watched_flags() const {
    std::vector<en::gal::FoeFlagTold> all;
    for (const en::shell::FoeFlag& f : en::shell::kFoeFlags) {
      all.push_back(en::gal::FoeFlagTold{f.id, static_cast<std::uint8_t>(f.kind)});
    }
    if (job_) {
      for (const std::uint32_t id : job_->flags) all.push_back(en::gal::FoeFlagTold{id, en::gal::FoeFlagTold::kJob});
    }
    return all;
  }
  [[nodiscard]] bool scan_like() const noexcept {
    return plan_ == w::kPlanTour || plan_ == w::kPlanTwice || plan_ == w::kPlanMenus || plan_ == w::kPlanCamera ||
           plan_ == w::kPlanSets || plan_ == w::kPlanTalk;
  }
  lodestar::CameraWatch* camera_watch_ = nullptr;   // the sets' plan: the camera as the reader read it
  lodestar::SetSeek* players_ = nullptr;            //   and the look at the set of players
  lodestar::ListsSeek* lists_ = nullptr;            // the talk's plan: the manager's other lists
  lodestar::TalkSeek* talk_ = nullptr;              //   and the talk's number and the line's text
  lodestar::FollowSeek* follow_ = nullptr;          // the voice's plan: the follow
  lodestar::TapeSeek* tape_ = nullptr;              // the tape's plan: the tape, and its file
  Written tape_written_{L"lodestar-tape.bin", "tape", {}};
#if EN_TRIAL
  Trials* trials_ = nullptr;                        // a job of the trials that write (O268)
#endif
  lodestar::PointsSeek* points_ = nullptr;          // the head's job (Engine's K915): the points that move with a body
  Written points_written_{L"lodestar-points.bin", "points", {}};
  // The compass's job (O280): the numbers that turn with the view; or a job's searches for a marker, one after another,
  // each with its file. turns_ is the one at work.
  struct Turning {
    lodestar::TurnSeek* seek = nullptr;
    Written written;
  };
  std::array<Turning, en::gal::job::kMaxMarkers> turnings_{{{nullptr, {L"lodestar-turns.bin", "turns", {}}},
                                                   {nullptr, {L"lodestar-turns-2.bin", "turns", {}}},
                                                   {nullptr, {L"lodestar-turns-3.bin", "turns", {}}},
                                                   {nullptr, {L"lodestar-turns-4.bin", "turns", {}}}}};
  lodestar::TurnSeek* turns_ = nullptr;
  std::size_t turns_tried_ = 0;  // how many of them were made, or could not be
  bool turns_missed_ = false;    // a press came too soon for one that has ended
  static constexpr int kUsesLines = 32;
  lodestar::UsesFound* uses_ = nullptr;
  std::size_t uses_next_ = 0, uses_row_ = 0;  // the function told of now, and which of its lines comes next
  bool uses_told_ = false;
  bool points_tried_ = false;                       //   and whether its making was tried (once)
  lodestar::WordsProof* words_ = nullptr;           // a job's talk_words
  std::uint32_t tables_said_ = 0;                   // the survey's passes told on the log
  lodestar::StoresWatch* stores_ = nullptr;         // the tables' job: the names EldenNet's own reader looks up
  lodestar::TablesSeek* tables_ = nullptr;          // the tables' job (plan 20): the survey of the two stores
  lodestar::LayoutWatch* layout_watch_ = nullptr;   // a job's fields, read through the build's table
  lodestar::SmallWatch* small_ = nullptr;           // the place's job (plan 21): the watch of small numbers
  std::uint64_t left_us_ = 0;  // when the game's window was seen gone (plan 13); nothing while it stands
  std::uint64_t foes_said_ = ~std::uint64_t{0};  // the foes watch's counts as the log last told them
  bool window_stood_ = false;  // the game's window was seen standing
  std::uint32_t gone_looks_ = 0;  // looks on end that found no window, after it stood
  bool tape_tried_ = false;                         //   and whether its making was tried (once)
  std::uint32_t tape_marks_ = 0;                    //   and how many of the marks it has had
  lodestar::CameraSeek* camera_ = nullptr;          // the camera's plan's two searches
  lodestar::HandleSeek* handles_ = nullptr;
  bool seeks_tried_ = false;
  lodestar::FieldWatch* fields_ = nullptr;          // the menus' plan's watch of listed fields
  bool fields_tried_ = false;
  lodestar::PhaseScan* phase_ = nullptr;            // the tour's scan by phases
  bool phase_tried_ = false;
  std::uint64_t began_us_ = 0;                      // when the round began
  std::uint64_t own_start_ = 0, own_most_ = 0;      // the DLL's own bytes then, and at their most at a report
  lodestar::CharSurvey* survey_ = nullptr;          // plan 1
  bool survey_tried_ = false;
  lodestar::SheetScan* sheet_ = nullptr;            // plan 2
  bool sheet_tried_ = false;
  std::uint32_t sheet_phase_said_ = 0;
  std::uint32_t gathered_said_ = 0;                 // the verdicts as last written for the launcher's panel
  bool marks_judged_ = true;                        // the newest mark's task has had its first verdict
  bool report_failed_ = false;                      // the last report could not be written
  std::uint64_t report_failures_ = 0;
  std::uint32_t survey_phase_said_ = 0;
  std::uint32_t survey_deaths_said_ = 0;
  std::size_t chars_looks_said_ = 0;                // looks whose end the log has told
  std::size_t state_looks_said_ = 0;                // looks whose end the log has told
  std::map<std::uint32_t, std::uint32_t> state_sites_;  // by slot: the code's references to it
  const en::gal::Gated* gated_ = nullptr;           // the gate's, which lives for the process
  en::gal::Discovery* discovery_ = nullptr;         // EldenNet's own, through the build's layout
  en::gal::Discovery* layout_ = nullptr;            // the same, from its making on: a job asks it before the backend
  bool layout_tried_ = false;
  std::uint64_t layout_ms_ = 0;
  en::gal::ErBackend* backend_ = nullptr;           // built on it; stepped on T2
  bool backend_tried_ = false;
  std::optional<lodestar::BackendFound> backend_found_;
  std::optional<std::uint32_t> holder_offset_;      // where the store keeps the holder, by the layout
  std::optional<std::uint32_t> index_field_;        // where a record keeps its block's index, by the layout
  std::vector<std::uint32_t> flag_ids_;             // the flags the backend is asked for
  std::vector<bool> flag_expected_;
  std::uint32_t flag_version_ = 0;
  std::vector<lodestar::BackendFlag> backend_flags_;
  bool store_looked_ = false;
  std::vector<std::uint32_t> divisor_at_;  // offsets in the flags' store that hold 1,000
  std::vector<std::uint32_t> block_at_;    // and 125
  std::uint32_t marks_seen_ = 0;
  std::vector<std::uint64_t> marks_kept_;  // each mark's time, on this process's clock
  std::size_t marks_given_ = 0;            // of those, the ones the sweep has
  bool flag_hops_ = false;
  bool flag_hops2_ = false;
  bool rising_stopped_ = false;
  std::vector<WayKey> left_out_;  // the watched objects whose words the report leaves out
  bool said_ways_ = true;
  std::uint32_t refusals_ = 0;
  lodestar::SearchFound search_;
  en::gal::probe::SlotSearch* slot_search_ = nullptr;  // the one T2 is stepping, if any
  en::gal::VtableSet* slot_set_ = nullptr;
  en::gal::probe::SlotSearch* retired_ = nullptr;      // the one taken back from T2, to be freed
  en::gal::VtableSet* retired_set_ = nullptr;
  std::uint64_t retired_step_ = 0;
  std::uint32_t slot_id_ = 0;
  std::map<std::uint32_t, std::uint64_t> searched_at_;  // by id: when its last slot search ended
  bool searching_ = false;
  std::uint64_t trial_at_ms_ = 0;
  std::uint64_t last_pass_ms_ = 0;
  std::uint64_t tabled_ = ~std::uint64_t{0};
};

}  // namespace

void run_read(Shell& s, const en::proto::Expected<en::gal::Gated, en::gal::GateFailure>* gated) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (gated == nullptr || !*gated) return;  // an unknown build took the banner path before this
    auto* round = new Round(s);                // lives for the process (R14): T1 stays its reporter
    round->run(**gated);
  });
}

}  // namespace eldennet

#else

namespace eldennet {
// A release build has no probe round.
void run_read(Shell&, const en::proto::Expected<en::gal::Gated, en::gal::GateFailure>*) noexcept {}
}  // namespace eldennet

#endif  // EN_PROBE
