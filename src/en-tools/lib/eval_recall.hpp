#pragma once
// What a character says with hundreds of memories behind them (O283; proposal 0023): lines to somebody whose store
// holds an invented trader's memories (tests/recall), each asked as the first line of a new talk, through the store, the
// search by meaning and the core's choice as in the game; exported as one Jobrunner jobpack, and the replies read back.
//
// The set:
//
//   schema = 1
//   name = "say"
//   kind = "recalled"
//   pack = "m3-what-they-say"              # the jobpack: a slug of at most 40 characters
//   scenario = "../scenarios/talk/x.toml"  # who it is, and one talk before (store = true)
//   memories = "memories.txt"              # beside the set; its form is in tests/recall/README.md
//   leave = ["m14"]                        # those of them that don't fit the character
//   seed = 1                               # each line's runs take seeds seed, seed + 1, ...
//   seeds = 3
//   [[ask]]
//   code = "brother"
//   line = "I still can't get over how he died, my brother."
//   right = ["m4", "m32"]                  # what the line is about; none: nothing that is remembered
//
// The import writes a reading sheet (CSV) with no server or model in it: for each line what is right for it, what stood
// in the prompt, and the replies. Whether a reply uses it well, the reader says. The sheet holds model text: local only,
// never committed or uploaded.
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "eval_x1.hpp"

namespace en::tools {

struct RecallAsk {
  std::string code, line;
  std::vector<std::string> right;  // ids of the memories' file
};

struct RecallSet {
  std::string name, pack;
  std::filesystem::path scenario;
  int seed = 1, seeds = 3;
  struct Memory {
    std::string id, text;
    double weight = 0;
    std::vector<std::string> subjects;
  };
  std::vector<Memory> memories;  // without those left out
  std::vector<RecallAsk> asks;
};

[[nodiscard]] bool is_recall_set(std::string_view text);
[[nodiscard]] proto::Expected<RecallSet, std::string> parse_recall_set(std::string_view text,
                                                                       const std::filesystem::path& folder);

struct RecallBuild {
  std::vector<X1Item> items;  // one a line, in the set's order
  struct Seen {
    std::vector<std::string> right;    // the right memories that stand in the prompt, by id
    std::vector<std::string> brought;  // every line under "You remember of this:"
  };
  std::vector<Seen> seen;  // beside `items`
};
// Every line's request, with the search model of that file (cmake/search_model.cmake makes it), or none: words, people
// and subjects alone. An error is the first problem.
[[nodiscard]] proto::Expected<RecallBuild, std::string> build_recall(const RecallSet& set,
                                                                     const std::filesystem::path& search_model);
[[nodiscard]] proto::Expected<X1Jobpack, std::string> recall_jobpack(const RecallSet& set, const RecallBuild& build);

struct RecallSheet {
  std::string sheet;       // CSV; model text
  nlohmann::json summary;  // numbers and labels only
  std::string printed;     // numbers alone
};
[[nodiscard]] RecallSheet recall_sheet(const RecallSet& set, const RecallBuild& build, const X1Import& import);

}  // namespace en::tools
