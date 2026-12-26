#pragma once
// own_voices.cpp's part for voice.cpp and the overlay's tick, all of it T6's: the voice files the player gave to the
// characters and to themselves (O277).
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "en/voice/own_voices.hpp"

namespace eldennet {

struct Shell;

// Each wake: what T10 has read and judged, and what it is to do next; true when somebody's voice has changed.
bool own_tick(Shell& s);
[[nodiscard]] en::voice::OwnVoices& own_voices();
// A file of the player's, as the reader has made a sound of it: T10 looks for its best stretches, and it is `person`'s.
void own_add(std::string_view person, en::voice::Sound sound);
// How the last one that was added came out, once: none while it is judged.
enum class OwnAdded : std::uint8_t { Good, NoVoice, Full, NotKept };
[[nodiscard]] std::optional<OwnAdded> own_added();

}  // namespace eldennet
