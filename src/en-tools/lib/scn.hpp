#pragma once
// The synthetic scenario DSL (ARCH §8.12, DESIGN §6.8): `tests/scenarios/*.scn`, parsed by en-tools into the inputs
// en-core's step takes (lifecycle messages and snapshots on a fixed period) and the expectations the golden runner
// checks. Our own form of §8.12's example for what v0.1 can say: no personas, cards, speech or barks yet, so
// `say` and `expect bark` are refused with the version they wait for. Every value is invented.
//
//   route <name>                 the golden file's name: tests/golden/<name>.events.jsonl
//   seed <n>  step <ms>  end <ms>
//   at <ms> <verb> ...           applied at the first snapshot at or after <ms>
//   expect event|no|count <n> <Kind> [field=value ...] [within <a>..<b>]
//   expect audience <Kind> [field=value ...] = [<persona> ...]
//
// Verbs: spawn <name> team=<n> pos=x,y,z [hp=c/m] [param=<n>] [offscreen] (spawn player hp=.. pos=.. sets the
// Tarnished's), despawn <name> [bar=stays], move <who> to=x,y,z [over=<ms>], hit <a> -> <b> dmg=<n>,
// heal <who> amount=<n>, kill <who> [by=<a>], lock <name>, unlock, throw <who> <n>, ride on|off, place <id>
// [area=<n>] [map=m10_00]|none (area: the land's number, by which regions.toml names the region; map: the map's first two
// numbers, which name it first; the open world without),
// grace <m>|none (the nearest lit site of grace, and how far off), banner <n>|none,
// boss <name> on|off [bar=<name id>], talk on|off, ng <n>, session solo|coop, title, load [over=<ms>] [revive], wait,
// drop_snapshots <n>.
//
// The core mode (v0.4; NPC §9.6; the plan's §4.4), `mode core`: the core runs with the shipped content loaded in the
// eval's realm, and the scenario's own records, as overrides:
//
//   content <folder>             an overrides folder, relative to the scenario's folder
//   card <id> verified           the card's `match` verified by a ci: record (S1's, in the eval's realm alone)
//   card <id> scripted=none      the card recorded `scripted = "none"` (S7's camps)
//   check <name>                 a check of the checks record verified by a ci: record: s3.observer,
//                                s3.detector.<kind key>, s8.sleep.<kind key>, s7.npc_last_hit_by, ...
//   off <reaction>               reactions.<id>.on = false
//   seeds <n>                    line choice's seed roots: 0 to n - 1 (default 5)
//   play_time <ms>               the Tarnished's play time at the scenario's start (default 600000: a journey adopted
//                                mid-playthrough; under 60000 the journey's start, for speaking up's record)
//   flags on                     the game task answers the core's watch list: every snapshot carries a flag frame,
//                                every watched flag valid and false (the first frame: the speaking-up motive's);
//                                `at <ms> set_flag <alias> on|off` sets one of the catalogue's from then on
//   table shipped                each snapshot with only the fields EldenNet's table of the game has (as_table.hpp)
//   model echo|silence|fail      a healthy dialogue model (L4) that answers each own line's call: with a line of its
//                                own from the task's motive (echo), a lone full stop, or a provider failure; without
//                                `model` the ladder stays at L2 and an own line is its seed
//
// and spawn takes card=<id> (the card's first row, or its first range's first row), model=<n> (a character id: 0, a
// humanoid's, by default) and asleep=true|false (S8's reading). A stand-in surface draws each line on the next
// snapshot's frame (BarkShown) or, past its deadline, drops it (BarkDropped{Late}); `at <ms> stall <ms>` stops its
// frames for that long. It draws an own line's page (PageShown) the same way, and `at <ms> model <answer>` changes the
// stand-in model's answer from then on. Expectations on the lines shown:
//
//   expect line [trigger=<id>] [speaker=<name>] [class=<c>] [has=<words>] count <a>[..<b>]
//                                (has=: the line's text holds the words, '_' standing for a space)
//   expect line [...] [within <a>..<b>]          at least one shown in [a, b] ms
//   expect line [...] of <Kind> within <ms>      the first one shown at most <ms> after the first event of <Kind>
//   expect no line [...] [within <a>..<b>]
//   expect lines gap <ms> [except <trigger>]     consecutive lines shown at least <ms> apart
//   expect lines window <ms> max <n> [except <trigger>]
//   expect lines group_gap <ms>                  no fighting group's Combat lines closer than <ms>
//   expect lines expiry                          every line shown before its deadline, none dropped late (C6)
//   expect lines p95 <ms>                        the 95th percentile of shown − event at most <ms> (C6)
//   (each `expect lines` may end with filters: trigger=, speaker=, class=)
//   expect dropped [why=<w>] [trigger=<id>] count <a>[..<b>]
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/core.hpp"
#include "en/proto/expected.hpp"

namespace en::tools {

struct ScnError {
  std::size_t line = 0;
  std::string problem;  // never a quote of the file beyond a word of its own grammar
};

struct Expect {
  enum class What : std::uint8_t { Event, No, Count, Audience, Line, NoLine, Lines, Dropped };
  What what = What::Event;
  std::size_t line = 0;
  std::string kind;
  std::vector<std::pair<std::string, std::string>> fields;
  std::optional<std::pair<std::uint64_t, std::uint64_t>> within;
  std::size_t count = 0;
  std::vector<std::uint32_t> audience;
  // The core mode's: a count range, the rule of `expect lines` with its numbers, `of <Kind>`, `except <trigger>`.
  std::optional<std::pair<std::size_t, std::size_t>> counted;
  std::string rule;  // gap, window, group_gap, expiry, p95
  std::uint64_t ms = 0;
  std::size_t max = 0;
  std::string of_kind;
  std::string except;
};

struct Action {
  std::uint64_t at = 0;
  std::size_t line = 0;
  std::string verb;
  std::vector<std::string> args;  // the words after the verb
};

struct Scenario {
  std::string route;
  std::uint64_t seed = 0;
  std::uint64_t step = 250;
  std::uint64_t end = 0;
  std::vector<Action> actions;
  std::vector<Expect> expects;
  // The core mode's (above).
  bool core = false;
  std::optional<std::string> content;
  std::vector<std::string> verified_cards;
  std::vector<std::string> scripted_none;
  std::vector<std::string> checks;
  std::vector<std::string> off;
  std::size_t seeds = 5;
  std::uint64_t play_time = 600000;
  bool flags = false;
  bool as_table = false;
  std::string model;  // "", "echo", "silence" or "fail"
};

[[nodiscard]] proto::Expected<Scenario, ScnError> parse_scn(std::string_view text);

// The card a spawn's card= names, as its first row: the core mode's lookup over the loaded cards.
using CardRow = std::function<std::optional<std::uint32_t>(std::string_view card)>;

// One input of en-core's step, at its time.
struct Step {
  std::uint64_t now = 0;
  core::CoreInput input;
};

// Handle → the scenario's name for it, in handle order (a vector: it moves without throwing in every standard library,
// as an Expected's value must).
using Names = std::vector<std::pair<std::uint64_t, std::string>>;
void set_name(Names& names, std::uint64_t handle, const std::string& name);
[[nodiscard]] std::string name_of(const Names& names, std::uint64_t handle);  // "unnamed" for a handle never named

struct Simulated {
  std::vector<Step> steps;
  Names names;
};

// The scenario played: the lifecycle messages at 0, then a snapshot every `step` ms to `end`. `drop_percent` drops
// that share of the snapshots at random from `seed` (the backpressure tests), on top of the scenario's own drops.
[[nodiscard]] proto::Expected<Simulated, ScnError> simulate(const Scenario& s, unsigned drop_percent = 0,
                                                            std::uint64_t drop_seed = 0,
                                                            const CardRow* cards = nullptr);

// The same, each step handed on as it is made: an hour of play is 14,400 snapshots, some 190 MB held at once. `names`
// holds everyone spawned so far whenever `play` is called. An action that can't be applied ends it with its error.
[[nodiscard]] std::optional<ScnError> simulate_each(const Scenario& s, unsigned drop_percent, std::uint64_t drop_seed,
                                                    const CardRow* cards, Names& names,
                                                    const std::function<void(Step)>& play);

// The expectations against the events, each failure as a line ("scn: line 12: expected ... ").
[[nodiscard]] std::vector<std::string> check_expects(const Scenario& s, const std::vector<augur::Event>& events,
                                                     const Names& names);

}  // namespace en::tools
