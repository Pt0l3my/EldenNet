// Whether the persona's last reply offered or asked for something, and the newest line leaves it lie (Lore's V116 to
// V119, WHY§2136; the owner, 2026-12-28: "Let it in"). A model that sees its own offer beside each new line makes it
// again in every reply: a merchant told of a dream sells arrows against it. So on that one turn block 11 says that the
// offer has been made, and that this reply is about what the Tarnished said. Where the line takes the offer up, asks
// back or points at what was said ("How far is it?", "Why?"), nothing is added: there the offer is the answer.
//
// By the words alone, which are English; pure. A reply taken wrongly costs little, since it is then only told to
// speak of what was said to it; an offer that is missed is made once more, as before.
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/prompt.hpp"  // Turn

namespace en::core {

// What a persona wants of whoever comes by, from its own record.
struct Want {
  std::vector<std::string> words;  // the stems of what somebody else is to do about it, sorted ("fort", "knight")
  bool sells = false;              // it trades

  friend bool operator==(const Want&, const Want&) = default;
};

// `seeks`: the record's `private.seeks`, of which those count that somebody else is to meet ("Have his fort won back",
// not "Get on with the work"); `road`: its stage's, which may say that it trades now.
[[nodiscard]] Want want_of(std::span<const std::string> seeks, std::string_view road);

// Whether a reply offers something or asks a deed of the Tarnished: by the words of asking ("would you", "if you could",
// "bring me"), by wares, in one who trades, or by what it wants.
[[nodiscard]] bool offers_or_asks(std::string_view reply, const Want& want);

// Whether a line stays with that: it asks back or points at what was said, answers it, asks for wares or names what is
// wanted.
[[nodiscard]] bool takes_it_up(std::string_view line, const Want& want);

// Whether the sentence is due: the talk so far (`history`) ends on an offer of the persona's, and none of the newest
// lines takes it up or has a word of that reply in it.
[[nodiscard]] bool offer_left_lying(std::span<const Turn> history, std::span<const std::string> newest,
                                    const Want& want);

}  // namespace en::core
