// The content pack's speech: its prompts and lexicon, and block 2's content lint (speech_content.hpp; WHY§388).
#include "en/core/speech_content.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <utility>

#include <toml.hpp>

#include "en/core/knowledge.hpp"  // kPublicLexiconPath
#include "en/core/unasked.hpp"
#include "wording.hpp"

namespace en::core {

namespace {

constexpr std::size_t kIdentity = static_cast<std::size_t>(Block::Identity);
constexpr std::size_t kVoice = static_cast<std::size_t>(Block::Voice);

const ContentFile* other(const ContentPack& pack, std::string_view path) {
  for (const ContentFile& f : pack.others) {
    if (f.path == path) return &f;
  }
  return nullptr;
}

// lexicon/public.toml's words (MEM §7.2). The file itself is checked where the knowledge is read.
std::vector<std::string> public_words(const ContentPack& pack) {
  std::vector<std::string> out;
  const ContentFile* f = other(pack, kPublicLexiconPath);
  if (f == nullptr || f->text.size() > kContentFileMaxBytes) return out;
  const toml::parse_result parsed = toml::parse(f->text);
  if (!parsed) return out;
  if (const auto* words = parsed.table()["words"].as_array()) {
    for (const toml::node& w : *words) out.push_back(w.value_or(std::string()));
  }
  return out;
}

using wording::has_quote;
using wording::kEffectWords;
using wording::kImperatives;
using wording::matches;

// A record's text at a dotted path: a string, or each string of a list.
std::vector<std::string> texts_at(const nlohmann::json& record, std::string_view path) {
  const nlohmann::json* v = &record;
  for (std::size_t start = 0; v != nullptr && start <= path.size();) {
    const std::size_t dot = std::min(path.find('.', start), path.size());
    const auto it = v->is_object() ? v->find(std::string(path.substr(start, dot - start))) : v->end();
    v = v->is_object() && it != v->end() ? &*it : nullptr;
    start = dot + 1;
  }
  std::vector<std::string> out;
  if (v == nullptr) return out;
  if (v->is_string()) out.push_back(v->get<std::string>());
  if (v->is_array()) {
    for (const auto& x : *v) {
      if (x.is_string()) out.push_back(x.get<std::string>());
      if (x.is_object() && x.contains("text") && x["text"].is_string()) out.push_back(x["text"].get<std::string>());
    }
  }
  return out;
}

}  // namespace

void lint_persona_wording(const ContentPack& pack, const Lexicon& lexicon, std::vector<ContentError>& errors,
                          std::vector<ContentError>& warnings) {
  // PL5's prompt-facing fields, and the stages' texts that render (NPC §3.1, §7.3).
  constexpr std::array<std::string_view, 22> kFacing = {
      "public.summary",   "public.appearance", "public.role",      "private.personality", "private.honesty",
      "private.claims",   "private.seeks",     "private.ties",     "voice.cadence",       "voice.diction",
      "voice.deflection", "voice.tics",        "subjects",         "stirs",               "instructions",
      "address_forms",    "title",  // the title renders in block 2 (O196)
      "public.what_they_are", "private.allegiance",  // blocks 2 and 3 (O193)
      "private.ground",                               // block 3, a character's `home` (NPC §4.5)
      "voice.style",          "voice.examples"};      // block 4; the examples alone are lines to be said
  // A stage's Journey line and title are the player's to read (S14.3.d), held to the same words as the rest; its
  // summary is read by the decisions of NPC §9.2.
  constexpr std::array<std::string_view, 9> kStageFacing = {"identity", "where",   "mood",          "gist",
                                                            "road",     "journey", "journey_title", "journey_fell",
                                                            "summary"};
  // And what a stage makes of the persona itself (`[stages.self]`): in the prompt in the persona's own fields' stead.
  constexpr std::array<std::string_view, 14> kSelfFacing = {
      "self.what_they_are", "self.role",    "self.appearance", "self.personality", "self.claims", "self.seeks",
      "self.cadence",       "self.diction", "self.deflection", "self.tics",        "self.style",  "self.examples",
      "self.allegiance",    "self.subjects"};
  constexpr std::array<std::string_view, 5> kSelfNoQuotes = {"self.cadence", "self.diction", "self.deflection", "self.claims",
                                                             "self.style"};
  constexpr std::array<std::string_view, 6> kNoQuotes = {"voice.cadence", "voice.diction",  "voice.deflection",
                                                         "voice.style",   "private.claims", "instructions"};
  constexpr std::array<std::string_view, 8> kEffectFields = {"voice.cadence",       "voice.diction",  "voice.deflection",
                                                             "voice.style",         "public.summary", "public.appearance",
                                                             "private.personality", "instructions"};
  // PL6's known words beside a profile's own: the public ones, and those of every persona's name (O196), as KN8 has it.
  std::vector<std::string> known = public_words(pack);
  for (const Persona& p : pack.personas) {
    if (p.character) continue;  // its label is our own words for a stranger, and holds no name
    for (const std::string& n : p.names()) {
      for (std::string& w : wording::proper_words(n, true)) known.push_back(std::move(w));
    }
  }
  for (const Persona& p : pack.personas) {
    if (p.character && p.character->own) continue;  // the player's own: read as a layer is (layer.cpp's apply_own)
    const PersonaRow* row = pack.row(p.id);
    const bool strict = p.origin == ContentOrigin::Shipped || (row != nullptr && row->test_only);
    auto& hard = strict ? errors : warnings;
    const auto banned = [&](const std::string& text) {
      const std::vector<std::string> words = lint_words(text);
      return std::any_of(lexicon.banned.begin(), lexicon.banned.end(), [&](const LexiconEntry& e) { return matches(e, words); });
    };
    for (const std::string_view field : kFacing) {
      for (const std::string& t : texts_at(p.record, field)) {
        if (banned(t)) hard.push_back(ContentError{p.file, 0, std::string(field) + ": holds a banned word (PL5)"});
      }
    }
    // A character's own (NPC §4.5): how others' prompts name it, and what it knows.
    if (p.character) {
      const auto own = [&](const std::string& text, const std::string& at, std::size_t line) {
        if (banned(text)) hard.push_back(ContentError{p.file, line, at + ": holds a banned word (PL5)"});
        if (has_quote(text)) hard.push_back(ContentError{p.file, line, at + ": a quoted sample line (PL5; NPC §3.3)"});
      };
      // PL6: a capitalised word that does not begin its sentence is a name, and stands in the character's own lexicon
      // or the public one. A persona's file has no lexicon: its names were read by hand on its sheet. What it `knows` is
      // held to the same as a segment of its knowledge (KN8). Its fallback lines are read by the seed rules (rule 4),
      // and its `brief` holds no name at all (character.cpp).
      const auto named = [&](const std::string& text, const std::string& at) {
        for (const std::string& w : wording::proper_words(text)) {
          if (wording::first_person(w) || std::find(known.begin(), known.end(), w) != known.end() ||
              std::find(p.character->lexicon.begin(), p.character->lexicon.end(), w) != p.character->lexicon.end()) {
            continue;
          }
          hard.push_back(
              ContentError{p.file, 0, at + ": a capitalised word is in neither its lexicon nor the public one (PL6)"});
          return;
        }
      };
      for (const std::string_view field : kFacing) {
        for (const std::string& t : texts_at(p.record, field)) named(t, std::string(field));
      }
      if (const auto rs = p.record.find("stages"); rs != p.record.end() && !rs->empty()) {
        for (const std::string& t : texts_at(rs->front(), "identity")) named(t, "identity");
      }
      own(p.character->brief, "brief", 0);
      for (std::size_t i = 0; i < p.character->knows.size(); ++i) {
        own(p.character->knows[i], "knows[" + std::to_string(i) + "]", 0);
      }
      for (std::size_t i = 0; i < p.character->knows_when.size(); ++i) {
        own(p.character->knows_when[i].text, "knows_when[" + std::to_string(i) + "].text", p.character->knows_when[i].line);
      }
    }
    if (const auto rs = p.record.find("stages"); rs != p.record.end() && rs->is_array()) {
      for (std::size_t i = 0; i < rs->size(); ++i) {
        const auto check = [&](const std::string& t, std::string_view field) {
          if (!banned(t)) return;
          hard.push_back(ContentError{p.file, i < p.stages.size() ? p.stages[i].line : 0,
                                      (p.character ? std::string() : "stages[" + std::to_string(i) + "].") + std::string(field) +
                                          ": holds a banned word (PL5)"});
        };
        for (const std::string_view field : kStageFacing) {
          for (const std::string& t : texts_at((*rs)[i], field)) check(t, field);
        }
        for (const std::string_view field : kSelfFacing) {
          for (const std::string& t : texts_at((*rs)[i], field)) check(t, field);
        }
        for (const std::string_view field : kSelfNoQuotes) {
          for (const std::string& t : texts_at((*rs)[i], field)) {
            if (!has_quote(t)) continue;
            hard.push_back(ContentError{p.file, i < p.stages.size() ? p.stages[i].line : 0,
                                        "stages[" + std::to_string(i) + "]." + std::string(field) +
                                            ": a quoted sample line (PL5; NPC §3.3)"});
          }
        }
        if (const auto in = (*rs)[i].find("where_in"); in != (*rs)[i].end()) {
          for (const nlohmann::json& w : *in) check(w.value("where", std::string()), "where_in");
        }
      }
    }
    const auto there = [&](const std::string& t, const std::string& at, std::size_t line) {
      if (banned(t)) hard.push_back(ContentError{p.file, line, "presence." + at + ": holds a banned word (PL5)"});
      if (has_quote(t)) {
        hard.push_back(ContentError{p.file, line, "presence." + at + ": a quoted sample line (PL5; NPC §3.3)"});
      }
    };
    if (p.presence && !p.presence->where.empty()) there(p.presence->where, "where", p.presence->line);
    if (p.presence && p.presence->visits) {  // what a visit puts in block 7 and its task
      const Visits& v = *p.presence->visits;
      const auto check = [&](const std::string& t, const std::string& at, std::size_t line) {
        there(t, "visits." + at, line);
      };
      check(v.where, "where", v.line);
      for (std::size_t i = 0; i < v.moments.size(); ++i) {
        check(v.moments[i].words, "moment[" + std::to_string(i) + "].words", v.moments[i].line);
      }
    }
    for (const std::string_view field : kNoQuotes) {
      for (const std::string& t : texts_at(p.record, field)) {
        if (has_quote(t)) hard.push_back(ContentError{p.file, 0, std::string(field) + ": a quoted sample line (PL5; NPC §3.3)"});
      }
    }
    for (const std::string_view field : kEffectFields) {
      for (const std::string& t : texts_at(p.record, field)) {
        const std::vector<std::string> words = lint_words(t);
        if (std::any_of(words.begin(), words.end(), [](const std::string& w) {
              return std::find(kEffectWords.begin(), kEffectWords.end(), w) != kEffectWords.end();
            })) {
          warnings.push_back(ContentError{p.file, 0, std::string(field) + ": an effect adjective (PL5; NPC §3.3)"});
        }
      }
    }
    // PL4: no two subjects of one profile share four words in a row, nor two of one stage's own; and subjects and stirs
    // are noun phrases: no sentence's end, no question, no quotation, no imperative.
    const auto phrases = [&](const nlohmann::json& of, std::string_view field, const std::string& at) {
      const std::vector<std::string> list = texts_at(of, field);
      for (std::size_t j = 1; field.ends_with("subjects") && j < list.size(); ++j) {
        if (std::any_of(list.begin(), list.begin() + static_cast<std::ptrdiff_t>(j),
                        [&](const std::string& t) { return wording::share_four(t, list[j]); })) {
          hard.push_back(ContentError{p.file, 0, at + std::string(field) + "[" + std::to_string(j) +
                                                    "]: shares four words in a row with an earlier one (PL4)"});
        }
      }
      for (const std::string& t : list) {
        const char last = t.empty() ? ' ' : t.back();
        const std::vector<std::string> words = lint_words(t);
        const bool imperative = std::any_of(words.begin(), words.end(), [](const std::string& w) {
          return std::find(kImperatives.begin(), kImperatives.end(), w) != kImperatives.end();
        });
        if (last == '.' || last == '!' || t.find('?') != std::string::npos || has_quote(t) || imperative) {
          hard.push_back(ContentError{p.file, 0, at + std::string(field) + ": must be a noun phrase (PL4)"});
        }
      }
    };
    phrases(p.record, "subjects", "");
    phrases(p.record, "stirs", "");
    if (const auto rs = p.record.find("stages"); rs != p.record.end() && rs->is_array()) {
      for (std::size_t i = 1; i < rs->size(); ++i) phrases((*rs)[i], "self.subjects", "stages[" + std::to_string(i) + "].");
    }
  }
}

void lint_identity_blocks(const ContentPack& pack, const DialoguePrompt& prompt, std::vector<ContentError>& errors,
                          std::vector<ContentError>& warnings) {
  const std::uint16_t cap = kBlocks[kIdentity].cap;
  for (const Persona& p : pack.personas) {
    if (p.character && p.character->own) continue;  // measured with its own words by apply_layers
    const PersonaRow* row = pack.row(p.id);
    // Shipped content and test personas are held to the cap; the player's own records are warned of.
    const bool strict = p.origin == ContentOrigin::Shipped || (row != nullptr && row->test_only);
    for (std::size_t i = 0; i < p.stages.size(); ++i) {
      // The shipped record alone: a layer of the player's is measured with its own words by apply_layers (profile.hpp).
      const nlohmann::json record = p.resolved(i, false);
      DialogueContext c;
      c.persona = p.id;
      c.record = &record;
      c.name = p.name_at(i);
      const std::string at = "stages[" + std::to_string(i) + "]";
      const auto tokens = prompt.block_tokens(c, Block::Identity);
      if (!tokens) {
        errors.push_back(ContentError{p.file, p.stages[i].line, at + ": block 2 does not render"});
        continue;
      }
      if (*tokens > cap) {
        ContentError e{p.file, p.stages[i].line,
                       at + ": block 2 (the stage's identity, the title, what it is, the role, summary and appearance) " +
                           "comes to about " + std::to_string(*tokens) + " tokens, past its cap of " + std::to_string(cap)};
        (strict ? errors : warnings).push_back(std::move(e));
      }
      // Block 4, the voice, is never trimmed either (NPC §7.3): held to its cap as block 2 is, once, and again at each
      // stage that sets a self of its own.
      if (i != 0 && !p.stages[i].self) continue;
      const auto voice = prompt.block_tokens(c, Block::Voice);
      if (voice && *voice > kBlocks[kVoice].cap) {
        ContentError e{p.file, i == 0 ? 0 : p.stages[i].line,
                       (i == 0 ? std::string() : at + ".self: ") + "voice: block 4 (the register, the voice fields and the instructions) comes to about " +
                           std::to_string(*voice) + " tokens, past its cap of " + std::to_string(kBlocks[kVoice].cap)};
        (strict ? errors : warnings).push_back(std::move(e));
      }
    }
  }
}

void lint_unasked_tasks(const ContentPack& pack, const DialoguePrompt& prompt, std::vector<ContentError>& errors,
                        std::vector<ContentError>& warnings) {
  if (!prompt.has_unasked()) return;
  for (const Persona& p : pack.personas) {
    const PersonaRow* row = pack.row(p.id);
    const bool strict = p.origin == ContentOrigin::Shipped || (row != nullptr && row->test_only);
    std::vector<std::string> subjects = texts_at(p.record, "subjects");
    for (const PersonaStage& st : p.stages) {
      if (st.self && st.self->subjects) subjects.insert(subjects.end(), st.self->subjects->begin(), st.self->subjects->end());
    }
    if (subjects.empty()) subjects.emplace_back();  // "A moment passes."
    const nlohmann::json* stages = nullptr;
    if (const auto s = p.record.find("stages"); s != p.record.end() && s->is_array()) stages = &*s;
    // The largest task block the persona can produce (W5): every motive, every stage's beckon, every subject, each at
    // its stage (block 11 reads the name and the pronoun alone, so the stage changes nothing else).
    std::uint32_t largest = 0;
    std::string what;
    bool broken = false;
    const nlohmann::json record = p.resolved(0, false);
    const auto measure = [&](OwnMotive m, std::string_view beckon, std::string_view subject, std::string label,
                             std::string_view speaker = {}) {
      const UnaskedTask task = unasked_task(m, beckon, subject, p.reply_words_max, speaker, speaker);
      DialogueContext c;
      c.persona = p.id;
      c.record = &record;
      c.name = p.display_name_fallback;
      c.unasked = &task;
      const auto tokens = prompt.block_tokens(c, Block::Task);
      if (!tokens) {
        broken = true;
        return;
      }
      if (*tokens > largest) {
        largest = *tokens;
        what = std::move(label);
      }
    };
    measure(OwnMotive::GreetPlayer, "", "", "greet_player");
    for (std::size_t i = 0; stages != nullptr && i < stages->size(); ++i) {
      const auto b = (*stages)[i].find("beckon");
      if (b == (*stages)[i].end() || !b->is_string()) continue;
      measure(OwnMotive::StageTalk, b->get<std::string>(), "", "stage_talk at stages[" + std::to_string(i) + "]");
    }
    for (const std::string& s : subjects) measure(OwnMotive::Autonomy, "", s, "autonomy");
    // An answer names the heard speaker twice (its line and to whom), a greeting between personas the one greeted: a
    // long stand-in name, 32 bytes, for both.
    measure(OwnMotive::Answer, "", "", "answer", "a speaker with a long, long name");
    measure(OwnMotive::GreetNpc, "", "", "greet_npc", "a speaker with a long, long name");
    measure(OwnMotive::SawKill, "", "", "saw_kill", "a speaker with a long, long name");
    if (p.presence && p.presence->by == Presence::By::Grace) {  // what she is told of where she comes (core_own.cpp)
      measure(OwnMotive::Visit, "", "", "a land kept for her", late_land_line("a land with a long, long name"));
      measure(OwnMotive::Visit, "", "", "a fall kept for her", late_fall_line("a foe with a long, long name"));
    }
    if (p.presence && p.presence->by == Presence::By::Tarnished) {
      measure(OwnMotive::NewLand, "", "", "new_land", "a land with a long, long name");
      measure(OwnMotive::TalkEnded, "", "", "talk_ended", "a speaker with a long, long name");
      for (std::size_t i = 0; p.presence->visits && i < p.presence->visits->moments.size(); ++i) {
        measure(OwnMotive::Visit, "", "", "visit " + std::to_string(i + 1),
                visit_words(p.presence->visits->moments[i], "a land with a long, long name"));
      }
    }
    if (broken) {
      errors.push_back(ContentError{p.file, 0, "the own-line task block (11_unasked) does not render"});
    } else if (largest > kUnaskedCap) {
      ContentError e{p.file, 0,
                     "W5: the own-line task block (" + what + ") comes to about " + std::to_string(largest) +
                         " tokens, past its cap of " + std::to_string(kUnaskedCap)};
      (strict ? errors : warnings).push_back(std::move(e));
    }
  }
}

proto::Expected<SpeechContent, std::vector<ContentError>> load_speech(const ContentPack& pack) {
  std::vector<ContentError> errors;
  SpeechContent out = load_speech(pack, errors);
  if (!errors.empty()) return proto::Unexpected{std::move(errors)};
  return out;
}

SpeechContent load_speech(const ContentPack& pack, std::vector<ContentError>& errors) {
  SpeechContent out;

  std::map<std::string, std::string> templates;
  for (const ContentFile& f : pack.others) {
    if (f.path.rfind("prompts/", 0) == 0) templates.emplace(f.path, f.text);
  }
  auto prompt = DialoguePrompt::load(templates);
  if (prompt) {
    out.prompt = std::shared_ptr<const DialoguePrompt>(std::move(*prompt));
  } else {
    errors.push_back(ContentError{"prompts/", 0, prompt.error().detail});
  }

  const ContentFile* banned = other(pack, kBannedPath);
  const ContentFile* safety = other(pack, kSafetyPath);
  if (banned == nullptr) errors.push_back(ContentError{std::string(kBannedPath), 0, "is missing"});
  if (safety == nullptr) errors.push_back(ContentError{std::string(kSafetyPath), 0, "is missing"});
  if (banned != nullptr && safety != nullptr) {
    auto lexicon = parse_lexicon(banned->text, safety->text);
    if (lexicon) {
      out.lint = std::make_shared<const SpeechLint>(std::move(*lexicon));
    } else {
      const LexiconError& e = lexicon.error();
      errors.push_back(ContentError{"lexicon/" + e.file, e.line, e.problem});
    }
  }

  if (const ContentFile* lf = other(pack, kLightPath); lf == nullptr) {
    errors.push_back(ContentError{std::string(kLightPath), 0, "is missing"});
  } else if (auto light = parse_light(lf->text); !light) {
    errors.push_back(ContentError{std::string(kLightPath), light.error().line, light.error().problem});
  } else {
    out.light = std::make_shared<const LightList>(std::move(*light));  // a persona the index lacks: its keys unused
  }

  if (out.prompt) lint_identity_blocks(pack, *out.prompt, errors, out.warnings);
  if (out.prompt) lint_unasked_tasks(pack, *out.prompt, errors, out.warnings);
  if (out.lint) lint_persona_wording(pack, out.lint->lexicon(), errors, out.warnings);
  return out;
}

}  // namespace en::core
