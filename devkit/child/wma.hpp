#pragma once
// Windows' own decoder of Windows Media sound (proposal 0022 §4), for the XWM and FUZ files that a player hands in.
#include <optional>

#include "en/dk/voice_file.hpp"

namespace en::dk::child {

// A WmaDecoder. Unsupported on another system than Windows, and on a Windows that came without its media parts.
[[nodiscard]] std::optional<Fault> decode_wma(const WmaPackets& sound, const TakeSamples& take);

}  // namespace en::dk::child
