#pragma once
// Where the number of a thing's picture stands in the game's table of its kind (O285): counted in play, for a build whose
// layout has it as a lead only. Of each kind some kCensusRows rows are read whole, spread over its table; at each second
// byte the 16-bit numbers there are gathered; and where nearly every row has one, and they differ, the devkit's reader
// is asked which of them have a picture. The right place is the one where nearly all have. A wider number shows at the
// same place, for its first half says it all.
//
// Pure; T6's, once a session of a probe build. Of the rows it keeps nothing but those numbers, and none is told: a note
// has a place and counts.
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "en/proto/wares_read.hpp"

namespace en::shell {

inline constexpr std::uint32_t kCensusRows = 64;   // of a kind's table
inline constexpr std::uint32_t kCensusLeast = 12;  // different numbers, or a place can't be a picture's
inline constexpr std::uint32_t kCensusRefs = 0x8000'0000;  // its questions' numbers have this bit, a shop's never
inline constexpr std::uint32_t kCensusTries = 3;    // a question of the reader's, which may be let go in between
inline constexpr std::size_t kCensusTold = 3;      // places of a kind, the best first, beside the layout's own

class WaresCensus {
 public:
  // The layout's own place of a kind's picture, or none for a kind it doesn't know: not looked at.
  using Places = std::array<std::optional<std::uint32_t>, proto::kItemKinds>;
  explicit WaresCensus(const Places& places) : places_(places) {}

  struct PicturedAsk {
    std::uint32_t ref = 0;
    std::vector<std::uint32_t> numbers;  // rising, none twice, none of them 0
  };
  struct Note {
    proto::ItemKind thing{};
    std::uint32_t place = 0;
    std::uint32_t rows = 0;      // read
    std::uint32_t held = 0;      // of them, with a number there that isn't 0 or all ones
    std::uint32_t numbers = 0;   // different ones
    std::uint32_t pictured = 0;  // of those, with a picture
    std::uint32_t looked = 0;    // how many places were asked about
    bool own = false;            // the layout's
  };

  // One question at a time, for the game's thread or for the reader; each given out once.
  [[nodiscard]] std::optional<proto::WaresAsk> ask() { return std::exchange(ask_, std::nullopt); }
  void told(const proto::WaresTold& told);
  [[nodiscard]] std::optional<PicturedAsk> pictured() { return std::exchange(pictured_ask_, std::nullopt); }
  // None: the reader couldn't say, or was let go.
  void found(std::uint32_t ref, std::optional<std::uint32_t> how_many);
  // Goes on where nothing waits; true once it is through.
  bool step();
  [[nodiscard]] std::vector<Note> notes() { return std::exchange(notes_, {}); }

 private:
  struct Place {
    std::uint32_t at = 0, held = 0;
    std::vector<std::uint32_t> numbers;
    std::optional<std::uint32_t> pictured;
  };
  void gather();
  void tell();

  Places places_;
  std::size_t kind_ = 0;
  enum class Now : std::uint8_t { Begin, Rows, Gathered, Numbers, Over } now_ = Now::Begin;
  std::uint32_t ref_ = kCensusRefs;
  std::uint32_t tries_ = 0;
  std::optional<proto::WaresAsk> ask_;
  std::optional<PicturedAsk> pictured_ask_;
  std::vector<std::vector<std::byte>> rows_;
  std::uint32_t read_ = 0;    // how many they were
  std::vector<Place> looks_;  // the places of this kind that can be one
  std::size_t at_ = 0;        // of them, the one asked about
  std::vector<Note> notes_;
};

}  // namespace en::shell
