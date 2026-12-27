#pragma once
// The player's own recordings (O62, O260): `<name>.wav` in EldenNet's voices folder, its words in `<name>.txt` beside
// it where they are known. The name says whose voice it is; `everyone` stands for all who have none of their own. The
// files are read elsewhere (the DLL's watcher); here they are judged and given to their people. Pure.
#include <cstddef>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/voice/client.hpp"

namespace en::voice {

inline constexpr std::size_t kRecordingsMost = 200;
inline constexpr std::string_view kEveryone = "everyone";
inline constexpr std::string_view kNamesFile = "names.txt";  // in the same folder
inline constexpr std::size_t kNamesMost = 300;
inline constexpr std::size_t kNameMaxBytes = 64;  // of a name, and of how it is said

// One file, as it was read.
struct Recording {
  enum class Is : std::uint8_t {
    Good,
    NotSound,  // no WAV that EldenNet can read
    TooShort,
    TooLong,
    TooLarge,
    Unread,  // Windows gave none of it
  };
  std::string name;  // the file's, without `.wav`
  Is is = Is::Good;
  double seconds = 0;
  bool words = false;
  std::shared_ptr<const Sample> sample;  // Good alone
};
[[nodiscard]] Recording judge_recording(std::string_view name, std::string_view wav, std::string_view words);

// A name as it is compared: small letters, accents off, `_` for a space, a hyphen or any other mark between words.
[[nodiscard]] std::string plain_name(std::string_view name);

// A character's name as a speech server is told it, for it takes a file's name for the voice's (the owner, 2026-12-27:
// "it's always <NPC name>.wav"): letters without accents, digits, spaces and hyphens alone, since a server puts a mark
// of its own in the place of anything else. One in other letters is told by a number, so that no two become one voice.
[[nodiscard]] std::string voice_name(std::string_view name);

// One who may speak: the persona's id, and the name they are shown by.
struct Person {
  std::string id;
  std::string name;
};

// Whose each recording is.
struct Given {
  std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples;  // by persona
  std::size_t from_game = 0;  // of them, their own out of the player's game
  std::shared_ptr<const Sample> everyone;
  std::vector<std::string> whose;  // one for each recording: a persona's id, kEveryone, or "" for nobody's
};
// By the persona's id first, then by the name; the first of two for one person stays. `game`: the characters' own
// samples (SampleBook), for whoever has no recording of the player's.
[[nodiscard]] Given give(std::span<const Recording> recordings, std::span<const Person> people,
                         const std::map<std::string, std::shared_ptr<const Sample>, std::less<>>& game = {});

// How a name is said: the voice gets `as` where the words have `name`. The words on the screen stay as they are.
struct Said {
  std::string name;
  std::string as;
  bool operator==(const Said&) const = default;
};
// The player's names.txt: `name = as said`, one to a line; `#` begins a remark. A line that isn't one is left out, and
// so is a name given before.
[[nodiscard]] std::vector<Said> read_names(std::string_view text);
// `text` with each name as it is said: whole words alone, whatever their capitals and accents, the longest name first.
[[nodiscard]] std::string as_said(std::string_view text, std::span<const Said> names);

}  // namespace en::voice
