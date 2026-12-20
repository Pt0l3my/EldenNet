#pragma once
// The light check measured offline (O224; K286 i): each reply of a Jobrunner results file through the engine's own
// speech, with the keys of its persona that the line's own messages leave live (core::light_for), counted by server
// and model and by persona. What it writes is numbers and the keys' short ids alone (light_catch's form): never a
// word, a reply, a prompt or a path. eldennet-engine lexicon measure runs it.
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/light_check.hpp"
#include "speech_tap.hpp"

namespace en::tools {

// A results line's persona: the second '-'-separated part of its id, as X1's ids have it (arm-persona-code-turn);
// empty when the id has none.
[[nodiscard]] std::string light_measure_persona(std::string_view id);

struct LightMeasure {
  nlohmann::json summary;          // {"kind": "light-measure", "lines", "refused", "models": [...]}
  std::vector<std::size_t> refused;  // the lines it could not read, by number from 1
};

// `results` is the file's text, one JSON object a line (Jobrunner's results.jsonl: id, ok, server, model, reply,
// messages). A line that is not such an object, or whose messages en-llm cannot read, is refused by its number. Each
// model's row counts its replies, the failures, the replies with keys left live and the replies the light check would
// catch; and per persona the same, with each short id's count among the caught.
[[nodiscard]] LightMeasure light_measure(const core::LightList& list, const SpeechTap& tap, std::string_view results);

}  // namespace en::tools
