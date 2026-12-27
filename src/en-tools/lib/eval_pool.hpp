#pragma once
// The prepared lines outside the game (NPC §9.5, §9.11; Lore's e365): for the characters, moments and opponents a set
// names, the very requests the pool's job sends (pool_messages, its schema and its sampling), exported as one Jobrunner
// jobpack, and the batches read back as the job reads them (parse_pool_reply, validate_pool_batch).
//
// The set:
//
//   schema = 1
//   name = "v13"
//   kind = "pool"
//   pack = "v13-lines"                     # the jobpack: a slug of at most 40 characters
//   seed = 1                               # each batch's runs take seeds seed, seed + 1, ...
//   seeds = 2
//   [[ask]]
//   who = ["istvan", "vyke"]               # personas and characters who fight, by their ids; or:
//   # card = "godrick_soldier"             #   a common fighter's card and its variant
//   # variant = "veteran"
//   stage = "found"                        # one `who` alone: a stage it fights at; default its first
//   moments = ["engaged", "low_hp"]        # the job's own keys; default every one the speaker has
//   against = ["tarnished", "other"]       # default ["tarnished"]; ["own"] for what a common fighter says to its
//                                          #   own side at rest: greet_npc, answer:idle, answer:greet_npc
//   recent = ["..."]                       # lines the key holds already, at most 6
//   note = "..."                           # for the reader
//
// With `one = true` beside `seeds`, the set asks as the fight goes instead (fight_lines.hpp; O262): each run is the call
// the game sends when a fighter's moment comes, for one line, on the `bark_fight` slot's sampling. An [[ask]] may then
// say what the game would know at that moment; `recent` is what was said in the fight:
//
//   shapes = ["short", "threat"]           # what the line is to be, one item each: cry, short, threat, call, ask;
//                                          #   default ["short"]; a call only with one of its own near
//   state = "hurt"                         # how the speaker fares: hurt, badly hurt; default well
//   near = 2                               # how many of its own stand near, 0 to 9
//   just_now = "..."                       # what one of them just said
//   ring = ["..."]                         # the speaker's own last lines, at most 6
//   may_name = true                        # the line may call the foe "Tarnished", as one in four may; never a call,
//                                          #   nor a line against another foe
//   struck_first = "now"                   # the Tarnished struck them, who had no quarrel with them, a moment ago
//                                          #   (now) or earlier in this fight (earlier); never against another foe
//
// A moment the job would never fill for that speaker, or never against that opponent, is refused: pool_keys and
// calm_keys say which there are. A mutter's keys (`idle`), which name a place and an hour, are not asked for here.
//
// The import writes a reading sheet (CSV), one row per line of every batch, with no server or model in it, so that it
// is read blind: a kept line is one the game would keep, and the reader answers it yes or no; a refused one names the
// check that refused it (the light check is off, as it ships). What the job then does with a short batch, its one
// retry, is not played here: the summary counts the batches that hold enough at once. The score joins the sheet and the
// results again and prints, for each model, its batches, its lines and the reader's answers: numbers, and no bar of its
// own. The sheet holds model text: local only, never committed or uploaded.
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/bark_pool.hpp"
#include "en/core/fight_lines.hpp"
#include "en/proto/expected.hpp"
#include "eval_x1.hpp"

namespace en::tools {

struct PoolAsk {
  std::vector<std::string> who;  // or
  std::string card, variant;
  std::string stage;
  std::vector<std::string> moments, against, recent;
  std::string note;
  // With PoolSet::one.
  std::vector<core::FightShape> shapes;
  core::LiveMoment moment;
  bool may_name = false;
  core::StruckFirst::When struck_first = core::StruckFirst::When::No;
  std::size_t source_line = 0;
};

struct PoolSet {
  std::string name, pack;
  int seed = 1, seeds = 2;
  bool one = false;  // one line for each moment, as the fight goes, in place of batches
  std::vector<PoolAsk> asks;
};

[[nodiscard]] bool is_pool_set(std::string_view text);
[[nodiscard]] proto::Expected<PoolSet, std::string> parse_pool_set(std::string_view text);

// The set's batches over the built-in content, and the reading of their replies.
class PoolAsks {
 public:
  // Every key the set asks for, in its order; or the first problem (nobody of that id, one who doesn't fight, a stage
  // or moment they don't have, the same batch twice).
  [[nodiscard]] static proto::Expected<PoolAsks, std::string> make(const PoolSet& set);
  PoolAsks(PoolAsks&&) noexcept;
  PoolAsks& operator=(PoolAsks&&) noexcept;
  ~PoolAsks();

  [[nodiscard]] const std::vector<X1Item>& items() const noexcept;  // `persona` who, `register_name` the stage or
                                                                    // variant, `code` the moment, `state` the opponent
  [[nodiscard]] const std::string& note(std::size_t item) const;    // its ask's, for the reader
  struct Read {
    bool readable = false;  // the reply held a list of lines; of one line: it held a word at all
    struct Line {
      std::string text;     // as it would show; a refused one as the model wrote it
      std::string refused;  // the check that refused it, in fixed words; empty: kept
    };
    std::vector<Line> lines;
    std::size_t kept = 0;
    std::size_t needed = core::kPoolBatchAcceptMin;  // one, of one line
    [[nodiscard]] bool enough() const noexcept { return kept >= needed; }
  };
  [[nodiscard]] Read read(std::size_t item, std::string_view reply) const;
  // The written lines the item's batch stands in for, and who says them: the card's label and the variant's temper.
  struct Written {
    std::string label, manner;
    std::vector<std::string> lines;
  };
  [[nodiscard]] Written written(std::size_t item) const;

 private:
  struct Impl;
  explicit PoolAsks(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

[[nodiscard]] proto::Expected<X1Jobpack, std::string> pool_jobpack(const PoolSet& set, const PoolAsks& asks);

struct PoolSheet {
  std::string sheet;       // CSV; model text
  nlohmann::json summary;  // numbers and labels only
  std::string printed;     // numbers and the models' bounded names
};
[[nodiscard]] PoolSheet pool_sheet(const PoolSet& set, const PoolAsks& asks, const X1Import& import);

// What the taste test (NPC §12.3, X2; tools/taste) makes its pairs of, for each key the set asks for: who speaks and
// their manner in our words, the moment, the card's own written lines, and each model's kept lines, each line once. The
// file holds model text and names the models, so it stays local, and no rater sees it.
[[nodiscard]] nlohmann::json pool_taste(const PoolSet& set, const PoolAsks& asks, const X1Import& import);

struct PoolScore {
  struct Model {
    std::string server, model;
    std::size_t batches = 0, failed = 0, enough = 0, lines = 0, kept = 0, right = 0;
  };
  std::vector<Model> models;
  std::vector<std::string> problems;  // the sheet's rows refused, by their numbers, never a value
  std::string printed;
};
// The labelled sheet, with the results it was made from.
[[nodiscard]] PoolScore score_pool_sheet(const PoolSet& set, const PoolAsks& asks, const X1Import& import,
                                         std::string_view sheet);

}  // namespace en::tools
