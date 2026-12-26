// eldennet-devkit.exe: the devkit's reader in a process of its own, for the dashboard's tools (proposal 0013 §13;
// proposal 0014, step 6). EldenNet's dashboard starts it, and only while the game is closed. It asks its questions
// through the standard input and gets the answers through the standard output, as en/dk/messages.hpp has them. It reads
// the player's own game files and nothing else, writes no file and no log, and ends when its input closes. Started for
// a sound file of the player's own (proposal 0022), it is handed that and opens no game.
//
// Exit codes: 0 its input closed, or nobody reads its answers; 1 the game could not be opened, which it has said;
// 2 not started with two pipes; 3 a message broke a rule; 4 it crashed.
#include <array>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>

#include "en/dk/messages.hpp"
#include "handed_file.hpp"
#include "reader.hpp"
#include "system.hpp"

namespace {

using namespace en::dk;
using namespace en::dk::child;

enum Code { kClosed = 0, kNoGame = 1, kNoPipes = 2, kBrokeRule = 3 };

// The questions that wait, from the thread that reads them to the one that answers.
class Waiting {
 public:
  // False when as many wait already as may.
  [[nodiscard]] bool put(messages::Question question) {
    {
      const std::lock_guard lock(mutex_);
      if (unanswered_ == messages::kMostWaiting) return false;
      ++unanswered_;
      questions_.push_back(std::move(question));
    }
    some_.notify_one();
    return true;
  }
  [[nodiscard]] messages::Question next() {
    std::unique_lock lock(mutex_);
    some_.wait(lock, [this] { return !questions_.empty(); });
    messages::Question out = std::move(questions_.front());
    questions_.pop_front();
    return out;
  }
  // Before the answer goes out, so that whoever has read it may ask again.
  void answered() {
    const std::lock_guard lock(mutex_);
    --unanswered_;
  }

 private:
  std::mutex mutex_;
  std::condition_variable some_;
  std::deque<messages::Question> questions_;
  std::size_t unanswered_ = 0;
};

bool begins(const messages::Question& question) {
  return std::holds_alternative<messages::Open>(question) || std::holds_alternative<messages::NoGame>(question);
}

void read_questions(Waiting& waiting) {
  for (bool first = true;; first = false) {
    std::array<char, messages::kLengthsBytes> begin{};
    if (!take(begin)) end(kClosed);
    const auto lengths = messages::question_lengths(begin);
    if (!lengths) end(kBrokeRule);
    std::string head(lengths->head, '\0'), body(lengths->body, '\0');
    if (!take(head) || !take(body)) end(kClosed);
    auto question = messages::read_question(head, body);
    if (!question || begins(*question) != first) end(kBrokeRule);
    if (!waiting.put(std::move(*question))) end(kBrokeRule);
  }
}

void say(Waiting& waiting, const messages::Answer& answer) {
  waiting.answered();
  if (!give(messages::bytes_of(answer))) end(kClosed);
}

std::optional<std::filesystem::path> path_of(const std::string& utf8) {
  try {
    std::filesystem::path out(std::u8string(utf8.begin(), utf8.end()));
    if (out.is_absolute()) return out;
    return std::nullopt;
  } catch (const std::system_error&) {
    return std::nullopt;  // no path this PC can name
  }
}

void answer_questions(Waiting& waiting, bool lowered) {
  const messages::Question first = waiting.next();
  std::optional<Reader> game;
  messages::Ready ready;
  ready.label = EN_DK_VERSION;
  ready.oodle = messages::Outcome::NotFound;
  ready.lowered = lowered;
  if (const auto* open = std::get_if<messages::Open>(&first)) {
    const auto path = path_of(open->executable);
    if (!path) end(kBrokeRule);
    auto reader = Reader::open(*path);
    if (!reader) {
      say(waiting, messages::Fault{0, reader.error()});
      end(kNoGame);
    }
    game.emplace(std::move(*reader));
    ready = game->ready(EN_DK_VERSION, lowered);
  }
  say(waiting, ready);
  HandedFile file;
  while (true) {
    const messages::Question question = waiting.next();
    if (const auto answer = file.answer(question)) {
      say(waiting, *answer);
    } else if (game) {
      say(waiting, game->answer(question));
    } else {
      say(waiting, messages::Fault{messages::id_of(question), messages::Outcome::NotFound});
    }
  }
}

// Each thread's whole work: whatever is thrown ends the process.
template <class Work>
[[noreturn]] void run(const Work& work) noexcept {
  try {
    work();
  } catch (...) {
    end(kCrashed);
  }
  end(kCrashed);  // no work ends by itself
}

}  // namespace

int main() {
  no_crash_reports();
  if (!has_pipes()) end(kNoPipes);
  const bool lowered = lower_rights();  // before a byte of a message is read
  Waiting waiting;
  std::thread([&waiting] { run([&] { read_questions(waiting); }); }).detach();
  run([&] { answer_questions(waiting, lowered); });
}
