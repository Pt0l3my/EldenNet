// The memory pages in the DLL (dll.hpp; S12.2.a, S12.2.b; PAGES §4.6.1, §4.6.4, §4.6.5): their facts (en-overlay's
// memory.hpp) from the store's page queries, sent to T9 from the pages' own sequence numbers (en-proto's kPageSeq up)
// and answered in C8's results, and from the core (the open journey, who is perceived now, who is speaking); and the
// space's requests: a forget goes to the core, which alone writes the store (CoreInput::Forget), and a transcript to
// T9, as do the journey graph's moments (S14.3.b) once a view watches a journey's graph, read again with the rest.
//
// Read again when the file opens, after each forget the core sent, when a conversation ends, and every 5 s while the
// file is open; only while it is open (never during the rollback choice). Chat and the memory job's words reach the
// facts for the pages that show them alone: nothing here logs them (PV4); a log line is a count.
#include <algorithm>
#include <charconv>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "dll.hpp"
#include "en/core/facts.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/lived.hpp"
#include "en/core/memory.hpp"
#include "en/proto/ffi_guard.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;
namespace db = en::proto::db;
namespace ov = en::overlay;

struct MemoryLink {
  ov::MemoryFacts facts;
  std::uint64_t next_seq = en::proto::db::kPageSeq;
  std::map<std::uint64_t, db::PageQuery> pending;  // the queries in flight, by sequence number
  bool open = false;                               // the file was open at the last tick
  std::uint64_t forgets = 0;                       // the core's forgets seen
  std::uint64_t refreshed = 0;                     // when the pages' data were last asked for (mono ms)
  bool talking = false;
  std::optional<std::int64_t> pt;                      // the play time at the last tick
  std::map<std::uint16_t, ov::JourneyFacts> journeys;  // being gathered
  std::set<std::uint16_t> graphs;                      // the journeys whose graph a view has watched since it opened
  std::set<std::uint16_t> past;                        // and those whose events (History › Events)
  std::set<std::uint16_t> books;                       // and those whose encyclopedia, made by `whole`
  // The characters whose every memory a view read last, the newest last, and what was read.
  using Whose = std::pair<std::uint16_t, std::string>;
  std::vector<Whose> kept_of;
  std::map<Whose, std::vector<ov::KeepsakeFacts>> kept;
  bool whole = false;                                  // the player's switch, as the space holds it
  std::pair<std::uint64_t, bool> book_of{};            // the core's revision and the switch the books were made at
  std::uint64_t read = 0;                          // answers taken, for the log
  std::uint64_t world_rev = 0;                     // the core's reading of the flags the land's news was taken at
  std::vector<std::string> news_of;                // and the people it was asked for
  // Off game (proposal 0014 §6): the account whose saved characters were asked for, and the question's number while it
  // is out.
  std::uint64_t saved_of = 0;
  std::uint64_t saved_seq = 0;
  std::vector<db::SavedCharacter> characters;  // the store's list, whose rows `saved` shows in the same order
  ov::SavedFacts saved;

  // Nothing of the file that was open is kept: not its journeys, and not an answer still on its way.
  void let_go() {
    facts = ov::MemoryFacts{};
    facts.revision = ++read;
    journeys.clear();
    pending.clear();
    graphs.clear();
    past.clear();
    books.clear();
    kept_of.clear();
    kept.clear();
    world_rev = 0;
    news_of.clear();
    open = false;
  }
};

namespace {

constinit MemoryLink* g_memory = nullptr;  // T6's alone
constexpr std::uint64_t kRefreshMs = 5000;

// A wall time (seconds since the epoch) as the PC's clock shows it, by Win32's own conversion with the time zone's
// rule for that date (O148; WHY§696: no zoned_time in DLL modules). en-overlay formats it; its tests give their own.
ov::LocalTime local_of(std::int64_t wall) {
  ULARGE_INTEGER u;
  u.QuadPart = static_cast<std::uint64_t>(wall + 11644473600ll) * 10000000ull;
  FILETIME ft;
  ft.dwLowDateTime = u.LowPart;
  ft.dwHighDateTime = u.HighPart;
  SYSTEMTIME utc;
  SYSTEMTIME local;
  if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) return {};
  return ov::LocalTime{local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute};
}

void ask(Shell& s, MemoryLink& m, db::PageQuery q) {
  const std::uint64_t seq = m.next_seq++;
  m.pending[seq] = q;
  std::vector<en::proto::DbRequest> one;
  one.push_back(en::proto::DbRequest{seq, q});
  store_send(s, one);
}

void refresh(Shell& s, MemoryLink& m, std::uint64_t now) {
  m.refreshed = now;
  ask(s, m, db::PageQuery{db::PageQuery::What::Journeys});
  ask(s, m, db::PageQuery{db::PageQuery::What::Backups});
  for (const std::uint16_t j : m.graphs) ask(s, m, db::PageQuery{db::PageQuery::What::Graph, j});
  for (const std::uint16_t j : m.past) ask(s, m, db::PageQuery{db::PageQuery::What::Seen, j});
  for (const auto& [j, who] : m.kept_of) ask(s, m, db::PageQuery{db::PageQuery::What::Kept, j, 0, who});
}

std::string name_of(const en::core::Core& core, const std::string& persona) {
  if (const auto i = core.directory().find(persona)) return core.shown_name(*i);
  return "Someone you know";
}

// The conversations a keepsake's refs cite (MEM §2.3), each once, in the order cited: "c:<id>" names one, and an
// "e:<id>" talk line names its own, as the store read it for the card. Any other ref names none.
std::vector<std::uint64_t> cited_conversations(const std::vector<std::string>& refs,
                                               const std::vector<std::pair<en::proto::EventId, en::proto::RowId>>& cites) {
  std::vector<std::uint64_t> out;
  const auto id_of = [](std::string_view r) -> std::optional<std::int64_t> {
    std::int64_t v = 0;
    const auto [p, ec] = std::from_chars(r.data() + 2, r.data() + r.size(), v);
    if (ec != std::errc() || p != r.data() + r.size() || v <= 0) return std::nullopt;
    return v;
  };
  for (const std::string& r : refs) {
    if (r.size() < 3 || r[1] != ':') continue;
    const std::optional<std::int64_t> n = id_of(r);
    if (!n) continue;
    std::optional<std::int64_t> conv;
    if (r[0] == 'c') {
      conv = *n;
    } else if (r[0] == 'e') {
      const auto it = std::lower_bound(cites.begin(), cites.end(), std::pair<en::proto::EventId, en::proto::RowId>{*n, 0},
                                       [](const auto& a, const auto& b) { return a.first < b.first; });
      if (it != cites.end() && it->first == *n) conv = it->second;
    }
    if (conv && std::find(out.begin(), out.end(), static_cast<std::uint64_t>(*conv)) == out.end()) {
      out.push_back(static_cast<std::uint64_t>(*conv));
    }
  }
  return out;
}

std::optional<std::uint64_t> number(const std::vector<en::proto::FactRow>& facts, std::string_view key) {
  for (const en::proto::FactRow& f : facts) {
    if (f.key != key) continue;
    std::uint64_t v = 0;
    for (const char c : f.value) {
      if (c < '0' || c > '9') return std::nullopt;
      v = v * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return v;
  }
  return std::nullopt;
}

// The lived layer's entries as the pages list them, one memory each (O282).
void lived_facts(const en::core::Core& core, const db::MemoryCard& c, ov::MemberFacts& m) {
  const std::optional<en::core::Lived> l = c.lived ? en::core::lived_of(*c.lived) : std::nullopt;
  if (!l) return;
  using Kind = ov::LivedFacts::Kind;
  const auto time = [](std::int64_t pt) { return static_cast<std::uint64_t>(std::max<std::int64_t>(0, pt)); };
  const auto add = [&](const en::core::LivedEntry& e, Kind kind, std::int64_t pt) {
    if (e.text.empty()) return;
    ov::LivedFacts out;
    out.item = e.id;
    out.kind = kind;
    out.text = e.text;
    out.pt = time(pt);
    if (kind == Kind::Sees && e.who.starts_with("npc:")) {
      out.about_persona = e.who.substr(4);
      out.about = name_of(core, out.about_persona);
    }
    m.lived.push_back(std::move(out));
  };
  for (const en::core::LivedEntry& e : l->towards) add(e, Kind::Sees, l->as_of_pt);
  for (const en::core::LivedEntry& e : l->aims) add(e, Kind::Wants, l->as_of_pt);
  for (const en::core::LivedEntry& e : l->learned) add(e, Kind::Learned, l->as_of_pt);
  if (l->self) add(*l->self, Kind::Self, l->self_pt.value_or(l->as_of_pt));
  if (l->manner) add(*l->manner, Kind::Manner, l->manner_pt.value_or(l->as_of_pt));
}

using Cites = std::vector<std::pair<en::proto::EventId, en::proto::RowId>>;

ov::KeepsakeFacts keepsake_facts(const en::core::Core& core, const en::core::Keepsake& k, const Cites& cites) {
  static_assert(en::core::kWeightWords.size() == ov::kStays);
  ov::KeepsakeFacts out;
  out.text = k.text;
  const std::string_view word = en::core::weight_word(k.weight);
  for (std::size_t i = 0; i < ov::kStays; ++i) {
    if (word == en::core::kWeightWords[i].word) out.stays = static_cast<ov::Stays>(i);
  }
  out.how = k.basis == en::core::Keepsake::Basis::Said    ? ov::Learned::Told
            : k.basis == en::core::Keepsake::Basis::Heard ? ov::Learned::Heard
                                                          : ov::Learned::Seen;
  out.about = k.about == "tarnished" ? "You"
              : k.about == "self"    ? "Themselves"
              : k.about == "world"   ? "The world"
                                     : name_of(core, std::string(en::core::about_npc(k)));
  out.about_persona = std::string(en::core::about_npc(k));
  out.pt = static_cast<std::uint64_t>(std::max<std::int64_t>(0, k.since_pt));
  out.convs = cited_conversations(k.refs, cites);
  out.item = k.id;
  out.emotion = k.emotion;
  out.tags = k.tags;
  out.subjects = k.subjects;
  return out;
}

// `now`: the play time, by which a talk the journal has taken in is told word for word no more (fresh_tail).
ov::MemberFacts member_of(const en::core::Core& core, const db::MemoryCard& c, std::optional<std::int64_t> now) {
  namespace fact = en::core::fact;
  ov::MemberFacts m;
  m.persona = c.persona;
  m.name = name_of(core, c.persona);
  m.met = static_cast<std::uint32_t>(number(c.facts, fact::kMetCount).value_or(0));
  m.seen = static_cast<std::uint32_t>(number(c.facts, fact::kSeenCount).value_or(0));
  m.struck = static_cast<std::uint32_t>(number(c.facts, fact::kTimesAttacked).value_or(0));
  m.fought_beside = static_cast<std::uint32_t>(number(c.facts, fact::kFoughtBeside).value_or(0));
  m.saw_fall = static_cast<std::uint32_t>(number(c.facts, fact::kSeenPlayerDie).value_or(0));
  m.first_met_pt = number(c.facts, fact::kFirstMetPt);
  m.last_met_pt = number(c.facts, fact::kLastMetPt);
  // Fell and Away come from the journey's records alone (SP7): a stored death the Tarnished perceived, and `away_pt`
  // (MEM §2.2), which PersonaAway sets and their next meeting clears.
  m.fell = c.fell;
  m.away = std::any_of(c.facts.begin(), c.facts.end(),
                       [](const en::proto::FactRow& f) { return f.key == fact::kAwayPt && !f.value.empty(); });
  if (c.journal) {
    if (const std::optional<en::core::Journal> j = en::core::journal_of(*c.journal)) {
      m.journal = true;
      m.summary = j->summary;
      m.disposition = j->disposition;
      m.feeling = j->feeling;
      m.written_pt = c.journal->as_of_pt;
      if (c.journal->told_name) m.told_name = *c.journal->told_name;
      m.told_name_heard = c.journal->told_name_heard;
      const std::optional<std::size_t> kept = en::core::protected_keepsake(*j);
      for (std::size_t i = 0; i < j->keepsakes.size(); ++i) {
        m.keepsakes.push_back(keepsake_facts(core, j->keepsakes[i], c.cites));
        m.keepsakes.back().kept = kept && *kept == i;
      }
    }
  }
  m.kept = c.kept;
  lived_facts(core, c, m);
  if (c.talk) {
    const bool taken_in = c.journal && !c.journal->summary.empty() && c.journal->upto_event_id >= c.talk->last;
    if (!taken_in || !now || *now < c.talk->pt + en::core::kTailFreshMs) {
      m.talk = ov::TalkFacts{static_cast<std::uint64_t>(c.talk->conv),
                             static_cast<std::uint64_t>(std::max<std::int64_t>(0, c.talk->pt)), c.talk->said,
                             c.talk->lines};
    }
  }
  m.queued = c.queued;
  m.running = c.running;
  if (c.last) m.last_job = en::proto::to_string(*c.last);
  return m;
}

}  // namespace

// A stage's Journey lines (S14.3.d; O213; K72), as the persona's content gives them: its line for the player and its
// title, whether it is the base stage (the first in file order), when its step stands, and its fell line; none for a
// persona or a stage the content does not hold, or a stage with neither line.
std::optional<ov::StageLine> stage_line(const en::core::Core& core, std::string_view persona, std::string_view stage) {
  const auto i = core.directory().find(persona);
  if (!i) return std::nullopt;
  const std::vector<en::core::PersonaStage>& stages = core.directory().persona(*i).stages;
  for (std::size_t n = 0; n < stages.size(); ++n) {
    const en::core::PersonaStage& st = stages[n];
    if (st.id != stage) continue;
    if (st.journey.empty() && st.journey_fell.empty()) return std::nullopt;
    using On = en::core::PersonaStage::JourneyOn;
    const ov::StageLine::On on = st.journey_on == On::Seen    ? ov::StageLine::On::Seen
                                 : st.journey_on == On::Event ? ov::StageLine::On::Event
                                                              : ov::StageLine::On::Meeting;
    return ov::StageLine{st.journey_title, st.journey, n == 0, on, st.journey_fell};
  }
  return std::nullopt;
}

void memory_tick(Shell& s, en::core::Core& core, std::uint64_t now,
                 std::optional<std::int64_t> play_time) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_memory == nullptr) g_memory = new MemoryLink();  // lives for the process (R14)
    MemoryLink& m = *g_memory;
    const auto& store = core.store();
    const bool open = store.mode() == en::core::StorePath::Mode::Open;
    const bool talking = core.conversation().state() != en::proto::ConvState::Closed;
    if (!open) {
      if (m.open || m.facts.loaded) m.let_go();
      m.open = false;
      m.talking = talking;
      return;
    }
    const bool ended = m.talking && !talking;
    const bool again = now - m.refreshed >= kRefreshMs && !store.reading();  // a file only looked at never changes
    const std::uint64_t changes = core.forgets() + core.memory_changes();
    if (!m.open || changes != m.forgets || ended || again) {
      m.forgets = changes;
      refresh(s, m, now);
    }
    m.open = true;
    m.talking = talking;
    m.pt = play_time;
    // From the core, each wake: the open journey, whether a forget may go, who is perceived and who is speaking. Fell
    // and Away are the store's (member_of), never the session's own view.
    ov::MemoryFacts& f = m.facts;
    const std::uint16_t current = store.journey();
    const bool can = core.can_forget(current);
    const auto present = core.present();
    const std::optional<std::string> partner = core.conversation().partner();
    bool changed = !f.loaded || f.current != current || f.can_forget != can;
    f.loaded = true;
    f.current = current;
    f.can_forget = can;
    for (ov::JourneyFacts& j : f.journeys) {
      j.current = j.journey == current;
      for (ov::MemberFacts& mm : j.members) {
        const auto p =
            std::find_if(present.begin(), present.end(), [&](const auto& x) { return x.first == mm.persona; });
        const bool here = j.current && p != present.end() && !p->second;
        const bool speaking = j.current && partner && *partner == mm.persona;
        if (here != mm.here || speaking != mm.speaking) changed = true;
        mm.here = here;
        mm.speaking = speaking;
      }
      // Any foe felled that has no entry, by the name the game's bar showed the player at the fight (NPC §2.7).
      for (ov::FoeFacts& foe : j.foes) {
        if (foe.great || !foe.felled_id || foe.bars.empty() || foe.bars.front() <= 0) continue;
        const auto bar = static_cast<std::uint32_t>(foe.bars.front());
        core.want_name(bar);
        if (const std::string_view name = core.names().of_id(bar); name != foe.name) {
          foe.name = std::string(name);
          changed = true;
        }
      }
    }
    // What the Tarnished perceived lately (Home's two event cards; SP7).
    en::proto::SeenEvents seen = core.seen(now);
    if (!(seen == f.seen)) {
      f.seen = std::move(seen);
      changed = true;
    }
    // What became of each line lately (Tools › Event monitor).
    std::vector<en::proto::LineFate> fates = core.fates();
    if (!(fates == f.fates)) {
      f.fates = std::move(fates);
      changed = true;
    }
    // The land's news (History › World): asked again when the flags' reading moved or the people met changed.
    if (std::vector<std::string> people = f.heard_of(); core.world_rev() != m.world_rev || people != m.news_of) {
      m.world_rev = core.world_rev();
      m.news_of = std::move(people);
      if (en::proto::WorldNews news = core.world_news(m.news_of); !(news == f.world)) {
        f.world = std::move(news);
        changed = true;
      }
    }
    // The encyclopedia of each journey a view watched: made again when a line opened, new content came or the player's
    // switch moved.
    const std::pair book_now{core.book_rev(), m.whole};
    for (ov::JourneyFacts& j : f.journeys) {
      if (m.books.count(j.journey) == 0 || (j.book && book_now == m.book_of)) continue;
      j.book = core.book(j.journey, m.whole);
      changed = true;
    }
    m.book_of = book_now;
    if (changed) ++f.revision;
  });
}

namespace {

// The saved character of that row is asked of the core, and the pages let the one before it go.
void open_saved(Shell& s, MemoryLink& m, std::size_t row) {
  m.let_go();
  m.saved.shown = row;
  ++m.saved.opened;
  s.browse_asked = en::core::CoreInput::Browse{m.characters[row].slot, m.characters[row].fp8};
}

// The first row that opens, the one played last; none: nothing is shown.
void open_first(Shell& s, MemoryLink& m) {
  const auto at = std::find_if(m.characters.begin(), m.characters.end(), [](const db::SavedCharacter& c) {
    return c.state == db::SavedCharacter::State::Ready;
  });
  if (at != m.characters.end()) open_saved(s, m, static_cast<std::size_t>(at - m.characters.begin()));
}

// What the log says of the last time the game ran (en-overlay's saved.hpp), its older file first when there is one.
ov::LastGame read_last_game(const Shell& s) {
  constexpr std::size_t kMost = 16u << 20;  // each is moved aside past 1 MiB, a test build's past 8 (logger.cpp)
  const std::wstring log = s.paths.data + L"\\logs\\eldennet";
  std::string text = read_text(log + L".1.log", kMost).value_or(std::string());
  text += read_text(log + L".log", kMost).value_or(std::string());
  return ov::last_game(text, ov::kReportLogLines);
}

}  // namespace

void saved_tick(Shell& s, const en::core::Core& core) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_memory == nullptr) {
      g_memory = new MemoryLink();  // lives for the process (R14)
      g_memory->saved.last = read_last_game(s);
    }
    MemoryLink& m = *g_memory;
    // The one asked for did not open after all: its row says so, and the next is tried.
    if (m.saved.shown && !s.browse_asked && core.store().mode() == en::core::StorePath::Mode::Down) {
      const std::size_t row = *m.saved.shown;
      m.saved.shown.reset();
      m.characters[row].state = m.saved.rows[row].state = db::SavedCharacter::State::Damaged;
      open_first(s, m);
    }
    const std::uint64_t account = store_account_id();
    if (account == 0 || account == m.saved_of) return;
    m.saved_of = account;
    m.saved_seq = m.next_seq++;
    std::vector<en::proto::DbRequest> one;
    one.push_back(en::proto::DbRequest{m.saved_seq, db::Characters{account}});
    store_send(s, one);
  });
}

namespace {

// The list of saved characters: the one played last that opens is asked of the core. Logged as counts alone.
void take_saved(Shell& s, MemoryLink& m, const en::proto::DbResult& r) {
  const auto* list = std::get_if<db::CharacterList>(&r.result);
  if (list == nullptr) {
    const auto* f = std::get_if<db::Failed>(&r.result);
    log(Line("saved").word("failed", f != nullptr ? db::to_string(f->fault) : std::string_view("answer")), LogLevel::Warn);
    return;
  }
  using St = db::SavedCharacter::State;
  const auto of = [&](St st) {
    return std::count_if(list->rows.begin(), list->rows.end(), [&](const auto& c) { return c.state == st; });
  };
  log(Line("saved").num("characters", list->rows.size()).num("ready", static_cast<std::uint64_t>(of(St::Ready)))
          .num("older", static_cast<std::uint64_t>(of(St::Older))).num("newer", static_cast<std::uint64_t>(of(St::Newer)))
          .num("damaged", static_cast<std::uint64_t>(of(St::Damaged))));
  m.characters = list->rows;
  m.saved.rows.clear();
  for (const db::SavedCharacter& c : m.characters) {
    m.saved.rows.push_back(ov::SavedRow{c.slot, c.journey, c.play_ms > 0 ? static_cast<std::uint64_t>(c.play_ms) : 0,
                                        local_of(c.last_played), c.state});
  }
  m.saved.shown.reset();
  open_first(s, m);
}

}  // namespace

bool memory_result(Shell& s, const en::core::Core& core, en::proto::DbResult& r) noexcept {
  if (r.seq < db::kPageSeq) return false;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    MemoryLink* m = g_memory;
    if (m == nullptr) return;
    if (r.seq == m->saved_seq) {
      m->saved_seq = 0;
      take_saved(s, *m, r);
      return;
    }
    const auto it = m->pending.find(r.seq);
    if (it == m->pending.end()) return;  // asked before the file closed
    const db::PageQuery q = it->second;
    m->pending.erase(it);
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    if (rows == nullptr) {
      if (const auto* f = std::get_if<db::Failed>(&r.result)) {
        log(Line("memory_pages").word("failed", db::to_string(f->fault)), LogLevel::Warn);
      }
      return;
    }
    ++m->read;
    ov::MemoryFacts& f = m->facts;
    using W = db::PageQuery::What;
    switch (q.what) {
      case W::Journeys:
        for (const db::JourneyRow& j : rows->journeys) {
          ask(s, *m, db::PageQuery{W::Conversations, j.journey});
          ask(s, *m, db::PageQuery{W::Memories, j.journey});
          m->journeys[j.journey].journey = j.journey;
          s.pictures.counted(j.journey, j.pictures);  // the journey's pictures as stored (S14.3.e)
        }
        std::erase_if(m->journeys, [&](const auto& kv) {
          return std::none_of(rows->journeys.begin(), rows->journeys.end(),
                              [&](const db::JourneyRow& j) { return j.journey == kv.first; });
        });
        break;
      case W::Conversations: {
        ov::JourneyFacts& j = m->journeys[q.journey];
        j.journey = q.journey;
        j.conversations.clear();
        for (const en::proto::ConversationRow& c : rows->conversations) {
          ov::ConversationFacts out;
          out.id = static_cast<std::uint64_t>(c.id);
          out.persona = c.persona;
          out.name = name_of(core, c.persona);
          if (const auto i = core.directory().find(c.persona)) out.also = core.other_names(*i, out.name);
          out.started_pt = static_cast<std::uint64_t>(c.started_pt);
          if (c.ended_pt) out.ended_pt = static_cast<std::uint64_t>(*c.ended_pt);
          out.end_reason = c.end_reason;
          out.lines = c.committed_lines;
          j.conversations.push_back(std::move(out));
        }
        break;
      }
      case W::Memories: {
        ov::JourneyFacts& j = m->journeys[q.journey];
        j.journey = q.journey;
        j.members.clear();
        for (const db::MemoryCard& c : rows->cards) j.members.push_back(member_of(core, c, m->pt));
        std::sort(j.members.begin(), j.members.end(),
                  [](const ov::MemberFacts& a, const ov::MemberFacts& b) { return a.name < b.name; });
        break;
      }
      case W::Kept: {
        std::vector<ov::KeepsakeFacts>& kept = m->kept[{q.journey, q.persona}];
        kept.clear();
        for (const en::core::Memory& of : en::core::memories_of(rows->kept)) {
          kept.push_back(keepsake_facts(core, of.k, rows->cites));
        }
        break;
      }
      case W::Transcript: {
        std::vector<ov::LineFacts>& lines = f.transcripts[q.conv];
        lines.clear();
        const std::string speaker = rows->conversations.empty() ? std::string("Someone you know")
                                                                 : name_of(core, rows->conversations.front().persona);
        for (const en::proto::StoredEvent& e : rows->lines) {
          if (!e.text) continue;
          const bool tarnished = e.kind == "PlayerSaid";
          lines.push_back(ov::LineFacts{tarnished, tarnished ? std::string() : speaker, *e.text,
                                        static_cast<std::uint64_t>(e.t_play_ms)});
        }
        break;
      }
      case W::Seen: {
        // Only a journey the file still holds, as for the graph.
        const auto it = m->journeys.find(q.journey);
        if (it == m->journeys.end()) break;
        it->second.past.clear();
        for (const en::proto::StoredEvent& e : rows->seen) {
          if (auto p = ov::past_of(e)) it->second.past.push_back(std::move(*p));
        }
        it->second.past_read = true;
        break;
      }
      case W::Graph: {
        // Only a journey the file still holds: an answer for one forgotten since is dropped.
        const auto it = m->journeys.find(q.journey);
        if (it == m->journeys.end()) break;
        it->second.moments.clear();
        for (const en::proto::StoredEvent& e : rows->moments) {
          if (auto mo = ov::moment_of(static_cast<std::uint64_t>(e.id), static_cast<std::uint64_t>(e.t_play_ms),
                                      e.kind, e.subject, e.payload, e.seen,
                                      static_cast<std::uint64_t>(e.conv_id.value_or(0)))) {
            // Recorded only once its capture ended ok (WHY§1129), so a step names only a key GraceUI took (D370).
            mo->pictured = std::binary_search(rows->pictured.begin(), rows->pictured.end(), e.id);
            it->second.moments.push_back(std::move(*mo));
          }
        }
        // A quest step at the first meeting at each stage with a Journey line (S14.3.d); the native talks go.
        ov::add_quest_steps(it->second.moments, [&core](std::string_view persona, std::string_view stage) {
          return stage_line(core, persona, stage);
        });
        // The foes fought (S14.3.f; O216), from every fight's start and end: a great foe by knowledge/foes.toml's entry,
        // a persona's taking its stage's Journey title and line as faced.
        std::vector<ov::FightEvent> fights;
        fights.reserve(rows->fights.size());
        for (const en::proto::StoredEvent& e : rows->fights) {
          if (auto fe = ov::fight_of(static_cast<std::uint64_t>(e.id), static_cast<std::uint64_t>(e.t_play_ms), e.kind,
                                     e.payload, e.seen, e.region)) {
            fe->pictured = std::binary_search(rows->pictured.begin(), rows->pictured.end(), e.id);
            fights.push_back(std::move(*fe));
          }
        }
        it->second.foes = ov::foes_of(fights, [&core](std::span<const std::int64_t> bars,
                                                      std::string_view region) -> std::optional<ov::FoeEntry> {
          std::vector<std::int32_t> ids;
          for (const std::int64_t b : bars) {
            if (b > 0 && b <= std::numeric_limits<std::int32_t>::max()) ids.push_back(static_cast<std::int32_t>(b));
          }
          const en::core::KnowledgeFiles::Foe* foe = core.knowledge().foe_of(ids, region);
          if (foe == nullptr) return std::nullopt;
          ov::FoeEntry entry{foe->key, foe->title, foe->faced, foe->felled};
          if (!foe->persona.empty()) {
            const std::optional<ov::StageLine> l = stage_line(core, foe->persona, foe->stage);
            if (!l || l->title.empty() || l->line.empty()) return std::nullopt;
            entry.title = l->title;
            entry.faced = l->line;
          }
          return entry;
        });
        it->second.moments_read = true;
        break;
      }
      case W::Backups:
        f.bytes = rows->bytes;
        f.backups = rows->backups;
        f.backup_times.clear();
        for (const std::int64_t w : rows->backup_walls) f.backup_times.push_back(local_of(w));
        break;
    }
    // The journeys gathered so far, in order, the members' perceived state kept (memory_tick sets it each wake).
    std::vector<ov::JourneyFacts> js;
    for (auto& [n, j] : m->journeys) {
      for (ov::MemberFacts& mm : j.members) {
        mm.others.clear();
        if (const auto k = m->kept.find({n, mm.persona}); k != m->kept.end()) {  // those beside the short list
          std::copy_if(k->second.begin(), k->second.end(), std::back_inserter(mm.others), [&](const auto& x) {
            return std::none_of(mm.keepsakes.begin(), mm.keepsakes.end(),
                                [&](const auto& s) { return s.item == x.item; });
          });
        }
        for (const ov::JourneyFacts& old : f.journeys) {
          if (old.journey != n) continue;
          for (const ov::MemberFacts& o : old.members) {
            if (o.persona == mm.persona) {
              mm.here = o.here;
              mm.speaking = o.speaking;
            }
          }
        }
      }
      for (ov::JourneyFacts& old : f.journeys) {  // its book is the core's, and stays until that moves
        if (old.journey == n) j.book = std::move(old.book);
      }
      js.push_back(j);
    }
    f.journeys = std::move(js);
    // A transcript read before its conversation was forgotten goes with it (MEM §9.5).
    if (q.what == W::Conversations) std::erase_if(f.transcripts, [&](const auto& kv) { return !f.holds(kv.first); });
    ++f.revision;
  });
  return true;
}

void memory_requests(Shell& s, en::overlay::Space& space) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (const auto row = space.take_pick(); row && g_memory != nullptr && *row < g_memory->characters.size()) {
      open_saved(s, *g_memory, *row);  // the space's other requests below were for the one let go: none is taken
      (void)space.take_memory_requests();
      return;
    }
    using End = en::core::Outputs::Forgot::End;
    for (const en::core::Outputs::Forgot& f : std::exchange(s.forgets_ended, {})) {
      const std::string_view end = f.end == End::Done      ? "done"
                                   : f.end == End::Refused ? "refused"
                                   : f.end == End::Gone    ? "gone"
                                                           : "failed";
      log(Line("memory_forget").word("what", !f.item.empty() ? "one" : f.persona.empty() ? "journey" : "npc")
              .word("end", end),
          f.end == End::Failed ? LogLevel::Warn : LogLevel::Info);
      space.forgotten(f.ask, f.end == End::Done      ? ov::Space::Forgot::Done
                             : f.end == End::Refused ? ov::Space::Forgot::Refused
                             : f.end == End::Gone    ? ov::Space::Forgot::Gone
                                                     : ov::Space::Forgot::Failed);
    }
    if (g_memory != nullptr) g_memory->whole = space.book_whole();
    for (const ov::MemoryRequest& r : space.take_memory_requests()) {
      switch (r.kind) {
        case ov::MemoryRequest::Kind::ForgetNpc:
        case ov::MemoryRequest::Kind::ForgetJourney:
          log(Line("memory_forget").word("what", r.kind == ov::MemoryRequest::Kind::ForgetNpc ? "npc" : "journey")
                  .num("journey", r.journey));
          s.forgets_asked.push_back(en::core::CoreInput::Forget{r.journey, r.persona, r.ask});
          break;
        case ov::MemoryRequest::Kind::Change:  // which kind of memory, and what is done with it: never its words
          log(Line("memory_forget").word("what", "one").word("kind", r.item.substr(0, 1))
                  .word("how", r.text ? "edit" : r.stays ? "weigh" : "delete").num("journey", r.journey));
          s.memory_changes_asked.push_back(en::core::CoreInput::ChangeMemory{
              r.journey, r.persona, r.item, r.text, r.ask,
              r.stays ? std::optional(en::core::kWeightWords.at(static_cast<std::size_t>(*r.stays)).written)
                      : std::nullopt});
          break;
        case ov::MemoryRequest::Kind::Kept:
          if (g_memory != nullptr && g_memory->open) {
            constexpr std::size_t kViews = 3;  // the game's and the browser's, and one a view is turning from
            MemoryLink& m = *g_memory;
            const MemoryLink::Whose whose{r.journey, r.persona};
            std::erase(m.kept_of, whose);
            m.kept_of.push_back(whose);
            if (m.kept_of.size() > kViews) {
              m.kept.erase(m.kept_of.front());
              m.kept_of.erase(m.kept_of.begin());
            }
            ask(s, m, db::PageQuery{db::PageQuery::What::Kept, r.journey, 0, r.persona});
          }
          break;
        case ov::MemoryRequest::Kind::Transcript:
          if (g_memory != nullptr && g_memory->open) {
            ask(s, *g_memory,
                db::PageQuery{db::PageQuery::What::Transcript, r.journey, static_cast<en::proto::RowId>(r.conv)});
          }
          break;
        case ov::MemoryRequest::Kind::Seen:
          if (g_memory != nullptr && g_memory->open) {
            g_memory->past.insert(r.journey);
            ask(s, *g_memory, db::PageQuery{db::PageQuery::What::Seen, r.journey});
          }
          break;
        case ov::MemoryRequest::Kind::Book:
          if (g_memory != nullptr && g_memory->open) g_memory->books.insert(r.journey);
          break;
        case ov::MemoryRequest::Kind::Graph:
          if (g_memory != nullptr && g_memory->open) {
            g_memory->graphs.insert(r.journey);
            ask(s, *g_memory, db::PageQuery{db::PageQuery::What::Graph, r.journey});
          }
          break;
      }
    }
  });
}

const en::overlay::MemoryFacts* memory_facts() noexcept { return g_memory != nullptr ? &g_memory->facts : nullptr; }
const en::overlay::SavedFacts* saved_facts(const Shell& s) noexcept {
  return s.host != nullptr && g_memory != nullptr ? &g_memory->saved : nullptr;
}

}  // namespace eldennet
