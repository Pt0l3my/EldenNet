#pragma once
// The dashboard with the game closed (O76; proposal 0014 §6, §7): the account's saved characters, and which of them the
// pages show. Pure data in, JSON out: the DLL fills the facts from the store's list and its own files.
//
// - **Home › Saved characters**, the topic `saved`: a row for each live file, the one played last first: its save slot,
//   journey, play time and when it was last played, and whether the pages show it. No name: the store keeps only its
//   hash (MEM §8.3). A file this EldenNet cannot open is listed with why, and never opened.
// - **The scope**, the topic `journeys`, as every scoped page's header offers it: the journeys of the character open, by
//   their numbers as in the game, then each other character that opens, by its place in the list and the count of
//   openings ("c<row>-<opened>"). Choosing one makes the view watch a member of that name, which is the request for it;
//   the count makes each such name good once, so that a second tab, or a tab's memory of an earlier choice, asks for
//   nothing by itself. Until its journeys are here, the one being opened stands under such a name too.
// - **The last game's log**, for the bug report: its newest lines, and the game build it ran on.
// Every word a player reads here is a draft for the owner's review.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/overlay/memory.hpp"
#include "en/proto/store.hpp"

namespace en::overlay {

inline constexpr std::string_view kSavedTopic = "saved";

struct SavedRow {
  std::uint8_t slot = 0;  // from 0, as the save file counts them
  std::uint16_t journey = 1;
  std::uint64_t play_ms = 0;
  LocalTime played;  // when the file last changed, in the PC's time zone
  proto::db::SavedCharacter::State state = proto::db::SavedCharacter::State::Ready;
};

// What EldenNet's log says of the last time the game ran.
struct LastGame {
  std::string build;  // the game's file version; empty: the log does not say
  // The newest, oldest first: when (ms since its start), and what.
  std::vector<std::pair<std::uint64_t, std::string>> lines;
};
// Read from eldennet.log's text: from its last start on, at most `most` lines.
[[nodiscard]] LastGame last_game(std::string_view log, std::size_t most);

struct SavedFacts {
  std::vector<SavedRow> rows;        // the last played first
  std::optional<std::size_t> shown;  // the one open, or being opened
  std::uint32_t opened = 0;          // how many were asked for so far
  LastGame last;
};

[[nodiscard]] nlohmann::json saved_body(const SavedFacts& f);
// The scope's body: `memory` is the character's that is open.
[[nodiscard]] nlohmann::json saved_scope(const SavedFacts& f, const MemoryFacts* memory);
// The one shown and when it was last played, in words ("Slot 1, last played …"); empty with none.
[[nodiscard]] std::string saved_shown(const SavedFacts& f);
// The character a watched topic asks for: "<family>/c<row>-<opened>", for a row that opens and is not the one shown.
[[nodiscard]] std::optional<std::size_t> saved_pick(const SavedFacts& f, std::string_view topic);

}  // namespace en::overlay
