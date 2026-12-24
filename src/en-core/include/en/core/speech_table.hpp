#pragma once
// `identity/speech.toml` (NPC §1.3; DESIGN §7.5; v0.4 slice 1): who is perceived, who may speak and who may remember,
// keyed by persona, persona row, NpcParam row, row range or model. Our own file; its `brief` and `note` are our own
// words. Pure: the content loader hands the text over.
//
// Precedence, most specific first: `persona_row` > `persona` > `param` > `range` (narrowest first) > `model` >
// `[default]`. An entry applies to every character it matches, whatever it resolved to (a persona inside a silent
// family speaks only through an entry of its own, DESIGN §7.5); `[default]` applies only to a character that resolved
// to nothing. With no entry, a persona is perceived, speaks and remembers, and a card is perceived and speaks as its
// `speech` says, and never remembers. A character profile speaks as its own file says, and no entry stands over it but
// a `persona_row` naming one of its forms: one man can be a foe the game voices and, under another row or a boss bar (the
// form "boss"), one it never does (O217). The built-in rules (a) to (f) run in code after the file and no entry
// overrides them (who.hpp).
//
// Load lints (errors): two entries of equal specificity for the same key (the same persona, the same row and form, the
// same param, the same model, or two ranges of the same width that overlap); a range whose ends are reversed; a
// `persona_row` whose persona has no row of that form. A `persona` or `persona_row` naming no persona of the pack is a
// warning; one that disable.toml turned off is none, and its entry waits for them.
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/proto/expected.hpp"

namespace en::core {

inline constexpr std::string_view kSpeechTablePath = "identity/speech.toml";

enum class Hint : std::uint8_t { None, NothingToSay };
[[nodiscard]] const char* to_string(Hint h) noexcept;  // "none", "nothing_to_say"

struct SpeechMatch {
  enum class Kind : std::uint8_t { PersonaRow, Persona, Param, Range, Model };
  Kind kind = Kind::Param;
  std::string persona;   // PersonaRow, Persona
  std::string form;      // PersonaRow
  std::uint32_t lo = 0;  // Param (lo == hi), Range
  std::uint32_t hi = 0;
  std::uint32_t model = 0;

  friend bool operator==(const SpeechMatch&, const SpeechMatch&) = default;
};

struct SpeechEntry {
  SpeechMatch match;
  bool perceivable = false;
  bool may_speak = false;
  bool may_remember = false;
  Hint hint = Hint::None;
  std::string brief;  // at most 24 characters, our own words: "nearby others" when no persona or card names it
  std::size_t line = 0;

  friend bool operator==(const SpeechEntry&, const SpeechEntry&) = default;
};

// What a character is, as far as the table asks: its persona and form if it resolved to one, and its row and model.
struct SpeechKey {
  std::string_view persona;  // empty: not a persona
  std::string_view form;
  std::uint32_t param = 0;
  std::uint32_t model = 0;
};

class SpeechTable {
 public:
  SpeechTable() = default;

  // `rows`: the persona index's rows (for the persona and form lints). Errors name the file, the line and the key, in
  // fixed words; `warnings` gets the entries that name no persona of the pack.
  [[nodiscard]] static proto::Expected<SpeechTable, std::vector<ContentError>> parse(
      const ContentFile& file, std::span<const PersonaRow> rows, std::vector<ContentError>& warnings);

  // The most specific entry that matches, or none (then the caller's base values, or `[default]` when unresolved).
  [[nodiscard]] const SpeechEntry* find(const SpeechKey& key) const noexcept;
  // A character's: the `persona_row` entry for this form of it, or none (then its own file's `speech`).
  [[nodiscard]] const SpeechEntry* find_form(std::string_view character, std::string_view form) const noexcept;
  [[nodiscard]] const SpeechEntry& fallback() const noexcept { return default_; }  // `[default]`
  [[nodiscard]] std::span<const SpeechEntry> entries() const noexcept { return entries_; }

 private:
  SpeechEntry default_;               // the file's `[default]`; all false and no hint when it has none
  std::vector<SpeechEntry> entries_;  // sorted most specific first (ranges narrowest first), then by file order
};

}  // namespace en::core
