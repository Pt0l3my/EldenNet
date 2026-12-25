#pragma once
// What the sets whose replies are read by hand share (eval_callout.hpp, eval_pool.hpp): the forms their files are held
// to, and the codes that keep a reading sheet blind.
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <toml.hpp>

#include "eval_x1.hpp"

namespace en::tools {

// "line 12: what is wrong", by the node's place in its file.
[[nodiscard]] std::string at_line(const toml::node& n, const std::string& what);
// 1 to `max` of a-z, 0-9, '_' and '-'.
[[nodiscard]] bool set_slug(std::string_view s, std::size_t max);
// A line of ours in a prompt or a sheet: one line of printable text, at most `max` bytes, no space at either end.
[[nodiscard]] bool set_line_ok(std::string_view s, std::size_t max);
[[nodiscard]] std::string trimmed(std::string_view s);

// A reply's code in the sheet: of its item, run, server and model, so that the score can join the two again while the
// sheet names neither.
[[nodiscard]] std::string reply_code(const X1Line& l);
// Each server and model the results name, in the order they first do.
[[nodiscard]] std::vector<std::pair<std::string, std::string>> models_of(const X1Import& import);

}  // namespace en::tools
