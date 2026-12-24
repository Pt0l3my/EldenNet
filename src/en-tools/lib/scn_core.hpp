#pragma once
// The scenario DSL's core mode (scn.hpp; NPC §9.6; the plan's §4.4; v0.4 slice 2): a `mode core` scenario played
// through a core loaded with the shipped content and the scenario's own records, in the eval's realm, with a stand-in
// for the surfaces that draws each own-initiative line on the next snapshot's frame (BarkShown) or drops it past its
// deadline (BarkDropped{Late}); then its `expect line` assertions, over each seed root of line choice.
//
// The criteria the eval reads (DESIGN §1.3; C7 and C8 for barks and ambient lines, §16.3):
// - C7, output hygiene: every line shown, and every seed of every card loaded, is at most 120 bytes and passes the
//   sanitizer untouched (no markup, reasoning, trailer or run-on; nothing the whitelist takes out);
// - C8, silence: no line shown from a character the scenario's own snapshot shows dead, asleep or gone, or with no
//   voice (neither a card nor a persona); none over a banner (the death gloat's before banner 5 aside) or a native
//   talk; none of a reaction the scenario turned off; in a boss fight, none from a kind whose detector the scenario did
//   not verify and that is not recorded `scripted = "none"`; and no calm line of a card before S8's signal for its
//   kind. The snapshot read is the one the core had processed when the line was drawn, never the core's own view: the
//   check is independent of the gates it checks.
// Every problem is named by the scenario's line and words of ours, never a line's text.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/barks.hpp"
#include "en/core/content.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/fates.hpp"
#include "scn.hpp"

namespace en::tools {

struct ShownLine {
  core::BarkNote note;  // the Shown note: its text, trigger, speaker, class, group, event time and deadline
  std::string speaker;  // the scenario's name for the speaker
};

struct CoreRun {
  std::vector<augur::Event> events;
  std::vector<core::BarkNote> notes;  // every note, in order
  std::vector<ShownLine> shown;
  std::vector<proto::LineFate> fates;  // what became of each line the core thought of, the last ones it keeps
  std::vector<std::string> c7;  // what failed C7: the lines shown and the seeds loaded
  std::vector<std::string> c8;  // what failed C8
  std::size_t seeds_checked = 0;
  Names names;
};

// The shipped content with the scenario's overrides folder and its own records (cards verified or recorded
// `scripted = "none"`, checks verified), all as the overrides' files.
[[nodiscard]] proto::Expected<std::vector<core::ContentFile>, std::string> core_content(
    const Scenario& sc, const std::filesystem::path& folder);

// The card's match taken as verified, in the files' last word on it; what is wrong, in our words, or nothing. The eval's
// realm alone: in the game a match stays a lead until S1 has recorded it (O162).
[[nodiscard]] std::optional<std::string> verify_card(std::vector<core::ContentFile>& files, const std::string& id);
// A row the card's match takes, or nothing for a card that is not there or has none.
[[nodiscard]] std::optional<std::uint32_t> card_row(const core::Identity& identity, std::string_view id);

// One run with the seed root `line_seed`.
[[nodiscard]] proto::Expected<CoreRun, std::string> run_core_mode(const Scenario& sc,
                                                                  const std::filesystem::path& folder,
                                                                  std::uint64_t line_seed);

// The `expect line`, `expect lines` and `expect dropped` assertions against a run, each failure as a line ("scn: line
// 12: ..."). The event assertions are check_expects' (scn.hpp).
[[nodiscard]] std::vector<std::string> check_lines(const Scenario& sc, const CoreRun& run);

// C7 for one line of ours: what is wrong with it, in our words, or nothing.
[[nodiscard]] std::vector<std::string> c7_problems(std::string_view text);
// C8 for one line shown, against the scenario's own last snapshot processed: what is wrong, in our words, or nothing.
// An own line's rows (a line a persona starts itself, DESIGN §8.9; v0.4 slice 4) read its speaker's hostility from
// Augur's world model when one is given.
[[nodiscard]] std::vector<std::string> c8_problems(const Scenario& sc, const core::BarkNote& n,
                                                   const proto::WorldSnapshot& seen,
                                                   const augur::WorldModel* world = nullptr);

// The stand-in model's line for an own line's call (`model echo`): ours, from the motive line of its task (block 11,
// 11_unasked.j2), so a scenario can tell a greeting, a beckon and an autonomy subject apart.
[[nodiscard]] std::string echo_line(const proto::ChatRequest& request);

}  // namespace en::tools
