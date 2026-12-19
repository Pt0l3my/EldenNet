#pragma once
// Rules that only the probe build loads, beside the shipped set (Engine's K192): a rule text of our own, kept here
// so that the probe and Augur's tests hold the same words. No release build loads it: the shipped rule files, and
// with them the golden files' rules_hash, do not carry it.
#include <string_view>

namespace en::augur {

// NativeLineHeard from the game's talk record (WHY§1306, WHY§1309): the line's id (ui.talk_line) changed. One change
// gives Ended for the line before and Started for the new one, by a rule for each half (the two payload builders).
// The order within one step (Engine's K211): closes innermost first, opens outermost first. The world's talk rules
// have priority 10, and a step's fires go by priority: the ended half at 9 comes before a talk's end, the started
// half at 11 after a talk's start, and between two lines of one talk the end of the one before the start of the
// next. T, like the world's talk rules. The record's fields are confirmed in one build by a read round; a release
// build takes the kind with its own item (v0.2 on).
inline constexpr std::string_view kProbeRuleFile = "probe.toml";
inline constexpr std::string_view kProbeRules = R"toml(
[[rule]]
id = "native_line_ended"
emits = "NativeLineHeard"
payload = "native_line_ended"
subjects = { kinds = ["world"] }
signal = "native_line"
detect = { kind = "changed_stable", stable_ms = 0 }
class = "T"
confidence = 0.9
audience = { radius = "speech" }
priority = 9

[[rule]]
id = "native_line_started"
emits = "NativeLineHeard"
payload = "native_line_started"
subjects = { kinds = ["world"] }
signal = "native_line"
detect = { kind = "changed_stable", stable_ms = 0 }
class = "T"
confidence = 0.9
audience = { radius = "speech" }
priority = 11
)toml";

}  // namespace en::augur
