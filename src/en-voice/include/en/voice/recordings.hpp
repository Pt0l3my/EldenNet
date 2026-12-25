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

// One who may speak: the persona's id, and the name they are shown by.
struct Person {
  std::string id;
  std::string name;
};

// Whose each recording is.
struct Given {
  std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples;  // by persona
  std::shared_ptr<const Sample> everyone;
  std::vector<std::string> whose;  // one for each recording: a persona's id, kEveryone, or "" for nobody's
};
// By the persona's id first, then by the name; the first of two for one person stays.
[[nodiscard]] Given give(std::span<const Recording> recordings, std::span<const Person> people);

}  // namespace en::voice
