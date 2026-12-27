#pragma once

// The player's addressee (NPC §9.2; O97, O164): the decision call that picks whom a line the Tarnished sends with no
// one named is for, when two or more profiled NPCs who hear it may answer it. Code gathers and labels the options and
// puts the labels in place of the names; the model picks one; the header's target is the rule and the fallback.

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/content.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

inline constexpr std::string_view kAddresseeTask = "player_addressee";
inline constexpr std::string_view kAddresseeTemplate = "prompts/decisions/20_addressee.j2";
inline constexpr std::string_view kAddresseeQuestion = "Whom is the Tarnished speaking to?";
inline constexpr std::size_t kAddresseeMaxOptions = 12;  // the header's target and the 11 nearest others

// `text` with every name of `names` (each a name and the label that stands for it) replaced by its label: a whole word
// or words, case and accents aside, a hyphen as good as a space, the longest name first where two could match at one
// place (NPC §9.2). A name of one letter counts only as a capital, and never as a part of "I'd" or "D'you". What two of
// them would both answer to is nobody's name.
[[nodiscard]] std::string labelled(std::string_view text, std::span<const std::pair<std::string, std::string>> names);

// What a line may call `p` by, besides `shown`, the name on screen: every name it goes by on its road, and of a name of
// several words each capitalised one of five letters or more ("Nepheli", "Gideon"), but never a title, a trade or a word
// of kin. Of our own names alone, which hold the short form too: the game says "Smithing Master Hewg", we say "Hewg".
[[nodiscard]] std::vector<std::string> called_by(const Persona& p, std::string_view shown);

struct AddresseeOption {
  std::string key;      // its neutral label: A, B, …
  std::string name;     // as the header shows it; never sent, only replaced by the key in the quoted lines
  std::string summary;  // who its persona is at its stage (Persona::summary_at)
  int metres = 0;       // how far off they stand; 0: not told
  bool companion = false;  // travels along with no body (O242)
  std::vector<std::string> also{};  // what else the line may call them by (called_by), replaced alike
};

struct AddresseeInput {
  std::string line;                    // the Tarnished's line, as sent
  std::vector<AddresseeOption> options;  // 2 to 12, in the order of their labels
  std::string target;                  // the header's target's key: the rule
  std::optional<std::string> last;     // the last line shown to the Tarnished: the target's, or `parted`'s when open
  // The other signs a line's addressee is read by, as SkyrimNet's selector gives them (O255): a line sent from a box
  // with nobody in it (`target` is the likeliest then, and nobody has been addressed), whom the Tarnished looks at, and
  // whom they spoke with a moment ago, each by key or empty.
  bool open = false;
  std::string looked;
  std::string parted;
};

// The call: task "player_addressee", the line and the last line with names put to labels, each option's summary, the
// target's key as the rule; its messages from the pack's template where `files` holds it (else the decision client's
// built-in layout). A template that fails to render leaves the built-in layout too.
[[nodiscard]] proto::DecisionCall addressee_call(const AddresseeInput& in, std::span<const ContentFile> files);

}  // namespace en::core
