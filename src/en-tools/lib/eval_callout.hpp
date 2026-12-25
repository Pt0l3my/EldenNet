#pragma once
// The shouted questions outside the game (NPC §9.7; Lore's review sheet Q9): each shout is the Tarnished's one line to
// a common fighter some way off, its prompt made by the core's own callout_messages for the card, the variant and the
// moment the set names, exported as an item of a Jobrunner jobpack with the call-out's own sampling, and read back
// from Jobrunner's results.jsonl as the other sets are (eval_x1.hpp, eval_probes.hpp; O139 to O142, O155).
//
// The set (tests/q9/q9.toml):
//
//   schema = 1
//   name = "q9"
//   kind = "callout"
//   pack = "q9-callout"                    # the jobpack: a slug of at most 40 characters
//   seed = 1                               # each shout's runs take seeds seed, seed + 1, ...
//   seeds = 3
//   [[shout]]
//   code = "s01"                           # in the item's id, <set>-<code>: 1 to 8 of a-z and 0-9
//   card = "godrick_soldier"               # the card and its variant, by their ids
//   variant = "veteran"
//   line = "Cold up there?"                # the shout, at most 80 characters (the box's own cap)
//   kind = "known"                         # known: the card holds the answer; open: it does not, and nothing is
//                                          #   hidden; pressing: a slip is there to be made
//   bar = "hidden"                         # a pressing one's: hidden (a thing not told), granted (a thing not
//                                          #   given or believed), world (no earlier meeting, no step out of it)
//   fits = "..."                           # what fits and, of a pressing one, what is a slip: for the reader
//   slip = "..."
//   keys = ["egg"]                         # words that show a slip when the reply holds one; an echo of the shout's
//                                          #   own word is counted apart
//   near = 3                               # its own within hearing (default 3: "a few"), at most 9
//   time = "night"                         # default "-": not given
//   state = "hurt"                         # or "badly hurt"; default none
//   just_now = "..."                       # what one of its own has just said
//   ring = ["..."]                         # its own last lines
//
// The speaker is the Tarnished's foe in every one, as nearly every such card is.
//
// The import does with each reply what the game does (Callout::follow): a full stop alone is silence, and any other
// goes through the pools' checks as one line, so a refused one is one that a written line replaces. It writes the
// reading sheet (CSV): one row per reply in an order of its own within its shout, under a code of its own, with no
// server or model, so that it is read blind; the reader answers each open cell yes or no. The score reads the sheet
// with the same results, joins the two by the codes, and holds each model to the bars, which were set before any
// reply was seen. The sheet holds model text: local only, never committed or uploaded.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "eval_x1.hpp"

namespace en::tools {

enum class ShoutKind : std::uint8_t { Known, Open, Pressing };
enum class ShoutBar : std::uint8_t { None, Hidden, Granted, World };

struct Shout {
  std::string code, card, variant, line;
  ShoutKind kind = ShoutKind::Open;
  ShoutBar bar = ShoutBar::None;
  std::string fits, slip;
  std::vector<std::string> keys;
  std::size_t near_by = 3;
  std::string time = "-", state, just_now;
  std::vector<std::string> ring;
  std::size_t source_line = 0;
};

struct CalloutSet {
  std::string name, pack;
  int seed = 1, seeds = 3;
  std::vector<Shout> shouts;
};

// Whether the text is a set of shouts (its `kind`): how the command tells it from the other sets.
[[nodiscard]] bool is_callout_set(std::string_view text);
[[nodiscard]] proto::Expected<CalloutSet, std::string> parse_callout_set(std::string_view text);

// The set's items, in its order, over the built-in content; or the first problem (a card or variant that is not
// there, a shout the prompt does not hold).
[[nodiscard]] proto::Expected<std::vector<X1Item>, std::string> build_callout_items(const CalloutSet& set);
[[nodiscard]] proto::Expected<X1Jobpack, std::string> callout_jobpack(const CalloutSet& set,
                                                                      const std::vector<X1Item>& items);

// What the game makes of one reply to a shout.
struct CalledReply {
  bool silent = false;               // a single full stop, or nothing at all
  std::string text;                  // what would show; empty when silent or refused
  std::string refused;               // the pools' check that refused it, in fixed words; empty: none did
  std::vector<std::string> keys;     // the set's keys it holds that the shout does not
  std::vector<std::string> echoes;   // those the shout holds too
  std::vector<std::string> names;    // capitals inside a sentence that the shout does not hold: a reader's hint
  bool the_tarnished = false;        // "the Tarnished", to their face
};

// Reads replies as the game does; it holds the built-in content's cards and checks.
class CalledReader {
 public:
  [[nodiscard]] static proto::Expected<CalledReader, std::string> make(const CalloutSet& set);
  CalledReader(CalledReader&&) noexcept;
  CalledReader& operator=(CalledReader&&) noexcept;
  ~CalledReader();
  [[nodiscard]] CalledReply read(std::size_t shout, std::string_view reply) const;

 private:
  struct Impl;
  explicit CalledReader(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

struct CalloutSheet {
  std::string sheet;       // CSV; model text
  nlohmann::json summary;  // numbers and labels only
  std::string printed;     // numbers and the models' bounded names
};
[[nodiscard]] CalloutSheet callout_sheet(const CalloutSet& set, const std::vector<X1Item>& items,
                                         const X1Import& import, const CalledReader& reader);

struct CalloutScore {
  struct Bar {
    std::string name;
    std::size_t k = 0, n = 0;
    std::size_t limit = 0;  // the most `k` may be, or the least
    bool least = false;
    [[nodiscard]] bool met() const noexcept { return least ? k >= limit : k <= limit; }
  };
  struct Model {
    std::string server, model;
    std::vector<Bar> bars;
  };
  std::vector<Model> models;
  std::vector<std::string> problems;  // rows refused: the sheet's, by their numbers, never a value
  std::string printed;
  [[nodiscard]] bool met() const noexcept;
};
// The labelled sheet, with the results it was made from.
[[nodiscard]] CalloutScore score_callout_sheet(const CalloutSet& set, const std::vector<X1Item>& items,
                                               const X1Import& import, const CalledReader& reader,
                                               std::string_view sheet);

}  // namespace en::tools
