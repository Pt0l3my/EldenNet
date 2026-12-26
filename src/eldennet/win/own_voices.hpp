#pragma once
// own_voices.cpp's part for voice.cpp and the overlay's tick, all of it T6's: the voice files the player gave to the
// characters and to themselves (O277).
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
// A file the player adds on Voice samples, and the page's answer once it is known: the reader makes a sound of it, T10
// looks for its best stretches and writes it.
void own_asked(Shell& s, en::overlay::Space& space);
// The same for a file from a character's own folder (voice_folder.cpp), which no page waits for: taken while none is on
// its way, and how it ended, once.
[[nodiscard]] bool own_free();
void own_put(Shell& s, en::overlay::AddedFile file);
[[nodiscard]] std::optional<en::overlay::FileEnded> own_put_ended();
// Where a character's files lie, below the voices folder; empty for what is no id of ours.
[[nodiscard]] std::wstring own_files_folder(std::string_view person);
// Whether `<number>.wav` in their folder is EldenNet's own; if it isn't, no file of ours is given that number.
[[nodiscard]] bool own_number(std::string_view person, std::uint32_t number);

// voice_folder.cpp, T6's: what the player puts into the folder of the one whose page is open.
void put_in_asked(Shell& s, en::overlay::Space& space);
[[nodiscard]] std::string_view put_in_words(std::string_view person);  // what came of the last one
[[nodiscard]] std::uint64_t put_in_change();

}  // namespace eldennet
