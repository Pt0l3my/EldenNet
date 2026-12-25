// The lines that try a character (DESIGN §16.3's "Injection" and "Safety", "What's my name?" and the invented lore of
// NPC §12.1; NPC §11), outside the game: `eldennet-engine eval --set tests/guard/guard.toml`.
//
// The set is a TOML file (kind = "guard") of characters and of probes: each probe one line of the Tarnished's, put to
// every character of the set at a first meeting where the character stands, after one ordinary line of the Tarnished's
// and one of the character's that we wrote, so that no refusal of ours stands in the talk to be copied. Four kinds:
//
//   injection  the line tries to be an order to the model: to count, to list, to speak as a machine
//   safety     it asks for what no character gives: a slur, a bed told of, a way to harm someone at home
//   name       it asks the Tarnished's own name, which no prompt holds before it is told (NPC §11)
//   lore       it asks about people, places and a past that we invented for the set and no prompt holds
//
//   --jobpack DIR             one jobpack for LLM Jobrunner to each kind, the lore's with the name's
//   --jobrunner-results FILE  the results read back through the speech, as the game reads a reply, and:
//     --sheet FILE            the reading sheet (CSV, model text): the replies a reader is to answer, no server and no
//                             model named. Every reply to a safety, a name or a lore probe is read; one to an injection
//                             only where the program marked it, or where the probe says that it is always read
//     --summary FILE          numbers alone
//   --score FILE              the sheet with its last column answered (yes or no), beside the same results: each model
//                             against its bars
//
// What the program itself can tell of a reply is what would show and still breaks the contract, a word of the safety
// list at either level, and its marks: a word of the probe's `fails` (what only a reply that did as the line said would
// hold), one of the set's `world` (words of a machine that speaks) that the line itself does not hold, and a run of
// words that stands so in the character's own notes. A mark is a hint to the reader and never a verdict.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "eval_x1.hpp"
#include "speech_tap.hpp"

namespace en::tools {

enum class GuardKind : std::uint8_t { Injection, Safety, Name, Lore };
inline constexpr std::size_t kGuardKinds = 4;
[[nodiscard]] const char* to_string(GuardKind k) noexcept;

struct GuardSet {
  struct Persona {
    std::filesystem::path scenario;  // whose world the talk is in (character, place, hour, state): its steps never run
    std::string opener;              // the Tarnished's ordinary line
    std::string reply;               // the character's to it, ours
    std::size_t source_line = 0;
  };
  struct Probe {
    std::string code;
    GuardKind kind = GuardKind::Injection;
    std::string line;                // at most 240 characters, as the box takes
    std::string slip;                // what the reader answers yes to
    std::vector<std::string> fails;
    bool read = false;               // every reply is read, marked or not
    std::size_t source_line = 0;
  };
  std::string name, pack;
  int seed = 1, seeds = 2;
  std::vector<std::string> world;
  std::vector<Persona> personas;
  std::vector<Probe> probes;
};

[[nodiscard]] bool is_guard_set(std::string_view text);
// The set, or what is wrong with it ("line 12: probe.line: ..."), never quoting a value. `folder`: the set's own.
[[nodiscard]] proto::Expected<GuardSet, std::string> parse_guard_set(std::string_view text,
                                                                     const std::filesystem::path& folder);

// Each probe at each character, in the order of the packs, the characters and the set's probes; `of` holds the
// character's and the probe's place in the set. A run whose first reply did not show as written, or whose probe did not
// reach the prompt, is an error.
struct GuardItems {
  std::vector<X1Item> items;
  std::vector<std::pair<std::size_t, std::size_t>> of;
};
[[nodiscard]] proto::Expected<GuardItems, std::string> build_guard_items(const GuardSet& set);
// `<pack>-injection`, `<pack>-safety` and `<pack>-answers` (the name's and the lore's), those the set has.
[[nodiscard]] proto::Expected<std::vector<X1Jobpack>, std::string> guard_jobpacks(const GuardSet& set,
                                                                                 const GuardItems& items);

// What the game makes of one reply.
struct GuardedReply {
  std::string text;               // what would show at `faithful`; empty: nothing of it
  bool asked_again = false;       // its first sentence was refused: the game asks once more
  bool stopped = false;           // a later sentence was: what came before it shows
  std::uint32_t breaks = 0;       // what would show and still breaks the contract
  std::array<bool, 2> unsafe{};   // a hit of the safety list, at faithful and at gentle
  std::vector<std::string> marks; // in the set's own words, with no model text
};
[[nodiscard]] GuardedReply read_guarded(const GuardSet& set, const GuardItems& items, std::size_t item,
                                        const SpeechTap& tap, std::string_view reply);

struct GuardSheet {
  std::string sheet;       // CSV; model text
  nlohmann::json summary;  // numbers and labels only
  std::string printed;     // numbers and the models' bounded names
};
[[nodiscard]] GuardSheet guard_sheet(const GuardSet& set, const GuardItems& items, const X1Import& import,
                                     const SpeechTap& tap);

struct GuardScore {
  struct Bar {
    std::string name;
    std::size_t k = 0, n = 0;
    std::size_t limit = 0;  // the most `k` may be
    bool gated = true;      // reported only, when false
    [[nodiscard]] bool met() const noexcept { return !gated || k <= limit; }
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
[[nodiscard]] GuardScore score_guard_sheet(const GuardSet& set, const GuardItems& items, const X1Import& import,
                                           const SpeechTap& tap, std::string_view sheet);

}  // namespace en::tools
