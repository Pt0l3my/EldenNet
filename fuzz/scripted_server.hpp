#pragma once
// A server whose answers are a fuzzer's bytes, as a transport of en-llm's (transport.hpp), for the targets whose reader
// sits behind a client: en_fuzz_speech and en_fuzz_answers. Each request takes the next answer: a status, a kind of
// sound, two bytes of length and the body, which comes in pieces of `cut` bytes, or whole at 0. The status' highest bit
// breaks the answer off at its end. When the bytes run out, nobody answers. Time passes only as a client waits.
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/llm/clock.hpp"
#include "en/llm/transport.hpp"

namespace en::fuzz {

struct Answers {
  std::string_view rest;
  std::size_t cut = 0;
  std::function<void(const llm::HttpRequest&)> look;  // at every request that goes out
  std::shared_ptr<llm::ManualClock> clock = std::make_shared<llm::ManualClock>();

  std::uint8_t byte() {
    if (rest.empty()) return 0;
    const auto b = static_cast<std::uint8_t>(rest.front());
    rest.remove_prefix(1);
    return b;
  }
};

class Wire final : public llm::Transport {
 public:
  explicit Wire(std::shared_ptr<Answers> answers) : all_(std::move(answers)) {}

  int start(const llm::HttpRequest& r) override {
    if (all_->look) all_->look(r);
    waiting_.push_back(++last_);
    return last_;
  }
  void cancel(int exchange) override { std::erase(waiting_, exchange); }
  void wait(std::chrono::milliseconds max_wait, std::vector<llm::TransportEvent>& out) override {
    all_->clock->advance(max_wait);
    for (const int exchange : std::exchange(waiting_, {})) answer(exchange, out);
  }

 private:
  static constexpr std::array<int, 8> kStatus = {200, 404, 200, 400, 500, 429, 401, 503};
  static constexpr std::array<const char*, 4> kKinds = {"", "audio/wav", "audio/pcm", "audio/L16;rate=24000"};
  static constexpr std::array<const char*, 8> kRates = {"",            "24000",         "0",     "-5",
                                                        "99999999999", "8000 and more", "48001", "44100"};

  static llm::TransportEvent event(int exchange, llm::TransportEventKind kind) {
    llm::TransportEvent e;
    e.exchange = exchange;
    e.kind = kind;
    return e;
  }

  void answer(int exchange, std::vector<llm::TransportEvent>& out) {
    if (all_->rest.size() < 4) {
      out.push_back(event(exchange, llm::TransportEventKind::Failed));
      out.back().error = "nobody there";
      return;
    }
    const std::uint8_t status = all_->byte(), kind = all_->byte(), low = all_->byte(), high = all_->byte();
    std::string_view body = all_->rest.substr(0, std::size_t{low} | std::size_t{high} << 8);
    all_->rest.remove_prefix(body.size());
    llm::TransportEvent head = event(exchange, llm::TransportEventKind::Head);
    head.status = kStatus[status & 7u];
    if (const char* k = kKinds[kind & 3u]; *k != 0) head.headers.push_back({"content-type", k});
    if (const char* k = kRates[(kind >> 2) & 7u]; *k != 0) head.headers.push_back({"x-audio-sample-rate", k});
    out.push_back(std::move(head));
    while (!body.empty()) {
      const std::string_view piece = body.substr(0, all_->cut == 0 ? body.size() : all_->cut);
      body.remove_prefix(piece.size());
      out.push_back(event(exchange, llm::TransportEventKind::Data));
      out.back().data = std::string(piece);
    }
    const bool breaks = (status & 0x80u) != 0;
    out.push_back(event(exchange, breaks ? llm::TransportEventKind::Failed : llm::TransportEventKind::Done));
    if (breaks) out.back().error = "broke off";
  }

  std::shared_ptr<Answers> all_;
  std::vector<int> waiting_;
  int last_ = 0;
};

class Wires final : public llm::TransportFactory {
 public:
  explicit Wires(std::shared_ptr<Answers> answers) : all_(std::move(answers)) {}
  std::unique_ptr<llm::Transport> open() override { return std::make_unique<Wire>(all_); }

 private:
  std::shared_ptr<Answers> all_;
};

}  // namespace en::fuzz
