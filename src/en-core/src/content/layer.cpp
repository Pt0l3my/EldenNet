// The player's own layer over a shipped persona: read, checked, written and merged (profile.hpp; NPC §4.5, §4.7, §4.8;
// S7.2.b). Every finding is in our own words and names a field and an item, never a value of the file.
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>
#include <map>

#include <toml.hpp>

#include "en/core/cards.hpp"
#include "en/core/dialogue_prompt.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/speech_lint.hpp"
#include "layer_read.hpp"
#include "own.hpp"
#include "schema.hpp"
#include "wording.hpp"

namespace en::core {

namespace {

using layer_read::Findings;
using layer_read::text_caps;
using layer_read::toml_string;
using layer_read::wording_of;
using layer_read::kRegisterNames;
constexpr std::string_view kTomlSuffix = ".toml";

constexpr std::string_view kind_word(LayerOf of) {
  switch (of) {
    case LayerOf::Persona: return "persona";
    case LayerOf::Character: return "character";
    case LayerOf::Card: return "card";
    case LayerOf::Own: return "mine";
    case LayerOf::Tarnished: return "tarnished";
  }
  return "persona";
}

// What `target` holds: "persona:<id>", "character:<id>" or "card:<id>" (an own character's file has its `id` instead).
std::string target_of(std::string_view id, LayerOf of) { return std::string(kind_word(of)) + ":" + std::string(id); }

bool is_hex16(std::string_view s) {
  return s.size() == 16 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

std::string field_place(const LayerFinding& f) {
  if (f.field.empty()) return "(file)";
  return f.item < 0 ? f.field : f.field + "[" + std::to_string(f.item) + "]";
}

}  // namespace

std::span<const std::string_view> register_names() noexcept { return kRegisterNames; }

std::span<const std::string_view> layer_fields(LayerOf of) noexcept {
  if (of == LayerOf::Own) return kOwnFields;
  if (of == LayerOf::Tarnished) return kTarnishedFields;
  return of == LayerOf::Card ? std::span<const std::string_view>(kCardLayerFields)
                             : std::span<const std::string_view>(kLayerFields);
}

std::string layer_path(std::string_view id, LayerOf of) {
  if (of == LayerOf::Tarnished) return std::string(kTarnishedPath);
  if (of == LayerOf::Own) return std::string(kCharacterFolder) + std::string(id) + std::string(kTomlSuffix);
  return std::string(kLayerFolder) + std::string(kind_word(of)) + "-" + std::string(id) + std::string(kTomlSuffix);
}

std::optional<LayerTarget> layer_target(std::string_view path) {
  if (path == kTarnishedPath) return LayerTarget{std::string(kTarnishedId), LayerOf::Tarnished};
  if (path.starts_with(kCharacterFolder) && path.ends_with(kTomlSuffix)) {
    const std::string_view id =
        path.substr(kCharacterFolder.size(), path.size() - kCharacterFolder.size() - kTomlSuffix.size());
    if (is_own_id(id)) return LayerTarget{std::string(id), LayerOf::Own};
    return std::nullopt;
  }
  for (const LayerOf of : {LayerOf::Persona, LayerOf::Character, LayerOf::Card}) {
    const std::string prefix = std::string(kLayerFolder) + std::string(kind_word(of)) + "-";
    if (path.size() <= prefix.size() + kTomlSuffix.size() || path.substr(0, prefix.size()) != prefix ||
        path.substr(path.size() - kTomlSuffix.size()) != kTomlSuffix) {
      continue;
    }
    const std::string_view id = path.substr(prefix.size(), path.size() - prefix.size() - kTomlSuffix.size());
    if (schema::is_slug(id, 32)) return LayerTarget{std::string(id), of};
  }
  return std::nullopt;
}

std::string record_hash(std::string_view text) {
  std::uint64_t h = 0xcbf29ce484222325ull;
  for (const char c : text) {
    h ^= static_cast<unsigned char>(c);
    h *= 0x100000001b3ull;
  }
  char buf[17];
  std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
  return buf;
}

std::string record_hash(const Card& card) { return record_hash(card.shipped_record().dump()); }

// Of the player's own character, not of a layer over one of EldenNet's.
static bool own_file(const LayerFinding& f) { return f.file.starts_with(kCharacterFolder); }
static bool tarnished_file(const LayerFinding& f) { return f.file == kTarnishedPath; }

std::string words(const LayerFinding& f) {
  const std::string n = std::to_string(f.limit);
  switch (f.problem) {
    case LayerProblem::NotRead: return "This file could not be read, so it was not loaded.";
    case LayerProblem::NewerSchema: return "This file was written by a newer EldenNet, so it is shown here read-only.";
    case LayerProblem::BadSchema: return "This file does not say which version of the format it follows.";
    case LayerProblem::Target: return "This file names no profile of EldenNet's, so it was not loaded.";
    case LayerProblem::UnknownKey:
      if (own_file(f)) return "This file sets something a character of your own may not: only what the editor shows.";
      if (tarnished_file(f)) return "This file sets something it may not: only what the editor shows.";
      return "This file sets something a layer may not: only your notes, the subjects, the way of speaking and the "
             "longest reply (for a kind of fighter, the longest line).";
    case LayerProblem::WrongType: return "This value is of the wrong kind.";
    case LayerProblem::TooManyWords: return "Too long: at most " + n + " words.";
    case LayerProblem::TooManyChars: return "Too long: at most " + n + " characters.";
    case LayerProblem::TooManyItems: return "Too many: at most " + n + ".";
    case LayerProblem::OutOfRange:
      if (f.field == "bark_words_max") {
        return "Must be a whole number from " + std::to_string(kLayerBarkWordsMin) + " to " +
               std::to_string(kLayerBarkWordsMax) + ".";
      }
      return "Must be a whole number from " + std::to_string(kLayerReplyWordsMin) + " to " +
             std::to_string(kLayerReplyWordsMax) + ".";
    case LayerProblem::NotAChoice:
      if (f.field == "pronouns") return "Not one of he, she, they and it.";
      if (f.field == "later" && f.error) return "Choose the turn of the land it waits for from the list.";
      if (f.field == "later") return "Left out: this EldenNet has no such turn of the land.";
      return "Not one of the ways of speaking EldenNet knows.";
    case LayerProblem::Empty:
      if (f.field == "identity") return "Say who they are: they speak from this, so it cannot be left out.";
      if (own_file(f)) return "Empty: write something here, or leave it out.";
      return "Empty: write something here, or leave it to the shipped profile.";
    case LayerProblem::Template: return "Holds {{, {% or {#, which EldenNet's prompts would read as their own: take it out.";
    case LayerProblem::Safety: return "Holds a word EldenNet never sends to a model: take it out.";
    case LayerProblem::Banned:
      return "Holds a word EldenNet keeps out of its characters' speech, such as a game term or a modern phrase: the "
             "model may not follow it.";
    case LayerProblem::Quote:
      return "Holds a quoted line, which a model tends to repeat word for word: describe the manner instead.";
    case LayerProblem::Effect:
      return "Names an effect, such as mysterious or gruff: say what they do, and the effect follows.";
    case LayerProblem::NounPhrase: return "Write a subject as a short phrase: not a sentence, a question or an instruction.";
    case LayerProblem::Block4:
      return "With your notes, the voice part of their prompt comes to about " + std::to_string(f.value) +
             " tokens, past its " + n + ": keep your notes short.";
    case LayerProblem::Block2:
      return "Who they are and what anyone can see come to about " + std::to_string(f.value) +
             " tokens together, past their " + n + ": keep both short.";
    case LayerProblem::Seen:
      return "This file does not say whom it is of, so it was not loaded: write a profile from the list of those you "
             "have met.";
    case LayerProblem::ContentDown: return "EldenNet's content does not load just now, so your notes cannot be checked.";
  }
  return "This file could not be read.";
}

ContentError to_content_error(const LayerFinding& f) {
  return ContentError{f.file, 0, field_place(f) + ": " + (f.error ? "refused: " : "") + words(f)};
}

std::optional<PersonaLayer> read_layer(const ContentFile& file, std::vector<LayerFinding>& findings) {
  const std::optional<LayerTarget> target = layer_target(file.path);
  if (target && target->of == LayerOf::Own) return read_own(file, target->id, findings);
  if (target && target->of == LayerOf::Tarnished) return read_tarnished(file, findings);
  Findings f(file.path, findings);
  if (!target) {
    f.add("", -1, true, LayerProblem::Target);
    return std::nullopt;
  }
  const std::optional<toml::table> parsed = layer_read::table_of(f, file);
  if (!parsed) return std::nullopt;
  const toml::table& t = *parsed;
  PersonaLayer layer;
  layer.file = file.path;
  layer.persona = target->id;
  layer.of = target->of;
  // The file's own keys: its version, revision and provenance, its target and the shipped record's hash.
  layer_read::read_head(f, t, layer);
  if (t["target"].value<std::string>() != target_of(target->id, target->of)) {
    f.add("", -1, true, LayerProblem::Target);
  }
  if (const toml::node* n = t.get("base_hash")) {
    if (const auto* h = n->as_string(); h != nullptr && is_hex16(h->get())) {
      layer.base_hash = h->get();
    } else {
      f.add("", -1, true, LayerProblem::WrongType);
    }
  }
  // The fields a layer may set (NPC §4.5), each held to NPC §3.1's caps.
  for (auto&& [key, node] : t) {
    const std::string_view k = key.str();
    if (k == "schema" || k == "target" || k == "rev" || k == "base_hash" || k == "drafted") continue;
    const auto may = layer_fields(layer.of);
    if (std::find(may.begin(), may.end(), k) == may.end()) {
      f.add("", -1, true, LayerProblem::UnknownKey);
      continue;
    }
    if (k == "instructions") {
      if (const auto* v = node.as_string()) {
        text_caps(f, k, -1, v->get(), kLayerInstructionWords, kLayerInstructionChars);
        layer.fields["instructions"] = v->get();
      } else {
        f.add(k, -1, true, LayerProblem::WrongType);
      }
    } else if (k == "subjects") {
      const auto* a = node.as_array();
      if (a == nullptr) {
        f.add(k, -1, true, LayerProblem::WrongType);
        continue;
      }
      if (a->size() > kLayerSubjectsMax) {
        f.add(k, -1, true, LayerProblem::TooManyItems, static_cast<std::uint32_t>(kLayerSubjectsMax));
      }
      nlohmann::json items = nlohmann::json::array();
      for (std::size_t i = 0; i < a->size(); ++i) {
        const int item = static_cast<int>(i);
        if (const auto* v = a->get(i)->as_string()) {
          text_caps(f, k, item, v->get(), kLayerSubjectWords, kLayerSubjectChars);
          items.push_back(v->get());
        } else {
          f.add(k, item, true, LayerProblem::WrongType);
        }
      }
      layer.fields["subjects"] = std::move(items);
    } else if (k == "register") {
      const auto v = node.value<std::string>();
      if (!node.is_string() || !v ||
          std::find(kRegisterNames.begin(), kRegisterNames.end(), *v) == kRegisterNames.end()) {
        f.add(k, -1, true, node.is_string() ? LayerProblem::NotAChoice : LayerProblem::WrongType);
      } else {
        layer.fields["register"] = *v;
      }
    } else {  // reply_words_max, or a card's bark_words_max
      const bool bark = layer.of == LayerOf::Card;
      const auto v = node.value<std::int64_t>();
      if (!node.is_integer() || !v) {
        f.add(k, -1, true, LayerProblem::WrongType);
      } else if (*v < (bark ? kLayerBarkWordsMin : kLayerReplyWordsMin) ||
                 *v > (bark ? kLayerBarkWordsMax : kLayerReplyWordsMax)) {
        f.add(k, -1, true, LayerProblem::OutOfRange);
      } else {
        layer.fields[std::string(k)] = *v;
      }
    }
  }
  if (f.errors()) return std::nullopt;
  return layer;
}

std::uint32_t layer_rev(std::string_view text) {
  if (text.size() > kLayerFileMaxBytes || proto::unsafe_for_toml(text, proto::TomlText::Player)) return 0;
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) return 0;
  const auto rev = parsed.table()["rev"].value<std::int64_t>();
  return rev && *rev > 0 && *rev <= std::numeric_limits<std::uint32_t>::max() ? static_cast<std::uint32_t>(*rev) : 0;
}

std::string layer_text(const PersonaLayer& layer) {
  if (layer.of == LayerOf::Own) return own_text(layer);
  if (layer.of == LayerOf::Tarnished) return tarnished_text(layer);
  std::string out;
  out += "# Your own layer over EldenNet's profile \"" + layer.persona +
         "\", written by EldenNet's profile editor (NPC §4.7). EldenNet's own file is never changed.\n";
  out += "schema = " + std::to_string(kLayerSchema) + "\n";
  out += "target = " + toml_string(target_of(layer.persona, layer.of)) + "\n";
  out += "rev = " + std::to_string(layer.rev) + "\n";
  if (!layer.base_hash.empty()) out += "base_hash = " + toml_string(layer.base_hash) + "\n";
  if (layer.assisted) out += "drafted = \"assisted\"\n";
  for (const std::string_view key : layer_fields(layer.of)) {
    const auto it = layer.fields.find(std::string(key));
    if (it == layer.fields.end()) continue;
    out += std::string(key) + " = ";
    if (it->is_string()) {
      out += toml_string(it->get<std::string>());
    } else if (it->is_number_integer()) {
      out += std::to_string(it->get<std::int64_t>());
    } else if (it->is_array()) {
      out += "[";
      bool first = true;
      for (const auto& v : *it) {
        if (!v.is_string()) continue;
        out += (first ? "" : ", ") + toml_string(v.get<std::string>());
        first = false;
      }
      out += "]";
    } else {
      out += "\"\"";  // never: the editor's glue writes the fields' own kinds
    }
    out += "\n";
  }
  return out;
}

// The wording of what a layer writes, its instructions and its subjects.
static void layer_wording(Findings& f, const Lexicon& lexicon, const PersonaLayer& layer) {
  if (const auto it = layer.fields.find("instructions"); it != layer.fields.end() && it->is_string()) {
    wording_of(f, lexicon, "instructions", -1, it->get<std::string>(), false);
  }
  if (const auto it = layer.fields.find("subjects"); it != layer.fields.end() && it->is_array()) {
    for (std::size_t i = 0; i < it->size(); ++i) {
      if ((*it)[i].is_string()) wording_of(f, lexicon, "subjects", static_cast<int>(i), (*it)[i].get<std::string>(), true);
    }
  }
}

// The player's own characters (S15.1.c): the wording of all they hold, and the two blocks of the prompt they fill
// themselves. One with an error leaves the pack, its row with it.
static void apply_own(ContentPack& pack, const DialoguePrompt& prompt, const Lexicon& lexicon,
                      std::vector<LayerFinding>& findings) {
  for (const PersonaLayer& layer : pack.layers) {
    if (layer.of != LayerOf::Own) continue;
    const auto persona = std::find_if(pack.personas.begin(), pack.personas.end(),
                                      [&](const Persona& p) { return p.id == layer.persona; });
    if (persona == pack.personas.end()) continue;
    Findings f(layer.file, findings);
    for (const auto& [key, value] : layer.fields.items()) {
      if (key == "pronouns" || key == "register") continue;  // one of a closed list
      if (value.is_string()) wording_of(f, lexicon, key, -1, value.get<std::string>(), false);
      if (!value.is_array()) continue;
      for (std::size_t i = 0; i < value.size(); ++i) {
        const auto& words = value[i].is_object() ? value[i]["text"] : value[i];  // `later`'s items are {text, choice}
        wording_of(f, lexicon, key, static_cast<int>(i), words.get<std::string>(), key == "subjects");
      }
    }
    if (f.errors()) {
      std::erase_if(pack.rows, [&](const PersonaRow& r) { return r.id == layer.persona; });
      pack.personas.erase(persona);
      continue;
    }
    const nlohmann::json record = persona->resolved(0);
    DialogueContext c;
    c.persona = persona->id;
    c.record = &record;
    c.name = persona->display_name_fallback;
    const auto measure = [&](Block b, std::string_view field, LayerProblem problem) {
      const std::uint32_t cap = kBlocks[static_cast<std::size_t>(b)].cap +
                                (b == Block::Voice && layer.fields.contains("instructions") ? kNoteRoom : 0);
      if (const auto tokens = prompt.block_tokens(c, b); tokens && *tokens > cap) {
        f.add(field, -1, false, problem, cap, *tokens);
      }
    };
    measure(Block::Identity, "identity", LayerProblem::Block2);
    measure(Block::Voice, "instructions", LayerProblem::Block4);
  }
}

// The Tarnished's own bio: the wording of both its fields, then block 8's words, each field ended as a sentence.
static void apply_tarnished(ContentPack& pack, const Lexicon& lexicon, std::vector<LayerFinding>& findings) {
  pack.tarnished_seen.clear();
  for (const PersonaLayer& layer : pack.layers) {
    if (layer.of != LayerOf::Tarnished) continue;
    Findings f(layer.file, findings);
    std::string seen;
    for (const std::string_view field : kTarnishedFields) {
      const auto it = layer.fields.find(std::string(field));
      if (it == layer.fields.end()) continue;
      std::string text = it->get<std::string>();
      wording_of(f, lexicon, field, -1, text, false);
      while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\n')) text.pop_back();
      if (text.empty()) continue;
      if (std::string_view(".!?\"").find(text.back()) == std::string_view::npos && !text.ends_with("…")) text += '.';
      seen += (seen.empty() ? "" : " ") + text;
    }
    if (!f.errors()) pack.tarnished_seen = std::move(seen);
  }
}

void apply_layers(ContentPack& pack, const DialoguePrompt& prompt, const Lexicon& lexicon,
                  std::vector<LayerFinding>& findings) {
  constexpr std::size_t kVoice = static_cast<std::size_t>(Block::Voice);
  for (const PersonaLayer& layer : pack.layers) {
    if (layer.of != LayerOf::Persona && layer.of != LayerOf::Character) continue;  // apply_card_layers', and below
    Findings f(layer.file, findings);
    const auto persona = std::find_if(pack.personas.begin(), pack.personas.end(),
                                      [&](const Persona& p) {
                                        return p.id == layer.persona &&
                                               p.character.has_value() == (layer.of == LayerOf::Character);
                                      });
    if (persona == pack.personas.end()) {
      f.add("", -1, true, LayerProblem::Target);  // a profile the indexes lack, or one turned off: never merged
      continue;
    }
    layer_wording(f, lexicon, layer);
    if (f.errors()) continue;
    Persona merged = *persona;
    merged.layer = layer;
    if (const auto it = layer.fields.find("register"); it != layer.fields.end() && it->is_string()) {
      merged.reg = schema::enum_of<Register>(it->get<std::string>(), kRegisterNames, merged.reg);
    }
    if (const auto it = layer.fields.find("reply_words_max"); it != layer.fields.end() && it->is_number_integer()) {
      merged.reply_words_max = static_cast<std::uint8_t>(it->get<std::int64_t>());
    }
    // Block 4 with the player's instructions and register, measured as the shipped one is, the note's own room beside
    // its cap (O109 (b)); past both, a warning, since the file is the player's own.
    if (layer.fields.contains("instructions") || layer.fields.contains("register")) {
      const nlohmann::json record = merged.resolved(0);
      DialogueContext c;
      c.persona = merged.id;
      c.record = &record;
      c.name = merged.display_name_fallback;
      const std::uint32_t cap = kBlocks[kVoice].cap + (layer.fields.contains("instructions") ? kNoteRoom : 0);
      if (const auto tokens = prompt.block_tokens(c, Block::Voice); tokens && *tokens > cap) {
        f.add("instructions", -1, false, LayerProblem::Block4, cap, *tokens);
      }
    }
    *persona = std::move(merged);
  }
  apply_own(pack, prompt, lexicon, findings);
  apply_tarnished(pack, lexicon, findings);
}

void apply_card_layers(CardSet& cards, std::span<const PersonaLayer> layers, const Lexicon& lexicon,
                       std::vector<LayerFinding>& findings) {
  for (const PersonaLayer& layer : layers) {
    if (layer.of != LayerOf::Card) continue;
    Findings f(layer.file, findings);
    const auto at = cards.index(layer.persona);
    if (!at) {
      f.add("", -1, true, LayerProblem::Target);  // a card the index lacks, or one turned off: never merged
      continue;
    }
    layer_wording(f, lexicon, layer);
    if (f.errors()) continue;
    Card& card = cards.cards[*at];
    card.shipped = card.record;
    for (const auto& [key, value] : layer.fields.items()) card.record[key] = value;
    if (const auto it = layer.fields.find("instructions"); it != layer.fields.end() && it->is_string()) {
      card.instructions = it->get<std::string>();
    }
    if (const auto it = layer.fields.find("subjects"); it != layer.fields.end() && it->is_array()) {
      card.subjects.clear();
      for (const auto& s : *it) {
        if (s.is_string()) card.subjects.push_back(s.get<std::string>());
      }
    }
    if (const auto it = layer.fields.find("register"); it != layer.fields.end() && it->is_string()) {
      card.reg = schema::enum_of<Register>(it->get<std::string>(), kRegisterNames, card.reg);
    }
    if (const auto it = layer.fields.find("bark_words_max"); it != layer.fields.end() && it->is_number_integer()) {
      card.bark_words_max = static_cast<std::uint8_t>(it->get<std::int64_t>());
    }
    card.hash = card_hash(card.record);
    card.layer = layer;
  }
}

bool LayerCheck::ok() const noexcept {
  return std::none_of(findings.begin(), findings.end(), [](const LayerFinding& f) { return f.error; });
}

std::map<std::string, LayerCheck> check_layers(std::span<const ContentFile> files) {
  std::map<std::string, LayerCheck> out;
  bool of_cards = false;
  for (const ContentFile& f : files) {
    const auto target = f.origin == ContentOrigin::Override ? layer_target(f.path) : std::nullopt;
    if (!target) continue;
    out.try_emplace(f.path);
    of_cards = of_cards || target->of == LayerOf::Card;
  }
  if (out.empty()) return out;
  const auto down = [&](bool cards_only) {
    for (auto& [path, check] : out) {
      if (cards_only && layer_target(path)->of != LayerOf::Card) continue;
      check = LayerCheck{};
      check.findings.push_back(LayerFinding{path, "", -1, true, LayerProblem::ContentDown, 0, 0});
    }
  };
  const auto place = [&](std::vector<LayerFinding>&& found) {
    for (LayerFinding& f : found) {
      if (const auto it = out.find(f.file); it != out.end()) it->second.findings.push_back(std::move(f));
    }
  };
  const auto keep = [&](const PersonaLayer& l) {
    if (const auto it = out.find(l.file); it != out.end()) it->second.layer = l;
  };
  auto pack = load_content(files);
  if (!pack) {
    down(false);
    return out;
  }
  auto speech = load_speech(*pack);
  if (!speech || !speech->prompt || !speech->lint) {
    down(false);
    return out;
  }
  std::vector<LayerFinding> found = pack->layer_findings;
  apply_layers(*pack, *speech->prompt, speech->lint->lexicon(), found);
  place(std::move(found));
  for (const Persona& p : pack->personas) {
    if (p.layer) keep(*p.layer);
  }
  for (const PersonaLayer& l : pack->layers) {  // the player's own characters, where still among the profiles
    if (l.of == LayerOf::Own && pack->persona(l.persona) != nullptr) keep(l);
    if (l.of == LayerOf::Tarnished && out[l.file].ok()) keep(l);
  }
  if (!of_cards) return out;
  std::vector<ContentError> ignored;  // disable.toml's and the like: the load's own to say
  auto cards = load_cards(pack->others, speech->lint->lexicon(), pack->rows, pack->disabled_cards, ignored);
  if (!cards) {
    down(true);
    return out;
  }
  std::vector<LayerFinding> of_a_card;
  apply_card_layers(*cards, pack->layers, speech->lint->lexicon(), of_a_card);
  place(std::move(of_a_card));
  for (const Card& c : cards->cards) {
    if (c.layer) keep(*c.layer);
  }
  return out;
}

LayerCheck check_layer(std::span<const ContentFile> files, const ContentFile& candidate) {
  std::vector<ContentFile> all;
  all.reserve(files.size() + 1);
  for (const ContentFile& f : files) {
    if (f.path != candidate.path) all.push_back(f);
  }
  all.push_back(ContentFile{candidate.path, candidate.text, ContentOrigin::Override});
  auto checked = check_layers(all);
  const auto it = checked.find(candidate.path);
  return it != checked.end() ? std::move(it->second) : LayerCheck{};
}

}  // namespace en::core
