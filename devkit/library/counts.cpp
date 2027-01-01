#include "counts.hpp"

#include <algorithm>
#include <deque>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/colour_count.hpp"
#include "en/dk/model_count.hpp"
#include "en/dk/speaker_count.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_count.hpp"
#include "en/dk/talk_named.hpp"
#include "en/dk/talk_rows.hpp"
#include "en/dk/talk_ways.hpp"
#include "en/dk/voice_count.hpp"

namespace en::dk {
namespace {

std::uint32_t told(std::uint64_t n) {
  return static_cast<std::uint32_t>(std::min<std::uint64_t>(n, std::numeric_limits<std::uint32_t>::max()));
}
std::int32_t named(std::int64_t n) {
  return static_cast<std::int32_t>(std::clamp<std::int64_t>(n, std::numeric_limits<std::int32_t>::min(),
                                                            std::numeric_limits<std::int32_t>::max()));
}
std::int32_t why(const std::optional<Fault>& fault) { return fault ? number_of(fault->kind) : EN_DK_OK; }

// Hands the tallies over until the caller has had enough.
struct Giver {
  en_dk_take_tally take;
  void* context;
  bool on = true;

  void operator()(const en_dk_tally& t) { on = on && take(context, &t) == 0; }
  [[nodiscard]] std::int32_t done() const { return on ? EN_DK_OK : EN_DK_STOPPED; }
};

// The talk scripts of all maps, each number once. A Talk points into its binder's bytes.
struct Talks {
  std::deque<std::vector<std::byte>> binders;
  std::deque<Talk> open;
  std::vector<TalkToCount> all;
  std::uint32_t unread = 0, again = 0, maps_unread = 0;
  std::int32_t refused = EN_DK_OK;  // the first

  void read(const GameFiles& files, std::span<const std::uint32_t> maps) {
    std::set<std::uint32_t> met;
    const auto refuse = [this](std::uint32_t& count, const Fault& fault) {
      ++count;
      if (refused == EN_DK_OK) refused = number_of(fault.kind);
    };
    for (const std::uint32_t map : maps) {
      auto bytes = files.read(talks_path(map_of(map)));
      if (!bytes && bytes.error().kind == FaultKind::NotFound) continue;
      if (!bytes) {
        refuse(maps_unread, bytes.error());
        continue;
      }
      binders.push_back(std::move(*bytes));
      const auto binder = open_binder(binders.back());
      if (!binder) {
        refuse(maps_unread, binder.error());
        continue;
      }
      for (const Binder::File& f : binder->files()) {
        const auto number = talk_number(binder->name(f));
        if (!number) continue;
        if (!met.insert(*number).second) {
          ++again;
          continue;
        }
        auto talk = Talk::open(f.bytes);
        if (!talk) {
          refuse(unread, talk.error());
          continue;
        }
        open.push_back(std::move(*talk));
        all.push_back({*number, &open.back()});
      }
    }
  }
};

template <class T, class Before>
bool in_order(const T* list, std::uint32_t count, std::uint32_t most, const Before& before) {
  if (count > most || (list == nullptr && count != 0)) return false;
  return std::adjacent_find(list, list + count, [&](const T& a, const T& b) { return !before(a, b); }) == list + count;
}

std::vector<std::int32_t> rows_of(const en_dk_count_ask& ask) {
  std::vector<std::int32_t> out;
  for (const en_dk_line& l : std::span(ask.lines, ask.line_count)) out.push_back(l.row);
  return out;
}

bool step_kinds_or_none(const en_dk_step_kind* kinds, std::uint32_t count) {
  if (count > EN_DK_STEP_KINDS_MOST || (kinds == nullptr && count != 0)) return false;
  const TalkNow leads = talk_leads();
  return std::all_of(kinds, kinds + count, [&](const en_dk_step_kind& k) { return may_be_named({k.bank, k.kind}, leads); });
}

std::vector<StepKind> kinds_of(std::span<const en_dk_step_kind> kinds) {
  std::vector<StepKind> out;
  for (const en_dk_step_kind& k : kinds) out.push_back({k.bank, k.kind});
  return out;
}

std::vector<PersonsTalk> people_of(const en_dk_count_ask& ask) {
  std::vector<PersonsTalk> out;
  for (const auto& p : std::span(ask.people, ask.people_count)) out.push_back({p.person, p.talk});
  return out;
}

std::vector<VoicedRow> voiced_rows(const en_dk_count_ask& ask) {
  std::vector<VoicedRow> out;
  for (const en_dk_line& l : std::span(ask.lines, ask.line_count)) out.push_back({l.row, {l.voices[0], l.voices[1]}});
  return out;
}

// Each person by the caller's number, in the order of their first talk, with their talks and the rows that these speak.
struct Speaking {
  std::vector<std::uint32_t> persons;
  std::vector<SpeakerCountAsk::Person> people;
  std::map<std::uint32_t, std::vector<std::int64_t>> named;  // the rows that each talk's script names
};
Speaking speaking_of(const GameFiles& files, const en_dk_count_ask& ask) {
  Speaking out;
  if (ask.people_count == 0) return out;
  Talks talks;
  talks.read(files, std::span(ask.maps, ask.map_count));
  const TalkNow leads = talk_leads();
  const SpokenRows spoken = spoken_rows(talks.all, rows_of(ask), leads);
  for (const TalkToCount& t : talks.all) out.named.emplace(t.number, named_rows(*t.talk, leads).rows);
  for (const en_dk_person_talk& p : std::span(ask.people, ask.people_count)) {
    const auto at = std::find(out.persons.begin(), out.persons.end(), p.person);
    const auto which = static_cast<std::size_t>(at - out.persons.begin());
    if (at == out.persons.end()) out.persons.push_back(p.person), out.people.emplace_back();
    SpeakerCountAsk::Person& to = out.people[which];
    to.talks.push_back(p.talk);
    if (const auto of = spoken.of.find(p.talk); of != spoken.of.end()) {
      to.rows.insert(to.rows.end(), of->second.begin(), of->second.end());
    }
  }
  return out;
}

// What both kinds of step tell of the numbers that one is given.
template <class Told, class Step>
void tell_numbers(Told& out, const Step& s) {
  static_assert(EN_DK_STEP_NUMBERS == NamedStep::kNumbers);
  out.mine = !s.another, out.person = s.person, out.takes = s.takes, out.held = s.held;
  for (std::size_t n = 0; n < NamedStep::kNumbers; ++n) {
    const std::int64_t number = s.numbers[n].value_or(0);
    if (!s.numbers[n] || number != named(number)) continue;
    out.known |= 1u << n, out.numbers[n] = named(number);
  }
}

}  // namespace

bool counts_ask_right(const en_dk_count_ask* ask) noexcept {
  if (ask == nullptr || ask->map_count == 0 || ask->line_count == 0) return false;
  return in_order(ask->lines, ask->line_count, EN_DK_LINES_MOST,
                  [](const en_dk_line& a, const en_dk_line& b) { return a.row < b.row; }) &&
         in_order(ask->texts, ask->text_count, EN_DK_LINES_MOST, [](std::int32_t a, std::int32_t b) { return a < b; }) &&
         in_order(ask->people, ask->people_count, EN_DK_PEOPLE_MOST, [](const auto&, const auto&) { return true; }) &&
         in_order(ask->maps, ask->map_count, EN_DK_MAPS_MOST, [](std::uint32_t, std::uint32_t) { return true; }) &&
         std::all_of(ask->maps, ask->maps + ask->map_count, [](std::uint32_t map) { return map < 100'000'000; });
}

std::int32_t count_talks_for(const GameFiles& files, const en_dk_count_ask& ask, en_dk_take_tally take, void* context) {
  Talks talks;
  talks.read(files, std::span(ask.maps, ask.map_count));
  if (talks.all.empty()) return talks.refused == EN_DK_OK ? EN_DK_NOT_FOUND : talks.refused;
  const std::vector<std::int32_t> rows = rows_of(ask);
  const std::vector<PersonsTalk> people = people_of(ask);
  TalkCountAsk a;
  a.rows = rows, a.texts = std::span(ask.texts, ask.text_count), a.people = people;
  a.leads = talk_leads();
  a.fixed = {{kFlagAlwaysOff, false}, {kFlagAlwaysOn, true}};
  const TalkCount c = count_talks(talks.all, a);

  Giver give{take, context};
  give({EN_DK_TALLY_TALKS, {talks.refused}, {c.scripts, talks.unread, talks.again, c.calls, c.lost, talks.maps_unread}});
  for (const auto& k : c.kinds) give({EN_DK_TALLY_CALL, {k.bank, k.kind}, {k.scripts, k.times, k.least, k.most}});
  for (const auto& n : c.numbers) {
    give({EN_DK_TALLY_NUMBER, {n.bank, n.kind, named(n.place)}, {n.known, n.unknown, n.rows, n.texts, n.small, n.parts}});
  }
  for (const auto& q : c.questions) {
    give({EN_DK_TALLY_QUESTION, {named(q.question)}, {q.scripts, q.least, q.most, q.before}});
  }
  for (const auto& x : c.compared) give({EN_DK_TALLY_COMPARED, {named(x.question), x.with}, {x.scripts}});
  for (const auto& f : c.fits) {
    give({EN_DK_TALLY_FIT, {a.leads.choices[f.choice].offers, named(f.question)}, {f.scripts, f.compared, f.offered}});
  }
  const SpokenRows& s = c.spoken;
  give({EN_DK_TALLY_ROWS, {named(s.no_row)}, {c.rows, c.silent, c.shared, s.starts, s.within, s.unknown}});
  for (std::size_t i = 0; i < s.runs.size(); ++i) {
    if (s.runs[i] != 0) give({EN_DK_TALLY_RUN, {static_cast<std::int32_t>(i) + 1}, {s.runs[i]}});
  }
  for (std::size_t i = 0; i < c.people.size(); ++i) {
    give({EN_DK_TALLY_OWNER, {static_cast<std::int32_t>(i)}, {static_cast<std::uint32_t>(c.people[i])}});
  }
  for (const auto& x : c.answers) {
    give({EN_DK_TALLY_ANSWER, {named(x.stir), named(x.turn), named(x.question), x.with}, {x.runs, x.lines, x.on, x.taken}});
  }
  for (const auto& x : c.stirs) {
    give({EN_DK_TALLY_STIR, {named(x.question), x.with}, {x.asked, x.scripts, x.lines, x.followed, x.on}});
  }
  for (const auto& h : c.halts) {
    give({EN_DK_TALLY_HALT,
          {named(h.stir), named(h.flags), static_cast<std::int32_t>(h.why), named(h.question)},
          {h.scripts, h.spoke}});
  }
  for (const auto& x : c.said) {
    give({EN_DK_TALLY_SAID, {named(x.stir), named(x.flags)}, {x.none, x.one, x.few, x.many}});
  }
  give({EN_DK_TALLY_WORK, {}, {told(c.work / 1'000'000), c.cut_short}});
  for (const auto& x : c.settled) give({EN_DK_TALLY_SETTLED, {named(x.question), x.with}, {x.scripts, x.changed}});
  for (const auto& x : c.stays) {
    const auto& n = x.scripts;
    give({EN_DK_TALLY_STAYS, {named(x.stir), named(x.calling), named(x.question), x.with}, {n[0], n[1], n[2], n[3], n[4]}});
  }
  for (const auto& x : c.done) give({EN_DK_TALLY_DONE, {x.bank, x.kind}, {x.scripts}});
  for (const auto& x : c.sought) {
    give({EN_DK_TALLY_SOUGHT, {static_cast<std::int32_t>(x.what), named(x.of), named(x.with)}, {x.n[0], x.n[1], x.n[2], x.n[3]}});
  }
  for (const auto& x : c.near) {
    give({EN_DK_TALLY_NEAR, {static_cast<std::int32_t>(x.what) + (x.sought ? 10 : 0), named(x.of), static_cast<std::int32_t>(x.how), x.with},
          {x.n[0], x.n[1], x.n[2], x.n[3]}});
  }
  return give.done();
}

bool step_kinds_right(const en_dk_step_kind* kinds, std::uint32_t count) {
  if (count == 0) return false;
  return step_kinds_or_none(kinds, count);
}

bool ways_ask_right(const en_dk_ways_ask* ways) {
  if (ways == nullptr || (ways->kind_count == 0 && ways->question_count == 0)) return false;
  if (!step_kinds_or_none(ways->kinds, ways->kind_count) || !step_kinds_or_none(ways->behind, ways->behind_count)) return false;
  if (ways->question_count > EN_DK_WAY_QUESTIONS_MOST || (ways->questions == nullptr && ways->question_count != 0)) return false;
  constexpr std::int32_t kAsksFlag = 15;
  return std::find(ways->questions, ways->questions + ways->question_count, kAsksFlag) == ways->questions + ways->question_count;
}

std::int32_t named_steps_for(const GameFiles& files, const en_dk_count_ask& ask, std::span<const en_dk_step_kind> kinds,
                             en_dk_take_named_step take, void* context, en_dk_named_count& count) {
  Talks talks;
  talks.read(files, std::span(ask.maps, ask.map_count));
  count.scripts = static_cast<std::uint32_t>(talks.all.size()), count.unread = talks.unread + talks.maps_unread;
  if (talks.all.empty()) return talks.refused == EN_DK_OK ? EN_DK_NOT_FOUND : talks.refused;
  const std::vector<StepKind> wanted = kinds_of(kinds);
  const std::vector<std::int32_t> rows = rows_of(ask);
  const std::vector<PersonsTalk> people = people_of(ask);
  NamedStepsAsk a;
  a.kinds = wanted, a.rows = rows, a.texts = std::span(ask.texts, ask.text_count), a.people = people;
  a.leads = talk_leads();
  const NamedSteps found = find_named_steps(talks.all, a);
  count.with = found.scripts, count.cut_short = found.cut_short;
  for (const NamedSteps::Some& some : found.steps) {
    const NamedStep& s = some.step;
    en_dk_named_step out{};
    out.bank = wanted[s.turn].bank, out.kind = wanted[s.turn].kind;
    tell_numbers(out, s);
    std::uint32_t at = 0;
    for (const std::int64_t question : s.own) {
      if (at < EN_DK_STEP_ASKS) out.asks[at++] = named(question);
    }
    out.own = at;
    for (const std::int64_t question : s.asks) {
      if (at < EN_DK_STEP_ASKS) out.asks[at++] = named(question);
    }
    out.ask_count = static_cast<std::uint32_t>(s.own.size() + s.asks.size());
    out.scripts = some.scripts, out.times = some.times;
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}

static_assert(static_cast<int>(WayAsk::Part::Step) == EN_DK_WAY_STEP && static_cast<int>(WayAsk::How::TooMany) == EN_DK_HOW_TOO_MANY &&
              static_cast<int>(WayAsk::Number::HeldBack) == EN_DK_WITH_HELD_BACK && TalkWay::kMostAsks == EN_DK_WAY_ASKS &&
              TalkWay::kMostFlags == EN_DK_WAY_FLAGS);

std::int32_t talk_ways_for(const GameFiles& files, const en_dk_count_ask& ask, const en_dk_ways_ask& ways,
                           en_dk_take_talk_way take, void* context, en_dk_way_count& count) {
  Talks talks;
  talks.read(files, std::span(ask.maps, ask.map_count));
  count.scripts = static_cast<std::uint32_t>(talks.all.size()), count.unread = talks.unread + talks.maps_unread;
  if (talks.all.empty()) return talks.refused == EN_DK_OK ? EN_DK_NOT_FOUND : talks.refused;
  const std::vector<StepKind> steps = kinds_of(std::span(ways.kinds, ways.kind_count));
  const std::vector<StepKind> behind = kinds_of(std::span(ways.behind, ways.behind_count));
  const std::vector<std::int64_t> questions(ways.questions, ways.questions + ways.question_count);
  const std::vector<std::int32_t> rows = rows_of(ask);
  const std::vector<PersonsTalk> people = people_of(ask);
  TalkWaysAsk a;
  a.steps = steps, a.questions = questions, a.behind = behind, a.rows = rows;
  a.texts = std::span(ask.texts, ask.text_count), a.people = people, a.leads = talk_leads();
  const TalkWaysFound found = find_talk_ways(talks.all, a);
  count.with = found.scripts, count.cut_short = found.cut_short, count.others = found.others;
  count.ways = static_cast<std::uint32_t>(found.ways.size());
  for (const TalkWaysFound::Some& some : found.ways) {
    const TalkWay& w = some.way;
    en_dk_talk_way out{};
    out.bank = w.step.bank, out.kind = w.step.kind;
    tell_numbers(out, w);
    out.said = w.said, out.left_out = w.left_out, out.scripts = some.scripts, out.times = some.times;
    out.ask_count = static_cast<std::uint32_t>(w.asks.size());
    for (std::size_t i = 0; i < w.asks.size(); ++i) {
      const WayAsk& from = w.asks[i];
      out.asks[i] = {static_cast<std::uint32_t>(from.part), named(from.question), from.flag,
                     static_cast<std::uint32_t>(from.how), static_cast<std::uint32_t>(from.number), named(from.with),
                     from.either};
    }
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}

static_assert(static_cast<int>(TalkCount::Own::Yes) == 4 && static_cast<int>(VoiceCount::Has::Enough) == 3);

std::int32_t count_voices_for(const Install& game, const GameFiles& files, const en_dk_count_ask& ask,
                              en_dk_take_tally take, void* context) {
  const std::vector<VoicedRow> rows = voiced_rows(ask);
  const Speaking speaking = speaking_of(files, ask);
  const std::vector<std::uint32_t>& persons = speaking.persons;
  std::vector<std::vector<std::int32_t>> their_rows;
  for (const SpeakerCountAsk::Person& p : speaking.people) their_rows.push_back(p.rows);
  const auto read = count_voices(game, {.rows = rows, .people = their_rows});
  if (!read) return number_of(read.error().kind);
  const VoiceCount& c = *read;

  Giver give{take, context};
  give({EN_DK_TALLY_BANKS, {why(c.why)}, {c.banks, c.unread, c.cut_short, c.made}});
  const auto each = [&](std::uint32_t what, const auto& counts) {
    for (std::size_t i = 0; i < counts.size(); ++i) {
      if (counts[i] != 0) give({what, {static_cast<std::int32_t>(i)}, {counts[i]}});
    }
  };
  each(EN_DK_TALLY_BANK_FOLDER, c.bank_folders);
  for (const auto& v : c.versions) {
    give({EN_DK_TALLY_VERSION, {named(v.version)}, {v.banks, v.entries, v.events, v.sounds, v.odd, v.elsewhere}});
  }
  for (std::size_t i = 0; i < c.bank_archives.size(); ++i) {
    if (c.bank_archives[i] + c.file_archives[i] == 0) continue;
    give({EN_DK_TALLY_ARCHIVE, {static_cast<std::int32_t>(i)}, {c.bank_archives[i], c.file_archives[i]}});
  }
  give({EN_DK_TALLY_RECORDINGS, {why(c.head_why)},
        {c.recordings, c.lies[0], c.lies[1], c.lies[2], c.missing, c.headless}});
  each(EN_DK_TALLY_FILE_PLACE, c.places);
  for (const auto& f : c.forms) {
    give({EN_DK_TALLY_FORM, {f.packing, f.channels, named(f.rate)}, {f.recordings}});
  }
  each(EN_DK_TALLY_LENGTH, c.lengths);
  if (c.no_length != 0) give({EN_DK_TALLY_LENGTH, {static_cast<std::int32_t>(kVoiceLengths)}, {c.no_length}});
  give({EN_DK_TALLY_READ, {why(c.broken_why)}, {c.checked, c.whole, c.empty, c.unlike}});
  for (std::int32_t i = 0; i < 2; ++i) {
    const VoiceCount::Way& w = c.ways[static_cast<std::size_t>(i)];
    give({EN_DK_TALLY_WAY, {i}, {w.voiced, w.event, w.sound, w.recording, w.head, c.same}});
  }
  for (std::size_t i = 0; i < c.people.size(); ++i) {
    give({EN_DK_TALLY_ENOUGH, {named(persons[i])}, {static_cast<std::uint32_t>(c.people[i])}});
  }
  const auto step = [](std::size_t n) { return static_cast<std::int32_t>(n); };
  for (const VoiceCount::Made& m : c.made_so) {
    give({EN_DK_TALLY_MADE, {named(m.maker), named(m.settings), m.apart ? 1 : 0, step(m.length)}, {m.sounds, m.banks, m.rows}});
  }
  for (const VoiceCount::Packed& p : c.packed) {
    give({EN_DK_TALLY_PACKED, {step(p.thin), step(p.packet), step(p.length)}, {p.sounds, p.banks, p.rows}});
  }
  for (std::size_t i = 0; i < c.silent.size(); ++i) {
    const VoiceCount::Silent& s = c.silent[i];
    if (s.sounds != 0) give({EN_DK_TALLY_SILENT, {step(i)}, {s.sounds, s.banks, s.rows, s.people, s.common}});
  }
  if (c.learnt != 0) give({EN_DK_TALLY_LEARNT, {}, {c.learnt}});
  return give.done();
}

namespace {
void names_told(const VoiceNameCount& c, Giver& give) {
  const auto small = [](std::uint32_t n) { return static_cast<std::int32_t>(n); };
  for (const VoiceNameCount::Numbers& n : c.numbers) {
    give({EN_DK_TALLY_DIGITS, {n.set, small(n.digits), small(n.first)}, {n.with, n.without}});
  }
  for (const VoiceNameCount::Archive& a : c.archives) {
    give({EN_DK_TALLY_HELD, {small(a.archive)}, {a.banks, a.events, a.reached, a.of_reached, a.of_missing}});
  }
  for (const VoiceNameCount::Rows& r : c.rows) {
    give({EN_DK_TALLY_STANDS, {static_cast<std::int32_t>(r.row)}, {r.with, r.without}});
  }
  for (const VoiceNameCount::Beginning& b : c.beginnings) {
    give({EN_DK_TALLY_NAMED, {1, b.set, small(b.rest)}, {b.tried, b.most, b.second, b.guessed}});
  }
  for (const VoiceNameCount::Ending& e : c.endings) {
    give({EN_DK_TALLY_NAMED, {2, e.set, small(e.letter)}, {e.tried, e.most, e.second, e.length}});
  }
  for (const VoiceNameCount::Every& e : c.every) {
    give({EN_DK_TALLY_NAMED, {3, small(e.digits)}, {e.beginnings, e.hits, e.chance, e.dense, e.inside}});
    give({EN_DK_TALLY_NAMED, {4, small(e.digits)}, {e.inside, e.near[0], e.near[1], e.near[2], e.near[3]}});
  }
}
}  // namespace

std::int32_t count_speakers_for(const Install& game, const GameFiles& files, const en_dk_count_ask& ask,
                                en_dk_take_tally take, void* context) {
  const std::vector<VoicedRow> rows = voiced_rows(ask);
  Speaking speaking = speaking_of(files, ask);
  const auto read =
      count_speakers(game, files, {.rows = rows, .people = speaking.people, .named = std::move(speaking.named)});
  if (!read) return number_of(read.error().kind);
  const SpeakerCount& c = *read;

  Giver give{take, context};
  for (std::size_t i = 0; i < c.tables.size(); ++i) {
    const SpeakerCount::Table& t = c.tables[i];
    if (t.there) give({EN_DK_TALLY_SPOKEN, {kSpokenTables[i]}, {t.numbers, t.texts, t.voiced, t.said, t.mute}});
  }
  give({EN_DK_TALLY_SHEET, {}, {c.sheet.voices, c.sheet.event, c.sheet.said, c.sheet.found}});
  const SpeakerCount::Speakers& s = c.speakers;
  give({EN_DK_TALLY_SPEAKERS, {}, {s.speakers, s.sayings, s.fitting, s.passed_over, s.beyond, s.standing}});
  give({EN_DK_TALLY_BODIES, {}, {s.bodies, s.theirs, s.maps, s.unread}});
  for (std::size_t i = 0; i < c.people.size(); ++i) {
    const SpeakerCount::Person& p = c.people[i];
    give({EN_DK_TALLY_ALIKE, {named(speaking.persons[i])}, {p.voices, p.alike, p.closer, p.beginnings, p.speakers, p.fitting}});
  }
  if (!c.theirs.empty()) {
    const SpeakerCount::Told& t = c.told;
    give({EN_DK_TALLY_TOLD, {}, {t.none, t.one, t.several, t.both, t.numbers, t.sheet}});
  }
  for (std::size_t i = 0; i < c.theirs.size(); ++i) {
    const SpeakerCount::Theirs& p = c.theirs[i];
    give({EN_DK_TALLY_THEIRS, {named(speaking.persons[i])}, {p.voices, p.both, p.shared, p.beginnings, p.alike}});
  }
  give({EN_DK_TALLY_TOOK, {}, {c.took[0], c.took[1], c.took[2], c.took[3], c.took[4]}});
  names_told(c.names, give);
  return give.done();
}

std::int32_t count_models_for(const Install& game, Unpacker* oodle, std::uint32_t most, en_dk_take_tally take,
                              void* context) {
  Limits limits;
  limits.max_stored = limits.max_unpacked = 256ull << 20;
  const auto read = count_models(GameFiles(game, oodle, limits), most);
  if (!read) return number_of(read.error().kind);
  const ModelCount& c = *read;

  Giver give{take, context};
  give({EN_DK_TALLY_MODELS, {}, {c.there, c.taken, c.unread, c.without, c.several, c.coarser}});
  give({EN_DK_TALLY_SHAPE, {},
        {told(c.corners), told(c.triangles), c.most_corners, c.most_triangles, told(c.largest / 1024)}});
  for (std::size_t i = 0; i < c.sizes.size(); ++i) {
    if (c.sizes[i] != 0) give({EN_DK_TALLY_SIZE, {static_cast<std::int32_t>(i)}, {c.sizes[i]}});
  }
  for (std::int32_t of = 0; of < 2; ++of) {
    const auto& faults = of == 0 ? c.why : c.broken_why;
    for (std::size_t i = 0; i < faults.size(); ++i) {
      if (faults[i] != 0) give({EN_DK_TALLY_FAULT, {of, number_of(static_cast<FaultKind>(i))}, {faults[i]}});
    }
  }
  give({EN_DK_TALLY_PIECES, {}, {c.pieces, c.most_pieces, c.broken, c.weighted, c.hanging, c.other}});
  give({EN_DK_TALLY_JOINTS, {}, {c.on_joint, c.on_none, c.on_missing, c.moved, c.joints, c.most_joints}});
  return give.done();
}

std::int32_t count_colours_for(const Install& game, Unpacker* oodle, std::uint32_t most, en_dk_take_tally take,
                               void* context) {
  Limits limits;
  limits.max_stored = limits.max_unpacked = 512ull << 20;
  const auto read = count_colours(GameFiles(game, oodle, limits), most);
  if (!read) return number_of(read.error().kind);
  const ColourCount& c = **read;
  const auto numbered = [](auto e) { return static_cast<std::int32_t>(e); };

  Giver give{take, context};
  for (std::size_t i = 0; i < c.binders.size(); ++i) {
    const auto& b = c.binders[i];
    give({EN_DK_TALLY_BINDERS, {numbered(i), why(b.fault)}, {b.files, told(b.bytes / 1024)}});
  }
  give({EN_DK_TALLY_MATERIALS, {}, {c.files, c.files_unread, c.names_again, c.files_plain, c.files_layered}});
  give({EN_DK_TALLY_PICTURES, {}, {c.pictures, c.with_path, c.by_kind, c.by_name, c.by_both}});
  give({EN_DK_TALLY_WEARERS, {}, {c.there, c.taken, c.unread, c.without, c.pieces, c.broken}});
  give({EN_DK_TALLY_WORN, {},
        {c.materials, c.materials_broken, c.own_pictures, c.own_paths, c.signs_differ, told(c.most_bytes / 1024)}});
  for (std::int32_t of = 0; of < 2; ++of) {
    const auto& faults = of == 0 ? c.file_why : c.why;
    for (std::size_t i = 0; i < faults.size(); ++i) {
      if (faults[i] != 0) give({EN_DK_TALLY_REFUSED, {of, number_of(static_cast<FaultKind>(i))}, {faults[i]}});
    }
  }
  for (const auto& [form, share] : c.spots) {
    const auto& [type, apart, each] = form;
    give({EN_DK_TALLY_SPOTS, {named(type), apart ? 1 : 0, named(each)}, {share.pieces, told(share.triangles)}});
  }
  for (std::size_t i = 0; i < c.reach.size(); ++i) {
    if (c.reach[i] + c.span[i] != 0) give({EN_DK_TALLY_REACH, {numbered(i)}, {c.reach[i], c.span[i]}});
  }
  for (std::size_t i = 0; i < c.ends.size(); ++i) {
    const auto& e = c.ends[i];
    if (e.pieces != 0) give({EN_DK_TALLY_ENDS, {numbered(i)}, {e.pieces, told(e.triangles), e.characters}});
  }
  for (std::size_t i = 0; i < c.layers.size(); ++i) {
    const Share& s = c.layers[i];
    if (s.pieces != 0) give({EN_DK_TALLY_LAYERS, {numbered(i)}, {s.pieces, told(s.triangles)}});
  }
  for (const auto& [where, share] : c.homes) {
    give({EN_DK_TALLY_HOMES, {numbered(where.first), numbered(where.second)}, {share.pieces, told(share.triangles)}});
  }
  for (const auto& [form, pictures] : c.forms) {
    const auto& [format, width, height, levels] = form;
    give({EN_DK_TALLY_COLOURS, {numbered(format), named(width), named(height), named(levels)}, {pictures}});
  }
  for (const auto& [format, steps] : c.clear) {
    for (std::size_t i = 0; i < steps.size(); ++i) {
      if (steps[i] != 0) give({EN_DK_TALLY_CLEAR, {numbered(format), numbered(i)}, {steps[i]}});
    }
  }
  give({EN_DK_TALLY_TIMES, {}, {c.took_materials, c.took_models}});
  return give.done();
}

}  // namespace en::dk
