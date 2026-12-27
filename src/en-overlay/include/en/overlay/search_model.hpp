#pragma once
// Behaviour › Awareness, "Their memory" (O284; proposal 0023 §5.3): the setting `memory.search_model` picks the model
// that finds memories by their meaning, EldenNet's own or a bigger one. The two rows under it say which of them serves
// and where the bigger one is: how much of it has come and what went wrong, with the buttons that fetch it, stop the
// fetch and take it off this PC. The DLL does the work (en-shell's search_model.hpp).
#include <cstdint>
#include <optional>
#include <string_view>

#include <nlohmann/json.hpp>

namespace en::overlay {

inline constexpr std::string_view kSearchModelKey = "memory.search_model";
inline constexpr std::string_view kSearchModelTopic = "search.model";  // members columns, rows
// args: the row's member of that name. All three write to this PC's disk or reach the network: from this PC alone.
inline constexpr std::string_view kSearchFetch = "search.fetch";
inline constexpr std::string_view kSearchStop = "search.stop";
inline constexpr std::string_view kSearchRemove = "search.remove";
inline constexpr std::string_view kSearchBigger = "bigger";  // the row they are in

enum class SearchAsk : std::uint8_t { Fetch, Stop, Remove };

struct SearchFacts {
  enum class State : std::uint8_t {
    Away,       // nothing of it is here, or a part (`have`)
    Fetching,
    Checking,   // all of it is here, and is held to its sum and opened
    Here,       // on the disk; `picked` says whether it serves
    Removing,
  };
  // Why the last try came to nothing; the words are the page's.
  enum class Trouble : std::uint8_t {
    None,
    Stopped,
    NoConnection,
    Busy,
    Refused,
    NotIt,
    NoRoom,
    Unread,  // its file stands there and can't be opened
    Held,    // it couldn't be removed
  };
  State state = State::Away;
  Trouble trouble = Trouble::None;
  bool picked = false;
  std::uint64_t have = 0, size = 0;  // bytes
  bool own = true;  // EldenNet's own model is there; without either, memories are found by their words

  friend bool operator==(const SearchFacts&, const SearchFacts&) = default;
};

[[nodiscard]] nlohmann::json search_model_body(const SearchFacts& f);
// Whether a button does something now; those that don't aren't in the row.
[[nodiscard]] bool search_can(const SearchFacts& f, SearchAsk what) noexcept;

}  // namespace en::overlay
