// The bio's shared fields, read into the record (bio.hpp).
#include "bio.hpp"

#include <string>

#include "en/core/profile.hpp"  // record_hash
#include "belongs_read.hpp"     // proposal 0009 §2.1

namespace en::core::bio {

std::vector<Tic> read_tics(const toml::array& tics) {
  std::vector<Tic> out;
  for (const toml::node& n : tics) {
    const toml::table& tt = *n.as_table();
    out.push_back(Tic{tt["text"].value_or(std::string()),
                      static_cast<std::uint8_t>(tt["max_per_conversation"].value_or(std::int64_t{1}))});
  }
  return out;
}

void read_shared(const toml::table& t, const ContentFile& file, const PersonaRow& row, std::string_view index,
                 Persona& p, Errors& errors) {
  p.id = t["id"].value_or(std::string());
  p.file = file.path;
  p.origin = file.origin;
  p.hash = record_hash(file.text);
  if (p.id != row.id) errors.add(file.path, line_of(*t.get("id")), "id: must be the id its row in " + std::string(index) + " gives");
  // PL12: a shipped persona records how it was drafted and its review (a test persona and the player's own need not).
  if (file.origin == ContentOrigin::Shipped && !row.test_only && (!t.contains("drafted") || !t.contains("review"))) {
    errors.add(file.path, line_of(*t.get("id")), std::string("drafted, review: a shipped ") + (p.character ? "character" : "persona") + " must set both (PL12)");
  }
  if (const auto honesty = t["private"]["honesty"].value<std::string>()) {
    const std::string_view h = *honesty;
    const bool known = h.rfind("truthful", 0) == 0 || h.rfind("guarded", 0) == 0 || h.rfind("liar", 0) == 0;
    if (!known) errors.add(file.path, line_of(*t["private"]["honesty"].node()), "private.honesty: must start with truthful, guarded or liar");
  }
  p.display_name_fallback = t["display_name_fallback"].value_or(std::string());
  p.title = t["title"].value_or(std::string());  // optional: empty means none (O196)
  if (const auto* tags = t["tags"].as_table()) {  // O193: each a word of the catalogue's (who.cpp checks which)
    for (auto&& [k, v] : *tags) {
      const std::string word = v.value_or(std::string());
      if (!is_slug(word, 32)) {
        errors.add(file.path, line_of(v), "tags." + std::string(k.str()) +
                                              ": must be a word: lower-case letters, digits and '_' (O193)");
        continue;
      }
      p.tags.emplace(std::string(k.str()), word);
    }
  }
  if (const auto* bt = t["belongs"].as_table()) p.belongs = read_belongs(*bt, file.path, errors);  // proposal 0009 §2.1
  p.reg = enum_of<Register>(t["register"].value_or(std::string()), kRegisters, Register::Formal);
  // The player's own number for somebody they wrote; a shipped profile's is left aside (behaviour.hpp's ReplyLimits).
  if (const auto words = t["reply_words_max"].value<std::int64_t>(); words && row.own) {
    p.reply_words_max = static_cast<std::uint8_t>(*words);
  }
  p.address_forms = strings_at(t, "address_forms");
  p.deflections = strings_at(t, "deflections");
  if (const auto* voice = t["voice"].as_table()) {
    p.openers = strings_at(*voice, "openers");
    if (const auto* tics = (*voice)["tics"].as_array()) p.tics = read_tics(*tics);
  }
}

}  // namespace en::core::bio
