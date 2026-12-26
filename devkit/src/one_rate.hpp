#pragma once
// Any sound to one channel at one rate, a piece at a time (proposal 0022 §4): the channels' mean, and the rate changed
// by a windowed sinc, which leaves out what lies above half the new rate.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace en::dk {

class OneRate {
 public:
  // From `from` samples a second to `to`, both from 1 on, and at most `most` samples of it.
  OneRate(std::uint32_t from, std::uint32_t to, std::size_t most);

  // The samples of `channels` channels side by side, each from about -1 to 1. False once there is no room for more.
  [[nodiscard]] bool take(std::span<const float> samples, std::size_t channels);
  // What was taken, with its end: nothing is taken after it.
  [[nodiscard]] std::vector<std::int16_t> end();
  // Whether something was left out because there was no room.
  [[nodiscard]] bool longer() const noexcept { return longer_; }

 private:
  void make();  // what the samples there are allow
  void put(float sample);

  std::uint32_t from_, to_;
  std::size_t most_;
  std::size_t half_ = 0;      // samples on each side of a place that it is made of; 0: the rate stays
  std::vector<float> table_;  // by part of a sample, then by sample
  std::vector<float> line_;   // of one channel: those that are still needed
  std::uint64_t first_ = 0;   // the number of the first of them, `half_` of silence before the sound among them
  std::uint64_t next_ = 0;    // the next sample to make
  std::vector<std::int16_t> out_;
  bool longer_ = false;
};

}  // namespace en::dk
