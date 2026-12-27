#pragma once
// The memory job outside the game (MEM §3; proposal 0023): short talks of our own, each with what the character's
// journal held before it, as the very requests the job sends (memory_messages, its schema and its sampling), exported
// as one Jobrunner jobpack; and the replies read back as the job reads them (validate_reply).
//
// The set:
//
//   schema = 1
//   name = "talks"
//   kind = "memory_job"
//   pack = "m1-what-to-keep"               # the jobpack: a slug of at most 40 characters
//   seed = 1                               # each talk's runs take seeds seed, seed + 1, ...
//   seeds = 3
//   talks = "talks"                        # the folder beside the set that holds one file a talk
//
// A talk's file (tests/recall/talks/README.md): `who`, any [[before]] (a memory the journal holds already), its
// [[line]]s, and [after], which says in plain words what the journal should hold then.
//
// The import writes a reading sheet (CSV) with no server or model in it: for each talk a row with what should come of
// it, then for each reply the summary and what it did to every memory. Whether that is right, the reader says: words
// can't be held to a rule here. The sheet holds model text: local only, never committed or uploaded.
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "eval_x1.hpp"

namespace en::tools {

struct MemoryTalk {
  struct Before {
    std::string id, text, basis, about;
    double weight = 0;
  };
  struct Said {
    bool player = false;
    std::string text;
  };
  std::string id;  // its file's name, without the ending
  std::string who;
  std::vector<Before> before;
  std::vector<Said> lines;
  std::vector<std::pair<std::string, std::string>> after;  // ("new", "..."), in the file's order
};

struct MemorySet {
  std::string name, pack;
  int seed = 1, seeds = 3;
  std::vector<MemoryTalk> talks;  // by their files' names
};

[[nodiscard]] bool is_memory_set(std::string_view text);
[[nodiscard]] proto::Expected<MemoryTalk, std::string> parse_memory_talk(std::string id, std::string_view text);
[[nodiscard]] proto::Expected<MemorySet, std::string> parse_memory_set(std::string_view text,
                                                                       const std::filesystem::path& folder);

class MemoryAsks {
 public:
  // Every talk as the job's request, over the built-in content; or the first problem.
  [[nodiscard]] static proto::Expected<MemoryAsks, std::string> make(const MemorySet& set);
  MemoryAsks(MemoryAsks&&) noexcept;
  MemoryAsks& operator=(MemoryAsks&&) noexcept;
  ~MemoryAsks();

  [[nodiscard]] const std::vector<X1Item>& items() const noexcept;  // one a talk, in the set's order
  struct Read {
    struct One {
      // "new", "changed", "as it was", "over", or "off the list": neither kept nor over, so no longer on the journal's
      // short list, and remembered still.
      std::string what;
      std::string id, text, basis, weight, about, subjects;
    };
    std::string failure;  // why the job would ask again, in its own word; empty: taken
    std::string summary, feeling;
    std::vector<One> memories;
    std::size_t dropped = 0;  // sentences and memories left out by the job's own rules
  };
  [[nodiscard]] Read read(std::size_t item, std::string_view reply, std::string_view finish) const;

 private:
  struct Impl;
  explicit MemoryAsks(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

[[nodiscard]] proto::Expected<X1Jobpack, std::string> memory_jobpack(const MemorySet& set, const MemoryAsks& asks);

struct MemorySheet {
  std::string sheet;       // CSV; model text
  nlohmann::json summary;  // numbers and labels only
  std::string printed;     // numbers and the models' bounded names
};
[[nodiscard]] MemorySheet memory_sheet(const MemorySet& set, const MemoryAsks& asks, const X1Import& import);

}  // namespace en::tools
