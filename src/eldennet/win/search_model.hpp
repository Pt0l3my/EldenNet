#pragma once
// The bigger search model in the DLL (O284; proposal 0023 R7): en-shell's search_model.hpp as T6 runs it, its one job
// at a time on a thread of its own at the lowest rank, and the model that serves, for whoever embeds.
#include <cstdint>
#include <memory>

#include "en/overlay/search_model.hpp"
#include "en/recall/model.hpp"
#include "en/shell/settings.hpp"

namespace eldennet {

struct Shell;

// T6, each wake before the space's step: what a job says is taken in, the next one begun, and the page's facts; null
// while there is no folder of ours to keep the file in.
const en::overlay::SearchFacts* search_model_tick(const Shell& s) noexcept;
// T6: memory.search_model changed, on the page or by hand in settings.toml; false for a word it doesn't know.
bool search_model_pick(const en::shell::SettingsEdit& e) noexcept;
// T6, each wake after the space's step: Fetch, Stop or Remove, pressed on the page.
void search_model_asked(en::overlay::SearchAsk what) noexcept;

// Any thread: the bigger model while it is picked and opened, else none, and EldenNet's own serves.
std::shared_ptr<const en::recall::Model> bigger_search_model() noexcept;
// Any thread: goes up whenever that has changed.
std::uint32_t bigger_search_turn() noexcept;
// Any thread: it is picked, on this PC and about to serve. Until then no memory is read by the small one, which would
// put its numbers in the place of the bigger one's.
bool bigger_search_coming() noexcept;

}  // namespace eldennet
