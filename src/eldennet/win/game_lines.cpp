// The game's own lines for the talk at hand, to be said in the person's own words (O267; proposal 0018; dll.hpp): what
// the core wants to know (Outputs::talk_want) and what it is told (CoreInput::GameLines), both on T6.
//
// - The talk's script is read by the devkit's reader, a process of its own beside the game (O73; en-shell's
//   talk_scripts.hpp). The flags that the script asks about, and the words of the rows it gives, are read in the game's
//   memory on the game's thread, a few at a time (en-gal's ask_talk), over the two rings of Shell. en-shell's
//   talk_read.hpp has the order of it.
// - Nothing of this runs, and nothing is asked of the game, while debug.game_talk is off.
// - What a person's own list holds (O285; rows_read.hpp) goes the same ways: Outputs::rows_want, and CoreInput::Rows
//   for an answer, while features.offers or features.game_answers is on. The reader runs for it from the first person
//   met until kRowsStayMs after the last. A probe build answers from the tests' file at ELDENNET_TEST_ROWS instead:
//   {"people": [{"row": of the table of characters, "entries": [{"entry", "text", "leads"}], "lists": [{"first", "box",
//   "says", "under": [{"list", "answer"}], "rows": [{"answer", "text", "leads", "sure"}]}]}]}.
// - Which of their lists or questions is open while their talk goes on (O286; open_question.hpp) comes of the same
//   reading and of the talk's window, which the snapshot has once anything was asked for: CoreInput::Question.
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
#include "en/shell/open_question.hpp"
#include "en/shell/rows_read.hpp"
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
using en::shell::OpenQuestion;
using en::shell::RowsReading;
using en::shell::ShopRows;
using en::shell::TalkList;
using en::shell::TalkReading;
using en::shell::TalkScripts;
using en::shell::TalkWhose;

namespace {

constexpr std::uint64_t kUseMs = 60'000;  // from one of the log's lines on what the reader uses to the next
constexpr std::uint64_t kRowsStayMs = 120'000;  // the reader goes on for a list after nobody's is wanted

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
  bool lines_on = false;                     // debug.game_talk, in the world
  std::optional<en::proto::ChrHandle> rows_wanted, rows_of;  // by the core now, and as last given to `rows`
  std::vector<ShopRows> test_shops;    // of a test's file, in place of the reader's
  std::vector<std::int64_t> test_sells;  // likewise
  bool rows_asked = false;                   // since the tests' file last answered
  bool rows_on = false;                      // the reader is wanted for them
  std::uint64_t rows_ms = 0;                 // the last wake that somebody's were wanted
  TalkWhose rows_whose;
  RowsReading rows;
  OpenQuestion open;
  std::optional<en::core::CoreInput::Question> question;  // what the core has yet to be told of it
  bool window_asked = false;           // the game's thread was asked for something, and so reads the talk's window
  std::vector<TalkList> test_lists;    // of a test's file, in place of the reader's
  Talk(std::wstring program, std::string game)
      : process(std::move(program)), scripts(process, std::string(kVersionLabel), std::move(game)) {}
};
constinit Talk* g_talk = nullptr;  // T6's alone: made when the setting is first on, never destroyed

Talk& talk(const Shell& s) {
  if (g_talk == nullptr) g_talk = new Talk(s.paths.dll_dir + L"\\eldennet-devkit.exe", reader_game(s));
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
    for (const Line& l : en::shell::lines_of(n)) log(l, n.what == What::Stopped ? LogLevel::Warn : LogLevel::Info);
  }
  // First what the game said in the stretch that ended: the reading's notes may be of the next one already.
  for (const en::shell::TalkSaid::Note& n : t.said.notes()) {
    Line l("game_lines");
    l.word("what", "said").num("named", n.named).num("said", n.said).num("first", n.first).num("in_order", n.in_order)
        .num("known_ms", n.known_ms).num("first_ms", n.first_ms).num("offers", n.offers).num("chose", n.chose)
        .num("on_offer", n.on_offer).num("picked", n.picked).num("picked_on_offer", n.picked_on_offer);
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

// What the game's thread told, each to its asker; and what the reader is asked, one of each kind.
void take_tolds(Talk& t, Shell& s, std::uint64_t now) {
  en::proto::TalkTold told;
  while (s.talk_tolds.try_pop(told)) {
    if ((told.ref & en::shell::kRowsRefs) != 0) {
      t.rows.told(told, now);
      continue;
    }
    count(t, told);
    t.reading.told(told, now);
  }
}

template <class Reading>
void put_asks(Reading& reading, Shell& s) {
  while (s.talk_asks.size() < kTalkAsks) {
    auto ask = reading.ask();
    if (!ask) break;
    (void)s.talk_asks.try_push(*ask);
  }
}

std::optional<en::core::CoreInput::GameLines> read_talk(Shell& s, const en::proto::WorldSnapshot* snapshot, bool on,
                                                        std::uint64_t now) {
  if (!on && (g_talk == nullptr || !g_talk->scripts.runs())) return std::nullopt;
  Talk& t = talk(s);
  t.lines_on = on;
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
    t.said.choice(ui.talk_choice);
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
  take_tolds(t, s, now);
  if (auto q = t.reading.question()) t.scripts.ask(std::move(*q));
  t.scripts.step(on || t.rows_on, now);
  for (TalkScripts::Heard& h : t.scripts.take_heard()) t.reading.road(h.ref, std::move(h.road), now);
  put_asks(t.reading, s);
  std::optional<en::core::CoreInput::GameLines> lines = t.reading.lines();
  if (lines) t.said.named(lines->ahead, lines->answers, now);
  write_notes(t);
  write_words(t, s);
  if (t.scripts.runs() && now - t.used_ms >= kUseMs) write_use(t, now);
  return lines;
}

// Which of the person's lists or questions stands on the screen (O286).
void look_question(Talk& t, Shell& s, const en::proto::WorldSnapshot* snapshot,
                   const std::optional<en::proto::ChrHandle>& body, const std::optional<RowsReading::Lists>& lists,
                   std::uint64_t now) {
  t.open.want(body);
  if (body && !t.window_asked) {
    en::proto::TalkAsk nothing;
    nothing.ref = en::shell::kRowsRefs;  // no question of the reading's has it
    nothing.kind = en::proto::TalkAsk::Kind::Flags;
    t.window_asked = s.talk_asks.try_push(nothing);
  }
  if (snapshot != nullptr) t.open.look(*snapshot, now);
  if (lists) t.open.lists(lists->all, lists->whole, lists->as_of_ms, now);
  if (auto news = t.open.news()) t.question = std::move(news);
  for (const OpenQuestion::Note& n : t.open.notes()) {
    log(Line("own_list").word("what", "window").word("how", n.how).num("list", n.list).num("question", n.question)
            .num("kind", n.kind).num("lists", n.lists).num("ms", n.ms).flag("box", n.box).word("chose", n.chose));
  }
}

// Whether what the player has to sell can be read in this build of the game.
bool knows_own(const Shell& s) {
  return s.task_set.load(std::memory_order_acquire) && s.task != nullptr && s.task->backend().knows_own();
}

// What the person's own list holds, as the core wants it.
std::optional<en::core::CoreInput::Rows> read_rows(Shell& s, const en::proto::WorldSnapshot* snapshot, bool on,
                                                   std::uint64_t now) {
  if (g_talk == nullptr) return std::nullopt;
  Talk& t = *g_talk;
  const std::optional<en::proto::ChrHandle> body = on ? t.rows_wanted : std::nullopt;
  if (body != t.rows_of) {
    t.rows_whose = {};
    t.rows_of = body;
  }
  // As they were first seen: a body that walks on to the next square is the same one.
  if (body && t.rows_whose.row == 0 && snapshot != nullptr) {
    for (const en::proto::Chr& c : snapshot->chars) {
      if (c.handle == *body) t.rows_whose = {c.entity, c.block.packed, c.param};
    }
  }
  const bool known = body && t.rows_whose.row != 0;
  t.rows.want(known ? body : std::nullopt, t.rows_whose, now);
  look_question(t, s, snapshot, known ? body : std::nullopt, t.rows.lists(now), now);
  if (t.open.waits()) t.rows.look_now();
  if (known) t.rows_ms = now;
  t.rows_on = on && (known || (t.rows_on && now - t.rows_ms < kRowsStayMs));
  if (!t.rows_on && !t.scripts.runs()) return std::nullopt;
  t.rows.tick(now);
  take_tolds(t, s, now);
  if (auto q = t.rows.question()) t.scripts.ask(std::move(*q));
  if (!t.lines_on) t.scripts.step(t.rows_on, now);
  for (TalkScripts::HeardRows& h : t.scripts.take_rows()) t.rows.found(h.ref, std::move(h.rows), now);
  put_asks(t.rows, s);
  std::optional<en::core::CoreInput::Rows> rows = t.rows.rows();
  if (rows && !knows_own(s)) {  // to sell something is the game's own page's alone, then
    for (en::core::TalkRow& r : rows->rows.rows) {
      if (r.leads == en::core::TalkRow::Leads::Sell) r.leads = en::core::TalkRow::Leads::Other;
    }
  }
  for (const RowsReading::Note& n : t.rows.notes()) {
    Line l("own_list");
    l.word("what", n.what).num("row", t.rows_whose.row).num("lists", n.lists).num("entries", n.all)
        .num("held", n.held).num("flags", n.flags).num("questions", n.questions).num("ms", n.ms);
    // Of those that hold, what each leads to, counted; and which questions the others hang on.
    using Leads = en::core::TalkRow::Leads;
    for (const Leads of : {Leads::Unknown, Leads::Talk, Leads::Shop, Leads::Sell, Leads::Other, Leads::Leave}) {
      if (const std::uint32_t c = n.leads[static_cast<std::size_t>(of)]; c != 0) l.num(en::core::to_string(of), c);
    }
    if (n.mute != 0) l.num("mute", n.mute);  // held without words: where those lie is a guess of the layout's
    if (n.left != 0) l.num("left", n.left);
    if (!n.asks.empty()) l.word("asks", n.asks);
    if (n.changed) l.flag("changed", true);
    if (n.more) l.flag("more", true);
    log(l);
  }
  if (!t.lines_on) {
    write_notes(t);
    if (t.scripts.runs() && now - t.used_ms >= kUseMs) write_use(t, now);
  }
  return rows;
}

#if EN_PROBE
// The path a test names, or empty.
std::wstring test_file(const wchar_t* name) {
  wchar_t path[1024];
  const DWORD n = GetEnvironmentVariableW(name, path, 1024);
  return n == 0 || n >= 1024 ? std::wstring() : std::wstring(path, n);
}

nlohmann::json json_of(const std::wstring& path) {
  std::ifstream f(std::filesystem::path(path), std::ios::binary);
  return nlohmann::json::parse(std::string(std::istreambuf_iterator<char>(f), {}));
}

std::optional<en::core::CoreInput::Rows> rows_from(const std::wstring& path, en::proto::ChrHandle body,
                                                   const en::proto::WorldSnapshot& snapshot, std::uint32_t& row) {
  using Leads = en::core::TalkRow::Leads;
  const auto c = std::ranges::find(snapshot.chars, body, &en::proto::Chr::handle);
  if (c == snapshot.chars.end() || c->param == 0) return std::nullopt;
  row = c->param;
  en::core::CoreInput::Rows out;
  out.rows.body = body;
  const nlohmann::json all = json_of(path);
  for (const nlohmann::json& p : all.at("people")) {
    if (p.at("row").get<std::uint32_t>() != c->param) continue;
    for (const nlohmann::json& e : p.at("entries")) {
      Leads leads = Leads::Unknown;
      for (const Leads l : {Leads::Talk, Leads::Shop, Leads::Sell, Leads::Other, Leads::Leave}) {
        if (e.at("leads").get<std::string>() == en::core::to_string(l)) leads = l;
      }
      out.rows.rows.push_back({e.at("entry").get<std::int64_t>(), e.at("text").get<std::string>(), leads});
    }
  }
  return out;
}

// The goods that a test's file puts behind an entry: "goods": [first, last].
std::vector<ShopRows> shops_from(const std::wstring& path, std::uint32_t row) {
  std::vector<ShopRows> out;
  const nlohmann::json all = json_of(path);
  for (const nlohmann::json& p : all.at("people")) {
    if (p.at("row").get<std::uint32_t>() != row) continue;
    for (const nlohmann::json& e : p.at("entries")) {
      if (const auto g = e.find("goods"); g != e.end()) {
        out.push_back({e.at("entry").get<std::int64_t>(), g->at(0).get<std::uint32_t>(), g->at(1).get<std::uint32_t>()});
      }
    }
  }
  return out;
}

// And the lists of their talk.
std::vector<TalkList> lists_from(const std::wstring& path, std::uint32_t row) {
  using Leads = en::core::TalkRow::Leads;
  std::vector<TalkList> out;
  const nlohmann::json all = json_of(path);
  for (const nlohmann::json& p : all.at("people")) {
    if (p.at("row").get<std::uint32_t>() != row || !p.contains("lists")) continue;
    for (const nlohmann::json& l : p.at("lists")) {
      TalkList& to = out.emplace_back();
      to.box = l.value("box", false);
      to.first = l.value("first", false);
      to.words = l.value("says", "");
      if (const auto under = l.find("under"); under != l.end()) {
        for (const nlohmann::json& u : *under) {
          to.under.push_back({u.at("list").get<std::uint32_t>(), u.at("answer").get<std::int64_t>()});
        }
      }
      for (const nlohmann::json& r : l.at("rows")) {
        to.rows.push_back({r.at("answer").get<std::int64_t>(), r.value("text", ""), r.value("sure", true), Leads::Talk});
      }
    }
  }
  return out;
}

std::vector<en::core::GameLine> lines_of(const nlohmann::json& in) {
  std::vector<en::core::GameLine> out;
  for (const nlohmann::json& l : in) out.push_back({l.at("id").get<std::uint32_t>(), l.at("text").get<std::string>()});
  return out;
}

std::optional<en::core::CoreInput::GameLines> from_file(const en::core::TalkWant& want) {
  const std::wstring path = test_file(L"ELDENNET_TEST_LINES");
  if (path.empty()) return std::nullopt;
  const nlohmann::json all = json_of(path);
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

TalkScripts* talk_reader() noexcept { return g_talk != nullptr ? &g_talk->scripts : nullptr; }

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

void rows_want(Shell& s, const std::optional<en::proto::ChrHandle>& body) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (!body && g_talk == nullptr) return;
    Talk& t = talk(s);
    if (body == t.rows_wanted) return;
    t.rows_wanted = body;
    t.rows_asked = body.has_value();
  });
}

std::optional<en::core::CoreInput::Question> question_news() noexcept {
  return g_talk != nullptr ? std::exchange(g_talk->question, std::nullopt) : std::nullopt;
}

std::optional<ShopRows> rows_shop(std::optional<std::int64_t> entry) noexcept {
  if (g_talk == nullptr) return std::nullopt;
  const std::vector<ShopRows>& test = g_talk->test_shops;
  if (test.empty()) return g_talk->rows.shop_of(entry);
  const auto at = entry ? std::ranges::find(test, *entry, &ShopRows::entry) : test.begin();
  return at == test.end() ? std::nullopt : std::optional(*at);
}

bool rows_sell(std::optional<std::int64_t> entry) noexcept {
  if (g_talk == nullptr) return false;
  const std::vector<std::int64_t>& test = g_talk->test_sells;
  if (g_talk->test_shops.empty() && test.empty()) return g_talk->rows.sells(entry);
  return entry ? std::ranges::find(test, *entry) != test.end() : !test.empty();
}

std::optional<en::core::CoreInput::Rows> rows_tick(Shell& s, const en::core::Core& core,
                                                   const en::proto::WorldSnapshot* snapshot,
                                                   std::uint64_t now) noexcept {
  std::optional<en::core::CoreInput::Rows> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
#if EN_PROBE
    if (const std::wstring path = test_file(L"ELDENNET_TEST_ROWS"); !path.empty()) {
      if (g_talk != nullptr && !g_talk->rows_wanted) {
        g_talk->test_shops.clear();
        g_talk->test_sells.clear();
        g_talk->test_lists.clear();
      }
      if (g_talk != nullptr) {
        look_question(*g_talk, s, snapshot, g_talk->rows_wanted, RowsReading::Lists{g_talk->test_lists, true, now}, now);
        // The reader for the pictures of their goods, as read_rows has it.
        g_talk->rows_on = !g_talk->test_shops.empty() || !g_talk->test_sells.empty();
        if (!g_talk->lines_on) {
          g_talk->scripts.step(g_talk->rows_on, now);
          write_notes(*g_talk);
        }
      }
      if (g_talk == nullptr || snapshot == nullptr || !g_talk->rows_asked) return;
      std::uint32_t row = 0;
      out = rows_from(path, *g_talk->rows_wanted, *snapshot, row);
      if (!out) return;
      g_talk->rows_asked = false;
      g_talk->test_shops = shops_from(path, row);
      g_talk->test_sells.clear();
      for (const en::core::TalkRow& r : out->rows.rows) {
        if (r.leads == en::core::TalkRow::Leads::Sell) g_talk->test_sells.push_back(r.entry);
      }
      g_talk->test_lists = lists_from(path, row);
      log(Line("own_list").word("what", "known").num("row", row).num("held", out->rows.rows.size()));
      return;
    }
#endif
    const bool in_world = snapshot != nullptr && snapshot->life.screen == en::proto::Screen::InGame;
    const auto& f = core.behaviour().features;
    out = read_rows(s, snapshot, s.host == nullptr && in_world && (f.offers || f.game_answers), now);
  });
  return out;
}

}  // namespace eldennet
