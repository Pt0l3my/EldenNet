#include "en/voice/output.hpp"

#include <array>
#include <chrono>
#include <string_view>
#include <system_error>
#include <utility>

namespace en::voice {
namespace {

using std::chrono::milliseconds;
using Steady = std::chrono::steady_clock;

constexpr milliseconds kAgain{1000};  // between two looks for a device while there is none

}  // namespace

std::string_view output_state_name(OutputState s) noexcept {
  switch (s) {
    case OutputState::Off: return "off";
    case OutputState::Idle: return "idle";
    case OutputState::Playing: return "playing";
    case OutputState::NoDevice: return "no_device";
  }
  return "off";
}

Output::Output(std::shared_ptr<Mixer> mixer) : mixer_(std::move(mixer)) {
  try {
    thread_ = llm::StackThread(proto::Component::Voice, std::size_t{512} << 10, [this] { run(); });
  } catch (const std::system_error&) {
    state_.store(OutputState::Off, std::memory_order_relaxed);
  }
}

Output::~Output() {
  {
    const std::lock_guard lock(mutex_);
    ending_.store(true, std::memory_order_relaxed);
  }
  wake_.notify_all();
  if (thread_.joinable()) thread_.join();
}

void Output::wake() {
  { const std::lock_guard lock(mutex_); }  // so that a thread about to wait sees what was added
  wake_.notify_one();
}

void Output::pass(int ms) {
  std::array<float, 960> gone{};  // 10 ms
  const Steady::time_point start = Steady::now();
  for (int done = 0; done < ms && !ending() && !mixer_->silent(); done += 10) {
    mixer_->render(gone.data(), gone.size() / 2);
    std::unique_lock lock(mutex_);
    wake_.wait_until(lock, start + milliseconds(done + 10), [this] { return ending(); });
  }
}

void Output::run() noexcept {
  for (;;) {
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [this] { return ending() || !mixer_->silent(); });
    }
    if (ending()) return;
    if (!play()) {
      state_.store(OutputState::NoDevice, std::memory_order_relaxed);
      pass(static_cast<int>(kAgain.count()));
      if (mixer_->silent()) state_.store(OutputState::Idle, std::memory_order_relaxed);
    } else {
      state_.store(OutputState::Idle, std::memory_order_relaxed);
    }
  }
}

#ifndef _WIN32
bool Output::play() { return false; }
#endif

}  // namespace en::voice
