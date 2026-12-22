#pragma once
// A player's TOML file with a change made and the rest of it as the player left it: their comments, their order, their
// spacing (ARCH §11.6; WHY on S15.1.f). toml++ writes a table whole and knows no comment, so the pages' changes to
// settings.toml and providers.toml took a player's notes with them.
//
// `toml_keep` takes the text the file has and the table it must read as after, and changes only what differs: a value
// in its place, a new key after the last of its table, a new table at the file's end, a key or a table no longer wanted
// taken out with its line and the comment on it. The comments on lines of their own all stay. What it made is then read
// again: where it does not read as `after` to the value, or toml_check.hpp would refuse it, or a change has a form it
// does not know (a table that becomes a value), the answer is the whole table written anew, as before. So the answer
// always reads as `after`.
//
// Not for secrets.toml: its writer overwrites every buffer that held a key (en-llm's edit_secrets); this does not.
#include <string>
#include <string_view>

#include <toml.hpp>

namespace en::proto {

// The table written whole, as toml++ writes it.
[[nodiscard]] std::string toml_whole(const toml::table& table);

// `before` as a text that reads as `after`. `kept`, when given, says whether the text is the player's own with the
// change made (true) or the table written whole.
[[nodiscard]] std::string toml_keep(std::string_view before, const toml::table& after, bool* kept = nullptr);

}  // namespace en::proto
