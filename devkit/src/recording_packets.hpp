#pragma once
// A Vorbis recording taken apart (en/dk/recording.hpp): the books' packet and those of the sound, in the order they come.
#include <cstddef>
#include <span>
#include <vector>

#include "en/dk/recording.hpp"
#include "vorbis_set_up.hpp"

namespace en::dk {

struct RecordingPackets {  // they point into the recording
  std::span<const std::byte> books;
  SetUp set_up;
  std::vector<std::span<const std::byte>> sound;
};

// check_recording's work and its faults.
[[nodiscard]] proto::Expected<RecordingPackets, Fault> split_recording(std::span<const std::byte> whole, const Recording& r);

}  // namespace en::dk
