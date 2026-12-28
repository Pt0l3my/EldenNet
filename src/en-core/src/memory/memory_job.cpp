// The memory job's input and prompt (memory_job.hpp; MEM §2.6, §3.3 to §3.5).
#include "en/core/memory_job.hpp"

#include <algorithm>
#include <cctype>
#include <map>

#include "en/augur/audience.hpp"
#include "en/core/facts.hpp"
#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;

constexpr proto::Pt kMin = 60000;
constexpr std::size_t kTalkMax = 60, kNotesMax = 10, kContextMax = 12, kOverheardMax = 6;
constexpr std::size_t kExchangeNotes = 3, kExchangeLines = 4;  // MEM §3.3: the talks between NPCs, and each's lines
constexpr std::string_view kMemoryFolder = "prompts/memory";
constexpr std::array<std::string_view, 6> kParts = {"01_frame.j2", "02_keeper.j2", "03_journal.j2",
                                                    "04_since.j2", "05_checks.j2", "06_task.j2"};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// The word as the Tarnished typed it, when `word` occurs in `line` as a whole word (case-insensitive).
std::optional<std::string> whole_word(std::string_view line, std::string_view word) {
  const std::string l = lower(line);
  const std::string w = lower(word);
  for (std::size_t at = l.find(w); at != std::string::npos; at = l.find(w, at + 1)) {
    const bool left = at == 0 || std::isalpha(static_cast<unsigned char>(l[at - 1])) == 0;
    const std::size_t end = at + w.size();
    const bool right = end >= l.size() || std::isalpha(static_cast<unsigned char>(l[end])) == 0;
    if (left && right) return std::string(line.substr(at, w.size()));
  }
  return std::nullopt;
}

std::string payload_text(const proto::StoredEvent& e, const char* key) {
  const json p = json::parse(e.payload, nullptr, false);
  if (!p.is_object() || !p.contains(key) || !p[key].is_string()) return {};
  return p[key].get<std::string>();
}

std::vector<std::string> payload_strings(const proto::StoredEvent& e, const char* key) {
  std::vector<std::string> out;
  const json p = json::parse(e.payload, nullptr, false);
  if (!p.is_object() || !p.contains(key) || !p[key].is_array()) return out;
  for (const json& s : p[key]) {
    if (s.is_string()) out.push_back(s.get<std::string>());
  }
  return out;
}

void add_unique(std::vector<std::string>& to, const std::vector<std::string>& from) {
  for (const std::string& s : from) {
    if (std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
  }
}

// What a line takes from one event of its evidence (MEM §2.3): its subject and object as actors, the keeper and
// `mute` left out; its place when it is the newest so far; and, for a talk line, the keys its turn resolved.
void take_event(JobLine& l, const proto::StoredEvent& e, const std::string& self, bool talk) {
  for (const std::string* a : {&e.subject, &e.object}) {
    if (a->empty() || *a == self || *a == "mute") continue;
    if (std::find(l.actors.begin(), l.actors.end(), *a) == l.actors.end()) l.actors.push_back(*a);
  }
  if (e.place_id) l.place = e.place_id;  // the evidence comes in event order: the last is the newest
  if (talk) add_unique(l.keys, payload_strings(e, "keys"));
}

std::string name_of_actor(std::string_view key, const InputCtx& ctx) {
  const std::string_view who = persona_of(key);
  if (who.empty()) return "someone";
  const std::string name = ctx.name_of ? ctx.name_of(who) : std::string();
  return name.empty() ? std::string("someone you know") : name;
}

// The talks between NPCs in the evidence (MEM §3.1): own-initiative lines from one profiled NPC to another, with no
// conversation of the Tarnished's, gathered while each comes within kExchangeGapMs of the last and between the same
// two. One the keeper neither heard nor was in never reaches its evidence.
struct Exchange {
  std::vector<const proto::StoredEvent*> lines;
  std::string a, b;  // the two, by profile id
};

std::vector<Exchange> exchanges_of(const proto::db::JobInputResult& r, const std::string& keeper, const InputCtx& ctx) {
  std::vector<Exchange> all;
  for (const proto::StoredEvent& e : r.evidence) {
    if (e.kind != "NpcSaid" || e.conv_id || !e.text || e.text->empty()) continue;
    if (!augur::visible_to(e, keeper, augur::VisCtx{e.journey})) continue;
    const std::string from(persona_of(e.subject)), to(persona_of(e.object));
    if (from.empty() || to.empty() || from == to) continue;
    const auto same = [&](const Exchange& x) {
      return ((x.a == from && x.b == to) || (x.a == to && x.b == from)) && x.lines.back()->journey == e.journey &&
             e.t_play_ms - x.lines.back()->t_play_ms <= kExchangeGapMs;
    };
    const auto it = std::find_if(all.rbegin(), all.rend(), same);
    if (it != all.rend()) {
      it->lines.push_back(&e);
    } else {
      all.push_back(Exchange{{&e}, from, to});
    }
  }
  // An exchange is two lines or more, one of them each's (MEM §3.1): a line nobody answered is no talk.
  std::erase_if(all, [&](const Exchange& x) {
    const bool answered = std::any_of(x.lines.begin(), x.lines.end(),
                                      [&](const proto::StoredEvent* e) { return persona_of(e->subject) == x.b; });
    const auto known = [&](const std::string& id) { return id == keeper || (ctx.name_of && !ctx.name_of(id).empty()); };
    return !answered || !known(x.a) || !known(x.b);
  });
  return all;
}

// Whom a keepsake is about, as the job's prompt says it: another NPC by the name the prompt gives it.
std::string about_words(const Keepsake& k, const JobInput& in) {
  const std::string_view who = about_npc(k);
  if (who.empty()) return k.about;
  const auto it = std::find_if(in.others.begin(), in.others.end(), [&](const auto& o) { return o.first == who; });
  return it != in.others.end() ? "other: " + it->second : std::string("other");
}

const char* certainty_word(std::string_view c) {
  if (c == "fact") return "knew";
  if (c == "belief") return "believed";
  return "heard";
}

std::string disposition_words(std::int8_t d) {
  switch (d) {
    case -2:
      return "distrust";
    case -1:
      return "wary";
    case 1:
      return "fairly well disposed";
    case 2:
      return "trusting";
    default:
      return "undecided";
  }
}

}  // namespace

std::string when_words(proto::Pt pt, proto::Pt now) {
  const proto::Pt gap = now > pt ? now - pt : 0;
  if (gap <= 10 * kMin) return "a moment ago";
  if (gap <= 60 * kMin) return "a little while ago";
  if (gap <= 6 * 60 * kMin) return "earlier today";
  return "some time ago";
}

namespace {
std::string region_name(const Knowledge& k, std::string_view key) {
  for (const Region& r : k.regions()) {
    if (r.key == key) return r.name;
  }
  return {};
}
}  // namespace

bool starts_job(const proto::StoredEvent& ev, proto::How how) {
  if (how != proto::How::Witnessed) return false;
  return ev.kind == "PersonaAttacked" || ev.kind == "PersonaDied" ||
         (ev.kind == "BossFightEnded" && payload_text(ev, "outcome") == "Victory");
}

namespace {

// The memories the evidence touches that the journal's short list no longer has (JobInput::older): each of the
// Tarnished's longest lines, and each talk overheard, asked for on its own, since one text of a whole talk is about
// nothing in particular.
std::vector<Keepsake> touched(const std::vector<Memory>& all, const JobInput& in, const MeaningSearch* meaning) {
  constexpr std::size_t kAsked = 4, kEach = 4, kOlder = 8;
  std::vector<std::string> listed;
  if (in.journal) {
    for (const Keepsake& k : in.journal->keepsakes) listed.push_back(k.id);
  }
  if (all.size() <= listed.size()) return {};
  std::vector<std::string_view> said;
  for (const JobLine& l : in.lines) {
    if (l.player) said.push_back(l.text);
  }
  std::ranges::stable_sort(said, [](std::string_view a, std::string_view b) { return a.size() > b.size(); });
  if (said.size() > kAsked) said.resize(kAsked);
  if (said.empty()) said.emplace_back();
  TalkMoment m;
  for (const auto& [id, name] : in.others) m.people.push_back(id);
  for (const auto* group : {&in.lines, &in.notes}) {
    for (const JobLine& l : *group) add_unique(m.keys, l.keys);
  }
  std::map<std::size_t, double> found;
  for (const std::string_view line : said) {
    m.line = std::string(line);
    for (const Reminded& r : reminded(all, m, meaning, listed, kEach)) {
      double& best = found[r.at];
      best = std::max(best, r.score);
    }
  }
  std::vector<std::pair<double, std::size_t>> order;
  for (const auto& [at, score] : found) order.emplace_back(score, at);
  std::ranges::sort(order, std::greater<>());
  if (order.size() > kOlder) order.resize(kOlder);
  std::vector<Keepsake> out;
  for (const auto& [score, at] : order) out.push_back(all[at].k);
  return out;
}

}  // namespace

JobInput assemble_input(const proto::db::JobInputResult& r, const InputCtx& ctx) {
  JobInput in;
  in.persona = r.job.persona;
  in.upto = r.job.upto_event_id.value_or(0);
  in.conv = r.job.conv_id;
  const Persona* p = ctx.persona;
  if (p != nullptr) {
    in.name = p->name_at(ctx.stage);
    const json rec = p->resolved(ctx.stage);
    if (const auto pub = rec.find("public"); pub != rec.end() && pub->is_object()) {
      in.brief = pub->value("summary", std::string());
    }
    if (const auto priv = rec.find("private"); priv != rec.end() && priv->is_object()) {
      in.honesty = priv->value("honesty", std::string());
    }
    if (const auto st = rec.find("stage"); st != rec.end() && st->is_object()) {
      in.gist = st->value("gist", std::string());
      if (!ctx.left_its_place) in.road = st->value("road", std::string());
    }
  }
  in.new_world = ctx.new_world;
  if (r.journal) in.journal = journal_of(*r.journal);
  const std::vector<Memory> all = memories_of(r.memories);
  // Changed by hand since the last journal: what stands now is as the player left it, and none of it gives way to the
  // lines from before that. Which one it was, and what it said, the running game alone knows (StorePath::by_hand): the
  // file holds no word that was taken away, so after a load all of them stay (WHY§2122).
  if (r.untold > r.watermark) {
    in.by_hand.upto = r.untold;
    in.by_hand.stays.emplace_back(proto::db::kNameItem);
    for (const Memory& m : all) in.by_hand.stays.push_back(m.k.id);
  }
  const std::string self = "persona:" + r.job.persona;
  std::vector<proto::RowId> own_convs;
  for (const proto::ConversationRow& c : r.conversations) {
    if (c.persona == r.job.persona) own_convs.push_back(c.id);
  }
  // Talk: this persona's conversations' committed lines, in order. Notes: the rest, as MEM §2.6 renders them.
  std::vector<JobLine> talk;
  std::vector<proto::RowId> talk_conv;  // each talk line's conversation
  struct Note {
    JobLine line;
    proto::Pt pt = 0;
  };
  std::vector<Note> notes;
  std::map<proto::RowId, Note> overheard;  // grouped per conversation
  proto::Pt last_fall = -10 * kMin - 1;
  std::string last_region;  // the last region a note told of (one who travels along with no body; O242)
  for (const proto::StoredEvent& e : r.evidence) {
    in.as_of_pt = std::max(in.as_of_pt, e.t_play_end_ms.value_or(e.t_play_ms));
    const auto v = augur::visible_to(e, r.job.persona, augur::VisCtx{e.journey});
    if (!v) continue;
    const proto::How how = v->how;
    const bool speech = e.kind == "PlayerSaid" || e.kind == "NpcSaid";
    const bool mine = e.conv_id && std::find(own_convs.begin(), own_convs.end(), *e.conv_id) != own_convs.end();
    if (speech && mine && how == proto::How::Direct && e.text) {
      JobLine l;
      l.kind = JobLine::Kind::Talk;
      l.player = e.kind == "PlayerSaid";
      l.own = e.kind == "NpcSaid" && e.subject == self;
      l.who = l.player ? "The Tarnished" : in.name;
      l.text = *e.text;
      l.event = e.id;
      l.ref = "e:" + std::to_string(e.id);
      l.begins = talk_conv.empty() || talk_conv.back() != *e.conv_id;
      take_event(l, e, self, true);
      talk.push_back(std::move(l));
      talk_conv.push_back(*e.conv_id);
      continue;
    }
    if (speech && how == proto::How::Overheard && e.text && e.conv_id) {
      Note& n = overheard[*e.conv_id];
      const std::string_view partner = persona_of(e.kind == "PlayerSaid" ? e.object : e.subject);
      const std::string name = ctx.name_of && !partner.empty() ? ctx.name_of(partner) : std::string();
      if (n.line.text.empty()) {
        n.line.kind = JobLine::Kind::Note;
        n.line.overheard = true;
        n.line.text = "You overheard the Tarnished speaking with " + (name.empty() ? "someone" : name) + ":";
        n.line.event = e.id;
        n.line.ref = "e:" + std::to_string(e.id);
      }
      take_event(n.line, e, self, true);
      n.line.player = n.line.player || e.kind == "PlayerSaid";
      const auto count = static_cast<std::size_t>(std::count(n.line.text.begin(), n.line.text.end(), '"')) / 2;
      if (count < kOverheardMax) {
        const std::string who = e.kind == "PlayerSaid" ? "The Tarnished" : name.empty() ? "Them" : name;
        n.line.text += " " + who + ": \"" + *e.text + "\"";
      }
      n.pt = e.t_play_ms;
      continue;
    }
    Note n;
    n.pt = e.t_play_ms;
    n.line.kind = JobLine::Kind::Note;
    n.line.event = e.id;
    n.line.ref = "e:" + std::to_string(e.id);
    n.line.seen = how == proto::How::Direct || how == proto::How::Witnessed;
    // MEM §2.3 `type`: a saw-death or saw-fall note makes a death, a fought or saw-victory note a fight, a struck or
    // saw-attack note a deed; a native talk stays talk.
    n.line.type = e.kind == "PersonaAttacked"                           ? "deed"
                  : e.kind == "FoughtBeside" || e.kind == "BossFightEnded" ? "fight"
                  : e.kind == "PersonaDied" || e.kind == "PlayerDied"      ? "death"
                                                                           : "talk";
    if (e.kind == "PersonaAttacked") {
      // Of another it says that they lived, unless a death of theirs is known too: told "strike the one and kill the
      // other", a model names both as fallen (WHY§1633).
      const bool died = std::any_of(r.evidence.begin(), r.evidence.end(), [&](const proto::StoredEvent& d) {
        return d.kind == "PersonaDied" && d.subject == e.subject && d.t_play_ms >= e.t_play_ms;
      });
      n.line.text = e.subject == self ? "The Tarnished struck you."
                                      : "You saw the Tarnished strike " + name_of_actor(e.subject, ctx) +
                                            (died ? "." : ", who lived.");
    } else if (e.kind == "FoughtBeside" && e.subject == self) {
      n.line.text = "You fought beside the Tarnished against a hard foe.";
    } else if (e.kind == "BossFightEnded" && payload_text(e, "outcome") == "Victory" && how == proto::How::Witnessed) {
      n.line.text = "You saw the Tarnished bring down a mighty foe.";
    } else if (e.kind == "PersonaDied" && how == proto::How::Witnessed) {
      const json pl = json::parse(e.payload, nullptr, false);
      const bool by = pl.is_object() && pl.value("by_player", false);
      n.line.text = "You saw " + name_of_actor(e.subject, ctx) + " die" + (by ? ", at the Tarnished's hand." : ".");
    } else if (e.kind == "PlayerDied" && how == proto::How::Witnessed) {
      if (e.t_play_ms - last_fall < 10 * kMin) continue;  // at most one fall per 10 min
      last_fall = e.t_play_ms;
      n.line.text = "You saw the Tarnished fall.";
    } else if (e.kind == "PlaceEntered" && how == proto::How::Witnessed) {
      // Only a companion who travels with the Tarnished witnesses a place reached (augur.cpp): one line a region, not
      // one a place.
      const std::string name = ctx.knowledge != nullptr ? region_name(*ctx.knowledge, e.region) : std::string();
      if (name.empty() || e.region == last_region) continue;
      last_region = e.region;
      n.line.text = "You travelled with the Tarnished in " + name + ".";
    } else if (e.kind == "NativeTalkEnded" && e.subject == self) {
      n.line.text = "You and the Tarnished spoke in your usual way.";
      n.line.seen = false;
    } else {
      continue;
    }
    take_event(n.line, e, self, false);
    if (ctx.event_keys) add_unique(n.line.keys, ctx.event_keys(e));
    notes.push_back(std::move(n));
  }
  // A turn's keys are stored with its reply, since the Tarnished's line is committed before its prompt renders: the
  // Tarnished's line takes those of the reply that answered it, in the same conversation.
  for (std::size_t i = 0; i < talk.size(); ++i) {
    if (!talk[i].player || !talk[i].keys.empty()) continue;
    for (std::size_t j = i + 1; j < talk.size() && !talk[j].player && talk_conv[j] == talk_conv[i]; ++j) {
      if (!talk[j].keys.empty()) {
        talk[i].keys = talk[j].keys;
        break;
      }
    }
  }
  for (auto& [conv, n] : overheard) notes.push_back(std::move(n));
  // The talks between NPCs, the newest three: each a note of its own, its last four lines quoted.
  std::vector<Exchange> talks = exchanges_of(r, r.job.persona, ctx);
  if (talks.size() > kExchangeNotes) {
    talks.erase(talks.begin(), talks.end() - static_cast<std::ptrdiff_t>(kExchangeNotes));
  }
  for (const Exchange& x : talks) {
    Note n;
    n.line.kind = JobLine::Kind::Note;
    n.line.exchange = true;
    n.line.took_part = x.a == r.job.persona || x.b == r.job.persona;
    n.line.event = x.lines.front()->id;
    n.line.ref = "e:" + std::to_string(x.lines.front()->id);
    n.pt = x.lines.back()->t_play_ms;
    const auto name = [&](const std::string& id) { return name_of_actor("persona:" + id, ctx); };
    n.line.text = !n.line.took_part ? "You overheard " + name(x.a) + " and " + name(x.b) + " talking."
                                    : "You talked with " + name(x.a == r.job.persona ? x.b : x.a) + ".";
    const std::size_t from = x.lines.size() > kExchangeLines ? x.lines.size() - kExchangeLines : 0;
    for (std::size_t i = 0; i < x.lines.size(); ++i) {
      const proto::StoredEvent& e = *x.lines[i];
      take_event(n.line, e, self, true);
      if (i < from) continue;
      const std::string who = e.subject == self ? std::string("You") : name_of_actor(e.subject, ctx);
      n.line.text += " " + who + ": \"" + *e.text + "\"";
    }
    notes.push_back(std::move(n));
  }
  // Notes: at most 10, newest first.
  std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.pt > b.pt; });
  if (notes.size() > kNotesMax) notes.resize(kNotesMax);
  if (talk.size() > kTalkMax) {
    talk.erase(talk.begin(), talk.end() - static_cast<std::ptrdiff_t>(kTalkMax));
    in.talk_cut = true;
  }
  for (std::size_t i = 0; i < talk.size(); ++i) talk[i].id = "L" + std::to_string(i + 1);
  in.lines = std::move(talk);
  for (std::size_t i = 0; i < notes.size(); ++i) {
    notes[i].line.id = "N" + std::to_string(i + 1);
    notes[i].line.when = when_words(notes[i].pt, ctx.now);
    in.notes.push_back(std::move(notes[i].line));
  }
  // Context: the conversations' shown_context (MEM §12.7): world items by short with their certainty word, then the
  // "just now" lines.
  for (const proto::ConversationRow& c : r.conversations) {
    if (c.persona != r.job.persona) continue;
    const json a = json::parse(c.shown_context, nullptr, false);
    if (!a.is_array()) continue;
    for (const json& e : a) {
      if (in.context.size() >= kContextMax) break;
      JobLine l;
      l.kind = JobLine::Kind::Context;
      if (e.contains("item") && e["item"].is_string()) {
        const std::string sh = ctx.knowledge != nullptr ? ctx.knowledge->short_of(e["item"].get<std::string>()) : "";
        if (sh.empty()) continue;
        l.world = true;
        l.text = std::string("(") + certainty_word(e.value("certainty", std::string("rumour"))) + ") " + sh;
        l.ref = "i:" + e["item"].get<std::string>();
      } else if (e.contains("unit") && e["unit"].is_string()) {
        // A knowledge unit shown in block 7 (MEM §5.5; proposal 0006 §5): its text from the content, by id and version.
        const std::string text = ctx.knowledge != nullptr
                                     ? ctx.knowledge->unit_text(r.job.persona, e["unit"].get<std::string>(), e.value("v", -1))
                                     : std::string();
        if (text.empty()) continue;
        l.text = std::string("(") + certainty_word(e.value("certainty", std::string("rumour"))) + ") " + text;
        l.ref = "u:" + e["unit"].get<std::string>();
      } else if (e.contains("line") && e["line"].is_string()) {
        l.just_now = true;
        l.text = e["line"].get<std::string>();
        l.ref = "c:" + std::to_string(c.id);
      } else {
        continue;
      }
      if (ctx.context_keys && !l.just_now) l.keys = ctx.context_keys(r.job.persona, l.ref);
      const bool dup =
          std::any_of(in.context.begin(), in.context.end(), [&](const JobLine& x) { return x.text == l.text; });
      if (!dup) in.context.push_back(std::move(l));
    }
  }
  for (std::size_t i = 0; i < in.context.size(); ++i) in.context[i].id = "C" + std::to_string(i + 1);
  // The checks offered (MEM §2.5): a boss the Tarnished named in a committed line of theirs, the Great Runes, the name.
  if (ctx.knowledge != nullptr) {
    for (const CatalogueFlag& f : ctx.knowledge->catalogue().flags) {
      if (f.alias.rfind("boss.", 0) != 0 || f.match.empty()) continue;
      const std::string boss = f.alias.substr(5);
      std::optional<std::string> said;
      for (const JobLine& l : in.lines) {
        if (!l.player) continue;
        for (const std::string& m : f.match) {
          if (!said) said = whole_word(l.text, m);
        }
      }
      if (said) {
        in.checks.push_back(CheckOffer{"slew:" + boss, "the Tarnished says they killed the one they called " + *said});
      }
    }
  }
  for (int n = 1; n <= 7; ++n) {
    in.checks.push_back(CheckOffer{"great_runes>=" + std::to_string(n), "the Tarnished says they hold at least " +
                                                                            std::to_string(n) + " of the Great Runes"});
  }
  in.checks.push_back(CheckOffer{"name", "the name the Tarnished gave as their own"});
  // The other NPCs a keepsake may be about: those in the notes, and those the journal remembers.
  const auto other = [&](std::string_view id) {
    if (id.empty() || id == r.job.persona) return;
    if (std::any_of(in.others.begin(), in.others.end(), [&](const auto& o) { return o.first == id; })) return;
    std::string name = ctx.name_of ? ctx.name_of(id) : std::string();
    if (!name.empty()) in.others.emplace_back(std::string(id), std::move(name));
  };
  for (const JobLine& l : in.notes) {
    for (const std::string& a : l.actors) other(persona_of(a));
  }
  in.older = touched(all, in, ctx.meaning);
  if (in.journal) {
    for (const Keepsake& k : in.journal->keepsakes) other(about_npc(k));
  }
  for (const Keepsake& k : in.older) other(about_npc(k));
  return in;
}

proto::Expected<std::vector<proto::Message>, std::string> memory_messages(std::span<const ContentFile> files,
                                                                          const JobInput& in,
                                                                          std::string_view reminder) {
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path.rfind(std::string(kMemoryFolder) + "/", 0) == 0) mine[f.path] = f.text;
  }
  for (const std::string_view part : kParts) {
    if (!mine.contains(std::string(kMemoryFolder) + "/" + std::string(part))) {
      return proto::Unexpected{"the pack has no " + std::string(kMemoryFolder) + "/" + std::string(part)};
    }
  }
  json keepsakes = json::array(), older = json::array();
  const auto shown = [&in](const Keepsake& k, bool prot) {
    return json{{"id", k.id},
                {"basis", to_string(k.basis)},
                {"weight", std::string(weight_word(k.weight))},
                {"about", about_words(k, in)},
                {"protected", prot},
                {"emotion", k.emotion},
                {"text", k.text}};
  };
  std::string summary, told;
  int disposition = 0;
  if (in.journal) {
    summary = in.journal->summary;
    told = in.journal->told_name.value_or(std::string());
    disposition = in.journal->disposition;
    const auto prot = protected_keepsake(*in.journal);
    for (std::size_t i = 0; i < in.journal->keepsakes.size(); ++i) {
      keepsakes.push_back(shown(in.journal->keepsakes[i], prot && *prot == i));
    }
  }
  for (const Keepsake& k : in.older) older.push_back(shown(k, false));
  const auto lines = [](const std::vector<JobLine>& v) {
    json a = json::array();
    for (const JobLine& l : v) a.push_back({{"id", l.id}, {"who", l.who}, {"text", l.text}, {"when", l.when}});
    return a;
  };
  json checks = json::array();
  for (const CheckOffer& c : in.checks) checks.push_back({{"key", c.key}, {"meaning", c.meaning}});
  // The rules on others are asked only of a job that holds some: a talk between NPCs, one of them seen to die, or a
  // memory of one.
  const auto someone = [&](const JobLine& l) {
    return l.type == "death" && std::any_of(l.actors.begin(), l.actors.end(), [&](const std::string& a) {
             return std::any_of(in.others.begin(), in.others.end(),
                                [&](const auto& o) { return a == "persona:" + o.first; });
           });
  };
  const bool others =
      std::any_of(in.notes.begin(), in.notes.end(), [&](const JobLine& l) { return l.exchange || someone(l); }) ||
      (in.journal && std::any_of(in.journal->keepsakes.begin(), in.journal->keepsakes.end(),
                                 [](const Keepsake& k) { return !about_npc(k).empty(); })) ||
      std::ranges::any_of(in.older, [](const Keepsake& k) { return !about_npc(k).empty(); });
  const json context = {{"name", in.name},
                        {"others", others},
                        {"brief", in.brief},
                        {"honesty", in.honesty},
                        {"gist", in.gist},
                        {"road", in.road},
                        {"new_world", in.new_world},
                        {"summary", summary},
                        {"keepsakes", keepsakes},
                        {"older", older},
                        {"disposition", disposition},
                        {"disposition_words", disposition_words(static_cast<std::int8_t>(disposition))},
                        {"told_name", told},
                        {"talk_cut", in.talk_cut},
                        {"set_right", !in.by_hand.stays.empty()},
                        {"lines", lines(in.lines)},
                        {"notes", lines(in.notes)},
                        {"context", lines(in.context)},
                        {"checks", checks},
                        {"reminder", std::string(reminder)}};
  try {
    const prompt::Environment env(std::make_shared<const prompt::MemorySource>(std::move(mine)));
    std::vector<proto::Message> out;
    for (const std::string_view part : kParts) {
      for (const prompt::Message& m : env.render(std::string(kMemoryFolder) + "/" + std::string(part), context)) {
        proto::Message msg;
        msg.role = m.role == prompt::Role::system ? proto::Role::System
                   : m.role == prompt::Role::user ? proto::Role::User
                                                  : proto::Role::Assistant;
        for (const prompt::Part& pp : m.parts) msg.parts.push_back(proto::Part{pp.text, pp.cache});
        proto::normalise(msg);
        out.push_back(std::move(msg));
      }
    }
    return out;
  } catch (const std::exception& e) {
    return proto::Unexpected{std::string("the memory prompt could not be made: ") + e.what()};
  }
}

json memory_schema() {
  const json id = {{"type", json::array({"string", "null"})}, {"pattern", "^k[0-9]{1,4}$"}};
  json emotions = json::array(), tags = json::array();
  for (const std::string_view e : kKeepsakeEmotions) emotions.push_back(std::string(e));
  for (const std::string_view t : kKeepsakeTags) tags.push_back(std::string(t));
  json weights = json::array();
  for (const WeightWord& w : kWeightWords) weights.push_back(std::string(w.word));
  // MEM §2.3: the model picks the feeling and at most two tags from closed lists; code sets type, actors, place and
  // keys from what `refs` cites, so none of them is asked.
  const json keepsake = {
      {"type", "object"},
      {"additionalProperties", false},
      {"required",
       json::array({"id", "text", "basis", "weight", "about", "emotion", "tags", "subjects", "refs", "check_key"})},
      {"properties",
       {{"id", id},
        {"text", {{"type", "string"}, {"maxLength", 200}}},
        {"basis", {{"enum", json::array({"said", "seen", "heard"})}}},
        {"weight", {{"enum", weights}}},
        {"about", {{"enum", json::array({"tarnished", "self", "world", "other"})}}},
        {"emotion", {{"enum", emotions}}},
        {"tags", {{"type", "array"}, {"maxItems", kKeepsakeTagsMax}, {"items", {{"enum", tags}}}}},
        {"subjects",
         {{"type", "array"}, {"maxItems", kSubjectsMax}, {"items", {{"type", "string"}, {"maxLength", kSubjectBytes}}}}},
        {"refs",
         {{"type", "array"}, {"maxItems", 4}, {"items", {{"type", "string"}, {"pattern", "^[LNC][0-9]{1,3}$"}}}}},
        {"check_key", {{"type", json::array({"string", "null"})}, {"maxLength", 32}}}}}};
  return {
      {"type", "object"},
      {"additionalProperties", false},
      {"required", json::array({"summary", "keep", "over", "keepsakes", "told_name", "disposition_delta", "feeling"})},
      {"properties",
       {{"summary", {{"type", "string"}, {"maxLength", 900}}},
        {"keep",
         {{"type", "array"},
          {"maxItems", 8 + kOthersMax},
          {"items", {{"type", "string"}, {"pattern", "^k[0-9]{1,4}$"}}}}},
        {"over",
         {{"type", "array"}, {"maxItems", 6}, {"items", {{"type", "string"}, {"pattern", "^k[0-9]{1,4}$"}}}}},
        {"keepsakes", {{"type", "array"}, {"maxItems", 10}, {"items", keepsake}}},
        {"told_name", {{"type", json::array({"string", "null"})}, {"maxLength", 32}}},
        {"disposition_delta", {{"enum", json::array({-1, 0, 1})}}},
        {"feeling", {{"type", json::array({"string", "null"})}, {"maxLength", 200}}}}}};
}

}  // namespace en::core
