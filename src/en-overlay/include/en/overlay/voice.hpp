#pragma once
// Voice › Text-to-speech (O260; SN09 §7.1 V4): characters heard as well as read, by a speech server of the player's
// own. Pure data in, JSON out: the DLL fills the facts from en-voice, which en-overlay never sees.
//
// - The switch, the server's address, the volume, and, under Advanced, one of the server's own voices for those without
// a
//   recording and the model's name are settings like any other; the address is set on this PC alone.
// - voice.try has one sentence made and played, with the switch on or off, and the page says how it went.
// - The recordings are the player's own files in a folder of EldenNet's: the page lists each with whose voice it is.
//
// The server's address stands in its own field alone: no sentence here repeats it. Every word a player reads here is a
// draft for the owner's review.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::overlay {

inline constexpr std::string_view kVoiceTopic = "voice";    // members sentence, game, tried, names, files
inline constexpr std::string_view kVoiceFolder = "voice.folder";  // no args; sensitive: it opens on this PC
// {id: a character's, words}, or none; sensitive (D221): it sounds on this PC.
inline constexpr std::string_view kVoiceTry = "voice.try";
inline constexpr std::string_view kVoiceSays = "The road is long, and the night is longer. Sit a while, if you like.";
inline constexpr std::size_t kVoiceTryMax = 200;  // bytes of words, as many as a form's one line holds

// A try to make: as whom (empty: as nobody), and the player's own words (empty: kVoiceSays). They go to the player's
// speech server alone, and nothing of ours keeps or logs them.
struct VoiceTry {
  std::string as, say;
};

// Why a sentence has no sound: en-voice's Fault, in its order.
enum class VoiceTrouble : std::uint8_t {
  None,
  Stopped,
  Address,
  NoConnection,
  TimedOut,
  Busy,
  Refused,
  NotFound,
  BadRequest,
  Server,
  NoSound,
  TooLarge,
  NeedsSample,
  TakesNoSample,
};

struct VoiceFile {
  // en-voice's Recording::Is, in its order.
  enum class Is : std::uint8_t { Good, NotSound, TooShort, TooLong, TooLarge, Unread };
  std::string name;   // the file's own, without its ending
  std::string whose;  // as shown; empty: nobody's
  bool everyone = false;
  bool twice = false;  // another file of the same one's is used
  Is is = Is::Good;
  double seconds = 0;
  bool words = false;
};

struct VoiceFacts {
  enum class Address : std::uint8_t { None, Good, Elsewhere };  // Elsewhere: on the internet, or not to be made out
  enum class Try : std::uint8_t { None, Running, Done };
  bool on = false;
  Address address = Address::None;
  std::size_t own = 0;    // how many characters have a recording of their own that is used
  bool everyone = false;  // and there is a voice for the others
  bool resting = false;   // the server failed three times on end and is left alone for half a minute
  VoiceTrouble trouble = VoiceTrouble::None;  // the last sentence's in a talk
  std::uint32_t made = 0;                     // sentences spoken this session
  std::uint32_t usual_ms = 0;  // how long one takes to be made, by the middle of the last few; 0: none yet
  Try tried = Try::None;
  std::string tried_as;  // whose voice; empty: nobody's own
  VoiceTrouble try_trouble = VoiceTrouble::None;
  std::uint32_t try_took_ms = 0, try_length_ms = 0;
  bool no_device = false;  // Windows has no sound device to play on
  std::size_t names = 0;   // of names.txt, said as the player wrote them
  std::vector<VoiceFile> files;
};

[[nodiscard]] std::string voice_trouble_words(VoiceTrouble trouble);
// `game`: how the game's own recordings stand, in a sentence (samples.hpp's samples_words); `waits`: nobody has a voice yet
// because they aren't there yet.
// How the last try went, in words, if it was made as `person` (empty: as nobody); else empty.
[[nodiscard]] std::string voice_tried(const VoiceFacts& f, std::string_view person);
[[nodiscard]] nlohmann::json voice_body(const VoiceFacts& f, std::string_view game = {}, bool waits = false);

}  // namespace en::overlay
