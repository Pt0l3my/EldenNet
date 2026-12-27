#pragma once
// A bank of the game's sound engine, Wwise (0013 §21): which event plays which recording. Of its many kinds of entry four
// are read, and of each no more than the way needs; the others are passed over by their length. What the numbers mean is
// known from other projects' notes alone, so each is a lead until a count over the player's own banks bears it out.
//
//   bank       sections one after the other, each with four letters and its length: BKHD the bank's version and number,
//              DIDX the recordings within the bank (number, place, length), DATA their bytes, HIRC the entries
//   entry      its kind, its length, its number, then by the kind:
//     sound      what packed it, whether it lies in the bank or in a file of its own, the recording's number, its parent
//     action     what is done (4 in the high byte: play), and to which entry
//     event      the numbers of its actions
//     group      (kinds 5, 6, 7 and 9: one of several sounds, or all of them) its parent
//     settings   (kinds 16 and 17) of something that makes or changes a sound: what, and what it is told
//
// A SoundBank holds no copy of the bank's bytes, and doesn't need them once it is open.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::uint32_t kSoundBankVersion = 135;  // the game's, LIKELY: another's sounds and events aren't read
inline constexpr std::uint32_t kSilenceMaker = 101;      // LIKELY: the engine's own maker of silence

struct SoundBankLimits {
  std::uint32_t max_entries = 100'000;
  std::uint32_t max_recordings = 100'000;  // within the bank
  std::uint32_t max_steps = 4'000'000;     // from events to sounds, all together
};

class SoundBank {
 public:
  enum class Lies : std::uint8_t { InBank = 0, Begins = 1, InFile = 2 };  // Begins: its first part alone is in the bank
  struct Recording {  // within the bank
    std::uint32_t number = 0;
    std::uint64_t at = 0;  // in the bank's file
    std::uint32_t bytes = 0;
  };
  struct Settings {  // of a sound that is made as it plays
    std::uint32_t bytes = 0;       // 0 when none were found
    bool apart = false;            // in an entry of their own, with the number that a recording would have
    std::optional<float> seconds;  // how long, for the maker of silence alone: LIKELY the first of its three numbers
  };
  struct Sound {
    std::uint32_t number = 0, parent = 0;
    std::uint32_t packer = 0;     // the number of what packed it; the low four bits: 1 a recording, 2 made as it plays
    std::uint32_t recording = 0;  // its number
    Lies lies = Lies::InBank;
    Settings settings = {};
    [[nodiscard]] bool recorded() const noexcept { return (packer & 15) == 1; }
    [[nodiscard]] bool made() const noexcept { return (packer & 15) == 2; }
    [[nodiscard]] std::uint32_t maker() const noexcept { return packer >> 16; }
  };
  struct Event {
    std::uint32_t number = 0;           // the hash of its name: sound_name_hash
    std::vector<std::uint32_t> sounds;  // which of sounds() it plays, each once
    // It plays something else too, or may: an entry that isn't in this bank or couldn't be read, or past max_steps.
    bool more = false;
  };

  [[nodiscard]] std::uint32_t version() const noexcept { return version_; }
  [[nodiscard]] std::uint32_t number() const noexcept { return number_; }
  [[nodiscard]] std::span<const Recording> recordings() const noexcept { return recordings_; }
  [[nodiscard]] std::span<const Sound> sounds() const noexcept { return sounds_; }
  [[nodiscard]] std::span<const Event> events() const noexcept { return events_; }
  [[nodiscard]] std::uint32_t entries() const noexcept { return entries_; }
  // Entries of the kinds above that are shorter than what they say they hold: 0 speaks for the reading.
  [[nodiscard]] std::uint32_t odd() const noexcept { return odd_; }
  // Actions that play an entry that isn't in this bank.
  [[nodiscard]] std::uint32_t elsewhere() const noexcept { return elsewhere_; }
  [[nodiscard]] bool cut_short() const noexcept { return cut_short_; }  // by max_steps: some events lack sounds

 private:
  friend struct SoundBankReader;

  std::uint32_t version_ = 0, number_ = 0, entries_ = 0, odd_ = 0, elsewhere_ = 0;
  bool cut_short_ = false;
  std::vector<Recording> recordings_;
  std::vector<Sound> sounds_;
  std::vector<Event> events_;
};

// Faults: Malformed; Unsupported, for a byte order of another machine; TooLarge. A bank of another version than ours is
// given with its version and its recordings alone.
[[nodiscard]] proto::Expected<SoundBank, Fault> open_sound_bank(std::span<const std::byte> bank,
                                                                const SoundBankLimits& limits = {});

// The number that the sound engine makes of a name: FNV-1 over its small letters, 32 bits.
[[nodiscard]] constexpr std::uint32_t sound_name_hash(std::string_view name) noexcept {
  std::uint32_t h = 2'166'136'261u;
  for (const char c : name) {
    const char low = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    h = h * 16'777'619u ^ static_cast<unsigned char>(low);
  }
  return h;
}

}  // namespace en::dk
