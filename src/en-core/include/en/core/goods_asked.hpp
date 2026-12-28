// Whether a line of the player's asks the one it is said to for what they have on offer (proposal 0024 §5; O285): to
// see or buy their goods, or to be taught what they teach. Then the screen beside them shows it, as it does when their
// own entry for it is chosen in the chat box.
//
// The signs are English, and take too few lines rather than too many: one that is missed is answered as any other, and
// the entry stands above the box; one that is taken wrongly puts a screen up that nobody asked for. A question about
// the trade itself ("Where do you find your goods?", "Why do you sell to us?") is none.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "en/core/talk_rows.hpp"

namespace en::core {

enum class GoodsAsked : std::uint8_t { None, Goods, Lessons };

[[nodiscard]] GoodsAsked goods_asked(std::string_view line);

// The entry of `rows` that opens the goods `line` asks for: the one whose words the line is, as the box's button says
// them, else the one that is meant, which for lessons is one whose own words speak of them. None when the line asks for
// nothing of the kind or nothing is on offer.
[[nodiscard]] const TalkRow* goods_row(std::string_view line, std::span<const TalkRow> rows);

}  // namespace en::core
