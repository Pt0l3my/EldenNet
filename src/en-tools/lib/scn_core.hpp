#pragma once
// The scenario DSL's core mode (scn.hpp; NPC §9.6; the plan's §4.4; v0.4 slice 2): a `mode core` scenario played
// through a core loaded with the shipped content and the scenario's own records, in the eval's realm, with a stand-in
// for the surfaces that draws each own-initiative line on the next snapshot's frame (BarkShown) or drops it past its
// deadline (BarkDropped{Late}); then its `expect line` assertions, over each seed root of line choice.
// Every problem is named by the scenario's line and words of ours, never a line's text.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "en/core/barks.hpp"
#include "en/core/content.hpp"
#include "en/proto/expected.hpp"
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
  Names names;
};

// The shipped content with the scenario's overrides folder and its own records (cards verified or recorded
// `scripted = "none"`, checks verified), all as the overrides' files.
[[nodiscard]] proto::Expected<std::vector<core::ContentFile>, std::string> core_content(
    const Scenario& sc, const std::filesystem::path& folder);

// One run with the seed root `line_seed`.
[[nodiscard]] proto::Expected<CoreRun, std::string> run_core_mode(const Scenario& sc,
                                                                  const std::filesystem::path& folder,
                                                                  std::uint64_t line_seed);

// The `expect line`, `expect lines` and `expect dropped` assertions against a run, each failure as a line ("scn: line
// 12: ..."). The event assertions are check_expects' (scn.hpp).
[[nodiscard]] std::vector<std::string> check_lines(const Scenario& sc, const CoreRun& run);

}  // namespace en::tools
