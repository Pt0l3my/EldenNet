#pragma once
// Which of a character's memories a moment brings back (O283; proposal 0023 §5.4). The store keeps every memory as a row
// of its own (proto::MemoryRow); the core reads them with the bundle and, for each reply and each line of a character's
// own accord, picks those the moment is about: by the meaning of what was said, by the people here or named, by the
// subjects of the encyclopedia they share with it, by the place, by rare words, a little by how much they weigh. What
// weighs most is shown without being asked for (tarnished_block); what neither weighs nor belongs here stays unsaid.
//
// Pure: the net that compares meanings is the shell's (en-recall), given here as functions. Without it, or for a memory
// whose numbers aren't made yet, the rest of the marks decide.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/memory.hpp"
#include "en/proto/store.hpp"

namespace en::core {

// A text's words for the comparing by words: small, without accents, the commonest left out, each cut to its stem.
[[nodiscard]] std::vector<std::string> stems_of(std::string_view text);

// The search by meaning (en-recall's Model behind it): a line's numbers, and how alike two things are.
struct MeaningSearch {
  std::string model;
  float least = 0;  // from here on a memory may be what a line is about
  bool cjk = false;  // it knows Chinese, Japanese and Korean; to one that doesn't, such a line is like everything
  float twin = 1;   // from here on two may be one thing told twice: the second waits for room
  std::function<std::vector<float>(std::string_view line)> line;
  // `least` for this very text, by its numbers: more for one that is near to what people say to anybody. Empty: the
  // net has no such measure.
  std::function<float(std::span<const float> line)> bound;
  std::function<float(std::span<const float> line, std::string_view kept)> like;
  std::function<float(std::string_view kept, std::string_view other)> alike;
};

// What a moment is about.
struct TalkMoment {
  std::string line;    // what is said now
  std::string before;  // what was said just before it, by either
  std::vector<std::string> people;  // profile ids: those near, and those the talk names
  std::vector<std::string> keys;    // the turn's subject keys
  std::optional<std::int64_t> place;
  std::vector<std::string> lately;  // the memories the last turns brought back, by id: a talk keeps its thread
};

enum class RemindedBy : std::uint8_t { Meaning, Words, Kin };  // Kin: its people, a shared subject or the place alone
struct Reminded {
  std::size_t at = 0;  // the memory's index
  double score = 0;
  RemindedBy by = RemindedBy::Meaning;
  friend bool operator==(const Reminded&, const Reminded&) = default;
};

// The numbers of a moment's two texts (its line, and its line with what came before), so that a reply asked for again
// needs none made anew.
struct TalkNumbers {
  std::string of;  // the model and the texts they were made from
  std::vector<float> line, whole;
};

// The memories `moment` brings back, the best first, at most `most`: none told in `shown` already, and what lies as near
// to another as a second telling (or its opposite, which a net can't tell from one) after all the rest.
[[nodiscard]] std::vector<Reminded> reminded(std::span<const Memory> all, const TalkMoment& moment,
                                             const MeaningSearch* meaning, std::span<const std::string> shown,
                                             std::size_t most, TalkNumbers* numbers = nullptr);

// How many memories a reply holds (the setting `memory.lines`, behaviour.hpp), those shown for their weight among them.
inline constexpr std::size_t kMemoryLinesLeast = 3, kMemoryLinesMost = 16, kMemoryLinesDefault = 8;
// Of these, so many are there for their weight whatever is talked of: what nobody would forget. With a small setting
// fewer, half of them at most, so that what is said always has room for what it brings back.
inline constexpr std::size_t kAlwaysShown = 3;
[[nodiscard]] constexpr std::size_t always_shown(std::size_t most) { return std::min(kAlwaysShown, most / 2); }
// The room one memory brought back adds to block 8's cap, to the prompt's target and to its hard cap, in tokens: 25
// words and a dash.
inline constexpr std::uint32_t kRemindedRoom = 40;

// What a call of `remind` found, for the log and the next turn; never the words of a memory.
struct RemindNote {
  std::vector<std::string> ids;  // the memories brought back
  std::size_t all = 0;           // searched
  std::size_t weighty = 0;       // shown for their weight beside them
  std::array<std::size_t, 3> by{};  // of `ids`, by RemindedBy
};
// Puts what `moment` brings back under a heading of its own in the block, the nearest last, and takes the lightest of
// those shown for their weight out for it, so that all of them are at most `most`. `proved` says whether a claim's check
// key holds now (BlockNow::proved). Nothing brought back: the block stays as it was, within `most`.
RemindNote remind(TarnishedBlock& b, std::span<const Memory> all, const TalkMoment& moment, const MeaningSearch* meaning,
                  std::size_t most, const std::function<bool(std::string_view)>& proved,
                  TalkNumbers* numbers = nullptr);

}  // namespace en::core
