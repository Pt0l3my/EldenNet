#pragma once
// The mixer (SN09 §6.2): the sounds of everyone who speaks, brought to one stream of two channels at 48 kHz, each from
// where its speaker stands. Pure: it knows no device, and whoever renders it sets the pace (output.hpp).
//
// A **voice** is what one speaker says without a break, a page of subtitles for the most part: its sounds come one after
// the other as they are made, and it ends once the last has sounded and it was closed. While it waits for its next sound
// it is silent and goes on.
#include <array>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

#include "en/voice/sound.hpp"

namespace en::voice {

inline constexpr int kMixRate = 48000;
inline constexpr double kNearM = 2.0;    // as loud as it gets
// How soon a voice grows softer with each metre: at 25 m, from where somebody may call out to the Tarnished, a third is
// left. An open space would leave less, but then nobody would hear them over the game (the owner, 2026-12-26).
inline constexpr double kFarther = 0.08;
inline constexpr double kFadesM = 35.0;  // from here it fades away,
inline constexpr double kGoneM = 50.0;   // and here nothing is left

// Where the listener is: their ear in the world, and the direction to their right (of length 1, on the level).
struct Ear {
  std::array<float, 3> at{};
  std::array<float, 3> right{1, 0, 0};
};

// How loud a voice is at a distance, 0 to 1.
[[nodiscard]] double loud_at(double metres) noexcept;
// The left and the right channel's share of a voice that stands at `from`; both 1 for one straight ahead, behind, or so
// near that it is all around.
[[nodiscard]] std::array<double, 2> sides(const Ear& ear, const std::array<float, 3>& from) noexcept;

struct VoiceState {
  std::uint64_t voice = 0;
  std::size_t sounds = 0;     // how many of its sounds have sounded to their end
  double heard_s = 0;         // of all its sounds together, pauses aside
  bool waits = false;         // open, with nothing left to sound
  bool ended = false;         // it won't be told again
  bool cut = false;           // ended by a stop
};

class Mixer {
 public:
  // Adds a sound to a voice, which begins with its first; `pause_ms` of silence come before it. Its loudness is evened
  // here (gain_to). A sound for a voice that has ended begins it anew.
  void add(std::uint64_t voice, Sound sound, int pause_ms = 0);
  // Nothing more comes for it.
  void close(std::uint64_t voice);
  // Stops it at once, within `fade_ms`.
  void stop(std::uint64_t voice, int fade_ms = 40);
  void stop_all(int fade_ms = 40);
  // Where it speaks from; nothing for one with no body of its own, who is heard as from beside the listener.
  void place(std::uint64_t voice, std::optional<std::array<float, 3>> from);
  void listen(const Ear& ear);
  void volume(double volume);  // 0 to 1, for everybody

  // Every voice there is, and those that ended since the last call.
  [[nodiscard]] std::vector<VoiceState> states();
  [[nodiscard]] bool silent() const;  // no voice at all

  // The next `frames` of two channels, in turn; it writes all of them, silence included.
  void render(float* out, std::size_t frames);

 private:
  struct Piece {
    std::vector<std::int16_t> samples;
    double step = 1;         // samples of it to one of ours
    float gain = 1;
    std::size_t silence = 0;  // our frames before it
  };
  struct Voice {
    std::uint64_t id = 0;
    std::deque<Piece> pieces;
    double at = 0;  // in the first piece's samples
    std::optional<std::array<float, 3>> from;
    std::array<float, 2> now{0, 0};  // each channel's gain, on its way to where it should be
    bool begun = false;
    bool closed = false;
    std::size_t fading = 0;  // our frames left of a stop's fade; 0 when none runs
    std::size_t fade = 0;
    std::size_t sounds = 0;
    double heard_s = 0;
  };
  Voice* find(std::uint64_t id);
  void end(std::size_t index, bool cut);
  void stop_one(Voice& v, int fade_ms);

  mutable std::mutex mutex_;
  std::vector<Voice> voices_;
  std::vector<VoiceState> ended_;
  Ear ear_;
  float volume_ = 1;
};

}  // namespace en::voice
