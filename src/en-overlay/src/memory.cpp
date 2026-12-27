// EldenNet's memory pages (memory.hpp; PAGES §4.6.1, §4.6.4, §4.6.5, SP1 to SP9).
#include "en/overlay/memory.hpp"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>
#include <utility>

#include "en/overlay/encyclopedia.hpp"
#include "en/overlay/monitor.hpp"
#include "en/overlay/pictures.hpp"

namespace en::overlay {

using nlohmann::json;

namespace {

const char* stays_word(Stays s) noexcept {
  switch (s) {
    case Stays::Passing: return "Passing";
    case Stays::Ordinary: return "Ordinary";
    case Stays::Weighty: return "Weighty";
    case Stays::Always: return "Never forgotten";
  }
  return "";
}

const char* learned_word(Learned how) noexcept {
  return how == Learned::Told ? "You told them" : how == Learned::Heard ? "Heard from others" : "Seen";
}

std::optional<std::uint64_t> digits(std::string_view s) {
  if (s.empty() || s.size() > 19) return std::nullopt;
  std::uint64_t v = 0;
  const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
  if (ec != std::errc() || p != s.data() + s.size()) return std::nullopt;
  return v;
}

// A family's member: "<family>/<member>".
std::optional<std::string_view> member_of(std::string_view topic, std::string_view family) {
  if (topic.size() <= family.size() + 1 || topic.substr(0, family.size()) != family || topic[family.size()] != '/') {
    return std::nullopt;
  }
  return topic.substr(family.size() + 1);
}

std::string key_of(std::uint16_t journey, const std::string& persona) {
  return std::to_string(journey) + "." + persona;
}

std::string times(std::uint32_t n) { return n == 1 ? "once" : n == 2 ? "twice" : std::to_string(n) + " times"; }

// At most `most` characters, an ellipsis ending one that was longer.
std::string cut(const std::string& s, std::size_t most) {
  std::vector<std::size_t> starts;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) starts.push_back(i);
  }
  if (starts.size() <= most || most == 0) return s;
  return s.substr(0, starts[most - 1]) + "…";
}

}  // namespace

// Home's two event cards (S13.3.b; proto/seen.hpp). An actor in the page's words: "You", a person by name once met on
// this journey, a character with a card by its card's words, and anyone else, a person not met among them, "Someone".
std::string seen_name(const proto::SeenActor& a, const JourneyFacts* journey) {
  using Kind = proto::SeenActor::Kind;
  if (a.kind == Kind::Tarnished) return "You";
  if (a.kind == Kind::Persona && journey != nullptr) {
    for (const MemberFacts& m : journey->members) {
      if (m.persona == a.persona && m.met != 0) return m.name;
    }
  }
  if (a.kind == Kind::Other && !a.label.empty()) return a.label;
  return "Someone";
}

std::string_view seen_sort(proto::SeenKind k) {
  using Kind = proto::SeenKind;
  switch (k) {
    case Kind::Struck:
    case Kind::LowHp:
    case Kind::Engaged:
    case Kind::Disengaged:
    case Kind::Fell:
    case Kind::CritLanded:
    case Kind::GreatFightBegan:
    case Kind::GreatFightWon:
    case Kind::GreatFightLeft:
    case Kind::GreatFightOver:
    case Kind::PersonaAttacked:
    case Kind::PersonaDied:
    case Kind::FoughtBeside:
    case Kind::PlayerDied: return "Fights and deaths";
    case Kind::PersonaSeen:
    case Kind::NativeTalk: return "People";
    case Kind::Mounted:
    case Kind::Dismounted:
    case Kind::GraceRested:
    case Kind::GraceLit: return "Journey";
  }
  return "Journey";
}

// Who and what, or an empty `who` for an event that is not told: one only a person with a profile has, of one not met.
std::pair<std::string, std::string> seen_words(const proto::SeenEvent& e, const JourneyFacts* journey) {
  using Kind = proto::SeenKind;
  using Actor = proto::SeenActor::Kind;
  const std::string who = seen_name(e.who, journey);
  const auto person = [&](std::string what) -> std::pair<std::string, std::string> {
    if (who == "Someone") return {};
    return {who, std::move(what)};
  };
  switch (e.kind) {
    case Kind::Struck:
      if (e.who.kind == Actor::Tarnished) {
        // Who struck is told only where it was read: a build may not say, and a fall has no one behind it.
        if (e.other.kind == Actor::None && !e.unseen) return {who, e.hard ? "Were hurt badly" : "Were hurt"};
        return {e.other.kind == Actor::None ? "Something unseen" : seen_name(e.other, journey),
                e.hard ? "Struck you hard" : "Struck you"};
      }
      return {who, e.other.kind == Actor::Tarnished ? "Struck by you" : "Was struck"};
    case Kind::LowHp: return {who, "Badly hurt"};
    case Kind::Engaged: return {who, e.other.kind == Actor::Tarnished ? "Turned on you" : "Began a fight"};
    case Kind::Disengaged: return {who, e.fled ? "Fled the fight" : "Gave up the fight"};
    case Kind::Fell: return {who, "Fell"};
    case Kind::CritLanded: return {who, "Took a critical hit from you"};
    case Kind::Mounted: return {who, "Mounted"};
    case Kind::Dismounted: return {who, "Dismounted"};
    case Kind::GraceRested: return {"You", "Rested at a grace"};
    case Kind::GraceLit: return {"You", "Found a new grace"};
    case Kind::GreatFightBegan: return {"You", "Began a great fight"};
    case Kind::GreatFightWon: return {"You", "Won a great fight"};
    case Kind::GreatFightLeft: return {"You", "Left a great fight"};
    case Kind::GreatFightOver: return {"You", "A great fight ended"};
    case Kind::PersonaSeen: return person("First seen");
    case Kind::PersonaAttacked: return person("Attacked by you");
    case Kind::PersonaDied: return person(e.by_tarnished ? "Died by your hand" : "Died");
    case Kind::FoughtBeside: return person("Fought beside you");
    case Kind::NativeTalk: return person("Spoke with you");
    case Kind::PlayerDied: return {"You", "Died"};
  }
  return {};
}

std::optional<PastEvent> past_of(const proto::StoredEvent& e) {
  using Kind = proto::SeenKind;
  using Actor = proto::SeenActor::Kind;
  static constexpr std::pair<std::string_view, Kind> kPeople[] = {
      {"PersonaSeen", Kind::PersonaSeen},   {"PersonaAttacked", Kind::PersonaAttacked},
      {"PersonaDied", Kind::PersonaDied},   {"FoughtBeside", Kind::FoughtBeside},
      {"NativeTalkEnded", Kind::NativeTalk}};
  if (!e.seen) return std::nullopt;  // SP7
  PastEvent out;
  out.id = static_cast<std::uint64_t>(e.id);
  out.conf = e.conf;
  out.event.journey = e.journey;
  out.event.t_play_ms = static_cast<std::uint64_t>(e.t_play_ms);
  const json p = json::parse(e.payload, nullptr, false);
  const auto is = [&](const char* k, const json& v) { return p.is_object() && p.contains(k) && p[k] == v; };
  const auto person =
      std::find_if(std::begin(kPeople), std::end(kPeople), [&](const auto& k) { return k.first == e.kind; });
  if (person != std::end(kPeople)) {
    constexpr std::string_view kPersona = "persona:";
    if (e.subject.size() <= kPersona.size() || !e.subject.starts_with(kPersona)) return std::nullopt;
    out.event.kind = person->second;
    out.event.who = proto::SeenActor{Actor::Persona, e.subject.substr(kPersona.size()), {}};
    out.event.by_tarnished = person->second == Kind::PersonaDied && is("by_player", true);
  } else if (e.kind == "GraceRested") {
    out.event.kind = Kind::GraceRested;
  } else if (e.kind == "GraceLit") {
    out.event.kind = Kind::GraceLit;
  } else if (e.kind == "BossFightStarted") {
    out.event.kind = Kind::GreatFightBegan;
  } else if (e.kind == "BossFightEnded") {
    if (is("outcome", "Death")) return std::nullopt;
    out.event.kind = is("outcome", "Victory") ? Kind::GreatFightWon
                     : is("outcome", "Left")  ? Kind::GreatFightLeft
                                              : Kind::GreatFightOver;
  } else if (e.kind == "PlayerDied") {
    out.event.kind = Kind::PlayerDied;
    out.event.who.kind = Actor::Tarnished;
  } else {
    return std::nullopt;
  }
  for (const proto::AudienceRow& a : e.audience) out.knew.push_back(a.persona);
  std::sort(out.knew.begin(), out.knew.end());
  return out;
}

namespace {

// The newest `most` that are told, of the open journey alone.
json seen_rows(const std::vector<proto::SeenEvent>& events, std::size_t most, const MemoryFacts& f, bool when) {
  json rows = json::array();
  const JourneyFacts* journey = f.journey(f.current);
  for (const proto::SeenEvent& e : events) {
    if (rows.size() >= most) break;
    if (e.journey != f.current) continue;
    auto [who, what] = seen_words(e, journey);
    if (who.empty()) continue;
    json r = {{"id", std::to_string(rows.size())}, {"who", std::move(who)}, {"what", std::move(what)}};
    if (when) r["when"] = play_clock(e.t_play_ms);
    rows.push_back(std::move(r));
  }
  return rows;
}

// A persona's id as a graph's node id may hold it: 1 to 62 of a-z, 0-9 and '_'.
bool graph_word(const std::string& s) {
  if (s.empty() || s.size() > 62) return false;
  return std::all_of(s.begin(), s.end(),
                     [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

// The journey graph's plan (S14.3.b, c; PAGES §4.6.4; GraceUI D361, D364): the people met, and the moments with them in
// the order of play, cut into pieces. The topic's own body holds the people, the chains and the newest stretch's last
// run of moments; every other run is a part, `journey.graph_part/<journey>.<stretch>.<run>`, which changes no more once
// its stretch has closed, so that a new moment sends the topic alone. The one exception is the oldest stretch drawn
// once the store's read (its newest kPageMoments) or GraceUI's limits leave its first moments out: its runs then start
// later with each new moment, and its parts are sent again.
// The chains (O212): one for each person met, headed by their node; and, of the foes fought (S14.3.f; O216), one of the
// great foes, from the first one faced, and one of the other foes felled, from the first felled.
struct GraphPlan {
  struct Piece {
    std::string key;
    std::size_t begin = 0, end = 0;  // drawn[begin, end)
  };
  std::uint16_t journey = 1;
  std::map<std::string, const MemberFacts*> met;
  json people = json::array();
  json chains = json::array();            // in the order of their first step
  std::vector<const MomentFacts*> drawn;  // oldest first
  std::size_t first = 0;                  // the first moment drawn: the fights beside are tied to foes from here
  std::vector<Piece> parts;               // oldest first
  std::size_t own = 0;                    // the topic's own moments: drawn[own, end)
  std::map<std::string, const MomentFacts*> firsts;  // a person met at their base stage: its line (WHY§1123)
  std::vector<const FoeFacts*> foes;  // by first facing: every great foe faced, and any other once felled
};

// The Journey's step family's keys (WHY§1126): a person's card, "<journey>.p.<persona>", a step, named by its
// first moment, "<journey>.e.<id>", a quest step, named by the meeting it was seen at, "<journey>.q.<id>"
// (S14.3.d), apart from the talk that meeting may also begin, and a foe's step, "<journey>.f.<key>" (S14.3.f).
std::string person_step(std::uint16_t journey, const std::string& persona) {
  return std::to_string(journey) + ".p." + persona;
}
std::string moment_step(std::uint16_t journey, const MomentFacts& m) {
  return std::to_string(journey) + (m.kind == MomentFacts::Kind::Stage ? ".q." : ".e.") + std::to_string(m.id);
}
std::string node_id(const MomentFacts& m) {
  return (m.kind == MomentFacts::Kind::Stage ? "q/" : "e/") + std::to_string(m.id);
}
// Whether a key names a member of the step family a view can ask for: "journey.step/<key>" within a topic's 64 bytes.
// A persona's id may be 62 long, so a person's card key may not fit; that person then opens no details.
bool step_fits(const std::string& key) { return kJourneyStepFamily.size() + 1 + key.size() <= 64; }

std::string chain_of(const MomentFacts& m) { return "c/" + m.persona; }

// A foe's step (S14.3.f; O216): a great foe's stands at its first facing, any other's at its fall.
std::uint64_t foe_pt(const FoeFacts& f) { return f.great ? f.first_pt : f.felled_pt.value_or(f.first_pt); }
std::string foe_step(std::uint16_t journey, const FoeFacts& f) { return std::to_string(journey) + ".f." + f.key; }

std::optional<GraphPlan> plan_of(const JourneyFacts& j) {
  GraphPlan g;
  g.journey = j.journey;
  std::vector<std::pair<std::uint64_t, json>> chains;  // by the play time of their first step
  for (const MemberFacts& m : j.members) {
    if (m.met == 0 || !graph_word(m.persona)) continue;  // only people met on this journey (SP4, SP5)
    g.met.emplace(m.persona, &m);
    const std::string name = cut(m.name.empty() ? "Someone you know" : m.name, 64);
    const std::uint64_t t = m.first_met_pt.value_or(0) / 1000;
    json person{{"id", "p/" + m.persona}, {"kind", "person"}, {"label", name}, {"t", t},
                {"chain", "c/" + m.persona}, {"tip", "Met " + times(m.met)}};
    json chain{{"id", "c/" + m.persona}, {"kind", "person"}, {"title", name}};
    if (const std::string card = person_step(j.journey, m.persona); step_fits(card)) {
      person["detail"] = card;
      chain["detail"] = card;
    }
    g.people.push_back(std::move(person));
    chains.emplace_back(t, std::move(chain));
  }
  for (const FoeFacts& f : j.foes) {
    if ((f.great || f.felled_id) && graph_word(f.key)) g.foes.push_back(&f);
  }
  if (g.met.empty() && g.foes.empty()) return std::nullopt;  // nobody met and no foe drawn: nothing (absence is silent)
  for (const MomentFacts& m : j.moments) {
    if (m.kind == MomentFacts::Kind::Native || m.kind == MomentFacts::Kind::Seen ||
        m.kind == MomentFacts::Kind::Changed) {
      continue;  // a meeting, a sighting or a stage change alone, never a step (add_quest_steps)
    }
    if (m.kind == MomentFacts::Kind::Stage && m.base) {   // the first meeting's line: on the person's card
      if (g.met.count(m.persona) != 0) g.firsts.emplace(m.persona, &m);
      continue;
    }
    if (g.met.count(m.persona) != 0) g.drawn.push_back(&m);
  }
  // GraceUI's 4,096 nodes across every body, the newest moments kept (a run of talks folded into one step leaves fewer);
  // links stay well under their 16,384, at most one a moment.
  if (const std::size_t fixed = g.people.size() + g.foes.size(); g.drawn.size() + fixed > kGraphNodes) {
    g.first = std::min(g.drawn.size(), g.drawn.size() + fixed - kGraphNodes);
  }
  g.own = g.drawn.size();
  const std::uint64_t newest = g.drawn.empty() ? 0 : g.drawn.back()->pt / kGraphStretchMs;
  for (std::size_t i = g.first; i < g.drawn.size();) {
    const std::uint64_t stretch = g.drawn[i]->pt / kGraphStretchMs;
    std::size_t end = i;
    while (end < g.drawn.size() && g.drawn[end]->pt / kGraphStretchMs == stretch) ++end;
    std::size_t run = 0;
    for (std::size_t b = i; b < end; b += kGraphPartMoments, ++run) {
      const std::size_t e = std::min(end, b + kGraphPartMoments);
      if (stretch == newest && e - b < kGraphPartMoments) {
        g.own = b;  // the newest stretch's last run, still growing
      } else {
        g.parts.push_back(GraphPlan::Piece{std::to_string(j.journey) + "." + std::to_string(stretch) + "." +
                                               std::to_string(run),
                                           b, e});
      }
    }
    i = end;
  }
  // GraceUI's 64 parts at most: the oldest left out.
  if (g.parts.size() > kGraphParts) {
    const std::size_t drop = g.parts.size() - kGraphParts;
    g.first = g.parts[drop].begin;
    g.parts.erase(g.parts.begin(), g.parts.begin() + static_cast<std::ptrdiff_t>(drop));
  }
  // The foes' two chains, each from its first step.
  for (const bool great : {true, false}) {
    std::optional<std::uint64_t> at;
    for (const FoeFacts* f : g.foes) {
      if (f->great == great && (!at || foe_pt(*f) < *at)) at = foe_pt(*f);
    }
    if (!at) continue;
    chains.emplace_back(*at / 1000, great ? json{{"id", "c/foes"}, {"kind", "boss"}, {"title", "Great foes"}}
                                          : json{{"id", "c/others"}, {"kind", "boss"}, {"title", "Other foes felled"}});
  }
  std::stable_sort(chains.begin(), chains.end(),
                   [](const auto& a, const auto& b) { return a.first < b.first; });
  for (auto& c : chains) g.chains.push_back(std::move(c.second));
  return g;
}

// A piece's steps (O212), drawn[begin, end) as lists of indexes into `drawn`, in the order of their first moment: a
// person's moments in their chain, each foe felled in the foes' chain, and a run of talks with one person, with no other
// step of theirs between, as one step, within the piece alone so that a closed part never changes. A quest step is a
// step of its own, so the talks at its stage start a new run after it (S14.3.d).
std::vector<std::vector<std::size_t>> steps_in(const GraphPlan& g, std::size_t begin, std::size_t end) {
  std::vector<std::vector<std::size_t>> steps;
  std::map<std::string, std::size_t> open;  // a person's open run of talks: its step
  for (std::size_t i = begin; i < end; ++i) {
    const MomentFacts& m = *g.drawn[i];
    if (m.kind == MomentFacts::Kind::Talk) {
      if (const auto run = open.find(m.persona); run != open.end()) {
        steps[run->second].push_back(i);
        continue;
      }
      open.emplace(m.persona, steps.size());
    } else {
      open.erase(m.persona);  // another step of theirs ends the run
    }
    steps.push_back({i});
  }
  return steps;
}

std::string name_in(const GraphPlan& g, const MomentFacts& m) {
  const MemberFacts* who = g.met.at(m.persona);
  return who->name.empty() ? "Someone you know" : who->name;
}

// A step's node: named by its first moment, its chain's, its label and tip, its details' key in the step family, and
// the picture of its first moment that has one (GraceUI D370, protocol 1.31; S14.3.e), keyed as it was captured.
json step_node(const GraphPlan& g, const std::vector<std::size_t>& step) {
  const MomentFacts& m = *g.drawn[step.front()];
  const std::string name = name_in(g, m);
  json n = {{"id", node_id(m)}, {"t", m.pt / 1000}, {"chain", chain_of(m)}, {"detail", moment_step(g.journey, m)}};
  for (const std::size_t i : step) {
    if (!g.drawn[i]->pictured) continue;
    n["image"] = Pictures::key(g.journey, static_cast<proto::EventId>(g.drawn[i]->id));
    break;
  }
  switch (m.kind) {
    case MomentFacts::Kind::Talk:
      n["kind"] = "talk";
      if (step.size() > 1) {
        n["label"] = cut("Talks with " + name, 64);
        n["tip"] = std::to_string(step.size()) + " talks";
      } else {
        n["label"] = cut("A talk with " + name, 64);
        if (m.lines > 0) n["tip"] = m.lines == 1 ? std::string("1 line") : std::to_string(m.lines) + " lines";
      }
      break;
    case MomentFacts::Kind::Beside:
      n["kind"] = "beside";
      n["label"] = cut("Fought beside " + name, 64);
      break;
    case MomentFacts::Kind::Fell:
      n["kind"] = "death";
      n["label"] = cut(name + " fell", 64);
      if (m.by_player) n["tip"] = "By your hand";
      break;
    case MomentFacts::Kind::Stage:
      n["kind"] = "quest";
      n["label"] = cut(m.title, 64);  // Lore's title for the player (O213), the content's 5 words
      break;
    case MomentFacts::Kind::Native:  // never drawn (plan_of)
    case MomentFacts::Kind::Seen:
    case MomentFacts::Kind::Changed:
      break;
  }
  return n;
}

// Moments drawn[begin, end) as their steps' nodes. The order in a chain is the steps' by play time, so no link is sent
// for it.
void moments_into(const GraphPlan& g, std::size_t begin, std::size_t end, json& nodes) {
  for (const std::vector<std::size_t>& step : steps_in(g, begin, end)) nodes.push_back(step_node(g, step));
}

// A foe's tip: before its fall, how often it was faced; at its fall, how often before (O216's count, no model text).
std::string foe_tip(const FoeFacts& f) {
  if (!f.felled_id) return "Faced " + times(f.faced_times);
  return f.tries == 0 ? std::string("Felled at the first try") : "Faced " + times(f.tries) + " before it fell";
}

// A foe in words: a great foe by Lore's title, any other by the name its bar showed (S14.3.a), in the engine's plain
// words while the game's names are not read.
std::string foe_label(const FoeFacts& f) {
  if (f.great) return cut(f.title, 64);
  return f.name.empty() ? std::string("A foe felled") : cut(f.name, 64);
}

// A foe's node (S14.3.f; O216): a great foe on the great foes' chain, a foe still standing until its fall; any other
// foe felled on the others' chain. The picture is the one taken at its fall (S14.3.e).
json foe_node(const GraphPlan& g, const FoeFacts& f) {
  json n = {{"id", "f/" + f.key},
            {"t", foe_pt(f) / 1000},
            {"chain", f.great ? "c/foes" : "c/others"},
            {"kind", f.great && !f.felled_id ? "foe" : "boss"},
            {"label", foe_label(f)},
            {"tip", foe_tip(f)}};
  if (const std::string key = foe_step(g.journey, f); step_fits(key)) n["detail"] = key;
  if (f.pictured && f.felled_id) n["image"] = Pictures::key(g.journey, static_cast<proto::EventId>(*f.felled_id));
  return n;
}

// The links between chains (O212's telling link): a fight beside someone to the foe fought in it, by the foe's bar:
// the foe drawn whose bars hold it, the latest faced by then. In the topic's own body alone, which holds every foe.
json links_of(const GraphPlan& g) {
  json links = json::array();
  for (std::size_t i = g.first; i < g.drawn.size(); ++i) {
    const MomentFacts& m = *g.drawn[i];
    if (m.kind != MomentFacts::Kind::Beside || m.foe == 0) continue;
    const FoeFacts* to = nullptr;
    for (const FoeFacts* f : g.foes) {
      if (std::find(f->bars.begin(), f->bars.end(), m.foe) == f->bars.end()) continue;
      if (to == nullptr || f->first_pt <= m.pt) to = f;
    }
    if (to != nullptr) links.push_back(json{{"from", node_id(m)}, {"to", "f/" + to->key}, {"kind", "with"}});
  }
  return links;
}

// The step whose first moment is `id`, a quest step's or another's, in whichever piece holds it; none for a moment that
// names no step.
std::optional<std::vector<std::size_t>> step_of(const GraphPlan& g, std::uint64_t id, bool quest) {
  std::vector<std::pair<std::size_t, std::size_t>> pieces;
  for (const GraphPlan::Piece& p : g.parts) pieces.emplace_back(p.begin, p.end);
  pieces.emplace_back(g.own, g.drawn.size());
  for (const auto& [begin, end] : pieces) {
    for (std::size_t i = begin; i < end; ++i) {
      if (g.drawn[i]->id != id || (g.drawn[i]->kind == MomentFacts::Kind::Stage) != quest) continue;
      for (std::vector<std::size_t>& step : steps_in(g, begin, end)) {
        const MomentFacts& first = *g.drawn[step.front()];
        if (first.id == id && (first.kind == MomentFacts::Kind::Stage) == quest) return std::move(step);
      }
      return std::nullopt;  // a talk folded into an earlier one
    }
  }
  return std::nullopt;
}

// A body within GraceUI's 256 KiB (D361 as amended), or nothing: a view keeps the graph it last drew whole (D364).
json within(json body) { return body.dump().size() <= kGraphBytes ? body : json::object(); }

json journey_graph(const JourneyFacts& j) {
  const std::optional<GraphPlan> g = plan_of(j);
  if (!g) return json::object();
  json nodes = g->people;
  moments_into(*g, g->own, g->drawn.size(), nodes);
  for (const FoeFacts* f : g->foes) nodes.push_back(foe_node(*g, *f));
  json body = {{"chains", g->chains}, {"nodes", std::move(nodes)}, {"links", links_of(*g)}};
  if (!g->parts.empty()) {
    json parts = json::array();
    for (const GraphPlan::Piece& p : g->parts) parts.push_back(p.key);
    body["parts"] = std::move(parts);
  }
  return within(std::move(body));
}

json journey_graph_part(const JourneyFacts& j, std::string_view key) {
  const std::optional<GraphPlan> g = plan_of(j);
  if (!g) return json::object();
  for (const GraphPlan::Piece& p : g->parts) {
    if (p.key != key) continue;
    json nodes = json::array();
    moments_into(*g, p.begin, p.end, nodes);
    return within(json{{"nodes", std::move(nodes)}, {"links", json::array()}});
  }
  return json::object();  // no such part: absence is silent
}


// PAGES §4.6.4's status words, by precedence (SP7): perceived now, then a seen death, then a last-seen point reached
// without them, then the last meeting.
std::string_view status_word(const MemberFacts& m) {
  if (m.here) return "Here now";
  if (m.fell) return "Fell";
  if (m.away) return "Away";
  return "Alive when last met";
}

std::string_view end_word(std::string_view r) {
  if (r.empty()) return "Still open";
  if (r == "walked_away") return "You walked away";
  if (r == "danger") return "Danger came";
  if (r == "travel") return "You travelled";
  if (r == "death") return "You fell";
  if (r == "idle") return "It went quiet";
  if (r == "crash") return "The game stopped";
  if (r == "trimmed") return "An earlier save was loaded";
  if (r == "retarget") return "You turned to someone else";
  if (r == "closed") return "You ended it";
  return "It ended";
}

json table(json columns, json rows) { return json{{"columns", std::move(columns)}, {"rows", std::move(rows)}}; }
json column(std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; }

// The people met on the journey who know of an event, the one it is about aside: at most kKnewNames by name, the rest by
// their number. Someone not met yet is neither named nor counted (SP5).
constexpr std::size_t kKnewNames = 3;
std::string knew_words(const PastEvent& e, const JourneyFacts& j) {
  std::vector<std::string> names;
  for (const MemberFacts& m : j.members) {
    if (m.met == 0 || m.persona == e.event.who.persona) continue;
    if (std::binary_search(e.knew.begin(), e.knew.end(), m.persona)) names.push_back(m.name);
  }
  std::string out;
  for (std::size_t i = 0; i < names.size() && i < kKnewNames; ++i) out += (i == 0 ? "" : ", ") + names[i];
  if (names.size() > kKnewNames) out += " and " + std::to_string(names.size() - kKnewNames) + " more";
  return out;
}

json past_body(const JourneyFacts& j) {
  json rows = json::array();
  json kind = column("sort", "Kind");
  for (const PastEvent& e : j.past) {
    auto [who, what] = seen_words(e.event, &j);
    if (who.empty()) continue;
    json r = {{"id", std::to_string(e.id)},      {"when", play_clock(e.event.t_play_ms)},
              {"who", std::move(who)},           {"what", std::move(what)},
              {"sort", seen_sort(e.event.kind)}};
    if (e.conf < kPastCertain) {  // a chip beside its kind, and nothing where it is certain
      r["sure"] = "Likely";
      kind["tag"] = "sure";
    }
    if (std::string knew = knew_words(e, j); !knew.empty()) r["knew"] = std::move(knew);
    rows.push_back(std::move(r));
  }
  return table(json::array({column("when", "Play time"), column("who", "Who"), column("what", "What"),
                            std::move(kind), column("knew", "Who else knows")}),
               std::move(rows));
}

// How sure someone is of a piece of the land's news, in our words.
const char* heard_words(proto::HeardAs as) noexcept {
  switch (as) {
    case proto::HeardAs::Fact: return "Knows it for certain";
    case proto::HeardAs::Belief: return "Believes it";
    case proto::HeardAs::Rumour: return "Has heard talk of it";
  }
  return "";
}

// Names in a row, the last joined by "and": at most kHeardNames of them, the rest by their number.
constexpr std::size_t kHeardNames = 8;
std::string names_words(const std::vector<std::string>& names) {
  if (names.size() > kHeardNames) {
    std::string out;
    for (std::size_t i = 0; i < kHeardNames; ++i) out += (i == 0 ? "" : ", ") + names[i];
    return out + " and " + std::to_string(names.size() - kHeardNames) + " more";
  }
  std::string out;
  for (std::size_t i = 0; i < names.size(); ++i) out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
  return out;
}

// History › World: each change that holds, by its title and its line; and for each that somebody met has heard of, who
// they are, by how sure they are of it.
json world_body(const MemoryFacts* f) {
  json changes = json::array();
  json heard = json::array();
  const JourneyFacts* j = f != nullptr ? f->journey(f->current) : nullptr;
  if (f != nullptr) {
    for (const proto::WorldChange& c : f->world.changes) changes.push_back(json{{"label", c.title}, {"value", c.line}});
  }
  if (j != nullptr) {
    struct Told {
      std::string title;
      std::array<std::vector<std::string>, 3> names;  // by HeardAs
    };
    std::vector<Told> told;  // in the order the news comes, the weightiest first
    for (const proto::WorldHeard& h : f->world.heard) {
      const auto m = std::find_if(j->members.begin(), j->members.end(),
                                  [&](const MemberFacts& x) { return x.persona == h.person; });
      if (m == j->members.end() || m->met == 0 || m->fell) continue;  // SP4, SP5: the people met, and still about
      auto at = std::find_if(told.begin(), told.end(), [&](const Told& t) { return t.title == h.title; });
      if (at == told.end()) at = told.insert(told.end(), Told{h.title, {}});
      at->names[static_cast<std::size_t>(h.as)].push_back(m->name);
    }
    struct Sure {
      proto::HeardAs as;
      std::string_view words;
    };
    constexpr std::array<Sure, 3> kSure = {{{proto::HeardAs::Fact, "Known for certain to "},
                                            {proto::HeardAs::Belief, "Believed by "},
                                            {proto::HeardAs::Rumour, "Heard as talk by "}}};
    for (const Told& t : told) {
      std::string words;
      for (const Sure& s : kSure) {
        const std::vector<std::string>& names = t.names[static_cast<std::size_t>(s.as)];
        if (!names.empty()) words += (words.empty() ? "" : " ") + std::string(s.words) + names_words(names) + ".";
      }
      heard.push_back(json{{"label", t.title}, {"value", std::move(words)}});
    }
  }
  return json{{"changes", json{{"items", std::move(changes)}}}, {"heard", json{{"items", std::move(heard)}}}};
}

// Whom a memory is about: another NPC by name only where the Tarnished has met or seen them on the journey (SP4).
std::string about_word(const KeepsakeFacts& k, const JourneyFacts& j) {
  if (k.about_persona.empty()) return k.about;
  const bool seen = std::any_of(j.members.begin(), j.members.end(), [&](const MemberFacts& m) {
    return m.persona == k.about_persona && (m.met > 0 || m.seen > 0);
  });
  return seen ? k.about : std::string("Someone else");
}

// ---- One memory by itself (O282) ----

std::string lower(std::string s) {  // one of our own words, within a sentence
  if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] - 'A' + 'a');
  return s;
}

// As a row shows it: the beginning, up to a word's end. The whole stands behind it.
constexpr std::size_t kRowText = 200;
std::string row_text(const std::string& s) {
  if (s.size() <= kRowText) return s;
  const std::size_t cut = s.rfind(' ', kRowText);
  std::size_t to = cut == std::string::npos || cut < kRowText / 2 ? kRowText : cut;
  while (to > 0 && (static_cast<unsigned char>(s[to]) & 0xC0u) == 0x80u) --to;  // never within a letter
  return s.substr(0, to) + "\xE2\x80\xA6";
}

// Whom an entry of the lived layer is about, by name only once seen on the journey (SP4).
std::string whom(const LivedFacts& l, const JourneyFacts& j) {
  if (l.about_persona.empty()) return {};
  const bool seen = std::any_of(j.members.begin(), j.members.end(), [&](const MemberFacts& m) {
    return m.persona == l.about_persona && (m.met > 0 || m.seen > 0);
  });
  return seen ? l.about : std::string("someone else");
}

struct Memory {
  std::string item;
  std::string title;  // what it is about, in a few words
  std::string text;
  std::optional<std::uint64_t> pt;
  const KeepsakeFacts* keepsake = nullptr;
  bool talk = false;
};

// A memory's title: what it is about, by the first of the phrases it is found again by. Whom it is about in nearly every
// memory (the Tarnished, and the character's own name) says nothing of this one. Without any, whom it is about.
constexpr std::size_t kTitleMost = 48, kTitlePhrases = 3;
std::string title_of(const KeepsakeFacts& k, const MemberFacts& m, const JourneyFacts& j) {
  const auto plain = [](std::string s) {
    for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    return s.rfind("the ", 0) == 0 ? s.substr(4) : s;
  };
  std::string out;
  std::size_t phrases = 0;
  for (const std::string& s : k.subjects) {
    const std::string p = plain(s);
    if (p.empty() || p == "tarnished" || p == "player" || p == plain(m.name)) continue;
    if (!out.empty() && out.size() + 2 + s.size() > kTitleMost) continue;
    out += (out.empty() ? "" : ", ") + s;
    if (++phrases == kTitlePhrases) break;
  }
  if (out.empty()) out = about_word(k, j);
  if (out.empty()) out = "A memory";
  if (out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
  return out;
}

// Everything they remember that a prompt may show of itself, each once, in the order it is read in.
std::vector<Memory> memories_of(const MemberFacts& m, const JourneyFacts& j) {
  std::vector<Memory> out;
  if (!m.summary.empty()) {
    out.push_back(Memory{std::string(proto::db::kSummaryItem), "The story so far", m.summary, m.written_pt});
  }
  for (const KeepsakeFacts& k : m.keepsakes) out.push_back(Memory{k.item, title_of(k, m, j), k.text, k.pt, &k});
  if (!m.told_name.empty()) {
    out.push_back(Memory{std::string(proto::db::kNameItem),
                         m.told_name_heard ? "The name they overheard" : "The name you told them", m.told_name, {}});
  }
  if (!m.feeling.empty()) {
    out.push_back(Memory{std::string(proto::db::kFeelingItem), "What your last talk left", m.feeling, m.written_pt});
  }
  for (const LivedFacts& l : m.lived) {
    std::string title;
    switch (l.kind) {
      case LivedFacts::Kind::Sees: {
        const std::string who = whom(l, j);
        title = who.empty() ? std::string("How they see you") : "How they see " + who;
        break;
      }
      case LivedFacts::Kind::Wants: title = "What they want now"; break;
      case LivedFacts::Kind::Learned: title = "What they learned"; break;
      case LivedFacts::Kind::Self: title = "How they see themselves"; break;
      case LivedFacts::Kind::Manner: title = "How they speak with you"; break;
    }
    out.push_back(Memory{l.item, std::move(title), l.text, l.pt});
  }
  if (m.talk) {
    // By your first line of it, for that is what you know it by.
    std::string words = m.talk->said.empty() ? std::string("All that was said, word for word.")
                                             : "You said: \"" + m.talk->said + "\"";
    const std::uint32_t more = m.talk->lines > 1 && !m.talk->said.empty() ? m.talk->lines - 1 : 0;
    if (more != 0) words += more == 1 ? " And one more line." : " And " + std::to_string(more) + " more lines.";
    Memory t{std::string(proto::db::kTalkItem), "Your last talk", std::move(words), m.talk->pt};
    t.talk = true;
    out.push_back(std::move(t));
  }
  for (const KeepsakeFacts& k : m.others) out.push_back(Memory{k.item, title_of(k, m, j), k.text, k.pt, &k});
  return out;
}

std::string grouped(std::size_t n) {  // 1204 as "1,204"
  std::string digits = std::to_string(n);
  for (std::size_t at = digits.size(); at > 3; at -= 3) digits.insert(at - 3, ",");
  return digits;
}

// How many that are, those beside the short list counted also while no view has them read.
std::size_t count_of(const MemberFacts& m, const JourneyFacts& j) {
  const std::size_t read = m.keepsakes.size() + m.others.size();
  return memories_of(m, j).size() + (m.kept > read ? m.kept - read : 0);
}

const MemberFacts* member(const MemoryFacts* f, std::string_view key) {
  if (f == nullptr) return nullptr;
  const auto k = MemoryPages::member_key(key);
  if (!k) return nullptr;
  const JourneyFacts* j = f->journey(k->first);
  if (j == nullptr) return nullptr;
  for (const MemberFacts& m : j->members) {
    if (m.persona == k->second) return &m;
  }
  return nullptr;
}

json paragraph(std::string text) { return json{{"paragraph", json::array({json{{"text", std::move(text)}}})}}; }

// A row opened: the memory whole, and what is known of it; the last talk's lines as they were shown.
json memory_document(const MemoryFacts& f, const JourneyFacts& j, const MemberFacts& m, const Memory& it) {
  json blocks = json::array();
  json known = json::array();
  const auto know = [&known](std::string words) {
    known.push_back(json::array({json{{"text", std::move(words)}}}));
  };
  if (it.talk) {
    const auto lines = f.transcripts.find(m.talk->conv);
    if (lines != f.transcripts.end()) {
      for (const LineFacts& l : lines->second) blocks.push_back(paragraph((l.tarnished ? "You" : l.speaker) + ": " + l.text));
    }
    blocks.push_back(json{{"note", json::array({json{{"text",
        "They have this word for word for a while, and what is worth keeping of it becomes a memory of its own. Deleted, "
        "it leaves none. History, Conversations keeps your own record of it."}}})}});
  } else {
    blocks.push_back(paragraph(it.text));
  }
  if (it.pt) know("After " + play_clock(*it.pt) + " of play.");
  if (const KeepsakeFacts* k = it.keepsake; k != nullptr) {
    know("How much it matters to them: " +
         (k->kept ? "most of all, the one they hold on to before any other" : lower(stays_word(k->stays))) + ".");
    know("How they know it: " + lower(learned_word(k->how)) + ".");
    if (std::string about = about_word(*k, j); !about.empty()) know("About: " + std::move(about) + ".");
    if (!k->emotion.empty()) know("How it left them: " + k->emotion + ".");
    if (!k->tags.empty()) {
      std::string all;
      for (const std::string& t : k->tags) all += (all.empty() ? "" : ", ") + t;
      know("What it is of: " + all + ".");
    }
    if (!k->subjects.empty()) {
      std::string all;
      for (const std::string& t : k->subjects) all += (all.empty() ? "" : ", ") + t;
      know("What brings it back: " + all + ".");
    }
    for (const std::uint64_t conv : k->convs) {
      for (const ConversationFacts& c : j.conversations) {
        if (c.id == conv) know("From your talk after " + play_clock(c.started_pt) + " of play.");
      }
    }
  }
  if (!known.empty()) blocks.push_back(json{{"list", std::move(known)}, {"ordered", false}});
  if (it.item == proto::db::kSummaryItem) {
    blocks.push_back(json{{"note", json::array({json{{"text",
        "They tell it to themselves from all of the others, and write it anew after each talk. It may still speak of a "
        "memory you deleted: edit it, or delete it too."}}})}});
  }
  return json{{"title", it.title}, {"blocks", std::move(blocks)}};
}

// The meetings: "once, after 50 min of play", "4 times, first after 10 min of play and last after 2 h 30". One time to
// say where there was one meeting, or all of them came within the same minute; the first minute in words, not "0 min".
std::string met_words(const MemberFacts& m) {
  const auto after = [](std::uint64_t ms) { return ms < 60000 ? std::string("less than a minute") : play_clock(ms); };
  const std::string first = m.first_met_pt ? after(*m.first_met_pt) : std::string();
  const std::string last = m.last_met_pt ? after(*m.last_met_pt) : std::string();
  std::string out = times(m.met);
  if (!first.empty() && !last.empty() && m.met > 1 && first != last) {
    out += ", first after " + first + " of play and last after " + last;
  } else if (!first.empty() || !last.empty()) {
    out += (first.empty() ? ", last after " : ", after ") + (first.empty() ? last : first) + " of play";
  }
  return out;
}

json status_items(const MemberFacts& m) {
  json items = json::array();
  const auto item = [&](std::string_view label, std::string value) {
    if (!value.empty()) items.push_back(json{{"label", label}, {"value", std::move(value)}});
  };
  item("Status", std::string(status_word(m)));
  if (m.met != 0) {
    std::string met = met_words(m);
    if (met.starts_with("once") || met.starts_with("twice")) met[0] = static_cast<char>(met[0] - 'a' + 'A');
    item("Met", std::move(met));
  }
  if (m.journal) item("How they feel", std::string(disposition_word(m.disposition)));
  // MEM §2.2's rendered facts alone (SP1), "fought beside you" without the boss (SP4).
  if (m.seen != 0) item("Seen you pass by", times(m.seen));
  if (m.fought_beside != 0) item("Fought beside you", times(m.fought_beside));
  if (m.saw_fall != 0) item("Saw you fall", times(m.saw_fall));
  if (m.struck != 0) item("Times you struck them", std::to_string(m.struck));
  return items;
}

// How somebody is, as their page on Named NPCs says it: the same facts in a passage of their own.
std::string status_sentence(const MemberFacts& m) {
  std::string out = std::string(status_word(m)) + ".";
  if (m.met != 0) out += " Met " + met_words(m) + ".";
  if (m.journal) out += " " + std::string(disposition_line(m.disposition));
  std::vector<std::string> done;
  if (m.seen != 0) done.push_back("seen you pass by " + times(m.seen));
  if (m.fought_beside != 0) done.push_back("fought beside you " + times(m.fought_beside));
  if (m.saw_fall != 0) done.push_back("seen you fall " + times(m.saw_fall));
  if (!done.empty()) out += " They have " + names_words(done) + ".";
  if (m.struck != 0) out += " You struck them " + times(m.struck) + ".";
  return out;
}

// The step family's member, "<journey>.p.<persona>", "<journey>.e.<id>", "<journey>.q.<id>" or "<journey>.f.<key>",
// split: the journey, the kind ('p', 'e', 'q' or 'f') and the rest; none for anything else.
struct StepKey {
  std::uint16_t journey = 0;
  char kind = 0;
  std::string rest;
};
std::optional<StepKey> step_key(std::string_view key) {
  const std::size_t dot = key.find('.');
  if (dot == std::string_view::npos || key.size() < dot + 4 || key[dot + 2] != '.') return std::nullopt;
  const auto j = digits(key.substr(0, dot));
  if (!j || *j == 0 || *j > 0xFFFF) return std::nullopt;
  StepKey k{static_cast<std::uint16_t>(*j), key[dot + 1], std::string(key.substr(dot + 3))};
  if ((k.kind == 'p' || k.kind == 'f') && graph_word(k.rest)) return k;
  if ((k.kind == 'e' || k.kind == 'q') && digits(k.rest)) return k;
  return std::nullopt;
}

// A step's talks, oldest first, and the newest kStepTalks of them whose transcripts the body shows.
std::vector<const MomentFacts*> talks_of(const GraphPlan& g, const std::vector<std::size_t>& step) {
  std::vector<const MomentFacts*> out;
  for (const std::size_t i : step) {
    if (g.drawn[i]->kind == MomentFacts::Kind::Talk) out.push_back(g.drawn[i]);
  }
  return out;
}

// A step's details (WHY§1126): its card; for talks, the talks, the newest transcripts read, and the memories the NPC
// kept from any of them. What a step does not have is left out (absence is silent).
json journey_step(const JourneyFacts& j, const MemoryFacts& f, const StepKey& k) {
  const std::optional<GraphPlan> g = plan_of(j);
  if (!g) return json::object();
  if (k.kind == 'p') {
    const auto it = g->met.find(k.rest);
    if (it == g->met.end()) return json::object();  // not met on this journey (SP4, SP5)
    json items = status_items(*it->second);
    // The base stage's line, the first meeting's, once they were met at that stage (WHY§1123; O213).
    if (const auto first = g->firsts.find(k.rest); first != g->firsts.end()) {
      items.push_back(json{{"label", "First meeting"}, {"value", first->second->line}});
    }
    return json{{"card", json{{"items", std::move(items)}}}};
  }
  if (k.kind == 'f') {
    // A foe's step (S14.3.f; O216): when it was first faced and felled, how often, and Lore's lines for a great foe.
    const auto it = std::find_if(g->foes.begin(), g->foes.end(), [&](const FoeFacts* e) { return e->key == k.rest; });
    if (it == g->foes.end()) return json::object();
    const FoeFacts& foe = **it;
    json items = json::array();
    const auto item = [&](std::string_view label, const std::string& value) {
      if (!value.empty()) items.push_back(json{{"label", label}, {"value", value}});
    };
    item("What", foe_label(foe));
    if (foe.great) item("First faced", "After " + play_clock(foe.first_pt) + " of play");
    if (foe.great) item("What happened", foe.faced);
    if (foe.felled_pt) item("Felled", "After " + play_clock(*foe.felled_pt) + " of play");
    item("Of note", foe_tip(foe));
    if (foe.felled_id) item("At its fall", foe.felled);
    return json{{"card", json{{"items", std::move(items)}}}};
  }
  const std::optional<std::vector<std::size_t>> step = step_of(*g, *digits(k.rest), k.kind == 'q');
  if (!step) return json::object();
  const MomentFacts& first = *g->drawn[step->front()];
  const MomentFacts& last = *g->drawn[step->back()];
  const json node = step_node(*g, *step);
  json items = json::array({json{{"label", "What"}, {"value", node["label"]}}});
  items.push_back(json{{"label", "When"},
                       {"value", step->size() > 1 ? "From " + play_clock(first.pt) + " to " + play_clock(last.pt) +
                                                        " of play"
                                                  : "After " + play_clock(first.pt) + " of play"}});
  if (node.contains("tip")) items.push_back(json{{"label", "Of note"}, {"value", node["tip"]}});
  // A quest step's line for the player (O213), as seen, and a fell step's for a death at a stage that ends the road
  // (K72); the NPC's quoted subtitles wait for their ids.
  if ((first.kind == MomentFacts::Kind::Stage || first.kind == MomentFacts::Kind::Fell) && !first.line.empty()) {
    items.push_back(json{{"label", "What happened"}, {"value", first.line}});
  }
  json body = {{"card", json{{"items", std::move(items)}}}};
  const std::vector<const MomentFacts*> talks = talks_of(*g, *step);
  if (talks.empty()) return body;
  json rows = json::array();
  std::vector<std::uint64_t> convs;
  for (const MomentFacts* t : talks) {
    rows.push_back(json{{"id", std::to_string(t->id)}, {"when", play_clock(t->pt)},
                        {"lines", t->lines == 0 ? std::string() : std::to_string(t->lines)}});
    if (t->conv != 0) convs.push_back(t->conv);
  }
  body["talks"] = table(json::array({column("when", "Ended"), column("lines", "Lines")}), std::move(rows));
  json lines = json::array();
  for (std::size_t n = talks.size() > kStepTalks ? talks.size() - kStepTalks : 0; n < talks.size(); ++n) {
    const auto it = talks[n]->conv == 0 ? f.transcripts.end() : f.transcripts.find(talks[n]->conv);
    if (it == f.transcripts.end()) continue;  // not read yet: absence is silent
    std::size_t i = 0;
    for (const LineFacts& l : it->second) {
      lines.push_back(json{{"id", std::to_string(talks[n]->conv) + "." + std::to_string(++i)},
                           {"who", l.tarnished ? "You" : l.speaker}, {"line", l.text}, {"when", play_clock(l.pt)}});
    }
  }
  if (!lines.empty()) {
    body["transcript"] =
        table(json::array({column("who", "Who"), column("line", "Line"), column("when", "When")}), std::move(lines));
  }
  json kept = json::array();
  std::size_t i = 0;
  for (const KeepsakeFacts& ks : g->met.at(first.persona)->keepsakes) {
    const bool from = std::any_of(ks.convs.begin(), ks.convs.end(), [&](std::uint64_t c) {
      return std::find(convs.begin(), convs.end(), c) != convs.end();
    });
    if (!from) continue;
    kept.push_back(json{{"id", std::to_string(++i)}, {"when", play_clock(ks.pt)}, {"keepsake", ks.text},
                        {"basis", learned_word(ks.how)}, {"about", about_word(ks, j)}});
  }
  if (!kept.empty()) {
    body["memories"] = table(json::array({column("when", "When"), column("keepsake", "Keepsake"),
                                          column("basis", "Basis"), column("about", "About")}),
                             std::move(kept));
  }
  return body;
}

}  // namespace

void add_quest_steps(std::vector<MomentFacts>& moments, const StageLines& lines) {
  using Key = std::pair<std::string, std::string>;  // (persona, stage)
  std::map<Key, std::optional<StageLine>> known;    // each stage's lines, looked up once
  const auto line_of = [&](const std::string& persona, const std::string& stage) -> const std::optional<StageLine>& {
    const auto [it, fresh] = known.try_emplace(Key{persona, stage});
    if (fresh && lines) it->second = lines(persona, stage);
    return it->second;
  };
  std::vector<MomentFacts> out;
  out.reserve(moments.size());
  std::set<Key> stood;                             // (persona, stage) whose step stands already
  std::map<std::string, const MomentFacts*> moved;  // each person's latest stage change, for the fell window
  for (MomentFacts& m : moments) {
    const bool own = !m.persona.empty() && !m.stage.empty();
    std::optional<StageLine::On> at;  // what this moment can stand a step at
    if ((m.kind == MomentFacts::Kind::Talk || m.kind == MomentFacts::Kind::Native) && m.meeting) {
      at = StageLine::On::Meeting;
    } else if (m.kind == MomentFacts::Kind::Seen) {
      at = StageLine::On::Seen;
    } else if (m.kind == MomentFacts::Kind::Changed) {
      at = StageLine::On::Event;
    }
    if (own && at && stood.count(Key{m.persona, m.stage}) == 0) {
      const std::optional<StageLine>& l = line_of(m.persona, m.stage);
      // A base stage stands at its first meeting, or, where it refuses talk, at the first sighting (the loader refuses
      // any other journey_on there).
      const StageLine::On on = l ? l->on : StageLine::On::Meeting;
      // A sighting's stage stands at a meeting too, if one comes first: the Tarnished saw them there.
      const bool stands = on == *at || (on == StageLine::On::Seen && *at == StageLine::On::Meeting);
      if (l && !l->title.empty() && !l->line.empty() && stands) {
        stood.emplace(m.persona, m.stage);
        MomentFacts q;
        q.kind = MomentFacts::Kind::Stage;
        q.id = m.id;
        q.pt = m.pt;
        q.persona = m.persona;
        q.stage = m.stage;
        q.title = l->title;
        q.line = l->line;
        q.base = l->base;
        // The picture taken at the moment it stands at is the quest step's (O213), not shown twice; a base stage's
        // line is no step, so its meeting keeps its own.
        if (!q.base) q.pictured = std::exchange(m.pictured, false);
        out.push_back(std::move(q));
      }
    }
    if (m.kind == MomentFacts::Kind::Fell && own) {
      const std::optional<StageLine>& l = line_of(m.persona, m.stage);
      if (l && !l->fell.empty()) {
        m.line = l->fell;
      } else if (const auto mv = moved.find(m.persona); mv != moved.end() && mv->second->stage == m.stage &&
                                                         !mv->second->from.empty() &&
                                                         m.pt <= mv->second->pt + kFellWindowMs) {
        const std::optional<StageLine>& before = line_of(m.persona, mv->second->from);
        if (before && !before->fell.empty()) m.line = before->fell;
      }
    }
    if (m.kind == MomentFacts::Kind::Changed && !m.persona.empty()) moved[m.persona] = &m;
    if (m.kind != MomentFacts::Kind::Native && m.kind != MomentFacts::Kind::Seen &&
        m.kind != MomentFacts::Kind::Changed) {
      out.push_back(std::move(m));
    }
  }
  moments = std::move(out);
}

std::vector<std::string> MemoryFacts::heard_of() const {
  std::vector<std::string> out;
  const JourneyFacts* j = loaded ? journey(current) : nullptr;
  if (j == nullptr) return out;
  for (const MemberFacts& m : j->members) {
    if (m.met > 0 && !m.fell) out.push_back(m.persona);
  }
  return out;
}

bool MemoryFacts::holds(std::uint64_t conversation) const noexcept {
  return std::any_of(journeys.begin(), journeys.end(), [&](const JourneyFacts& jf) {
    return std::any_of(jf.conversations.begin(), jf.conversations.end(),
                       [&](const ConversationFacts& c) { return c.id == conversation; });
  });
}

const JourneyFacts* MemoryFacts::journey(std::uint16_t j) const noexcept {
  for (const JourneyFacts& f : journeys) {
    if (f.journey == j) return &f;
  }
  return nullptr;
}

std::string_view disposition_word(int d) noexcept {
  switch (d) {
    case -2: return "Hostile";
    case -1: return "Wary";
    case 1: return "Warm";
    case 2: return "Fond";
    default: return "Neutral";
  }
}

std::string_view disposition_line(int d) noexcept {
  switch (d) {
    case -2: return "Hostile to you.";
    case -1: return "Wary of you.";
    case 1: return "Warm towards you.";
    case 2: return "Fond of you.";
    default: return "Neither warm nor cold towards you.";
  }
}

std::string time_words(const LocalTime& t) {
  static constexpr std::string_view kMonths[] = {"January", "February", "March",     "April",   "May",      "June",
                                                 "July",    "August",   "September", "October", "November", "December"};
  const std::string_view month = t.month >= 1 && t.month <= 12 ? kMonths[t.month - 1] : std::string_view("January");
  const auto two = [](int v) { return (v < 10 ? "0" : "") + std::to_string(v); };
  return std::to_string(t.day) + " " + std::string(month) + " " + std::to_string(t.year) + ", " + two(t.hour) + ":" +
         two(t.minute);
}

std::string play_clock(std::uint64_t ms) {
  const std::uint64_t minutes = ms / 60000;
  if (minutes < 60) return std::to_string(minutes) + " min";
  const std::uint64_t m = minutes % 60;
  return std::to_string(minutes / 60) + " h " + (m < 10 ? "0" : "") + std::to_string(m);
}

std::optional<std::pair<std::uint16_t, std::string>> MemoryPages::member_key(std::string_view key) {
  const std::size_t dot = key.find('.');
  if (dot == std::string_view::npos || dot + 1 >= key.size()) return std::nullopt;
  const auto j = digits(key.substr(0, dot));
  if (!j || *j == 0 || *j > 0xFFFF) return std::nullopt;
  const std::string_view persona = key.substr(dot + 1);
  for (const char c : persona) {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return std::nullopt;
  }
  return std::pair<std::uint16_t, std::string>{static_cast<std::uint16_t>(*j), std::string(persona)};
}

std::optional<MomentFacts> moment_of(std::uint64_t id, std::uint64_t pt, std::string_view kind,
                                     std::string_view subject, std::string_view payload, bool seen,
                                     std::uint64_t conv) {
  MomentFacts m;
  m.id = id;
  m.pt = pt;
  const json p = json::parse(payload, nullptr, false);
  const bool obj = p.is_object();
  constexpr std::string_view kPersona = "persona:";
  const bool persona = subject.size() > kPersona.size() && subject.substr(0, kPersona.size()) == kPersona;
  if (persona) m.persona = std::string(subject.substr(kPersona.size()));
  const auto whole = [&](const char* k) -> std::int64_t {
    return obj && p.contains(k) && p[k].is_number_integer() ? p[k].get<std::int64_t>() : 0;
  };
  const auto word = [&](const char* k) {
    return obj && p.contains(k) && p[k].is_string() ? p[k].get<std::string>() : std::string();
  };
  if (kind == "ConversationEnded" && persona) {
    m.kind = MomentFacts::Kind::Talk;
    m.conv = conv;
    if (obj && p.contains("committed") && p["committed"].is_number_unsigned()) {
      m.lines = static_cast<std::uint32_t>(std::min<std::uint64_t>(p["committed"].get<std::uint64_t>(), 0xFFFFFFFFu));
    }
    // MEM's meeting: a line of the NPC's committed, the conversation's lines less the Tarnished's (en-core's facts).
    m.meeting = whole("committed") - whole("player_lines") >= 1;
    m.stage = word("stage");
    return m;
  }
  if (kind == "NativeTalkEnded" && persona) {  // always a meeting
    m.kind = MomentFacts::Kind::Native;
    m.meeting = true;
    m.stage = word("stage");
    return m;
  }
  if (kind == "FoughtBeside" && persona) {
    m.kind = MomentFacts::Kind::Beside;
    if (obj && p.contains("boss") && p["boss"].is_number_integer()) m.foe = p["boss"].get<std::int64_t>();
    return m;
  }
  if (kind == "PersonaDied" && persona && seen) {  // a death the Tarnished perceived alone (SP7)
    m.kind = MomentFacts::Kind::Fell;
    m.by_player = obj && p.contains("by_player") && p["by_player"].is_boolean() && p["by_player"].get<bool>();
    m.stage = word("stage");
    return m;
  }
  if (kind == "PersonaSeen" && persona) {  // a sighting: the Tarnished within 10 m of them for 2 s
    m.kind = MomentFacts::Kind::Seen;
    m.stage = word("stage");
    return m;
  }
  if (kind == "StageChanged" && persona) {
    m.kind = MomentFacts::Kind::Changed;
    m.stage = word("to");
    m.from = word("from");
    return m;
  }
  return std::nullopt;
}

std::optional<FightEvent> fight_of(std::uint64_t id, std::uint64_t pt, std::string_view kind, std::string_view payload,
                                   bool seen, std::string_view region) {
  const bool start = kind == "BossFightStarted";
  if (!start && kind != "BossFightEnded") return std::nullopt;
  FightEvent f{id, pt, start, false, seen, {}, std::string(region), false};
  const json p = json::parse(payload, nullptr, false);
  if (p.is_object()) {
    if (p.contains("bars") && p["bars"].is_array()) {
      for (const json& b : p["bars"]) {
        if (b.is_number_integer() && b.get<std::int64_t>() != 0) f.bars.push_back(b.get<std::int64_t>());
      }
    }
    f.won = !start && p.contains("outcome") && p["outcome"] == "Victory";
  }
  return f;
}

std::vector<FoeFacts> foes_of(std::span<const FightEvent> fights, const FoeEntries& entries) {
  std::vector<FoeFacts> out;
  constexpr std::size_t kNone = static_cast<std::size_t>(-1);
  const auto shares = [](const std::vector<std::int64_t>& a, const std::vector<std::int64_t>& b) {
    return std::any_of(a.begin(), a.end(), [&](std::int64_t x) { return std::find(b.begin(), b.end(), x) != b.end(); });
  };
  // The foe a fight's bars name: a great foe by its entry's key; any other by a bar shared with one not yet felled, or
  // a new one keyed by its first bar.
  const auto foe = [&](const FightEvent& e) -> std::size_t {
    const std::optional<FoeEntry> entry = entries ? entries(e.bars, e.region) : std::nullopt;
    if (entry) {
      for (std::size_t i = 0; i < out.size(); ++i) {
        if (out[i].great && out[i].key == entry->key) return i;
      }
    } else {
      for (std::size_t i = 0; i < out.size(); ++i) {
        if (!out[i].great && !out[i].felled_id && shares(out[i].bars, e.bars)) return i;
      }
    }
    FoeFacts f;
    f.great = entry.has_value();
    if (entry) {
      f.key = entry->key;
      f.title = entry->title;
      f.faced = entry->faced;
      f.felled = entry->felled;
    } else {
      const std::string base = "b" + std::to_string(e.bars.front());
      const auto n = std::count_if(out.begin(), out.end(), [&](const FoeFacts& o) {
        return o.key == base || o.key.rfind(base + "_", 0) == 0;
      });
      f.key = n == 0 ? base : base + "_" + std::to_string(n + 1);
    }
    f.region = e.region;
    f.first_id = e.id;
    f.first_pt = e.pt;
    out.push_back(std::move(f));
    return out.size() - 1;
  };
  const auto merge = [](FoeFacts& f, const std::vector<std::int64_t>& bars) {
    for (const std::int64_t b : bars) {
      if (std::find(f.bars.begin(), f.bars.end(), b) == f.bars.end()) f.bars.push_back(b);
    }
  };
  std::size_t open = kNone;
  for (const FightEvent& e : fights) {
    if (e.start) {
      open = kNone;
      if (!e.seen || e.bars.empty()) continue;  // a fight the Tarnished did not perceive, or no bar: none
      open = foe(e);
      FoeFacts& f = out[open];
      merge(f, e.bars);
      if (f.felled_id) {
        open = kNone;  // fought again after its fall: nothing more is counted
        continue;
      }
      ++f.faced_times;
      continue;
    }
    std::size_t at = std::exchange(open, kNone);
    if (at == kNone) {
      if (!(e.won && e.seen) || e.bars.empty()) continue;  // an end with no start read: only a fall stands alone
      at = foe(e);
    }
    FoeFacts& f = out[at];
    merge(f, e.bars);
    if (f.felled_id) continue;
    if (e.won && e.seen) {
      f.felled_id = e.id;
      f.felled_pt = e.pt;
      f.pictured = e.pictured;  // the picture taken at its fall (S14.3.e)
    } else {
      ++f.tries;
    }
  }
  return out;
}

json how_they_are(const MemoryFacts& f, const JourneyFacts& journey, const MemberFacts& m) {
  if (m.met == 0) return json::object();  // only somebody met on this journey (SP4, SP5)
  json heard = json::array();
  if (journey.journey == f.current && !m.fell) {  // the land's news is the journey's being played
    for (const proto::WorldHeard& h : f.world.heard) {
      if (h.person == m.persona) heard.push_back(json{{"label", h.title}, {"value", heard_words(h.as)}});
    }
  }
  return json{{"sentence", status_sentence(m)}, {"heard", json{{"items", std::move(heard)}}}};
}

bool MemoryPages::owns(std::string_view topic) noexcept {
  if (topic == kJourneysTopic || topic == kMemoryStateTopic || topic == kNearbyTopic || topic == kNowTopic ||
      topic == kRecentTopic || topic == kDecisionsTopic || topic == kWorldTopic || topic == kWeightsTopic) {
    return true;
  }
  for (const std::string_view f : {kPastFamily, kConversationsFamily, kConversationFamily, kMemoriesFamily,
                                   kJournalFamily, kJourneyGraphFamily, kJourneyGraphPartFamily, kJourneyStepFamily,
                                   kBookFamily, kBookRecordFamily, kMemoryFamily}) {
    if (member_of(topic, f)) return true;
  }
  return false;
}

json MemoryPages::body(std::string_view topic, const MemoryFacts* f) {
  const bool loaded = f != nullptr && f->loaded;
  if (topic == kJourneysTopic) {
    json choices = json::array();
    if (loaded) {
      for (const JourneyFacts& j : f->journeys) {
        json c = {{"id", std::to_string(j.journey)}, {"label", "Journey " + std::to_string(j.journey)}};
        if (!j.current) c["read_only"] = true;  // an earlier journey: read only (D254)
        choices.push_back(std::move(c));
      }
      return json{{"choices", std::move(choices)}, {"current", std::to_string(f->current)}};
    }
    return json{{"choices", std::move(choices)}};
  }
  if (topic == kWeightsTopic) {  // the same four words the memory job weighs a memory by
    constexpr std::array<std::string_view, kStays> kNotes = {"The first to go when they hold too many",
                                                             "Comes back when a talk touches it",
                                                             "Before others, when several could come back",
                                                             "They keep it, whatever else they forget"};
    json choices = json::array();
    for (std::size_t i = 0; i < kStays; ++i) {
      const std::string word = stays_word(static_cast<Stays>(i));  // as the row's own column has it
      choices.push_back(json{{"value", word}, {"label", word}, {"note", std::string(kNotes[i])}});
    }
    return json{{"choices", std::move(choices)}};
  }
  if (topic == kMemoryStateTopic) {
    json b = {{"can_forget", loaded && f->can_forget}};
    if (loaded) {
      std::string words = f->backups == 0 ? std::string("No backup yet") : std::to_string(f->backups) +
                                                                              (f->backups == 1 ? " backup" : " backups");
      if (f->backups != 0 && !f->backup_times.empty()) {
        words += std::string(f->backups == 1 ? ", of " : ", the newest of ") + time_words(f->backup_times.front());
      }
      b["sentence"] = words + ".";
    }
    return b;
  }
  if (topic == kNearbyTopic) {
    json rows = json::array();
    json columns = json::array({column("name", "Name"), column("state", "Now")});
    if (loaded) {
      if (const JourneyFacts* j = f->journey(f->current)) {
        for (const MemberFacts& m : j->members) {
          if (!m.here || m.met == 0) continue;  // SP7: perceived now; met on this journey (SP4)
          json r = {{"id", key_of(j->journey, m.persona)}, {"name", m.name},
                    {"state", m.speaking ? "Speaking" : "Here"}};
          if (m.journal) {
            r["disposition"] = disposition_word(m.disposition);
            if (columns.size() == 2) columns.push_back(column("disposition", "How they feel"));  // with nobody's, no column
          }
          rows.push_back(std::move(r));
        }
      }
    }
    return table(std::move(columns), std::move(rows));
  }
  if (topic == kDecisionsTopic) return decisions_body(loaded ? f : nullptr);
  if (topic == kWorldTopic) return world_body(loaded ? f : nullptr);
  if (topic == kNowTopic) {
    return table(json::array({column("who", "Who"), column("what", "What")}),
                 loaded ? seen_rows(f->seen.now, kNowRows, *f, false) : json::array());
  }
  if (topic == kRecentTopic) {
    return table(json::array({column("when", "Play time"), column("who", "Who"), column("what", "What")}),
                 loaded ? seen_rows(f->seen.recent, kRecentRows, *f, true) : json::array());
  }
  if (const auto j = member_of(topic, kJourneyGraphFamily)) {
    const auto n = digits(*j);
    const JourneyFacts* jf = loaded && n && *n <= 0xFFFF ? f->journey(static_cast<std::uint16_t>(*n)) : nullptr;
    if (jf == nullptr || !jf->moments_read) return json::object();  // not read yet: absence is silent
    return journey_graph(*jf);
  }
  if (const auto key = member_of(topic, kJourneyGraphPartFamily)) {
    const auto n = digits(key->substr(0, key->find('.')));
    const JourneyFacts* jf = loaded && n && *n <= 0xFFFF ? f->journey(static_cast<std::uint16_t>(*n)) : nullptr;
    if (jf == nullptr || !jf->moments_read) return json::object();
    return journey_graph_part(*jf, *key);
  }
  if (const auto key = member_of(topic, kJourneyStepFamily)) {
    const std::optional<StepKey> k = step_key(*key);
    const JourneyFacts* jf = loaded && k ? f->journey(k->journey) : nullptr;
    if (jf == nullptr || !jf->moments_read) return json::object();
    return journey_step(*jf, *f, *k);
  }
  if (const auto j = member_of(topic, kPastFamily)) {
    const auto n = digits(*j);
    const JourneyFacts* jf = loaded && n && *n <= 0xFFFF ? f->journey(static_cast<std::uint16_t>(*n)) : nullptr;
    if (jf == nullptr || !jf->past_read) return json::object();  // not read yet: absence is silent
    return past_body(*jf);
  }
  if (const auto j = member_of(topic, kConversationsFamily)) {
    json rows = json::array();
    const auto n = digits(*j);
    const JourneyFacts* jf = loaded && n ? f->journey(static_cast<std::uint16_t>(*n)) : nullptr;
    if (jf == nullptr) return json::object();
    {
      for (const ConversationFacts& c : jf->conversations) {
        // Under the person's name, their heading: the newest first, so whom you last spoke with stands first.
        rows.push_back(json{{"id", std::to_string(c.id)}, {"with", c.name}, {"when", play_clock(c.started_pt)},
                            {"lines", std::to_string(c.lines) + (c.lines == 1 ? " line" : " lines")},
                            {"ended", end_word(c.end_reason)}});
        if (!c.also.empty()) rows.back()["also"] = c.also;
      }
    }
    // Whom with is the heading and the search's alone: a member no column names, or each row would repeat its heading.
    return table(json::array({column("when", "Play time"), column("lines", "Lines"), column("ended", "How it ended")}),
                 std::move(rows));
  }
  if (const auto id = member_of(topic, kConversationFamily)) {
    const auto n = digits(*id);
    if (!loaded || !n) return json::object();
    const auto it = f->transcripts.find(*n);
    // Not read yet, or forgotten since it was (MEM §9.5): absence is silent.
    if (it == f->transcripts.end() || !f->holds(*n)) return json::object();
    // A transcript (GraceUI D427): the player's own lines marked so, and last, once it is over, how it ended, as a line of
    // nobody's. Whom a line is said to is not named: there are the two of them.
    json lines = json::array();
    for (const LineFacts& l : it->second) {
      json line{{"who", l.tarnished ? "You" : l.speaker}, {"text", l.text}, {"when", play_clock(l.pt)}};
      if (l.tarnished) line["own"] = true;
      lines.push_back(std::move(line));
    }
    for (const JourneyFacts& jf : f->journeys) {
      for (const ConversationFacts& c : jf.conversations) {
        if (c.id != *n || c.end_reason.empty() || lines.empty()) continue;
        json line{{"text", std::string(end_word(c.end_reason)) + "."}};
        if (c.ended_pt) line["when"] = play_clock(*c.ended_pt);
        lines.push_back(std::move(line));
      }
    }
    return json{{"lines", std::move(lines)}};
  }
  if (const auto j = member_of(topic, kMemoriesFamily)) {
    json rows = json::array();
    const auto n = digits(*j);
    const JourneyFacts* jf = loaded && n ? f->journey(static_cast<std::uint16_t>(*n)) : nullptr;
    if (jf == nullptr) return json::object();
    {
      for (const MemberFacts& m : jf->members) {
        if (!m.listed()) continue;
        // In words: both views show this column under the name, with no heading beside it (Grace's GR73).
        const std::size_t held = count_of(m, *jf);
        json r = {{"id", key_of(jf->journey, m.persona)}, {"name", m.name},
                  {"memories", held == 0 ? std::string("Nothing yet")
                                         : grouped(held) + (held == 1 ? " memory" : " memories")}};
        r["written"] = m.written_pt ? play_clock(*m.written_pt) : std::string("Not yet");
        rows.push_back(std::move(r));
      }
    }
    return table(json::array({column("name", "Character"), column("memories", "Memories"),
                              column("written", "Last written")}),
                 std::move(rows));
  }
  if (const auto key = member_of(topic, kJournalFamily)) {
    const MemberFacts* m = loaded ? member(f, *key) : nullptr;
    if (m == nullptr || !m->listed()) return json::object();
    const auto k_of = member_key(*key);  // as member() read it
    // An earlier journey's that waited stays unwritten: only the one being played has its memories written (MEM §9.4).
    const bool played = k_of->first == f->current;
    json card = json::array();
    const auto item = [&](std::string_view label, std::string value) {
      if (!value.empty()) card.push_back(json{{"label", label}, {"value", std::move(value)}});
    };
    if (m->journal) item("How they feel", std::string(disposition_word(m->disposition)));
    if (m->written_pt) item("Last written", "After " + play_clock(*m->written_pt) + " of play");
    for (json& s : status_items(*m)) {
      if (s["label"] != "Status" && s["label"] != "How they feel") card.push_back(std::move(s));
    }
    // Each of what they remember in a row of its own (O282). The buttons go by a member of their own, which an earlier
    // journey's rows have not: it is read only.
    const std::vector<Memory> held = memories_of(*m, *f->journey(k_of->first));
    json memories = json::array();
    std::size_t bytes = 0;
    for (const Memory& x : held) {
      const std::string id = std::string(*key) + "." + x.item;
      json r = {{"id", id}, {"about", x.title}, {"text", row_text(x.text)}};
      if (x.keepsake != nullptr) {
        r["stays"] = stays_word(x.keepsake->stays);
        if (!x.keepsake->subjects.empty()) r["subjects"] = x.keepsake->subjects;  // the search's alone
        if (played) r["weigh"] = id;
      }
      if (played) {
        r["delete"] = id;
        if (!x.talk) {
          r["edit"] = id;
          r["whole"] = x.text;  // what Edit begins with
        }
      }
      if (bytes += r.dump().size() + 1; bytes > kMemoryRowsBytes) break;
      memories.push_back(std::move(r));
    }
    const std::size_t listed = memories.size();
    // Three columns, for the memory's own words need the room (in game a table's first column keeps a third of the
    // width, GraceUI D262): when it was is told in the opened row.
    json columns = json::array({column("about", "About"), column("text", "Memory"), column("stays", "Matters")});
    if (const std::size_t all = count_of(*m, *f->journey(k_of->first)); all > listed && !m->others.empty()) {
      item("Memories", grouped(all) + ", of which the newest are listed");
    }
    if (const std::uint32_t more = played ? m->running + m->queued : 0; more != 0) {
      item("Memory work", more == 1 ? "One more is being written." : std::to_string(more) + " more are being written.");
    } else if (m->last_job == "parked") {
      item("Memory work", "The last one could not be written, and is set aside.");
    }
    json forget = json::array();
    if (played) {  // an earlier journey is read only: no button that would only say so (MEM §9.5)
      forget.push_back(json{{"id", *key}, {"what", "Everything " + m->name + " remembers of this journey: all of the "
                                                   "above, that you met, and your conversations."}});
    }
    return json{{"memories", table(std::move(columns), std::move(memories))},
                {"card", json{{"items", std::move(card)}}},
                {"forget", table(json::array({column("what", "What goes")}), std::move(forget))}};
  }
  if (const auto key = member_of(topic, kMemoryFamily)) {
    const auto k = memory_key(*key);
    const MemberFacts* m = loaded && k ? member(f, k->first) : nullptr;
    if (m == nullptr || !m->listed()) return json::object();
    const JourneyFacts& j = *f->journey(member_key(k->first)->first);
    const std::vector<Memory> held = memories_of(*m, j);
    const auto it = std::find_if(held.begin(), held.end(), [&](const Memory& x) { return x.item == k->second; });
    if (it == held.end()) {
      return json{{"title", "Gone"}, {"blocks", json::array({paragraph("They do not remember this any more.")})}};
    }
    return memory_document(*f, j, *m, *it);
  }
  return json::object();
}

std::optional<std::pair<std::string, std::string>> MemoryPages::memory_key(std::string_view key) {
  const std::size_t dot = key.rfind('.');
  if (dot == std::string_view::npos || !proto::db::is_item(key.substr(dot + 1))) return std::nullopt;
  if (!member_key(key.substr(0, dot))) return std::nullopt;
  return std::pair(std::string(key.substr(0, dot)), std::string(key.substr(dot + 1)));
}

std::string MemoryPages::command(std::string_view name, const json& args, const MemoryFacts* f, std::uint64_t ask) {
  const auto confirmed = args.is_object() ? args.find("confirm") : args.end();
  const bool edits = name == kEditMemory;
  const bool weighs = name == kWeighMemory;
  if (!args.is_object() || (!edits && !weighs && (confirmed == args.end() || *confirmed != json(true)))) {
    return "confirm_required";
  }
  if (f == nullptr || !f->loaded) return "not_now";
  if (edits || weighs || name == kDeleteMemory) {
    // The row's, under the word its button names (space.toml).
    const auto key = args.find(edits ? "edit" : weighs ? "weigh" : "delete");
    const auto k = key != args.end() && key->is_string() ? memory_key(key->get<std::string>()) : std::nullopt;
    if (!k) return "invalid_value";
    const auto who = member_key(k->first);
    if (who->first != f->current) return "read_only";
    const MemberFacts* m = member(f, k->first);
    if (m == nullptr) return "not_found";
    const std::vector<Memory> held = memories_of(*m, *f->journey(who->first));
    const auto it = std::find_if(held.begin(), held.end(), [&](const Memory& x) { return x.item == k->second; });
    if (it == held.end()) return "not_found";
    MemoryRequest r{MemoryRequest::Kind::Change, who->first, who->second, 0, ask, k->second, {}, {}};
    if (weighs) {
      const auto to = args.find("value");
      if (it->keepsake == nullptr || to == args.end() || !to->is_string()) return "invalid_value";
      for (std::size_t i = 0; i < kStays; ++i) {
        if (to->get<std::string>() == stays_word(static_cast<Stays>(i))) r.stays = static_cast<Stays>(i);
      }
      if (!r.stays) return "invalid_value";
    }
    if (edits) {
      const auto words = args.find("value");
      if (words == args.end() || !words->is_string()) return "invalid_value";
      r.text = words->get<std::string>();
      if (r.text->find_first_not_of(" \t\r\n") == std::string::npos) return "empty";
      if (r.text->size() > proto::db::item_words_max(k->second)) return "too_long";
    }
    if (!f->can_forget) return "busy";
    requests_.push_back(std::move(r));
    return {};
  }
  if (!f->can_forget) return "busy";
  if (name == kForgetJourney) {
    requests_.push_back(MemoryRequest{MemoryRequest::Kind::ForgetJourney, f->current, {}, 0, ask});
    return {};
  }
  const auto key = args.find("id");  // the row's, under the word the page's action names (space.toml)
  if (key == args.end() || !key->is_string()) return "invalid_value";
  const auto k = member_key(key->get<std::string>());
  if (!k) return "invalid_value";
  if (k->first != f->current) return "read_only";  // an earlier journey's
  if (member(f, key->get<std::string>()) == nullptr) return "not_found";
  requests_.push_back(MemoryRequest{MemoryRequest::Kind::ForgetNpc, k->first, k->second, 0, ask});
  return {};
}

void MemoryPages::want(const std::set<std::string>& watched, const MemoryFacts* f) {
  if (f == nullptr || !f->loaded) {
    asked_.clear();
    graphs_.clear();
    past_.clear();
    books_.clear();
    kept_.clear();
    return;
  }
  // A journey's own read, asked once while its file stays open.
  const auto journey_read = [&](std::string_view member, MemoryRequest::Kind kind, std::set<std::uint16_t>& asked) {
    const auto n = digits(member);
    if (!n || *n == 0 || *n > 0xFFFF) return;
    const auto j = static_cast<std::uint16_t>(*n);
    if (f->journey(j) != nullptr && asked.insert(j).second) requests_.push_back(MemoryRequest{kind, j, {}, 0});
  };
  std::erase_if(kept_, [&](const std::string& key) {
    return watched.count(std::string(kJournalFamily) + "/" + key) == 0;
  });
  for (const std::string& topic : watched) {
    if (const auto key = member_of(topic, kJournalFamily)) {
      const MemberFacts* m = member(f, *key);
      if (m == nullptr || !m->listed() || !kept_.insert(std::string(*key)).second) continue;
      requests_.push_back(MemoryRequest{MemoryRequest::Kind::Kept, member_key(*key)->first, m->persona, 0});
      continue;
    }
    if (const auto g = member_of(topic, kJourneyGraphFamily)) {
      journey_read(*g, MemoryRequest::Kind::Graph, graphs_);
      continue;
    }
    if (const auto e = member_of(topic, kPastFamily)) {
      journey_read(*e, MemoryRequest::Kind::Seen, past_);
      continue;
    }
    if (const auto b = member_of(topic, kBookFamily)) {
      journey_read(*b, MemoryRequest::Kind::Book, books_);
      continue;
    }
    if (const auto b = member_of(topic, kBookRecordFamily)) {
      journey_read(b->substr(0, b->find('.')), MemoryRequest::Kind::Book, books_);
      continue;
    }
    // An opened step's talks: the transcripts of the newest kStepTalks it shows (WHY§1126).
    if (const auto key = member_of(topic, kJourneyStepFamily)) {
      const std::optional<StepKey> k = step_key(*key);
      const JourneyFacts* jf = k && k->kind == 'e' ? f->journey(k->journey) : nullptr;
      const std::optional<GraphPlan> g = jf != nullptr && jf->moments_read ? plan_of(*jf) : std::nullopt;
      const std::optional<std::vector<std::size_t>> step = g ? step_of(*g, *digits(k->rest), false) : std::nullopt;
      if (!step) continue;
      const std::vector<const MomentFacts*> talks = talks_of(*g, *step);
      for (std::size_t n = talks.size() > kStepTalks ? talks.size() - kStepTalks : 0; n < talks.size(); ++n) {
        const std::uint64_t conv = talks[n]->conv;
        if (conv == 0 || f->transcripts.count(conv) != 0 || !asked_.insert(conv).second) continue;
        requests_.push_back(MemoryRequest{MemoryRequest::Kind::Transcript, k->journey, {}, conv});
      }
      continue;
    }
    // The last talk opened among someone's memories: its transcript.
    if (const auto one = member_of(topic, kMemoryFamily)) {
      const auto k = memory_key(*one);
      const MemberFacts* m = k && k->second == proto::db::kTalkItem ? member(f, k->first) : nullptr;
      if (m == nullptr || !m->talk || f->transcripts.count(m->talk->conv) != 0 || !asked_.insert(m->talk->conv).second) {
        continue;
      }
      requests_.push_back(MemoryRequest{MemoryRequest::Kind::Transcript, member_key(k->first)->first, {}, m->talk->conv});
      continue;
    }
    const auto id = member_of(topic, kConversationFamily);
    const auto n = id ? digits(*id) : std::nullopt;
    if (!n || f->transcripts.count(*n) != 0 || !asked_.insert(*n).second) continue;
    requests_.push_back(MemoryRequest{MemoryRequest::Kind::Transcript, f->current, {}, *n});
  }
}

std::vector<MemoryRequest> MemoryPages::take_requests() {
  std::vector<MemoryRequest> out = std::move(requests_);
  requests_.clear();
  return out;
}

}  // namespace en::overlay
