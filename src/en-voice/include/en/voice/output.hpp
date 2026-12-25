#pragma once
// Where the mixer's sound goes (SN09 §6.2): the PC's default sound device, through Windows' own shared-mode output
// (WASAPI; no library beside it: WHY§1877), on a thread of its own. The device is open only while somebody speaks and a
// little after. When it goes or another becomes the default, the sound moves over within a second; while there is none,
// time goes on for the mixer all the same, so that a talk never waits for a device. On other systems there is no
// device: the time goes on alone.
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>

#include "en/llm/thread.hpp"
#include "en/voice/mixer.hpp"

namespace en::voice {

enum class OutputState : std::uint8_t {
  Off,       // no thread to be had
  Idle,      // nobody speaks
  Playing,
  NoDevice,  // none there, or it refused, when somebody last spoke
};
[[nodiscard]] std::string_view output_state_name(OutputState state) noexcept;

class Output {
 public:
  explicit Output(std::shared_ptr<Mixer> mixer);
  ~Output();  // stops at once
  Output(const Output&) = delete;
  Output& operator=(const Output&) = delete;

  // Something was given to the mixer: called after each Mixer::add.
  void wake();
  [[nodiscard]] OutputState state() const noexcept { return state_.load(std::memory_order_relaxed); }
  // How often a device was opened, and the system's last refusal (an HRESULT; 0 for none): for the log.
  [[nodiscard]] std::uint32_t opened() const noexcept { return opened_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint32_t refusal() const noexcept { return refusal_.load(std::memory_order_relaxed); }

 private:
  void run() noexcept;
  // Plays on the device until it is lost, another takes its place or nobody has spoken for a while; false when there is
  // none to play on.
  bool play();
  // Lets `ms` go by for the mixer, unheard.
  void pass(int ms);
  [[nodiscard]] bool ending() const noexcept { return ending_.load(std::memory_order_relaxed); }

  const std::shared_ptr<Mixer> mixer_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::atomic<bool> ending_{false};
  std::atomic<OutputState> state_{OutputState::Idle};
  std::atomic<std::uint32_t> opened_{0};
  std::atomic<std::uint32_t> refusal_{0};
  llm::StackThread thread_;  // last: it uses everything above
};

}  // namespace en::voice
