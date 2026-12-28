#include "en/voice/speech.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

namespace en::voice {

Speech::Speech(std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock)
    : transport_(std::move(transport)), clock_(std::move(clock)) {
  try {
    thread_ = llm::StackThread(proto::Component::Voice, llm::kNetStack, [this] { run(); });
  } catch (const std::system_error&) {  // NOLINT(bugprone-empty-catch): what follows of it is written here
    // No thread to be had: ask() says so by 0, and the text goes on without a voice.
  }
}

Speech::~Speech() {
  {
    const std::lock_guard lock(mutex_);
    ending_ = true;
    waiting_.clear();
    drop_running();
  }
  wake_.notify_all();
  if (thread_.joinable()) thread_.join();
}

void Speech::drop_running() {
  if (running_ == 0) return;
  wanted_ = false;
  stop_.store(true, std::memory_order_relaxed);
}

void Speech::set_notify(std::function<void()> notify) {
  const std::lock_guard lock(mutex_);
  notify_ = std::move(notify);
}

void Speech::use(Server server) {
  auto client = std::make_shared<Client>(std::move(server), transport_, clock_);
  const std::lock_guard lock(mutex_);
  waiting_.clear();
  made_.clear();
  drop_running();
  client_ = std::move(client);  // the running one holds the former until it has seen the stop
}

std::uint64_t Speech::ask(Line line, bool first) {
  std::uint64_t number = 0;
  {
    const std::lock_guard lock(mutex_);
    if (ending_ || !client_ || !thread_.joinable() || waiting_.size() >= kQueueMost) return 0;
    number = next_++;
    waiting_.insert(first ? waiting_.begin() : waiting_.end(), Job{number, std::move(line)});
  }
  wake_.notify_one();
  return number;
}

bool Speech::drop(std::uint64_t job) {
  const std::lock_guard lock(mutex_);
  std::erase_if(waiting_, [&](const Job& j) { return j.number == job; });
  std::erase_if(made_, [&](const Made& m) { return m.job == job; });
  if (running_ != job) return false;
  drop_running();
  return true;
}

void Speech::drop_all() {
  const std::lock_guard lock(mutex_);
  waiting_.clear();
  made_.clear();
  drop_running();
}

std::vector<Made> Speech::take() {
  const std::lock_guard lock(mutex_);
  return std::exchange(made_, {});
}

bool Speech::idle() const {
  const std::lock_guard lock(mutex_);
  return waiting_.empty() && running_ == 0;
}

void Speech::run() {
  std::unique_lock lock(mutex_);
  for (;;) {
    wake_.wait(lock, [&] { return ending_ || !waiting_.empty(); });
    if (ending_) return;
    const Job job = std::move(waiting_.front());
    waiting_.pop_front();
    const std::shared_ptr<Client> client = client_;
    running_ = job.number;
    wanted_ = true;
    stop_.store(false, std::memory_order_relaxed);
    lock.unlock();
    Reply reply = client->speak(job.line, &stop_);
    lock.lock();
    running_ = 0;
    if (!wanted_) continue;
    made_.push_back({job.number, std::move(reply)});
    if (notify_) notify_();
  }
}

}  // namespace en::voice
