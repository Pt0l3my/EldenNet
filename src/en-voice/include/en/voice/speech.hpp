#pragma once
// The speech client's thread and queue: sentences are asked for in the order they are to be heard, one at a time, for a
// server at home makes one at a time anyway, and each comes back by its number. Whoever asks never waits: every call
// here takes a lock for a few instructions.
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

#include "en/llm/thread.hpp"
#include "en/voice/client.hpp"

namespace en::voice {

struct Made {
  std::uint64_t job = 0;
  Reply reply;
};

class Speech {
 public:
  static constexpr std::size_t kQueueMost = 64;

  explicit Speech(std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock = nullptr);
  // Stops what runs and waits for the thread, which sees it within a few hundredths of a second.
  ~Speech();
  Speech(const Speech&) = delete;
  Speech& operator=(const Speech&) = delete;

  // Called on the thread, once a sentence is made or has failed: it wakes whoever takes it. Set before the first ask.
  void set_notify(std::function<void()> notify);
  // Another server, or the same with other settings; all that was asked for is dropped.
  void use(Server server);
  // Asks for a sentence: its number, or 0 while the queue is full or no thread could be had. `first`: before those that
  // wait, for a sentence asked for again, which the ones after it wait for.
  [[nodiscard]] std::uint64_t ask(Line line, bool first = false);
  // No longer wanted, whether it waits or is being made. It doesn't come back.
  bool drop(std::uint64_t job);  // true: the server had this one
  void drop_all();
  // What was made since the last call, in the order it was made.
  [[nodiscard]] std::vector<Made> take();
  [[nodiscard]] bool idle() const;

 private:
  struct Job {
    std::uint64_t number = 0;
    Line line;
  };
  void run();  // on the thread, whose entry contains an exception: noexcept here would end the game with it
  void drop_running();  // under mutex_

  const std::shared_ptr<llm::TransportFactory> transport_;
  const std::shared_ptr<llm::Clock> clock_;
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<Job> waiting_;
  std::vector<Made> made_;
  std::uint64_t next_ = 1;
  std::uint64_t running_ = 0;  // 0 between two
  bool wanted_ = false;        // whether the running one still is
  std::shared_ptr<Client> client_;
  std::function<void()> notify_;
  std::atomic<bool> stop_{false};  // for the running one
  bool ending_ = false;
  llm::StackThread thread_;  // last: it uses everything above
};

}  // namespace en::voice
