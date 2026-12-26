#pragma once
// Banks and recordings made up for the tests, in the forms that en/dk/sound_bank.hpp and en/dk/recording.hpp tell of.
// The recordings hold no sound: their packets are filled with one byte.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "invented.hpp"

namespace invented {

struct SoundSpec {
  std::uint32_t number = 0, recording = 0, parent = 0;
  std::uint8_t lies = 2;  // 0 in the bank, 1 its first part, 2 in a file of its own
  std::uint32_t packer = 0x0004'0001;
  std::uint8_t effects = 0;
  std::optional<Bytes> settings = {};  // of a made one: six bytes that say nothing when none are given
};
struct ActionSpec {
  std::uint32_t number = 0, target = 0;
  std::uint16_t does = 0x0403;
};
struct EventSpec {
  std::uint32_t number = 0;
  std::vector<std::uint32_t> actions;
};
struct GroupSpec {
  std::uint32_t number = 0, parent = 0;
  std::uint8_t kind = 5;
};
struct BankSpec {
  std::uint32_t version = 135, number = 77;
  std::vector<std::pair<std::uint32_t, Bytes>> recordings;  // within it
  std::vector<SoundSpec> sounds;
  std::vector<ActionSpec> actions;
  std::vector<EventSpec> events;
  std::vector<GroupSpec> groups;
  struct Settings {  // of a maker, in an entry of their own
    std::uint32_t number = 0, packer = 0;
    Bytes bytes;
    std::uint8_t kind = 17;
  };
  std::vector<Settings> settings;
  std::vector<std::pair<std::uint8_t, Bytes>> others;  // entries of any kind, after their number 1

  // An event that plays one sound, by the name of a voice.
  void line(std::uint32_t voice, std::uint32_t recording, std::uint8_t lies = 2);
};
Bytes sound_bank(const BankSpec& spec);

inline constexpr std::uint32_t kSilencePacker = 0x0065'0002;
Bytes silence(float seconds);  // what the maker of silence is told

struct RecordingSpec {
  std::uint16_t packing = 0xffff, channels = 1;
  std::uint32_t rate = 48'000;
  double seconds = 6;
  std::vector<std::uint16_t> packets = {40, 3, 200, 120};  // their lengths
  std::uint32_t largest = 200;
  std::uint32_t head = 0x42;     // bytes of the head
  std::uint32_t seek = 0;        // bytes before the books' packet
  std::uint32_t book = 597;      // the largest book's number
  std::uint32_t too_many = 0;    // bits after the books' packet
  bool between = false;          // a part that nobody knows before the packets
};
Bytes recording(const RecordingSpec& spec = {});

}  // namespace invented
