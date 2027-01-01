// Whose turn a reply is. Somebody who wants a thing back, or has goods to sell, brings it up in every reply, whatever
// is said to them: the talk above shows them doing so, and a model goes on as the talk goes (V116 to V119, WHY§2129).
// So where their last reply has just offered or asked, block 11 says for one reply that this is said, and that the
// reply is the Tarnished's (the owner, 2026-12-28: "Let it in"; O287). Not where the newest line asks for the offer
// itself: then they speak of it, as anyone would.
//
// All by the words alone, which are English, and by what the persona seeks; pure. The signs take too few replies
// rather than too many: one that is missed is answered as before.
#pragma once

#include <span>
#include <string>
#include <string_view>

namespace en::core {

// Whether a reply offers the Tarnished something, asks something of them, or names what the persona would have of them:
// `seeks`, the persona's own list, of which only what is to be had, sold or brought counts ("Have her necklace back"),
// and not what it would hear, keep or know. A question out of interest ("What brings you here?") asks nothing of them.
[[nodiscard]] bool offers_or_asks(std::string_view reply, std::span<const std::string> seeks);

// Whether the reply to `line` is the Tarnished's: `last`, what the persona said before it, offered or asked, and the
// line doesn't ask for that.
[[nodiscard]] bool their_turn(std::string_view line, std::string_view last, std::span<const std::string> seeks);

}  // namespace en::core
