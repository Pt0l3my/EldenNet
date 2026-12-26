// What a persona has just seen (witnessed.hpp; MEM §1.4).
#include "en/core/witnessed.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <type_traits>
#include <utility>
#include <variant>

#include "en/augur/audience.hpp"  // audience_size

namespace en::core {

namespace {

constexpr std::string_view kAgo = "a moment ago ";
constexpr std::string_view kCloseBy = " close by";

std::string count_word(std::size_t n) {
  constexpr std::array<std::string_view, 11> kWords = {"no",   "one", "two",   "three", "four", "five",
                                                       "six",  "seven", "eight", "nine",  "ten"};
  return std::string(n < kWords.size() ? kWords[n] : std::string_view("many"));
}

bool is_player(const augur::ActorRef& a) { return a.kind == augur::ActorRef::Kind::Player; }

// The event is about persona p itself: its own state is the "you, now" line's (NPC §7.3), never a "just now" line.
bool about(const augur::Event& ev, augur::PersonaId p) {
  const auto is = [&](const augur::ActorRef& a) { return a.kind == augur::ActorRef::Kind::Persona && a.id == p.index; };
  if ((ev.subject && is(*ev.subject)) || (ev.object && is(*ev.object))) return true;
  return std::visit(
      [&](const auto& k) {
        using K = std::decay_t<decltype(k)>;
        if constexpr (std::is_same_v<K, augur::Struck>) {
          return is(k.vic) || (k.att && is(*k.att));
        } else if constexpr (std::is_same_v<K, augur::Engaged> || std::is_same_v<K, augur::Disengaged>) {
          return is(k.subject) || is(k.opponent);
        } else if constexpr (std::is_same_v<K, augur::AllyDied> || std::is_same_v<K, augur::CritLanded>) {
          return is(k.victim);
        } else if constexpr (std::is_same_v<K, augur::FoeKilled>) {
          return is(k.victim) || is(k.by);
        } else {
          return false;
        }
      },
      ev.kind);
}

// Whose fall the event is, and the characters whose fight it tells: a fall told leaves the rest of its fight untold.
std::optional<std::uint64_t> fallen(const augur::Event& ev) {
  const auto who = fallen_one(ev);
  return who ? std::optional<std::uint64_t>(who->handle.raw) : std::nullopt;
}

// What a fall's line adds for one who tells the living from those who live in death.
std::string_view life_words(Life life) noexcept {
  switch (life) {
    case Life::Living:
      return ", one of the living";
    case Life::InDeath:
      return ", one of those who live in death";
    case Life::Unsaid:
      break;
  }
  return {};
}

bool fights(const augur::Event& ev, const std::set<std::uint64_t>& dead) {
  const auto is = [&](const augur::ActorRef& a) { return !is_player(a) && dead.count(a.handle.raw) != 0; };
  if (const auto* s = std::get_if<augur::Struck>(&ev.kind)) return is(s->vic) || (s->att && is(*s->att));
  if (const auto* e = std::get_if<augur::Engaged>(&ev.kind)) return is(e->subject) || is(e->opponent);
  if (const auto* d = std::get_if<augur::Disengaged>(&ev.kind)) return is(d->subject) || is(d->opponent);
  if (const auto* c = std::get_if<augur::CritLanded>(&ev.kind)) return is(c->victim);
  return false;
}

}  // namespace

std::optional<augur::ActorRef> fallen_one(const augur::Event& ev) {
  if (const auto* a = std::get_if<augur::AllyDied>(&ev.kind)) return a->victim;
  if (const auto* f = std::get_if<augur::FoeKilled>(&ev.kind)) return f->victim;
  if (std::holds_alternative<augur::KilledNear>(ev.kind)) return ev.subject;
  return std::nullopt;
}

std::string seen_line(const augur::Event& ev, const ActorNamer& name, std::size_t kills, std::string_view bar) {
  const auto named = [&](const augur::ActorRef& a) { return name ? name(a) : std::string(); };
  return std::visit(
      [&](const auto& k) -> std::string {
        using K = std::decay_t<decltype(k)>;
        if constexpr (std::is_same_v<K, augur::Struck>) {
          if (!k.att) return {};
          const std::string att = named(*k.att), vic = named(k.vic);
          if (is_player(*k.att)) {
            return vic.empty() ? "the Tarnished is trading blows close by"
                               : "the Tarnished is trading blows with " + vic + " close by";
          }
          if (is_player(k.vic)) {
            if (!k.hard) return {};
            return att.empty() ? "the Tarnished just took a heavy blow"
                               : att + " just dealt the Tarnished a heavy blow";
          }
          return att.empty() || vic.empty() ? std::string() : att + " and " + vic + " are trading blows close by";
        } else if constexpr (std::is_same_v<K, augur::Engaged>) {
          const std::string who = named(k.subject), on = named(k.opponent);
          if (is_player(k.opponent)) {
            return who.empty() ? "the Tarnished was just set upon nearby"
                               : who + " just attacked the Tarnished nearby";
          }
          return who.empty() || on.empty() ? std::string() : who + " just attacked " + on + " nearby";
        } else if constexpr (std::is_same_v<K, augur::Disengaged>) {
          if (!k.fled || !is_player(k.opponent)) return {};
          const std::string who = named(k.subject);
          return "the Tarnished just broke away from " + (who.empty() ? std::string("a fight") : who);
        } else if constexpr (std::is_same_v<K, augur::KilledNear>) {
          const std::string who = ev.subject ? named(*ev.subject) : std::string();
          if (kills > 1) {
            return "the Tarnished just killed " + count_word(kills) +
                   (who.empty() ? std::string(" foes nearby") : " nearby, the last " + who);
          }
          return "the Tarnished just killed " + (who.empty() ? std::string("a foe") : who) + " nearby";
        } else if constexpr (std::is_same_v<K, augur::CritLanded>) {
          const std::string who = named(k.victim);
          return "the Tarnished just struck " + (who.empty() ? std::string() : who + " ") + "a crushing blow";
        } else if constexpr (std::is_same_v<K, augur::AllyDied>) {
          const std::string who = named(k.victim);
          return who.empty() ? std::string() : who + " just fell nearby";
        } else if constexpr (std::is_same_v<K, augur::MountChanged>) {
          return k.riding ? "the Tarnished just rode up on a spectral steed"
                          : "the Tarnished just stepped down from a spectral steed";
        } else if constexpr (std::is_same_v<K, augur::FoeKilled>) {
          const std::string by = named(k.by), who = named(k.victim);
          if (by.empty()) return who.empty() ? std::string() : who + " just fell nearby";
          return by + " just killed " + (who.empty() ? std::string("someone") : who) + " nearby";
        } else if constexpr (std::is_same_v<K, augur::BossFightEnded>) {
          if (k.outcome != augur::BossOutcome::Victory) return {};
          std::string line = "the Tarnished just brought down a great foe nearby", who;
          std::vector<std::uint32_t> told;  // one with two bars, one after the other, is told once
          for (const augur::BossRef& r : k.bars) {
            if (r.boss.kind != augur::ActorRef::Kind::Persona) continue;
            if (std::find(told.begin(), told.end(), r.boss.id) != told.end()) continue;
            told.push_back(r.boss.id);
            if (const std::string n = named(r.boss); !n.empty()) who += (who.empty() ? "" : " and ") + n;
          }
          if (!who.empty()) return line + ", " + who;
          return bar.empty() ? line : line + ", by the name of " + std::string(bar);
        } else {
          return {};
        }
      },
      ev.kind);
}

std::string aged_line(std::string_view line) {
  std::string out(line);
  if (out.empty() || out.starts_with(kAgo)) return out;
  if (const auto at = out.find(" just "); at != std::string::npos) out.erase(at, 5);
  for (const auto& [now, then] : {std::pair{" is trading ", " was trading "}, {" are trading ", " were trading "},
                                  {"there is fighting", "there was fighting"}, {" has broken out ", " broke out "}}) {
    if (const auto at = out.find(now); at != std::string::npos) out.replace(at, std::string_view(now).size(), then);
  }
  return std::string(kAgo) + out;
}

std::string late_line(std::string_view fall) {
  constexpr std::string_view kJust = "the Tarnished just brought down a great foe nearby";
  if (!fall.starts_with(kJust)) return {};
  return "since you last stood beside them, the Tarnished has brought down a great foe" +
         std::string(fall.substr(kJust.size()));
}

bool companions_moment(const Deed& d) noexcept {
  return d.late || std::holds_alternative<augur::PlaceEntered>(d.ev.kind) ||
         std::holds_alternative<augur::ConversationEnded>(d.ev.kind);
}

void Deeds::add(Deed d) {
  if ((d.line.empty() && !d.visit) || augur::audience_size(d.ev) == 0) return;
  deeds_.push_back(std::move(d));
  while (deeds_.size() > kDeedsMax) deeds_.pop_front();
}

void Deeds::forget(augur::PersonaId persona) {
  for (Deed& d : deeds_) augur::leave_audience(d.ev, persona);
}

void Deeds::let_go(const augur::EventId& deed, augur::PersonaId persona) {
  for (Deed& d : deeds_) {
    if (d.ev.id == deed) augur::leave_audience(d.ev, persona);
  }
}

void Deeds::expire(Mono now) {
  std::erase_if(deeds_, [&](const Deed& d) { return now >= d.at + kDeedKeptMs; });
  std::erase_if(fell_, [&](const Fell& f) { return now >= f.at + kDeedKeptMs; });
}

void Deeds::fell(proto::ChrHandle who, Life life, Mono at) {
  std::erase_if(fell_, [&](const Fell& f) { return f.who == who; });
  if (life == Life::Unsaid) return;
  fell_.push_back(Fell{who, life, at});
  while (fell_.size() > kFellMax) fell_.pop_front();
}

Life Deeds::life_of(proto::ChrHandle who) const noexcept {
  const auto it = std::find_if(fell_.begin(), fell_.end(), [&](const Fell& f) { return f.who == who; });
  return it != fell_.end() ? it->life : Life::Unsaid;
}

std::vector<JustNow> seen_lately(augur::PersonaId p, Mono now, const augur::KStore& live, const Deeds& deeds,
                                 const ActorNamer& name, bool sees, bool tells_dead) {
  struct Seen {
    const augur::Event* ev;
    Mono at;
  };
  std::vector<Seen> events;
  const auto take = [&](const augur::Event& ev, Mono at) {
    const bool there = sees ? augur::seen_by(ev, p) : augur::visible_to(ev, p);  // one who cannot see goes by ear anyway
    if (ev.confidence + 1e-6f >= kJustNowConfidence && there && !about(ev, p)) events.push_back(Seen{&ev, at});
  };
  for (const augur::KEntry& e : live.entries()) {
    if (now < e.expires) take(e.event, e.t_last);
  }
  std::set<std::uint64_t> bosses;  // a great foe felled: its own kill is the same deed
  for (const Deed& d : deeds.deeds()) {
    const auto* b = std::get_if<augur::BossFightEnded>(&d.ev.kind);
    if (b == nullptr || d.late || now >= d.at + kDeedKeptMs) continue;
    take(d.ev, d.at);
    for (const augur::BossRef& r : b->bars) bosses.insert(r.boss.handle.raw);
  }
  std::stable_sort(events.begin(), events.end(), [](const Seen& a, const Seen& b) {
    return a.at != b.at ? a.at > b.at : a.ev->priority < b.ev->priority;
  });
  // The falls first: a kill says its victim's fall, and either says the end of its fight.
  std::set<std::uint64_t> dead, killed;
  std::vector<const augur::Event*> kills;
  for (const Seen& s : events) {
    const auto who = fallen(*s.ev);
    if (!who) continue;
    dead.insert(*who);
    if (!std::holds_alternative<augur::AllyDied>(s.ev->kind)) killed.insert(*who);
    if (std::holds_alternative<augur::KilledNear>(s.ev->kind) && bosses.count(*who) == 0) kills.push_back(s.ev);
  }
  std::vector<JustNow> out;
  for (const Deed& d : deeds.deeds()) {  // a companion's own two moments, told as they were noted
    if (!companions_moment(d) || now >= d.at + kDeedKeptMs || !augur::seen_by(d.ev, p)) continue;
    const bool aged = !d.late && now - d.at > kJustNowMs;
    out.push_back(JustNow{aged ? aged_line(d.line) : d.line, d.at, d.ev.priority, {d.ev.id}});
  }
  if (!sees) {
    // What is heard of all of it: a fight that goes on, of one who has not fallen, else its end.
    JustNow line;
    for (const Seen& s : events) {
      const bool over = fallen(*s.ev) || std::holds_alternative<augur::BossFightEnded>(s.ev->kind);
      std::string_view said;
      if (over) {
        said = "there was fighting nearby, and it has stopped";
      } else if (!fights(*s.ev, dead)) {
        if (std::holds_alternative<augur::Engaged>(s.ev->kind)) said = "fighting has just broken out nearby";
        if (std::holds_alternative<augur::Struck>(s.ev->kind)) said = "there is fighting close by";
      }
      if (said.empty()) continue;
      line.events.push_back(s.ev->id);
      // The newest first; but a fight that goes on is what is heard, whoever fell in it.
      if (line.text.empty() || (!over && line.text.find("stopped") != std::string::npos)) {
        line.text = now - s.at > kJustNowMs ? aged_line(said) : std::string(said);
        line.at = s.at;
        line.priority = s.ev->priority;
      }
    }
    if (!line.text.empty()) out.push_back(std::move(line));
    return out;
  }
  for (const Seen& s : events) {
    const auto who = fallen(*s.ev);
    if (who && std::holds_alternative<augur::AllyDied>(s.ev->kind) && killed.count(*who) != 0) continue;
    if (fights(*s.ev, dead)) continue;
    JustNow line;
    if (std::holds_alternative<augur::KilledNear>(s.ev->kind)) {
      if (kills.empty() || kills.front() != s.ev) continue;  // the newest stands for them all
      line.text = seen_line(*s.ev, name, kills.size());
      for (const augur::Event* k : kills) line.events.push_back(k->id);
    } else {
      const auto fall = std::find_if(deeds.deeds().begin(), deeds.deeds().end(),
                                     [&](const Deed& d) { return d.ev.id == s.ev->id; });
      line.text = seen_line(*s.ev, name, 1, fall != deeds.deeds().end() ? std::string_view(fall->about)
                                                                        : std::string_view());
      line.events.push_back(s.ev->id);
    }
    if (line.text.empty()) continue;
    // One the Tarnished only struck is said to stand: else it is taken for dead, beside a death (WHY§1633) or when the
    // Tarnished asks whether it was seen to die (Lore's e398).
    if (const auto* blow = std::get_if<augur::Struck>(&s.ev->kind);
        blow != nullptr && blow->att && is_player(*blow->att) && name && !name(blow->vic).empty() &&
        line.text.ends_with(kCloseBy)) {
      line.text.replace(line.text.size() - kCloseBy.size(), kCloseBy.size(), ", who still stands");
    }
    // Of many with no name for the last one, nothing shows which of them it would be said of.
    if (const auto one = tells_dead ? fallen_one(*s.ev) : std::nullopt;
        one && (line.events.size() == 1 || (name && !name(*one).empty()))) {
      line.text += life_words(deeds.life_of(one->handle));
    }
    if (now - s.at > kJustNowMs) line.text = aged_line(line.text);
    line.at = s.at;
    line.priority = s.ev->priority;
    // Two of a kind read as one: "a castle soldier just turned on the Tarnished nearby".
    if (std::any_of(out.begin(), out.end(), [&](const JustNow& o) { return o.text == line.text; })) continue;
    out.push_back(std::move(line));
  }
  return out;
}

std::vector<std::string> just_now_lines(std::vector<JustNow> heard, std::vector<JustNow> seen,
                                        const augur::EventId* moment) {
  std::vector<JustNow> all = std::move(heard);
  std::move(seen.begin(), seen.end(), std::back_inserter(all));
  const auto tells = [&](const JustNow& l) {
    return moment != nullptr && std::find(l.events.begin(), l.events.end(), *moment) != l.events.end();
  };
  std::stable_sort(all.begin(), all.end(), [&](const JustNow& a, const JustNow& b) {
    if (tells(a) != tells(b)) return tells(a);
    return a.at != b.at ? a.at > b.at : a.priority < b.priority;
  });
  std::vector<std::string> out;
  for (JustNow& l : all) {
    if (out.size() >= kJustNowMax) break;
    out.push_back(std::move(l.text));
  }
  return out;
}

}  // namespace en::core
