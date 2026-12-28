#pragma once
// How a bank's events are named, looked for where "Play_v" and a voice's nine digits lead to none (0013 §21.8). A bank keeps
// no name, only its hash, and that is FNV-1, which can be taken back letter by letter. So a beginning that nobody has guessed
// shows itself: with a voice's digits taken off an event's hash, what is left is the hash of the beginning, and it is the
// same for every voice and its own event, where any other pair leaves a number of its own.
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::dk {

// `hash` with letters added to its name, or with the last letters of its name taken off. Capitals count as small letters.
[[nodiscard]] std::uint32_t sound_name_more(std::uint32_t hash, std::string_view letters) noexcept;
[[nodiscard]] std::uint32_t sound_name_less(std::uint32_t hash, std::string_view letters) noexcept;

struct NameAgreed {
  std::uint32_t hash = 0;               // of the beginning that the most pairs agree upon; the lowest of several
  std::uint32_t most = 0, second = 0;   // how many do, and how many upon the next
  // Chance leaves no more than three or four. A close second is no doubt: where voices follow one another, a voice and its
  // neighbour's event often leave one and the same number too.
  [[nodiscard]] bool sure() const noexcept { return most >= 10 && most > second; }
};
// The beginning of names that go on with one of `rests` to their end. `events` are hashes of whole names. At most
// kMostNamePairs are tried: of more, the rests are taken at even steps.
inline constexpr std::size_t kMostNamePairs = 1'000'000;
[[nodiscard]] NameAgreed name_beginning(std::span<const std::uint32_t> events, std::span<const std::string> rests);

struct NameEnding {
  std::string letters;                 // small letters, digits and "_"
  std::uint32_t most = 0, second = 0;  // how many of the names have an event with it, and with the next
};
// An ending of up to `longest` letters, 4 at most, that the names have in common. `names` are the hashes of what is known of
// them, `events` hashes of whole names, rising.
[[nodiscard]] NameEnding name_ending(std::span<const std::uint32_t> events, std::span<const std::uint32_t> names,
                                     std::uint32_t longest);

// The numbers from `first` * 10^`digits` on, `digits` more digits long, 7 at most, whose name behind `beginning` is an event's.
// `events` are rising. By chance one in 2^32 / events.size() is.
[[nodiscard]] std::vector<std::uint64_t> named_numbers(std::span<const std::uint32_t> events, std::string_view beginning,
                                                       std::uint32_t first, std::uint32_t digits);

// The numbers of so many digits, 10 at most, whose name behind a beginning of the hash `beginning` has the hash `name`:
// rising, and none that begins with a 0 unless there are nine digits or fewer. A hash of 32 bits is met by chance as
// well: by one of nine digits for about every fourth name. It goes from both ends to the middle, a few milliseconds.
[[nodiscard]] std::vector<std::uint64_t> numbers_of_name(std::uint32_t name, std::uint32_t beginning, std::uint32_t digits);

}  // namespace en::dk
