// The game's own lines for the talk at hand, to be said in the person's own words (O267; proposal 0018; dll.hpp): what
// the core wants to know (Outputs::talk_want) and what it is told (CoreInput::GameLines), both on T6.
//
// - The talk's script is read by the devkit's reader, a process of its own beside the game (O73; en-shell's
//   talk_scripts.hpp). The flags that the script asks about, and the words of the rows it gives, are read in the game's
//   memory on the game's thread, a few at a time (en-gal's ask_talk), over the two rings of Shell. en-shell's
//   talk_read.hpp has the order of it.
// - Nothing of this runs, and nothing is asked of the game, while debug.game_talk is off.
// - A probe build answers from the tests' file instead, at the path ELDENNET_TEST_LINES names: one person's talk, as
//   the reader would give it, in words of the tests' own. {"roads": [{"after": [answers chosen], "lines": [{"id",
//   "text"}], "answers": [{"answer", "text", "lines": [...]}]}]}. A road that isn't there has no lines.
// - The words are the game's: in memory alone, never in a log. The log has how many lines, by numbers.
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/talk_read.hpp"
#include "en/shell/talk_said.hpp"
#include "en/shell/talk_scripts.hpp"
#include "reader_process.hpp"

#if EN_PROBE
#include <nlohmann/json.hpp>
#endif

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
using en::shell::TalkReading;
using en::shell::TalkScripts;
using en::shell::TalkWhose;

namespace {

constexpr std::uint64_t kUseMs = 60'000;  // from one of the log's lines on what the reader uses to the next

// What the words of one kind came to in one table, since the log last told it: counts, and the longest text met there.
struct Tally {
  en::proto::TalkAsk::Kind kind = en::proto::TalkAsk::Kind::Lines;
  std::uint32_t table = 0;  // 0: in none of them
  std::uint32_t read = 0, none = 0, unread = 0;
  std::uint32_t longest = 0;  // in UTF-16 units, as it stands there
};

struct Talk {
  std::optional<en::core::TalkWant> wanted;  // by the core, now
  bool asked = false;                        // since the tests' file last answered
  ReaderPipe process;
  TalkScripts scripts;
  TalkReading reading;
  en::shell::TalkSaid said;                  // what the game then says, held against it
  std::optional<en::core::TalkWant> want;    // as last given to the reading, and whose it was
  TalkWhose whose;
  bool warmed = false;                       // the game's tables proved, before the first talk needs them
  std::uint64_t used_ms = 0;                 // the last look at what the reader uses
  std::uint8_t words = 0;                    // the talk's words, as last logged
  std::vector<Tally> tallies;
  std::string_view none = "unseen";          // why nothing is named for this stretch, as far as the reading has told
  bool unseen = false;                       // said once of a talk with somebody whose body no snapshot has
  Talk(std::wstring program, std::string game)
      : process(std::move(program)), scripts(process, std::string(kVersionLabel), std::move(game)) {}
};
constinit Talk* g_talk = nullptr;  // T6's alone: made when the setting is first on, never destroyed

Talk& talk(const Shell& s) {
  if (g_talk == nullptr) g_talk = new Talk(s.paths.dll_dir + L"\\eldennet-devkit.exe", game_path(s));
  return *g_talk;
}

// What the reader's process holds and has cost so far: the first package's question (Quarry's ESQ24.5).
void write_use(Talk& t, std::uint64_t now) {
  t.used_ms = now;
  const auto use = t.process.use();
  if (!use) return;
  log(Line("game_lines").word("what", "reader_use").num("held_kb", use->held_kb).num("most_kb", use->most_kb)
          .num("cpu_ms", use->cpu_ms));
}

void count(Talk& t, const en::proto::TalkTold& told) {
  using Got = en::proto::TalkTold::Got;
  if (told.kind == en::proto::TalkAsk::Kind::Flags || told.id == 0) return;
  const auto same = [&](const Tally& y) { return y.kind == told.kind && y.table == told.table; };
  auto at = std::ranges::find_if(t.tallies, same);
  if (at == t.tallies.end()) at = t.tallies.insert(at, Tally{told.kind, told.table});
  ++(told.got == Got::Read ? at->read : told.got == Got::None ? at->none : at->unread);
  at->longest = std::max<std::uint32_t>(at->longest, told.units);
}

void write_tallies(Talk& t) {
  for (const Tally& y : std::exchange(t.tallies, {})) {
    log(Line("game_lines").word("what", "texts")
            .word("of", y.kind == en::proto::TalkAsk::Kind::Lines ? "lines" : "answers").num("table", y.table)
            .num("read", y.read).num("none", y.none).num("unread", y.unread).num("longest", y.longest));
  }
}

void write_notes(Talk& t) {
  using What = TalkScripts::Note::What;
  for (const TalkScripts::Note& n : t.scripts.take_notes()) {
    Line l("game_lines");
    l.word("what", "reader").word("does", en::shell::to_string(n.what)).word("how", n.how).num("ms", n.ms);
    if (n.what == What::Road) {
      l.num("lines", n.lines).num("answers", n.answers).num("needs", n.needs);
      if (n.asks) l.num("asks", *n.asks);
      if (n.more) l.flag("more", true);
      if (!n.stays.empty()) l.word("stays", n.stays);
    }
    if (n.exit) l.hex("exit", *n.exit);
    log(l, n.what == What::Stopped ? LogLevel::Warn : LogLevel::Info);
  }
  // First what the game said in the stretch that ended: the reading's notes may be of the next one already.
  for (const en::shell::TalkSaid::Note& n : t.said.notes()) {
    Line l("game_lines");
    l.word("what", "said").num("named", n.named).num("said", n.said).num("first", n.first).num("in_order", n.in_order)
        .num("known_ms", n.known_ms).num("first_ms", n.first_ms).num("offers", n.offers).num("chose", n.chose)
        .num("on_offer", n.on_offer);
    if (n.named == 0) l.word("none", t.none);
    log(l);
  }
  for (const TalkReading::Note& n : t.reading.notes()) {
    using Came = TalkReading::Note::What;
    t.none = n.what == Came::Wanted  ? "asking"
             : n.what == Came::Late  ? "late"
             : n.what == Came::Known ? "choice"  // the script stays at one before anybody speaks
                                     : n.why;
    Line l("game_lines");
    l.word("what", en::shell::to_string(n.what));
    if (n.what != TalkReading::Note::What::Wanted) {
      l.num("ms", n.ms).num("questions", n.questions).num("flags", n.flags).num("lines", n.lines)
          .num("answers", n.answers);
    }
    if (!n.why.empty()) l.word("why", n.why);
    log(l);
    if (n.what != TalkReading::Note::What::Wanted) write_tallies(t);
  }
}

// Whether the game's own words can be read, when that changes: the first package's other question.
void write_words(Talk& t, const Shell& s) {
  const en::gal::GalTask* const task = s.task_set.load(std::memory_order_acquire) ? s.task : nullptr;
  if (task == nullptr) return;
  using Seen = en::gal::ErBackend::TalkWordsSeen;
  const Seen seen = task->backend().talk_words();
  const auto state = static_cast<std::uint8_t>(seen.state);
  if (state == std::exchange(t.words, state)) return;
  Line l("game_lines");
  l.word("what", "words");
  switch (seen.state) {
    case Seen::State::Unasked: l.word("state", "unasked"); break;
    case Seen::State::Proving: l.word("state", "proving"); break;
    case Seen::State::Ready: l.word("state", "ready"); break;
    case Seen::State::Off:
      l.word("state", "off").num("sheet", static_cast<std::uint32_t>(seen.sheet))
          .num("text", static_cast<std::uint32_t>(seen.text)).num("table", seen.table);
      break;
  }
  log(l, seen.state == Seen::State::Off ? LogLevel::Warn : LogLevel::Info);
}

// Whom the core asks about, as the game's files know them: from the newest snapshot, or as they were last found.
TalkWhose whose_of(const Talk& t, const std::optional<en::core::TalkWant>& want,
                   const en::proto::WorldSnapshot* snapshot) {
  if (!want) return {};
  if (snapshot != nullptr) {
    for (const en::proto::Chr& c : snapshot->chars) {
      if (c.handle == want->body) return {c.entity, c.block.packed, c.param};
    }
  }
  return t.want && t.want->body == want->body ? t.whose : TalkWhose{};
}

std::optional<en::core::CoreInput::GameLines> read_talk(Shell& s, const en::proto::WorldSnapshot* snapshot, bool on,
                                                        std::uint64_t now) {
  if (!on && (g_talk == nullptr || !g_talk->scripts.runs())) return std::nullopt;
  Talk& t = talk(s);
  const std::optional<en::core::TalkWant> want = on ? t.wanted : std::nullopt;
  TalkWhose whose = whose_of(t, want, snapshot);
  if (want && whose.row == 0) {  // nobody by that handle was seen yet
    if (!std::exchange(t.unseen, true)) log(Line("game_lines").word("what", "unseen"));
    return std::nullopt;
  }
  t.unseen = false;
  // A body that walks on to the next square is the same one: what was asked for them holds.
  if (want && t.want == want) whose = t.whose;
  t.want = want;
  t.whose = whose;
  t.reading.want(want, whose, now);
  t.said.want(want, now);
  if (snapshot != nullptr && want) {
    const auto& ui = snapshot->ui;
    t.said.entry(ui.talk_entry);
    t.said.line(ui.talk_speaker == want->body ? ui.talk_line.value_or(0) : 0, now);
  }
  if (on && !std::exchange(t.warmed, true)) {
    en::proto::TalkAsk proofs;
    proofs.kind = en::proto::TalkAsk::Kind::Lines;
    (void)s.talk_asks.try_push(proofs);
  }
  // The offer goes with the talk's key, before the script has done anything: so this comes first, and then what was read.
  const bool offered = snapshot != nullptr && want && snapshot->ui.offer_kind &&
                       snapshot->ui.offer_shown.value_or(true) && snapshot->ui.offer_at_hand == want->body;
  t.reading.tick(now, offered);
  en::proto::TalkTold told;
  while (s.talk_tolds.try_pop(told)) {
    count(t, told);
    t.reading.told(told, now);
  }
  if (auto q = t.reading.question()) t.scripts.ask(std::move(*q));
  t.scripts.step(on, now);
  for (TalkScripts::Heard& h : t.scripts.take_heard()) t.reading.road(h.ref, std::move(h.road), now);
  while (s.talk_asks.size() < kTalkAsks) {
    auto ask = t.reading.ask();
    if (!ask) break;
    (void)s.talk_asks.try_push(*ask);
  }
  std::optional<en::core::CoreInput::GameLines> lines = t.reading.lines();
  if (lines) t.said.named(lines->ahead, lines->answers, now);
  write_notes(t);
  write_words(t, s);
  if (t.scripts.runs() && now - t.used_ms >= kUseMs) write_use(t, now);
  return lines;
}

#if EN_PROBE
std::vector<en::core::GameLine> lines_of(const nlohmann::json& in) {
  std::vector<en::core::GameLine> out;
  for (const nlohmann::json& l : in) out.push_back({l.at("id").get<std::uint32_t>(), l.at("text").get<std::string>()});
  return out;
}

std::optional<en::core::CoreInput::GameLines> from_file(const en::core::TalkWant& want) {
  wchar_t path[1024];
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_LINES", path, 1024);
  if (n == 0 || n >= 1024) return std::nullopt;
  std::ifstream f(std::filesystem::path(std::wstring(path, n)), std::ios::binary);
  const nlohmann::json all = nlohmann::json::parse(std::string(std::istreambuf_iterator<char>(f), {}));
  en::core::CoreInput::GameLines out;
  out.body = want.body;
  out.talk = want.talk;
  out.choices = static_cast<std::uint32_t>(want.chosen.size());
  for (const nlohmann::json& road : all.at("roads")) {
    if (road.at("after").get<std::vector<std::int64_t>>() != want.chosen) continue;
    out.ahead = lines_of(road.at("lines"));
    out.ends = road.value("ends", false);
    if (!road.contains("answers")) continue;
    for (const nlohmann::json& a : road["answers"]) {
      out.answers.push_back(
          {a.at("answer").get<std::int64_t>(), a.at("text").get<std::string>(), lines_of(a.at("lines"))});
    }
  }
  return out;
}
#endif

}  // namespace

void lines_want(Shell& s, const std::optional<en::core::TalkWant>& want) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (!want && g_talk == nullptr) return;
    Talk& t = talk(s);
    if (want == t.wanted) return;
    t.wanted = want;
    t.asked = want.has_value();
  });
}

std::optional<en::core::CoreInput::GameLines> lines_tick(Shell& s, const en::core::Core& core,
                                                         const en::proto::WorldSnapshot* snapshot,
                                                         std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::GameLines> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
#if EN_PROBE
    if (GetEnvironmentVariableW(L"ELDENNET_TEST_LINES", nullptr, 0) != 0) {
      if (g_talk == nullptr || !std::exchange(g_talk->asked, false)) return;
      out = from_file(*g_talk->wanted);
      if (!out) return;
      log(Line("game_lines").word("what", "known").num("chosen", out->choices).num("lines", out->ahead.size())
              .num("answers", out->answers.size()));
      return;
    }
#endif
    const bool in_world = snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame;
    const bool on = s.host == nullptr && in_world && core.behaviour().talk_way() != en::core::TakenWay::Off;
    out = read_talk(s, snapshot, on, now);
  });
  return out;
}

}  // namespace eldennet
