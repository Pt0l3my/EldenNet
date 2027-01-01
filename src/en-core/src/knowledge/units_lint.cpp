// The knowledge files' lints and the unlock golden (units_lint.hpp; proposal 0006 §9.3, §9.4).
#include "en/core/units_lint.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <set>

#include <toml.hpp>

#include "../content/schema.hpp"     // words_of
#include "en/core/dialogue_prompt.hpp"  // the block's cap
#include "en/core/speech_content.hpp"  // kLightPath
#include "en/core/speech_lint.hpp"  // lint_words
#include "en/prompt/messages.hpp"
#include "../content/wording.hpp"  // proper_words
#include "word_forms.hpp"          // same_word

namespace en::core {

namespace {

constexpr std::array<std::string_view, 6> kStale = {"still alive", "still lives", "still stands",
                                                    "still holds", "not yet",     "has yet to"};  // MEM §12.8
constexpr std::array<std::string_view, 3> kWitness = {"saw", "watched", "witnessed"};            // W7
constexpr std::array<std::string_view, 4> kSecondPerson = {"you", "your", "yours", "yourself"};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

bool has_word(const std::vector<std::string>& words, std::string_view w) {
  return std::find(words.begin(), words.end(), w) != words.end();
}

// O207's floors: what a chain asks is what each of its levels asks (`&&`); a level asks what every one of its criteria
// asks (`||`); a level without criteria asks nothing.
void ask_both(Knowledge::Asks& a, const Knowledge::Asks& b) {
  std::vector<std::size_t> flags;
  std::set_union(a.flags.begin(), a.flags.end(), b.flags.begin(), b.flags.end(), std::back_inserter(flags));
  a = {std::max(a.runes, b.runes), std::move(flags), a.place || b.place, a.event || b.event};
}
void ask_either(Knowledge::Asks& a, const Knowledge::Asks& b) {
  std::vector<std::size_t> flags;
  std::set_intersection(a.flags.begin(), a.flags.end(), b.flags.begin(), b.flags.end(), std::back_inserter(flags));
  a = {std::min(a.runes, b.runes), std::move(flags), a.place && b.place, a.event && b.event};
}

struct UnitLint {
  const Knowledge& k;
  std::span<const LintState> states;
  const UnitLintOptions& options;
  std::vector<UnitFinding> out;
  std::vector<WorldView> views;
  std::vector<std::string> names;  // the words of the personas' names (O196), each known to KN8
  std::set<std::string> held;      // the library texts somebody holds at some state (KN18), by held_key

  void add(const char* rule, LintLevel level, const std::string& file, std::size_t line, std::string words) {
    UnitFinding f{rule, level, file, line, std::move(words)};
    if (std::find(out.begin(), out.end(), f) == out.end()) out.push_back(std::move(f));
  }

  // Every rule here reads a memory term in the unit's favour (proposal 0008 §3 rule 2): such a term only narrows,
  // so what the lints find is found for the most a memory could open.
  bool open(const Criteria& c, std::size_t reader, std::size_t state, const WorldView& view, std::uint8_t spoiler) const {
    return k.criteria(c, reader, states[state].state, view, spoiler, {}, kRecallFavour).open;
  }

  // A level that holds whatever the playthrough: one of its criteria is `true`, or reads memory terms alone.
  bool always(const Criteria& c) const {
    for (std::size_t i = 0; i < c.source.size(); ++i) {
      if (c.source[i] == "true" || k.unconditional(c, i)) return true;
    }
    return false;
  }
  static std::uint8_t most(const Criteria& c) {
    std::uint8_t m = 0;
    for (const std::uint8_t r : c.reads) m = std::max(m, r);
    return m;
  }

  // KN16: shut in the game for good, whatever the fixture states show, by a step nothing reads.
  void shut(const Knowledge::Shut& by, const std::string& file, std::size_t line, const std::string& what) {
    const auto list = [&](const std::vector<std::size_t>& steps) {
      std::string words;
      for (const std::size_t f : steps) words += (words.empty() ? "" : ", ") + k.catalogue().flags[f].alias;
      return words;
    };
    if (!by.not_yet.empty()) {
      add("KN16", LintLevel::Warn, file, line, what + " in the game: it asks \"not yet\" of a step with no number: " + list(by.not_yet));
    }
    if (!by.named.empty()) {
      add("KN16", LintLevel::Warn, file, line,
          what + " in the game: at spoiler 2 or more its condition and its stage's may name no step without a number: " + list(by.named));
    }
  }

  // KN5 (its own criteria), KN6 and KN16, for one level. `above`: the highest spoiler of the levels it stands in.
  void level(const Criteria& c, std::uint8_t spoiler, const std::string& file, std::size_t line, const std::string& at,
             std::size_t reader, std::uint8_t above = 0) {
    if (spoiler < most(c)) add("KN5", LintLevel::Error, file, line, at + ".spoiler: lower than the flags and world stages its criteria read");
    // KN12 (O207): a place reached asks the event that opens its part of the game, from knowledge/floors.toml.
    for (std::size_t i = 0; i < c.programs.size(); ++i) {
      for (const std::string& region : k.ungated(c, i)) {
        add("KN12", LintLevel::Report, file, line,
            at + ".when[" + std::to_string(i) + "]: reached('" + region + "') waits for its gate in knowledge/floors.toml (O207)");
      }
    }
    shut(k.shut_for_good(c, std::max(spoiler, above), reader), file, line, at + ".when: never opens");
    if (!options.release || spoiler < 2) return;
    for (std::size_t i = 0; i < c.programs.size(); ++i) {
      for (const std::size_t f : k.flags_read(c, i)) {
        if (k.catalogue().read(f, Realm::Game)) continue;  // O209: an id from research is read, verified or not
        add("KN6", LintLevel::Report, file, line, at + ".when[" + std::to_string(i) + "]: inert in game, a flag it reads not read there (O209: no id yet, or a test alias)");
        break;
      }
    }
  }

  // KN12 (O207): a unit of spoiler 2 or more opens on its level's floor (knowledge/floors.toml) and its own place
  // reached or its event seen, asked somewhere on its chain; where the floor says so, its event seen opens it alone.
  // A step of a character's own story is an event as a boss's fall is: it has happened (O235). Reported where the
  // unit's spoiler is set: at its part, or at a version that raises it.
  const KnowledgeFiles::Floor* floor_of(std::uint8_t spoiler) const {
    const KnowledgeFiles::Floor* best = nullptr;
    for (const auto& f : k.knowledge_files().floors) {
      if (f.spoiler <= spoiler && (best == nullptr || f.spoiler > best->spoiler)) best = &f;
    }
    return best;
  }
  Knowledge::Asks level_asks(const Criteria& c) const {
    if (!c.given || c.programs.empty()) return {};
    Knowledge::Asks out = k.asks(c, 0);
    for (std::size_t i = 1; i < c.programs.size(); ++i) ask_either(out, k.asks(c, i));
    return out;
  }
  void floors(const Criteria& parent, const KnPart& p, const std::string& file) {
    if (k.knowledge_files().floors.empty()) return;
    Knowledge::Asks chain = level_asks(parent);
    ask_both(chain, level_asks(p.when));
    for (const KnVersion& v : p.versions) {
      const KnowledgeFiles::Floor* floor = floor_of(v.spoiler);
      if (floor == nullptr) continue;
      Knowledge::Asks a = chain;
      ask_both(a, level_asks(v.when));
      if (floor->event_opens && a.event) continue;
      std::vector<std::string> lacks;
      if (a.runes < floor->runes) lacks.push_back("runes >= " + std::to_string(floor->runes));
      for (const std::string& alias : floor->flags) {
        const auto f = k.catalogue().find(alias);
        if (!f || !std::binary_search(a.flags.begin(), a.flags.end(), *f)) lacks.push_back("flag('" + alias + "')");
      }
      if (!a.place && !a.event) lacks.emplace_back("a place reached or an event seen");
      if (lacks.empty()) continue;
      std::string words;
      for (const std::string& l : lacks) words += (words.empty() ? "" : ", ") + l;
      const bool raised = v.spoiler > p.spoiler;
      add("KN12", LintLevel::Error, file, raised ? v.line : p.line,
          (raised ? v.at : p.at) + ": spoiler " + std::to_string(v.spoiler) +
              (floor->event_opens ? " opens on its floor with its place reached, or on its event seen"
                                  : " opens on its floor with its place reached or its event seen") +
              " (O207); its chain lacks " + words);
    }
  }

  // KN8, for one text. `kind`: 'l' the library's, 'k' a known segment's, 's' a self segment's, 'n' a news line.
  // 'i' is a library text's `inside`: told to one who is in the thing, so it holds the second person. 'f' is a great
  // foe's title or line (O216), for the player: impersonal, as the library's, and named by its own field. 'b' is a
  // line of a character's own profile (NPC §4.5): "You know:" introduces it, so it may speak to the character. 't' is
  // one of a library text's tales or other wordings, as impersonal as the text. 'a' is a known segment of mode "asked" (B106): what its
  // speaker would say of themselves, so it speaks to them; and so do the one on how they first met the Tarnished
  // ("met_first", V45), which is found by topic, and the one on what they gave them ("gave", B217), by its name.
  void wording(const std::string& text, char kind, const std::vector<std::string>& lexicon, const std::string& file, std::size_t line,
               const std::string& where) {
    const std::string at = kind == 'i' ? where + ".inside" : kind == 'f' || kind == 't' ? where : where + ".text";
    const std::vector<std::string> words = lint_words(text);
    const std::string low = lower(text);
    for (const std::string& w : wording::proper_words(text)) {
      const std::span<const std::string> pub = k.public_lexicon();
      const bool known = std::find(lexicon.begin(), lexicon.end(), w) != lexicon.end() ||
                         std::find(pub.begin(), pub.end(), w) != pub.end() ||
                         std::find(options.public_lexicon.begin(), options.public_lexicon.end(), w) !=
                             options.public_lexicon.end() ||
                         std::find(names.begin(), names.end(), w) != names.end();
      if (!known) {
        add("KN8", LintLevel::Error, file, line,
            at + ": a capitalised word is in neither its lexicon nor the public one (W6): " + w);
        break;
      }
    }
    if (kind == 'l' || kind == 'k' || kind == 'f' || kind == 't') {
      for (const std::string_view w : kSecondPerson) {
        if (has_word(words, w)) {
          add("KN8", LintLevel::Error, file, line, at + ": is impersonal, with no second person");
          break;
        }
      }
    }
    if (kind == 'i' || kind == 'a') {
      const bool second = std::any_of(kSecondPerson.begin(), kSecondPerson.end(), [&](std::string_view w) { return has_word(words, w); });
      if (!second) add("KN8", LintLevel::Error, file, line, at + (kind == 'a' ? ": is about its speaker, in the second person"
                                                                                 : ": speaks to the one inside, in the second person"));
    }
    if (kind == 'n') {
      for (const std::string_view w : kWitness) {
        if (has_word(words, w)) add("KN8", LintLevel::Error, file, line, at + ": a news line holds no witness verb (W7)");
      }
      if (low.find("the tarnished") != std::string::npos || low.find("by your hand") != std::string::npos) {
        add("KN8", LintLevel::Error, file, line, at + ": a news line names no doer (W7)");
      }
      if (std::any_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        add("KN8", LintLevel::Error, file, line, at + ": a news line holds no number (W7)");
      }
    }
    // A foe's line is a dated record of its moment for the player's page, and never reaches a prompt: what held then
    // stays true of then, as a persona's Journey line does (O213).
    for (const std::string_view phrase : kStale) {
      if (kind != 'f' && low.find(phrase) != std::string::npos) {
        add("KN8", LintLevel::Error, file, line, at + ": says a later event has not happened (the stale-safe list, W7)");
        break;
      }
    }
    if (has_word(words, "quest") || has_word(words, "quests")) add("KN8", LintLevel::Error, file, line, at + ": holds a banned word (W7)");
  }

  // KN5 for the library's region() (O198): a place entry may open on its own region, and only ground of spoiler 1 at
  // most: standing in a place never opens a reveal.
  void own_region(const Criteria& c, std::uint8_t spoiler, const std::string& file, std::size_t line, const std::string& at) {
    if (spoiler < 2) return;
    for (std::size_t i = 0; i < c.programs.size(); ++i) {
      if (k.reads_region(c, i)) {
        add("KN5", LintLevel::Error, file, line,
            at + ".when[" + std::to_string(i) + "]: region() opens library ground of spoiler 1 at most (O198)");
      }
    }
  }
  // KN3, KN4, KN5's own criteria, KN6 and KN8 for the parts of one entry or segment, read by `reader`.
  void parts(const std::vector<KnPart>& ps, const Criteria& parent, std::uint8_t parent_spoiler, std::size_t reader, char kind,
             const std::vector<std::string>& lexicon, const std::string& file) {
    for (const KnPart& p : ps) {
      if (p.when.given) level(p.when, p.spoiler, file, p.line, p.at, reader, parent_spoiler);
      if (kind != 'n') floors(parent, p, file);
      if (kind == 'l') own_region(p.when, std::max(parent_spoiler, p.spoiler), file, p.line, p.at);
      std::vector<std::string> part_lexicon = lexicon;
      part_lexicon.insert(part_lexicon.end(), p.lexicon.begin(), p.lexicon.end());
      for (const KnVersion& v : p.versions) {
        if (v.when.given) level(v.when, v.spoiler, file, v.line, v.at, reader, std::max(parent_spoiler, p.spoiler));
        if (kind == 'l') own_region(v.when, std::max({parent_spoiler, p.spoiler, v.spoiler}), file, v.line, v.at);
        std::vector<std::string> lx = part_lexicon;
        lx.insert(lx.end(), v.lexicon.begin(), v.lexicon.end());
        wording(v.text, kind, lx, file, v.line, v.at);
        if (!v.inside.empty()) wording(v.inside, 'i', lx, file, v.line, v.at);
        for (std::size_t i = 0; i < v.tales.size(); ++i) wording(v.tales[i], 't', lx, file, v.line, v.at + ".tales[" + std::to_string(i) + "]");
        for (std::size_t i = 0; i < v.said.size(); ++i) wording(v.said[i], 't', lx, file, v.line, v.at + ".said[" + std::to_string(i) + "]");
      }
      // The world stages the versions name: each is also turned off (as W10 turns an awaited one off).
      std::set<std::size_t> named;
      for (const KnVersion& v : p.versions) {
        for (std::size_t i = 0; i < v.when.programs.size(); ++i) {
          for (const std::size_t x : k.stages_read(v.when, i)) named.insert(x);
        }
      }
      std::vector<bool> holds_somewhere(p.versions.size(), false);
      for (std::size_t s = 0; s < states.size(); ++s) {
        std::vector<std::optional<std::size_t>> variants = {std::nullopt};
        for (const std::size_t x : named) {
          if (x < views[s].stages.size() && views[s].stages[x] == Tri::T) variants.emplace_back(x);
        }
        for (const auto& off : variants) {
          WorldView view = views[s];
          if (off) view.stages[*off] = Tri::F;
          const std::string where = " at " + states[s].name + (off ? " with " + k.stages()[*off].id + " off" : "");
          const std::uint8_t spoiler = std::max(parent_spoiler, p.spoiler);
          const bool parent_open = open(parent, reader, s, view, spoiler);
          const bool part_open = open(p.when, reader, s, view, spoiler);
          if (p.when.given && part_open && !parent_open) {
            add("KN3", LintLevel::Warn, file, p.line, p.at + ".when: holds" + where + ", where its parent is closed");
          }
          std::optional<std::size_t> first, last;
          for (std::size_t vi = 0; vi < p.versions.size(); ++vi) {
            const KnVersion& v = p.versions[vi];
            if (!open(v.when, reader, s, view, std::max(spoiler, v.spoiler))) continue;
            if (!(parent_open && part_open)) {
              if (p.versioned && !always(v.when)) {
                add("KN3", LintLevel::Warn, file, v.line, v.at + ".when: holds" + where + ", where its part is closed");
              }
              continue;
            }
            if (!off) holds_somewhere[vi] = true;
            if (!first) first = vi;
            last = vi;
          }
          if (!p.versioned || !(parent_open && part_open)) continue;
          if (!last && !p.silent) {
            add("KN4", LintLevel::Warn, file, p.line,
                p.at + ": is open" + where + " and no version holds (a gap; declare silent = true if it is meant)");
          }
          if (last) {
            for (std::size_t vi = *first; vi < *last; ++vi) {
              const bool earlier = open(p.versions[vi].when, reader, s, view, std::max(spoiler, p.versions[vi].spoiler));
              if (earlier && p.versions[*last].spoiler < p.versions[vi].spoiler) {
                add("KN4", LintLevel::Warn, file, p.versions[*last].line,
                    p.versions[*last].at + ": wins" + where + " over an earlier version of a higher spoiler (their order?)");
              }
            }
          }
        }
      }
      if (!p.versioned) continue;
      for (std::size_t vi = 0; vi < p.versions.size(); ++vi) {
        if (!holds_somewhere[vi]) add("KN4", LintLevel::Warn, file, p.versions[vi].line, p.versions[vi].at + ": holds at no fixture state");
      }
    }
  }

  void library() {
    const KnowledgeFiles& files = k.knowledge_files();
    for (const LoreEntry& e : files.entries) {
      level(e.when, e.spoiler, e.file, e.line, e.at, Knowledge::kLand);
      own_region(e.when, e.spoiler, e.file, e.line, e.at);
      parts(e.parts, e.when, e.spoiler, Knowledge::kLand, 'l', e.lexicon, e.file);
      for (const KnPart& p : e.parts) {
        for (const KnVersion& v : p.versions) {
          chain_shut({{&e.when, e.spoiler}, {&p.when, std::max(e.spoiler, p.spoiler)}}, std::max({e.spoiler, p.spoiler, v.spoiler}),
                     Knowledge::kLand, e.file, v.line, v.at);
        }
      }
    }
    // KN9: the census's ids no entry holds.
    std::size_t missing = 0;
    for (const std::int64_t id : options.census) {
      const bool held = std::any_of(files.entries.begin(), files.entries.end(), [&](const LoreEntry& e) {
        return std::find(e.ids.begin(), e.ids.end(), id) != e.ids.end();
      });
      if (!held) ++missing;
    }
    if (missing > 0) add("KN9", LintLevel::Report, std::string(kLoreDir), 0, std::to_string(missing) + " census ids have no entry");
  }

  // KN16 for a whole chain: a level that can open for its own spoiler may be shut for a deeper unit below it, since each
  // level of a chain is read at the unit's spoiler (MEM §7.4). Each level comes with the highest spoiler it has been
  // looked at for already.
  void chain_shut(const std::vector<std::pair<const Criteria*, std::uint8_t>>& levels, std::uint8_t spoiler, std::size_t reader,
                  const std::string& file, std::size_t line, const std::string& at) {
    if (spoiler < 2) return;
    for (const auto& [c, seen] : levels) {
      if (seen >= 2 || !k.shut_for_good(*c, seen, reader).empty()) continue;  // named already, at its own table
      shut(k.shut_for_good(*c, spoiler, reader), file, line, at + ": never opens");
    }
  }

  // KN5's chain rule: a unit of an effective spoiler of 1 or more has, somewhere on its chain, no `true` criterion.
  void chain(const std::vector<const Criteria*>& levels, std::uint8_t spoiler, const std::string& file, std::size_t line,
             const std::string& at) {
    if (spoiler == 0) return;
    if (std::all_of(levels.begin(), levels.end(), [&](const Criteria* c) { return always(*c); })) {
      add("KN5", LintLevel::Error, file, line, at + ": a unit of spoiler 1 or more is open at every state: its chain needs a criterion");
    }
  }

  void npc(const NpcKnowledge& n) {
    const KnowledgeFiles& files = k.knowledge_files();
    const auto subject = k.subject(n.npc);
    if (!subject) return;
    // A derived segment stands at its membership's line, in the file that gives the [belongs] (a persona's own).
    const auto file_of = [&](const Segment& seg) -> const std::string& { return n.file_of(seg); };
    for (const Segment& seg : n.segments) {
      level(seg.when, seg.spoiler, file_of(seg), seg.line, seg.at, *subject);
      const char known = seg.mode == UnitMode::Asked || seg.id == "met_first" || seg.id == "gave" ? 'a' : 'k';
      const char kind = seg.bio ? 'b' : seg.block == UnitBlock::Known ? known : seg.block == UnitBlock::Self ? 's' : 'n';
      parts(seg.parts, seg.when, seg.spoiler, *subject, kind, seg.lexicon, n.file);
      if (seg.block == UnitBlock::News) continue;
      for (const KnPart& p : seg.parts) {
        for (const KnVersion& v : p.versions) {
          const std::uint8_t deepest = std::max({seg.spoiler, p.spoiler, v.spoiler});
          chain({&seg.when, &p.when, &v.when}, deepest, n.file, v.line, v.at);
          chain_shut({{&seg.when, seg.spoiler}, {&p.when, std::max(seg.spoiler, p.spoiler)}}, deepest, *subject, n.file, v.line, v.at);
        }
      }
      for (const auto& hide : seg.hides) {
        const bool linked = std::any_of(n.linked.begin(), n.linked.end(), [&](const LinkedUnit& l) {
          return l.entry == hide.first && l.lore_part == hide.second;
        });
        if (!linked) {
          add("KN1", LintLevel::Warn, n.file, seg.line, seg.at + ".over: stands in for a unit this file does not link");
          break;
        }
      }
    }
    for (const LinkedUnit& l : n.linked) {
      const Segment& seg = n.segments[l.segment];
      const LoreEntry& e = files.entries[l.entry];
      const KnPart& p = e.parts[l.lore_part];
      for (const KnVersion& v : p.versions) {
        std::vector<const Criteria*> levels = {&seg.when, &e.when, &p.when, &v.when};
        std::uint8_t spoiler = std::max({seg.spoiler, e.spoiler, p.spoiler, v.spoiler});
        if (l.part != kNoPart) {
          levels.push_back(&seg.parts[l.part].when);
          spoiler = std::max(spoiler, seg.parts[l.part].spoiler);
        }
        chain(levels, spoiler, file_of(seg), seg.line, seg.at + ".link");
        const std::uint8_t of_entry = std::max({e.spoiler, p.spoiler, v.spoiler});
        chain_shut({{&seg.when, seg.spoiler}, {&e.when, of_entry}, {&p.when, of_entry}, {&v.when, of_entry}}, spoiler, *subject,
                   file_of(seg), seg.line, seg.at + ".link");
      }
    }
    // KN7: what is open together. Words are counted by spaces, as the schema's caps and block 3's cut in play count
    // them (WHY§1243): a hyphenated word is one.
    // KN21: a turn has room for ten lines, and a character's own stand in every one of them. Whoever holds as many as a
    // turn has room for is told nothing of what the talk is about.
    std::size_t bio_lines = 0;
    for (const Segment& s : n.segments) {
      if (s.bio) bio_lines += s.parts.size();
    }
    if (bio_lines > kBioLinesMax) {
      add("KN21", LintLevel::Warn, n.bio_file, 0,
          "knows, knows_when: " + std::to_string(bio_lines) + " lines together, and more than " +
              std::to_string(kBioLinesMax) + " leave the talk too little room");
    }
    // KN14: a character's later truths (`knows_when`) that hold together: a prompt shows the last kKnowsWhenMax, so any
    // before them goes unsaid. Each is named once, at the first state it falls out at.
    std::set<std::string> unsaid;
    for (std::size_t s = 0; s < states.size(); ++s) {
      std::size_t always_open = 0;
      std::size_t self_words = 0;
      std::vector<std::string> later;
      for (const OpenUnit& u : k.open_units(*subject, states[s].state, views[s], {}, kRecallFavour)) {
        if (u.library) held.insert(held_key(u.id, u.version));
        if (u.bio && u.block == UnitBlock::Known && u.via.rfind(kBioKnowsWhen, 0) == 0) {
          later.push_back("knows_when[" + std::string(u.via.substr(kBioKnowsWhen.size())) + "]");
        }
        if (u.block == UnitBlock::Known && u.mode == UnitMode::Always && !u.bio) ++always_open;
        if (u.block == UnitBlock::Self) self_words += schema::words_of(u.text);
      }
      if (always_open > kAlwaysOpenMax) {
        add("KN7", LintLevel::Error, n.file, 0, "more than 4 always units are open at " + states[s].name);
      }
      if (self_words > kSelfWordsMax) {
        add("KN7", LintLevel::Error, n.file, 0, "the open self units pass 80 words at " + states[s].name);
      }
      for (std::size_t i = 0; i + kKnowsWhenMax < later.size(); ++i) {
        if (!unsaid.insert(later[i]).second) continue;
        add("KN14", LintLevel::Warn, n.file, 0,
            later[i] + ": left out at " + states[s].name + ", where " + std::to_string(later.size()) +
                " hold and a prompt shows the last " + std::to_string(kKnowsWhenMax));
      }
    }
    walk_stages(n, *subject);
    const std::vector<Knowledge::StageFlags> stages = k.stage_flags(*subject);
    for (std::size_t i = 0; i < stages.size(); ++i) {
      Criteria c;
      c.programs = {stages[i].when};
      c.reads = {0};  // a stage shows by its condition alone
      shut(k.shut_for_good(c, 0), "personas/" + n.npc + ".toml", 0, "stages[" + std::to_string(i) + "].when: never holds");
    }
  }

  // KN7 by stage (WHY§1242): a fixture state reaches only the stages its flags set, and a stage on a step of no id
  // none, so each stage of a persona is walked as the active one at each state. The flags its own `when` names are
  // tried both ways, so that the stage holds by them; those an earlier stage names are set, and those only a later
  // stage names are clear. A flag the NPC's self units name under `!`, of an earlier stage (which may have been passed
  // by) or of none, is tried both ways too, since holding it may close a line its absence leaves open (Lore's e155); one
  // they name only plainly is set, as holding it can only open more. Every other flag is the state's. What is open is
  // counted as at a state, once the stage is the active one.
  static constexpr std::size_t kWalkFree = 10;  // flags tried both ways at most; past them, set

  void walk_stages(const NpcKnowledge& n, std::size_t subject) {
    const std::vector<Knowledge::StageFlags> stages = k.stage_flags(subject);
    if (stages.size() < 2) return;
    const KnowledgeFiles& files = k.knowledge_files();
    std::set<std::size_t> self, negated;
    const auto named = [&](const Criteria& c) {
      for (std::size_t i = 0; i < c.programs.size(); ++i) {
        for (const std::size_t f : k.flags_named(c, i)) self.insert(f);
        for (const std::size_t f : k.flags_negated(c, i)) negated.insert(f);
      }
    };
    for (const Segment& seg : n.segments) {
      if (seg.block != UnitBlock::Self) continue;
      named(seg.when);
      for (const KnPart& p : seg.parts) {
        named(p.when);
        for (const KnVersion& v : p.versions) named(v.when);
      }
    }
    for (const LinkedUnit& l : n.linked) {
      const Segment& seg = n.segments[l.segment];
      if (seg.block != UnitBlock::Self) continue;
      const LoreEntry& e = files.entries[l.entry];
      named(e.when);
      named(e.parts[l.lore_part].when);
      for (const KnVersion& v : e.parts[l.lore_part].versions) named(v.when);
      if (l.part != kNoPart) named(seg.parts[l.part].when);
    }
    for (std::size_t i = 0; i < stages.size(); ++i) {
      std::set<std::size_t> earlier, later, all(self.begin(), self.end());
      for (std::size_t j = 0; j < stages.size(); ++j) {
        if (j == i) continue;
        (j < i ? earlier : later).insert(stages[j].flags.begin(), stages[j].flags.end());
        all.insert(stages[j].flags.begin(), stages[j].flags.end());
      }
      all.insert(stages[i].flags.begin(), stages[i].flags.end());
      std::vector<std::size_t> free;
      std::vector<std::pair<std::size_t, std::uint8_t>> fixed;
      for (const std::size_t f : all) {
        const bool own = std::binary_search(stages[i].flags.begin(), stages[i].flags.end(), f);
        const bool before = earlier.count(f) != 0;
        if ((own || (negated.count(f) != 0 && (before || later.count(f) == 0))) && free.size() < kWalkFree) {
          free.push_back(f);
        } else {
          fixed.emplace_back(f, static_cast<std::uint8_t>(own || before || later.count(f) == 0 ? 1 : 0));
        }
      }
      bool always_over = false;
      bool words_over = false;
      for (std::size_t s = 0; s < states.size() && !(always_over && words_over); ++s) {
        for (std::uint32_t m = 0; m < (1u << free.size()) && !(always_over && words_over); ++m) {
          FlagState fs = states[s].state;
          for (const auto& [f, v] : fixed) fs.bits[f] = v;
          for (std::size_t b = 0; b < free.size(); ++b) fs.bits[free[b]] = static_cast<std::uint8_t>((m >> b) & 1u);
          if (k.active_stage(subject, fs) != i) continue;
          std::size_t always_open = 0;
          std::size_t self_words = 0;
          for (const OpenUnit& u : k.open_units(subject, fs, k.derive(fs), {}, kRecallFavour, Knowledge::Units::SelfAndAlways)) {
            if (u.block == UnitBlock::Known && u.mode == UnitMode::Always && !u.bio) ++always_open;
            if (u.block == UnitBlock::Self) self_words += schema::words_of(u.text);
          }
          const std::string at = "stage " + stages[i].id + " (from " + states[s].name + ")";
          if (!always_over && always_open > kAlwaysOpenMax) {
            add("KN7", LintLevel::Error, n.file, 0, "more than 4 always units are open at " + at);
            always_over = true;
          }
          if (!words_over && self_words > kSelfWordsMax) {
            add("KN7", LintLevel::Error, n.file, 0, "the open self units pass 80 words at " + at);
            words_over = true;
          }
        }
      }
    }
  }

  // KN18: a library text that is given to nobody at any fixture state. KN4 says of a version that its conditions hold
  // nowhere; this asks who hears it where they do, for a line that waits on the news of a thing is given only to those
  // whom that news reaches. Said once for a part, or of each version that never wins for anybody.
  static std::string held_key(const std::string& id, int version) {
    return version < 0 ? id : id + "~" + std::to_string(version);
  }
  void unheld() {
    if (states.empty() || !options.npcs.empty() || k.knowledge_files().npcs.empty()) return;
    for (const LoreEntry& e : k.knowledge_files().entries) {
      for (const KnPart& p : e.parts) {
        const std::string id = p.id == "base" ? e.id : e.id + "#" + p.id;
        std::vector<std::size_t> lost;
        for (std::size_t v = 0; v < p.versions.size(); ++v) {
          if (held.count(held_key(id, p.versioned ? static_cast<int>(v) : -1)) == 0) lost.push_back(v);
        }
        if (lost.size() == p.versions.size()) {
          add("KN18", LintLevel::Warn, e.file, p.line, p.at + ": is given to nobody at any fixture state");
          continue;
        }
        for (const std::size_t v : lost) {
          add("KN18", LintLevel::Warn, e.file, p.versions[v].line, p.versions[v].at + ": is given to nobody at any fixture state");
        }
      }
    }
  }

  // KN20: a line's looks are what one sees or hears, never a name nor what another entry is found by: the talk that names
  // the one would bring the other. The second is a warning, for the entry that took the word may be the later one; what
  // a player's own entry is found by is theirs to choose.
  void looks() {
    struct Word {
      std::string word;
      const LoreEntry* of = nullptr;
    };
    std::vector<Word> topics;  // each search word that is one word alone, with its entry
    for (const LoreEntry& e : k.knowledge_files().entries) {
      const auto take = [&](const std::vector<std::string>& phrases) {
        for (const std::string& t : phrases) {
          if (std::vector<std::string> w = topic_words(t); w.size() == 1) topics.push_back({std::move(w.front()), &e});
        }
      };
      if (!e.shipped) continue;
      take(e.topics);
      for (const KnPart& p : e.parts) take(p.topics);
    }
    for (const LoreEntry& e : k.knowledge_files().entries) {
      for (const KnPart& p : e.parts) {
        for (std::size_t i = 0; i < p.looks.size(); ++i) {
          const std::string& w = p.looks[i];
          const std::string at = p.at + ".looks[" + std::to_string(i) + "]: ";
          if (k.spelling().is_name(w)) add("KN20", LintLevel::Error, e.file, p.line, at + "is one of the names of aliases.toml");
          const auto other = std::find_if(topics.begin(), topics.end(), [&](const Word& t) {
            return t.of != &e && same_word(t.word, w);
          });
          if (other == topics.end()) continue;
          add("KN20", LintLevel::Warn, e.file, p.line, at + "is a search word of " + other->of->id);
        }
      }
    }
  }

  void run() {
    for (const LintState& s : states) views.push_back(k.derive(s.state));
    // KN1: what the build accepted and says so: a tie to a persona the player turned off (a report), a file or an
    // `about` for an NPC the index does not hold (a warning: a slip in an id reads the same).
    for (const Knowledge::Note& n : k.notes()) {
      add("KN1", n.unheld ? LintLevel::Warn : LintLevel::Report, n.at.file, n.at.line, n.at.problem);
    }
    library();
    for (const NpcKnowledge& n : k.knowledge_files().npcs) {
      if (options.npcs.empty() || std::find(options.npcs.begin(), options.npcs.end(), n.npc) != options.npcs.end()) npc(n);
    }
    unheld();
    looks();
    // KN9: profiles with no knowledge file.
    for (std::size_t s = 0; s < k.subjects(); ++s) {
      const std::string id(k.subject_id(s));
      if (k.knowledge_files().npc(id) == nullptr) {
        add("KN9", LintLevel::Report, std::string(kNpcKnowledgeDir) + id + ".toml", 0, "a profile has no knowledge file");
      }
    }
    // KN11: one word of the Tarnished's under two alias tables, compared as the matcher compares it (a plural's ending
    // aside). Where the tables name different topics the word would find both, which no one meant: an error. Where
    // they name the same topic, or a table says it twice, it is only said twice: a warning.
    const std::span<const TopicAlias> aliases = k.aliases();
    for (std::size_t j = 0; j < aliases.size(); ++j) {
      for (std::size_t n = 0; n < aliases[j].says.size(); ++n) {
        bool found = false;
        for (std::size_t i = 0; i <= j && !found; ++i) {
          const std::size_t until = i == j ? n : aliases[i].says.size();
          for (std::size_t m = 0; m < until && !found; ++m) {
            if (!same_topic(aliases[i].says[m], aliases[j].says[n])) continue;
            found = true;
            const bool same = same_topic(aliases[i].topic, aliases[j].topic);
            const std::string at = "alias[" + std::to_string(j) + "].says[" + std::to_string(n) + "]: ";
            add("KN11", same ? LintLevel::Warn : LintLevel::Error, std::string(kAliasesPath), aliases[j].line,
                at + (same ? "is said already for this topic, in alias[" : "stands for another topic in alias[") +
                    std::to_string(i) + "]");
          }
        }
      }
    }
    // KN8 for knowledge/foes.toml (O216): each title and line, its capitalised words in the entry's lexicon or the
    // public one.
    for (std::size_t i = 0; i < k.knowledge_files().foes.size(); ++i) {
      const KnowledgeFiles::Foe& foe = k.knowledge_files().foes[i];
      const std::string file(kFoesFile);
      const std::string at = "foe[" + std::to_string(i) + "]";
      if (!foe.title.empty()) wording(foe.title, 'f', foe.lexicon, file, foe.line, at + ".title");
      if (!foe.faced.empty()) wording(foe.faced, 'f', foe.lexicon, file, foe.line, at + ".faced");
      if (!foe.felled.empty()) wording(foe.felled, 'f', foe.lexicon, file, foe.line, at + ".felled");
    }
    // KN15: the encyclopedia's records, over the library as it stands.
    if (const KnowledgeFiles& files = k.knowledge_files(); !files.records.empty()) {
      std::vector<bool> placed(files.entries.size(), false);
      std::vector<std::size_t> open(files.records.size(), 0), locked(files.records.size(), 0);
      // The names a note may use: those of the library's texts and the records' titles that are open when it is. So no
      // note tells a name early.
      std::vector<std::string> early, any;
      for (const Knowledge::BookText& t : k.book_texts()) {
        ++(t.locked ? locked : open)[t.record];
        if (t.entry != kNoPart) {
          const LoreEntry& e = files.entries[t.entry];
          const KnPart& p = e.parts[t.part];
          for (const std::vector<std::string>* names : {&e.lexicon, &p.lexicon, &p.versions[t.version].lexicon}) {
            any.insert(any.end(), names->begin(), names->end());
            if (!t.locked) early.insert(early.end(), names->begin(), names->end());
          }
        }
        if (t.opener) continue;
        const KnowledgeFiles::BookRecord& r = files.records[t.record];
        const auto shut = [&](const std::string& file, const auto& text) {
          add("KN15", LintLevel::Error, file, text.line,
              text.at + ": is locked in the encyclopedia, and neither a place nor an event opens it");
        };
        if (t.profile) {
          shut(r.file, r.profiles[t.version]);
        } else if (t.entry == kNoPart) {
          shut(r.file, r.notes[t.version]);
        } else {
          shut(files.entries[t.entry].file, files.entries[t.entry].parts[t.part].versions[t.version]);
        }
      }
      for (std::size_t i = 0; i < files.records.size(); ++i) {
        const KnowledgeFiles::BookRecord& r = files.records[i];
        for (const std::string& w : wording::proper_words(r.title, true)) {
          any.push_back(w);
          if (open[i] != 0) early.push_back(w);
        }
        for (const std::size_t e : r.entries) placed[e] = true;
        const std::string_view opens = locked[i] == 0 ? "start" : open[i] == 0 ? "shut" : "part";
        if (r.opens != opens) {
          add("KN15", LintLevel::Error, r.file, r.line, r.at + ".opens: the texts say \"" + std::string(opens) + "\"");
        }
        for (const std::string& key : r.regions) {
          const auto reg = std::find_if(k.regions().begin(), k.regions().end(), [&](const Region& g) { return g.key == key; });
          if (reg == k.regions().end() || reg->name.empty()) {
            add("KN15", LintLevel::Error, r.file, r.line, r.at + ".regions: \"" + key + "\" has no name in regions.toml");
          }
        }
        for (const KnowledgeFiles::BookProfile& p : r.profiles) {
          if (p.text.empty()) add("KN15", LintLevel::Error, r.file, p.line, p.at + ".id: names no profile with a public summary");
        }
        if (r.see.empty()) add("KN15", LintLevel::Error, r.file, r.line, r.at + ".see: leads to no other record");
        for (std::size_t n = 0; n < r.see.size(); ++n) {
          const std::vector<std::size_t>& back = files.records[r.see[n]].see;
          if (std::find(back.begin(), back.end(), i) == back.end()) {
            add("KN15", LintLevel::Error, r.file, r.line, r.at + ".see[" + std::to_string(n) + "]: does not lead back");
          }
        }
      }
      for (const Knowledge::BookText& t : k.book_texts()) {
        if (t.entry != kNoPart || t.profile) continue;  // a profile's words are its own file's to hold
        const KnowledgeFiles::BookRecord& r = files.records[t.record];
        const KnowledgeFiles::BookNote& n = r.notes[t.version];
        wording(n.text, 'l', t.locked ? any : early, r.file, n.line, n.at);
      }
      for (std::size_t e = 0; e < placed.size(); ++e) {
        const LoreEntry& entry = files.entries[e];
        if (placed[e] || !entry.shipped) continue;  // an entry of the player's own needs no place in the book
        add("KN15", LintLevel::Error, entry.file, entry.line, entry.at + ": stands in no record of the encyclopedia");
      }
    }
    // KN17's other half: a `called` is a name its own text gives, in every version, or the one who holds it wouldn't know it.
    for (const LoreEntry& e : k.knowledge_files().entries) {
      for (const KnPart& p : e.parts) {
        for (const KnVersion& v : p.versions) {
          if (p.called.empty()) continue;
          const auto lacks = [&](const std::string& text) { return text.find(p.called) == std::string::npos; };
          if (!lacks(v.text) && std::none_of(v.said.begin(), v.said.end(), lacks)) continue;
          add("KN17", LintLevel::Error, e.file, v.line, v.at + ": holds no \"" + p.called + "\", its `called`");
        }
        // A `named` is the name its text leaves out, and one the search finds the line by: else nobody could say it.
        if (p.named.empty()) continue;
        const auto it = [&](const std::string& topic) { return same_topic(topic, p.named); };
        if (std::none_of(e.topics.begin(), e.topics.end(), it) && std::none_of(p.topics.begin(), p.topics.end(), it)) {
          add("KN17", LintLevel::Error, e.file, p.line, p.at + ".named: \"" + p.named + "\" is none of its topics");
        }
        for (const KnVersion& v : p.versions) {
          if (v.text.find(p.named) == std::string::npos) continue;
          add("KN17", LintLevel::Error, e.file, v.line, v.at + ": holds \"" + p.named + "\", so it is `called` that");
        }
      }
    }
    // KN13: news of a great foe who has a profile says so (`about`), or their own fall would come to them as news. A
    // foe's key is its profile's id, or that id and what tells this form of them apart ("<id>_lord").
    for (std::size_t i = 0; i < k.stages().size(); ++i) {
      const WorldStage& w = k.stages()[i];
      if (w.boss.empty() || !w.about.empty()) continue;
      std::string_view who = w.boss;
      while (!who.empty() && !k.subject(who)) {
        const std::size_t cut = who.rfind('_');
        who = cut == who.npos ? std::string_view() : who.substr(0, cut);
      }
      if (who.empty()) continue;
      add("KN13", LintLevel::Warn, std::string(kWorldStagesPath), w.source_line,
          "world_stage[" + std::to_string(i) + "].about: missing, so the news of this fall comes to the one who fell: \"" +
              std::string(who) + "\"");
    }
    // KN10 (release): a review still to come is no review record (PL12): nothing ships on a draft's word.
    if (options.release) {
      const auto pending = [](const std::string& review) { return review.empty() || review == "pending"; };
      for (const LoreEntry& e : k.knowledge_files().entries) {
        if (pending(e.review)) add("KN10", LintLevel::Error, e.file, e.line, e.at + ".review: is still to come (PL12)");
      }
      for (const NpcKnowledge& n : k.knowledge_files().npcs) {
        if (pending(n.review)) add("KN10", LintLevel::Error, n.file, 0, "review: is still to come (PL12)");
      }
      if (k.knowledge_files().has_foes && pending(k.knowledge_files().foes_review)) {
        add("KN10", LintLevel::Error, std::string(kFoesFile), 0, "review: is still to come (PL12)");
      }
    }
  }
};

}  // namespace

const char* to_string(LintLevel v) noexcept {
  return v == LintLevel::Error ? "error" : v == LintLevel::Warn ? "warn" : "report";
}

std::string describe(const UnitFinding& f) {
  return f.rule + " " + to_string(f.level) + " " + f.file + ":" + std::to_string(f.line) + ": " + f.words;
}

std::vector<UnitFinding> lint_reviews(std::span<const ContentFile> files) {
  std::vector<UnitFinding> out;
  for (const ContentFile& f : files) {
    const std::string_view path = f.path;
    const bool card = path.starts_with("archetypes/");
    const bool profile = path.starts_with("personas/") || path.starts_with("characters/");
    if (f.origin != ContentOrigin::Shipped || (!card && !profile) || !path.ends_with(".toml")) continue;
    const toml::parse_result parsed = toml::parse(f.text);
    if (!parsed) continue;
    const toml::table& t = parsed.table();
    const toml::node* at = t.get("review");
    if (at == nullptr && !card) continue;
    const std::string review = t["review"].value_or(std::string());
    if (card ? review == "reviewed" : !review.empty() && review != "pending") continue;
    out.push_back({"KN10", LintLevel::Error, f.path, at == nullptr ? 0 : schema::line_of(*at),
                   card ? "review: is still to come (PL12; O166)" : "review: is still to come (PL12)"});
  }
  return out;
}

std::vector<UnitFinding> lint_calls(std::span<const ContentFile> files) {
  std::set<std::string> known;
  for (const PersonaRow& r : shipped_index(files)) known.insert(r.id);
  std::vector<UnitFinding> out;
  for (const ContentFile& f : files) {
    const std::string_view path = f.path;
    if (f.origin != ContentOrigin::Shipped || !path.ends_with(".toml") ||
        (!path.starts_with("personas/") && !path.starts_with("characters/"))) {
      continue;
    }
    const toml::parse_result parsed = toml::parse(f.text);
    if (!parsed) continue;
    const auto* calls = parsed.table()["calls"].as_array();
    for (std::size_t i = 0; calls != nullptr && i < calls->size(); ++i) {
      const auto* row = calls->get(i)->as_table();
      if (row == nullptr || known.contains((*row)["who"].value_or(std::string()))) continue;
      out.push_back({"KN17", LintLevel::Error, f.path, schema::line_of(*row),
                     "calls[" + std::to_string(i) + "].who: names no character of the indexes"});
    }
  }
  return out;
}

namespace {

// Block 3 as 03_private.j2 lays it out, its later truths left out.
std::string self_block(const nlohmann::json& record) {
  std::string out = "Within:\n";
  if (record.value("young", false)) out.append(170, 'x');  // the block's own line for a child
  const auto own = record.find("private");
  if (own == record.end() || !own->is_object()) return out;
  const auto line = [&](const char* label, const char* key) {
    const auto it = own->find(key);
    if (it == own->end()) return;
    std::string words;
    if (it->is_string()) words = it->get_ref<const std::string&>();
    if (it->is_array()) {
      for (const nlohmann::json& one : *it) {
        if (one.is_string()) words += (words.empty() ? "" : "; ") + one.get_ref<const std::string&>();
      }
    }
    if (!words.empty()) out += label + words + ".\n";
  };
  line("", "personality");
  line("What you tell a stranger of your past: ", "claims");
  line("Whom you serve: ", "allegiance");
  line("Your ground: ", "ground");
  line("What you want: ", "seeks");
  line("Others in your life: ", "ties");
  line("How you hold to your account: ", "honesty");
  return out;
}

}  // namespace

std::vector<UnitFinding> lint_self_block(std::span<const Persona> people, const Knowledge& k,
                                         std::span<const LintState> states) {
  const auto cap = std::find_if(kBlocks.begin(), kBlocks.end(),
                                [](const auto& b) { return b.block == Block::Private; });
  std::vector<UnitFinding> out;
  std::vector<WorldView> views;
  for (const LintState& s : states) views.push_back(k.derive(s.state));
  for (std::size_t i = 0; i < people.size(); ++i) {
    const Persona& p = people[i];
    // The later truths each stage opens, the longest of any state.
    std::vector<std::string> later(p.stages.size());
    for (std::size_t n = 0; n < states.size(); ++n) {
      std::string lines;
      for (const std::string& l : k.self_lines(i, states[n].state, views[n], {}, {})) lines += l + "\n";
      std::string& most = later[std::min(k.active_stage(i, states[n].state), later.size() - 1)];
      if (lines.size() > most.size()) most = std::move(lines);
    }
    std::size_t worst = 0, at = 0;
    for (std::size_t stage = 0; stage < p.stages.size(); ++stage) {
      const std::size_t tokens = prompt::estimate_tokens(self_block(p.resolved(stage)) + later[stage]);
      if (tokens > worst) worst = tokens, at = stage;
    }
    if (worst <= cap->cap) continue;
    out.push_back({"KN19", LintLevel::Error, p.file, p.stages[at].line,
                   "stages[" + std::to_string(at) + "]: what they are within is about " + std::to_string(worst) +
                       " tokens there, and block 3 holds " + std::to_string(cap->cap)});
  }
  return out;
}

std::vector<UnitFinding> lint_light_keys(const LightList& light, std::span<const Persona> people, const Knowledge& k,
                                         const LintState& first, std::span<const LightOpen> known) {
  std::vector<UnitFinding> out;
  std::vector<bool> met(known.size(), false);
  const WorldView view = k.derive(first.state);
  for (std::size_t i = 0; i < people.size(); ++i) {
    const Persona& p = people[i];
    const LightKeys* keys = light.of(p.id);
    if (keys == nullptr) continue;
    // Where each key stands: the profile first, then the lines in their own order; the first is the one named. A key of
    // several forms is one key: named by the first it is written with, whichever of them stands there, and let stand by
    // any form's id.
    struct Stand {
      std::vector<std::string> forms;  // short ids, as the list has them
      std::vector<std::string> where;
    };
    std::vector<Stand> stands;
    const auto read = [&](const std::string& text, const std::string& where) {
      for (const std::string& fingerprint : light_keys_in(text, *keys)) {
        const std::string id = fingerprint.substr(0, kLightShortId);
        auto it = std::find_if(stands.begin(), stands.end(), [&](const Stand& s) {
          return std::find(s.forms.begin(), s.forms.end(), id) != s.forms.end();
        });
        if (it == stands.end()) {
          Stand s;
          for (const std::vector<std::string>& g : keys->groups) {
            if (std::find(g.begin(), g.end(), fingerprint) == g.end()) continue;
            for (const std::string& form : g) s.forms.push_back(form.substr(0, kLightShortId));
          }
          if (s.forms.empty()) s.forms.push_back(id);
          stands.push_back(std::move(s));
          it = stands.end() - 1;
        }
        if (it->where.empty() || it->where.back() != where) it->where.push_back(where);
      }
    };
    if (!p.stages.empty()) {
      read(self_block(p.resolved(std::min(k.active_stage(i, first.state), p.stages.size() - 1))), "");
    }
    if (const auto subject = k.subject(p.id)) {
      for (const OpenUnit& u : k.open_units(*subject, first.state, view)) read(u.text, u.id);
    }
    for (const auto& [forms, where] : stands) {
      bool stays = false;
      for (std::size_t n = 0; n < known.size(); ++n) {
        if (known[n].persona != p.id || std::find(forms.begin(), forms.end(), known[n].id) == forms.end()) continue;
        met[n] = true;
        stays = true;
      }
      if (stays) continue;
      std::string words = p.id + ": the light check's key " + forms.front();
      words += where.front().empty() ? " stands in their own profile, so it never fires"
                                     : " stands in " + where.front() + ", which they may tell from the start";
      if (where.size() > 1) words += " (and " + std::to_string(where.size() - 1) + " more)";
      out.push_back({"KN22", LintLevel::Warn, std::string(kLightPath), 0, std::move(words)});
    }
  }
  for (std::size_t i = 0; i < known.size(); ++i) {
    if (met[i]) continue;
    out.push_back({"KN22", LintLevel::Warn, std::string(kLightPath), 0,
                   known[i].persona + ": the key " + known[i].id + " is allowed in an open line, and stands in none"});
  }
  return out;
}

std::optional<std::vector<LightOpen>> parse_light_open(std::string_view text) {
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) return std::nullopt;
  std::vector<LightOpen> out;
  for (auto&& [persona, ids] : parsed.table()) {
    const toml::array* list = ids.as_array();
    if (list == nullptr) return std::nullopt;
    for (const toml::node& n : *list) {
      const auto* id = n.as_string();
      if (id == nullptr || id->get().size() != kLightShortId) return std::nullopt;
      out.push_back({std::string(persona.str()), id->get()});
    }
  }
  return out;
}

std::vector<UnitFinding> lint_reach(std::span<const ContentFile> files, const KnowledgeFiles& k) {
  std::vector<UnitFinding> out;
  const auto tell = [&](const char* file, std::size_t of, const char* what, const std::vector<std::string>& who) {
    if (who.empty()) return;
    std::string words = std::to_string(who.size()) + " of " + std::to_string(of) + what;
    for (std::size_t i = 0; i < who.size(); ++i) words += (i == 0 ? " " : ", ") + who[i];
    out.push_back({"PL10", LintLevel::Report, file, 0, std::move(words)});
  };
  const auto sure = [](const auto& rows) {
    return std::any_of(rows.begin(), rows.end(), [](const auto& r) { return r.verified; });
  };
  std::vector<std::string> lost;
  std::size_t cast = 0;
  for (const PersonaRow& r : shipped_index(files)) {
    if (!r.enabled || r.test_only) continue;
    ++cast;
    if (!sure(r.npc_params) && !sure(r.entity_ids) && !sure(r.bars)) lost.push_back(r.id);
  }
  tell("identity", cast, " profiles have no verified row, placement or bar:", lost);
  lost.clear();
  for (const KnowledgeFiles::Foe& f : k.foes) {
    const bool named = !f.bars.empty() || (!f.boss.empty() && std::any_of(k.bars.begin(), k.bars.end(), [&](const auto& b) {
      return b.second == f.boss;
    }));
    if (!named) lost.push_back(f.key);
  }
  tell("knowledge/foes.toml", k.foes.size(), " great foes have no verified bar:", lost);
  return out;
}

std::vector<UnitFinding> lint_units(const Knowledge& k, std::span<const LintState> states, const UnitLintOptions& options) {
  UnitLint lint{k, states, options, {}, {}, {}, {}};
  for (const std::string& name : k.persona_names()) {
    for (std::string& w : wording::proper_words(name, true)) lint.names.push_back(std::move(w));
  }
  lint.run();
  return std::move(lint.out);
}

std::vector<std::string> unlock_npcs(const Knowledge& k, std::span<const std::string> only) {
  std::vector<std::string> out;
  for (const NpcKnowledge& n : k.knowledge_files().npcs) {
    if (!k.subject(n.npc)) continue;
    if (!only.empty() && std::find(only.begin(), only.end(), n.npc) == only.end()) continue;
    out.push_back(n.npc);
  }
  std::sort(out.begin(), out.end());  // by id, so that the index never changes by order alone
  return out;
}

std::string book_golden(const Knowledge& k, std::span<const LintState> states) {
  std::string out =
      "# The encyclopedia's golden (proposal 0015 9): each locked text, as <id> <place|event>: the fixture states at\n"
      "# which it is open, folded at 120 columns. A text not listed is open from the start. Made by\n"
      "# `eldennet-engine golden update --book`; read it, never edit it.\n\n";
  std::vector<std::set<std::string>> open;
  for (const LintState& s : states) {
    const std::vector<std::string> ids = k.book_open(s.state, k.derive(s.state));
    out += "@ " + s.name + ": " + std::to_string(k.book(ids, false).records.size()) + " records, " + std::to_string(ids.size()) +
           " locked texts open\n";
    open.emplace_back(ids.begin(), ids.end());
  }
  std::size_t locked = 0, started = 0;
  std::string rows;
  for (const Knowledge::BookText& t : k.book_texts()) {
    if (!t.locked) {
      ++started;
      continue;
    }
    ++locked;
    std::string row = t.id + (t.by_event ? " event:" : " place:");
    bool any = false;
    for (std::size_t i = 0; i < states.size(); ++i) {
      if (open[i].count(t.id) == 0) continue;
      if (any) row += ",";
      any = true;
      if (row.size() - (row.rfind('\n') + 1) + states[i].name.size() + 2 > 120) row += "\n   ";  // the comma to come counts
      row += " " + states[i].name;
    }
    rows += row + (any ? "\n" : " -\n");
  }
  out += "= " + std::to_string(started) + " texts open from the start, " + std::to_string(locked) + " locked\n\n";
  return out + rows;
}

std::string unlock_index(const Knowledge& k, std::string_view folder, std::span<const std::string> only) {
  std::string out =
      "# The unlock golden (proposal 0006 9.4), one file per character: each line below names a file beside this one,\n"
      "# which lists the units open for that character at each fixture state. Made by\n"
      "# `eldennet-engine golden update --unlock`; read them, never edit them.\n";
  for (const std::string& npc : unlock_npcs(k, only)) {
    out += "@ ";
    out += folder;
    out += "/" + npc + ".txt\n";
  }
  return out;
}

std::string unlock_golden(const Knowledge& k, std::span<const LintState> states, std::span<const std::string> only) {
  std::string out =
      "# The unlock golden (proposal 0006 9.4): the units open for each NPC at each fixture state, as\n"
      "# <block> <mode> <certainty> s<effective spoiler> <text|vN> <id>, each with its text below it, folded at 120\n"
      "# columns. A character's first section is the state `fresh`, in full (without one, the state at which the\n"
      "# fewest units are open); each other state says what differs from that one: + a unit open here and not there,\n"
      "# - a unit open there and not here.\n"
      "# Made by `eldennet-engine golden update --unlock`; read it, never edit it.\n"
      "# A line marked ~ is a unit only what the NPC remembers of the Tarnished opens (proposal 0008): it is\n"
      "# shut for a stranger, and shown here as it stands when every memory term reads in its favour.\n";
  // The text under its unit, folded at spaces so no line passes 120 columns (a word longer than a line stands alone).
  const auto fold = [&out](std::string_view text) {
    constexpr std::size_t kWidth = 116;
    while (!text.empty()) {
      std::size_t cut = text.size();
      if (cut > kWidth) {
        cut = text.rfind(' ', kWidth);
        if (cut == std::string_view::npos || cut == 0) cut = std::min(text.find(' ', kWidth), text.size());
      }
      out += "    ";
      out += text.substr(0, cut);
      out += "\n";
      text.remove_prefix(std::min(cut + 1, text.size()));
    }
  };
  struct Row {
    std::string line, text;
    bool operator==(const Row&) const = default;
  };
  for (const NpcKnowledge& n : k.knowledge_files().npcs) {
    const auto subject = k.subject(n.npc);
    if (!subject) continue;
    if (!only.empty() && std::find(only.begin(), only.end(), n.npc) == only.end()) continue;
    std::vector<std::vector<Row>> open(states.size());
    for (std::size_t si = 0; si < states.size(); ++si) {
      const LintState& s = states[si];
      const WorldView view = k.derive(s.state);
      const auto row = [](const OpenUnit& u) {
        return std::string(to_string(u.block)) + " " + (u.block == UnitBlock::Known ? to_string(u.mode) : "-") + " " +
               (u.certainty ? to_string(*u.certainty) : "-") + " s" + std::to_string(u.spoiler) + " " +
               (u.version < 0 ? std::string("text") : "v" + std::to_string(u.version)) + " " + u.id;
      };
      // A stranger's reading first, then what only a memory opens or gives another version of.
      const std::vector<OpenUnit> stranger = k.open_units(*subject, s.state, view);
      for (const OpenUnit& u : stranger) open[si].push_back(Row{row(u), u.text});
      for (const OpenUnit& u : k.open_units(*subject, s.state, view, {}, kRecallFavour)) {
        const bool same = std::any_of(stranger.begin(), stranger.end(), [&](const OpenUnit& o) {
          return o.id == u.id && o.version == u.version && o.text == u.text && o.certainty == u.certainty;
        });
        if (!same) open[si].push_back(Row{"~ " + row(u), u.text});
      }
    }
    // The game's start, `fresh`, stands in full; the others against it, so that a character's file holds each line once
    // for each state that changes it, not once for every state. Until B206 it was the state at which the fewest are
    // open, and a line or two that closed at a foe's fall moved it and wrote a hundred files anew.
    std::size_t base = 0;
    const auto start = std::find_if(states.begin(), states.end(), [](const LintState& s) { return s.name == "fresh"; });
    for (std::size_t si = 1; si < states.size(); ++si) {
      if (open[si].size() < open[base].size()) base = si;
    }
    if (start != states.end()) base = static_cast<std::size_t>(start - states.begin());
    const auto has = [](const std::vector<Row>& rows, const Row& r) { return std::find(rows.begin(), rows.end(), r) != rows.end(); };
    const auto section = [&](std::size_t si) {
      out += "\n== " + n.npc + " @ " + states[si].name + "\n";
      if (si == base) {
        for (const Row& r : open[si]) {
          out += r.line + "\n";
          fold(r.text);
        }
        return;
      }
      out += "= as @ " + states[base].name + "\n";
      for (const Row& r : open[base]) {
        if (!has(open[si], r)) out += "- " + r.line + "\n";
      }
      for (const Row& r : open[si]) {
        if (has(open[base], r)) continue;
        out += "+ " + r.line + "\n";
        fold(r.text);
      }
    };
    if (states.empty()) continue;
    section(base);
    for (std::size_t si = 0; si < states.size(); ++si) {
      if (si != base) section(si);
    }
  }
  return out;
}

}  // namespace en::core
