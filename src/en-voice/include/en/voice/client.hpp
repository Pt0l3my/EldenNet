#pragma once
// The speech client (O260; SN09 §7.1 V1): one sentence, one request, its sound back. It speaks to a server of the
// player's own, on this PC or at a private address of the home network, and to nothing else, for a sample of a voice may
// go with a sentence (O62). Two kinds of server are known (WHY§1874):
//
// - Speech: `POST /v1/audio/speech`, as audio.cpp, SGLang-Omni, vLLM-Omni and many others have it. How such a server
//   takes a sample differs, and one that doesn't know a field passes over it; so the way is found once, by a broken
//   sample: the server that refuses it reads the field.
// - Page: a Gradio page with the function `generate_audio`, which the Higgs servers made for SkyrimNet put before their
//   engine: the sample is uploaded, the sentence asked for, the answer awaited in an event stream and the file fetched.
//   Such a server has no voice of its own. A proxy that takes SkyrimNet's calls alone has the function and doesn't say
//   so, and keeps the first recording it got under a name for good; so a recording's name is made of its sound.
//
// A Client is used by one thread at a time and blocks; Speech (speech.hpp) gives it a thread and a queue.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "en/llm/clock.hpp"
#include "en/llm/transport.hpp"
#include "en/voice/sound.hpp"

namespace en::voice {

// Why a sentence has no sound, in the player's terms (SN09 §5): the page says each in words.
enum class Fault : std::uint8_t {
  None,
  Stopped,       // by us: it is no longer wanted
  Address,       // no address, or one that isn't on this PC or in the home network
  NoConnection,  // nobody there
  TimedOut,
  Busy,          // 429 or 503: another program has the server, or it is still loading
  Refused,       // 401 or 403
  NotFound,      // it answers, but has neither of the calls
  BadRequest,    // any other 4xx: a model or a voice it doesn't have, for the most part
  Server,        // a 5xx, or an answer that broke off
  NoSound,       // it answered with something that is no sound, or a silent one
  TooLarge,
  NeedsSample,   // it speaks only with a voice's sample, and this person has none
  TakesNoSample, // it has no way to take one that is known here
};
[[nodiscard]] std::string_view fault_name(Fault fault) noexcept;

enum class Door : std::uint8_t { Find, Speech, Page };
enum class SampleWay : std::uint8_t { Find, None, VoiceRef, RefAudio, References };
[[nodiscard]] std::string_view door_name(Door door) noexcept;
[[nodiscard]] std::string_view sample_way_name(SampleWay way) noexcept;

struct Server {
  std::string base;  // as check_server gives it
  Door door = Door::Find;
  SampleWay sample_way = SampleWay::Find;
  std::string model;  // "" takes the first the server names
  std::chrono::milliseconds connect{3000};
  std::chrono::milliseconds timeout{30000};  // for one sentence, whole
};

// What the player typed, as a base address without a path the calls add themselves; empty when it can't be used:
// `elsewhere` says that it is a server on the internet or a name, which may be anywhere (`localhost` is this PC's).
struct ServerAddress {
  std::string base;
  bool elsewhere = false;
};
[[nodiscard]] ServerAddress check_server(std::string_view typed);

inline constexpr std::size_t kSampleMaxBytes = std::size_t{5} << 20;
inline constexpr double kSampleMinS = 3.0;
inline constexpr double kSampleMaxS = 30.0;

// A recording that a voice is made from, and its words ("" when they aren't known).
struct Sample {
  std::string wav;
  std::string words;
  std::string id;     // 16 hex digits of its content, its words included; none has a name in it
  std::string sound;  // and of its sound alone
  std::uint32_t length_ms = 0;
  bool from_game = false;  // taken from the player's game; else a file of the player's
};
// Nothing when the file is no WAV that read_wav takes, too large, or not of 3 to 30 seconds.
[[nodiscard]] std::shared_ptr<const Sample> make_sample(std::string_view wav, std::string_view words,
                                                        bool from_game = false);

struct Line {
  std::string text;
  std::string voice;                     // one of the server's voices by its name, or ""
  std::shared_ptr<const Sample> sample;  // or a sample; it goes before `voice`
  std::string called;                    // the speaker, as voice_name() says them: the sample's name for a server
  bool unasked = false;                  // nobody waits for it: a server that broke down over it is asked once more
};

struct Reply {
  Fault fault = Fault::None;
  int status = 0;  // the server's last status, 0 without one
  Sound sound;     // without its silent ends
  std::chrono::milliseconds took{0};
};

class Client {
 public:
  Client(Server server, std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock = nullptr);
  ~Client();
  Client(const Client&) = delete;
  Client& operator=(const Client&) = delete;

  // Speaks one sentence. Waits until it is made, fails, runs out of time or `*stop` becomes true, which it sees within
  // a few hundredths of a second. A fault of the server's (a 5xx) is tried once more. Never throws.
  [[nodiscard]] Reply speak(const Line& line, const std::atomic<bool>* stop = nullptr) noexcept;

  // What was found out about the server so far: Find until the first sentence.
  [[nodiscard]] Door door() const noexcept;
  [[nodiscard]] SampleWay sample_way() const noexcept;
  // The voices the server names; empty when it names none. Asks each time.
  [[nodiscard]] std::vector<std::string> voices(const std::atomic<bool>* stop = nullptr) noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace en::voice
