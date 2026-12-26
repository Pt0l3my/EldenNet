#pragma once
// own_voices.cpp's part for voice.cpp and the overlay's tick, all of it T6's: the voice files the player gave to the
// characters and to themselves (O277).
#include "en/voice/own_voices.hpp"

namespace en::overlay {
class Space;
}

namespace eldennet {

struct Shell;

// Each wake: what T10 has read and judged, and what it is to do next; true when somebody's voice has changed.
bool own_tick(Shell& s);
[[nodiscard]] en::voice::OwnVoices& own_voices();
// A file the player adds on Voice samples, and the page's answer once it is known: the reader makes a sound of it, T10
// looks for its best stretches and writes it.
void own_asked(Shell& s, en::overlay::Space& space);

}  // namespace eldennet
