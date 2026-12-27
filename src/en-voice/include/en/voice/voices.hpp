#pragma once
// The characters' voices (SN09 §7.1 V4; O260): the core's orders (proto::SpeechOrder) taken to the speech server and to
// the mixer, and how each sentence stands told back. One thread uses it and never waits here: the server's and the
// sound device's threads are their own.
//
// A server that fails three times on end is left alone for half a minute: nobody has a voice meanwhile, so that a talk
// doesn't wait for it page by page.
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/speech.hpp"
#include "en/voice/mixer.hpp"
#include "en/voice/output.hpp"
#include "en/voice/recordings.hpp"
#include "en/voice/speech.hpp"

namespace en::voice {

// Who speaks, with what and through whom.
struct Cast {
  bool on = true;       // off: nobody has a voice; the player's own try goes on
  Server server;        // no address: likewise, and no try
  double volume = 0.8;  // 0 to 1
  std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples;  // by persona
  // For those of `people` without a sample of their own: a sample, or one of the server's voices by its name.
  std::shared_ptr<const Sample> everyone;
  std::string everyone_voice;
  std::vector<std::string> people;
  std::vector<Said> names;  // how names are said
};

// What a sentence is for a voice (said.cpp): without quotation marks and asterisks, a dash as the pause it stands for, dots
// only where they are one; no growl without a vowel, and no word in capitals, for both would be spelled. The subtitle
// keeps what was written. Empty when nothing in it can be said ("...", "Hnngh!").
[[nodiscard]] std::string to_say(std::string_view text);

// One sentence of the server's, for the log: numbers alone.
// Whose voice a sentence was asked for in: a recording the player put there, one from their game, the one for everybody
// without their own, a voice of the server's by its name, or whatever the server has.
enum class Of : std::uint8_t { Any, File, Game, Everyone, Named };
[[nodiscard]] std::string_view of_name(Of of) noexcept;

struct SpeechNote {
  Fault fault = Fault::None;
  int status = 0;
  std::uint32_t took_ms = 0;
  std::uint32_t length_ms = 0;
  std::size_t letters = 0;
  Of of = Of::Any;
  std::uint32_t sample_ms = 0;  // how long the recording handed over is
  bool again = false;           // the second time this sentence was asked for
  std::string sample;           // the recording's own number (Sample::id): never logged
  std::uint32_t alone_ms = 0;   // of its time, what no sentence of ours before it took
  bool behind = false;          // the one before it was let go: a server that makes that one to its end comes to it late
};
// Whether the model ran past this sentence's end: the server failed at it, or took far longer than its sound is long.
// Nothing where the note doesn't tell: no answer to judge by, one dropped before it was due, one that may have waited
// for the server to end another, or the second try of a sentence, which counts once.
[[nodiscard]] std::optional<bool> ran_past(const SpeechNote& note) noexcept;

// The player's own try of the server, from the settings' page.
struct Trial {
  enum class At : std::uint8_t { None, Running, Done };
  At at = At::None;
  std::string persona;                     // whose voice was asked for; empty: nobody's own
  SpeechNote note;                         // once Done
  OutputState output = OutputState::Idle;  // where its sound went
};

class Voices {
 public:
  static constexpr int kFailures = 3;  // on end, and the server rests
  static constexpr std::uint64_t kRestMs = 30'000;
  // The longest a sentence's sound may be: this, and so much more for each letter (four times a slow speaker's).
  static constexpr std::uint64_t kLongestMs = 3'000, kLetterMs = 250;
  static constexpr int kPauseMs = 120;  // between two sentences of one voice

  explicit Voices(std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock = nullptr);
  Voices(const Voices&) = delete;
  Voices& operator=(const Voices&) = delete;

  // Called on another thread once the server has answered.
  void set_notify(std::function<void()> notify) { speech_.set_notify(std::move(notify)); }
  // What was asked for goes; what sounds is stopped.
  void use(Cast cast);
  // Whose sample is whose from here on, and nothing else of the cast: what sounds or is being made goes on as it was.
  void learn(std::map<std::string, std::shared_ptr<const Sample>, std::less<>> samples);
  // The name a persona is shown by now, which a server that keeps voices by name is told; without one, the persona's
  // id. The player is the Tarnished.
  void called(const std::string& persona, std::string name) { called_[persona] = std::move(name); }
  void volume(double volume) { mixer_->volume(volume); }

  void take(std::span<const proto::SpeechOrder> orders);
  // Whoever gave the orders is gone: every voice falls silent and is forgotten.
  void forget_all();
  // What the server and the mixer have done since; true when `now()` has changed. `ms`: any steady clock's.
  bool poll(std::uint64_t ms);
  [[nodiscard]] const proto::SpeechNow& now() const noexcept { return now_; }

  // Where the listener is, and where each speaker is: `where` gives nothing for one who isn't in sight of the reader,
  // who then stays where they last stood; one with no body is heard from beside the listener.
  void place(const Ear& ear, const std::function<std::optional<std::array<float, 3>>(proto::ChrHandle)>& where);

  // Says `text` once through the server: as `persona` would, or with any sample there is; its end is in trial().
  void try_it(std::string_view text, std::string_view persona = {});
  [[nodiscard]] const Trial& trial() const noexcept { return trial_; }
  // Plays a sound as it is, beside the listener: a recording the player asked to hear. One before it stops.
  void play(Sound sound);

  [[nodiscard]] std::vector<SpeechNote> notes();  // since the last call
  [[nodiscard]] bool resting() const noexcept { return rest_until_ != 0; }
  [[nodiscard]] const Output& output() const noexcept { return output_; }
  [[nodiscard]] Mixer& mixer() noexcept { return *mixer_; }  // for the tests

 private:
  struct Piece {
    proto::SpeechState state;
    proto::SpeechId voice = 0;
    std::uint64_t job = 0;  // 0: not with the server
    SpeechNote asked;  // its letters, and whose voice it was asked for in
    Line line;         // to ask once more with; empty when that has been done
    std::uint64_t since_ms = 0;  // asked for
    Sound sound;
    bool dropped = false;
  };
  struct Speaker {
    proto::SpeechId voice = 0;
    proto::ChrHandle body;
    std::uint64_t channel = 0;           // the mixer's voice; another after each stop
    std::vector<proto::SpeechId> given;  // to that channel, in order
    bool placed = false;
  };
  [[nodiscard]] Speaker& speaker(proto::SpeechId voice);
  [[nodiscard]] Piece* piece(proto::SpeechId id);
  [[nodiscard]] Line line_of(const std::string& persona, std::string text) const;
  [[nodiscard]] SpeechNote note_of(const Line& l) const;
  void silence(Speaker& s);
  void let_go(Piece& p);  // what the server still has of it is no longer wanted
  void took(Made& made);
  void judge(Fault fault);
  void tell_voiced();

  Speech speech_;
  std::shared_ptr<Mixer> mixer_;
  Output output_;
  Cast cast_;
  std::map<std::string, std::string, std::less<>> called_;  // by persona
  std::vector<Piece> pieces_;
  std::vector<Speaker> speakers_;
  std::uint64_t channels_ = 0;
  std::uint64_t played_ = 0;  // the channel of play()'s last
  proto::SpeechNow now_;
  std::vector<SpeechNote> notes_;
  Trial trial_;
  std::uint64_t trial_job_ = 0;
  SpeechNote trial_asked_;
  int failures_ = 0;
  std::uint64_t last_made_ms_ = 0;  // when the last one the server had came or was let go
  bool let_go_ = false;             // it was let go
  std::uint64_t rest_until_ = 0;
  std::uint64_t ms_ = 0;
};

}  // namespace en::voice
