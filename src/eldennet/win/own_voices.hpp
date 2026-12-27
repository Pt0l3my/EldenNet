#pragma once
// own_voices.cpp's part for voice.cpp and the overlay's tick, all of it T6's: the voices the player brings, for the
// characters and for themselves (O277).
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "en/overlay/samples.hpp"
#include "en/voice/own_voices.hpp"

namespace en::overlay {
class Space;
}

namespace eldennet {

struct Shell;

// Each wake: what T10 has read and judged, and what it is to do next; true when somebody's voice has changed.
bool own_tick(Shell& s);
[[nodiscard]] en::voice::OwnVoices& own_voices();
// A file the player adds on Custom voice samples, and the page's answer once it is known: the reader makes a sound of
// it, T10 looks for its best stretches and writes it.
void own_asked(Shell& s, en::overlay::Space& space);
// The same for a file that was put into the folder by hand (voice_folder.cpp), which no page waits for: taken while
// none is on its way, and how it ended, once.
[[nodiscard]] bool own_free();
void own_put(Shell& s, en::overlay::AddedFile file);
[[nodiscard]] std::optional<en::overlay::FileEnded> own_put_ended();
// Whether the sound of this name in the folder is EldenNet's own; if it isn't, no file of ours is given that name.
[[nodiscard]] bool own_place(std::string_view name);

// voice_folder.cpp, T6's: what the player puts into the folder while Custom voice samples is open.
void put_in_asked(Shell& s, en::overlay::Space& space);
[[nodiscard]] std::string_view put_in_words();  // what came of the last one
[[nodiscard]] std::uint64_t put_in_change();

}  // namespace eldennet
