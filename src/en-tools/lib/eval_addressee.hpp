#pragma once
// Whom a line is for, outside the game (NPC §9.2; O97, O164, O255): scenes of two to twelve people near the Tarnished,
// a line sent with no one named, and whom it is plainly for. Each prompt is made by the core's own addressee_call over
// the shipped personas, exported as an item of a Jobrunner jobpack at the `decisions` slot's temperature, and the
// label that comes back is read as the decision client reads a plain answer. Whom each line is for is written in the
// set before any answer is seen, so the results need no reader. Beside each model stands the rule alone, which the
// game falls back on: what it would have picked with no model at all.
//
// The set (tests/addressee/rooms.toml):
//
//   schema = 1
//   name = "rooms"
//   kind = "addressee"
//   pack = "v53-whom-it-is-for"            # the jobpack: a slug of at most 40 characters
//   [[scene]]
//   code = "t01"                           # in the item's id, <set>-<code>: 1 to 8 of a-z and 0-9
//   kind = "trade"                         # what the line goes by (kAddresseeKinds): the counts are by it
//   near = ["hewg:unbound 3", "fia 6"]     # profile ids, a stage's id after a colon (default: the first stage), and
//                                          #   how many metres off; "-" for one who travels along unseen (O242)
//   line = "Can you mend my sword?"
//   to = ["hewg"]                          # whom it is for: any of these is right
//   speaking = "fia"                       # the one the Tarnished is speaking with; without it, no one yet
//   looked = "fia"                         # the one the Tarnished looks at
//   parted = "fia"                         # the one spoken with a moment ago
//   last = "..."                           # the last line shown to them: `speaking`'s, or `parted`'s
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"
#include "eval_x1.hpp"

namespace en::tools {

// By name in the line; by what they are; by whom the Tarnished looks at; by what was last said; the nearest, for want
// of anything else; the one spoken with, for want of anything else; from the one spoken with to another; a line that
// speaks of somebody near and is not for them; one who travels unseen.
inline constexpr std::array<std::string_view, 9> kAddresseeKinds = {"named", "trade", "looked", "parted", "nearest",
                                                                    "stays", "turns", "about",  "unseen"};

struct AddresseeScene {
  struct Near {
    std::string persona, stage;  // no stage: the first
    int metres = 0;
    bool unseen = false;
  };
  std::string code, kind, line, speaking, looked, parted;
  std::optional<std::string> last;
  std::vector<Near> near_by;
  std::vector<std::string> to;
  std::size_t source_line = 0;
};

struct AddresseeSet {
  std::string name, pack;
  std::vector<AddresseeScene> scenes;
};

[[nodiscard]] bool is_addressee_set(std::string_view text);
[[nodiscard]] proto::Expected<AddresseeSet, std::string> parse_addressee_set(std::string_view text);

// A scene as the core asks it, with whom each label stands for.
struct AddresseeAsk {
  proto::DecisionCall call;
  std::vector<std::string> people;  // by label: people[0] is A
  [[nodiscard]] std::string who(std::string_view key) const;  // empty: no such label
};
struct AddresseeAsks {
  std::vector<AddresseeAsk> asks;  // in the scenes' order, as `items`
  std::vector<X1Item> items;
};
[[nodiscard]] proto::Expected<AddresseeAsks, std::string> build_addressee_asks(const AddresseeSet& set);
[[nodiscard]] proto::Expected<X1Jobpack, std::string> addressee_jobpack(const AddresseeSet& set,
                                                                        const AddresseeAsks& asks);

struct AddresseeResult {
  nlohmann::json summary;  // numbers, labels and the scenes' codes
  std::string printed;     // the same, for standard output, with the models' bounded names
};
[[nodiscard]] AddresseeResult addressee_result(const AddresseeSet& set, const AddresseeAsks& asks,
                                               const X1Import& import);

}  // namespace en::tools
