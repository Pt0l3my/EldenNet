#pragma once
// The search by meaning among a character's memories (O283, O284; proposal 0023 §5.3): the net that EldenNet ships
// beside its DLL (EldenNet\search.model), opened once, and in its place the bigger one while the player has picked it
// and it is here (search_model.hpp). Without either a memory is found by its words, its people and its subjects alone;
// everything else is as ever. Nothing of it leaves the PC, and no text it reads is logged.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "en/core/remind.hpp"
#include "en/recall/model.hpp"
#include "en/store/store.hpp"

namespace eldennet {

// Opens the net of the folder our DLL lies in: some 30 ms, once, before the store starts.
void search_open(const std::wstring& dll_dir) noexcept;
// It was looked for and isn't there, or can't be read: any thread.
[[nodiscard]] bool search_missing() noexcept;
// The net that serves now, for any thread, the player's bigger one before ours; null: none is there. And how often that
// has changed.
[[nodiscard]] std::shared_ptr<const en::recall::Model> search_model() noexcept;
[[nodiscard]] std::uint32_t search_turn() noexcept;
// How long the lines asked about took since the last ask, in microseconds, for the log.
[[nodiscard]] std::uint64_t search_took_us() noexcept;

// The same net for the store's thread, which makes the memories' numbers while it has nothing else to do, and for the
// core, which asks it about the line it is to answer.
[[nodiscard]] en::store::Meaning search_for_store();
[[nodiscard]] std::optional<en::core::MeaningSearch> search_for_core();

}  // namespace eldennet
