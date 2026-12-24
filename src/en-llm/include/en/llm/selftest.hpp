#pragma once
// "Try every job" and the model list of EldenNet's AI pages (ARCH §11.7's steps 4a, 4b, 4d and 4e; PAGES §4.6.2), run on
// the handle's workers and driven from the caller's thread without waiting: the caller calls step() after it has
// made the run and after each batch of the handle's events, and hands each event to take().
//
// - The lists: each provider a slot in use names (its model or its fallback) lists its models (Service::list_models);
//   it passes when it answers and lists every model of those slots that it serves.
// - The jobs, one at a time, each a short request of our own on the job's own slot, so with its model, its fallback and
//   its budgets: Conversation answers in a sentence, "Who is meant" picks one of two (a decision call), Quick lines call
//   out, and the three that work in the background (prepared lines, memories, profile drafts) answer with a small object
//   in JSON, against a schema. Background jobs on the same model are asked once, and share what it answered.
// - Each job's report: whether it answered, its time to the first words, and why not. Conversation has a verdict: the
//   first page's estimated time, the first token's plus 15 tokens at the measured rate: quick (1.6 s or less),
//   acceptable (3.0 s or less) or slow (C5's cloud targets).
//
// The report holds numbers, error classes and ids from the configuration only, and each list's ids for the pages'
// pickers: never a key, an address or the model's text. The requests are our own fixed words; their answers are read
// here and dropped. The model list (lists_only) asks every provider, or one of them; the jobs' run those a slot names.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/llm/clock.hpp"
#include "en/llm/config.hpp"
#include "en/llm/service.hpp"

namespace en::llm {

enum class CheckState : std::uint8_t { Waiting, Running, Passed, Failed, Skipped };
enum class Verdict : std::uint8_t { None, Quick, Acceptable, Slow };

[[nodiscard]] const char* to_string(CheckState s) noexcept;
[[nodiscard]] const char* to_string(Verdict v) noexcept;

inline constexpr Millis kQuickPage{1600};
inline constexpr Millis kAcceptablePage{3000};
inline constexpr int kPageTokens = 15;  // ARCH §11.7's first page

[[nodiscard]] Verdict verdict_of(Millis first_page) noexcept;

// The jobs a run tries, in the pages' order, and so the number of ids it takes.
inline constexpr std::array<std::string_view, 6> kTriedJobs = {kDialogue, kDecisions, kBarkLive,
                                                               kBarkPool, kMemory,    kDraft};
inline constexpr RequestId kSelfTestIds = kTriedJobs.size();

struct ListCheck {
  std::string provider;
  CheckState state = CheckState::Waiting;
  ErrorClass error = ErrorClass::None;
  int status = 0;
  int listed = 0;
  Millis time{0};                    // how long the list took to come
  std::vector<std::string> missing;  // the slots (their names) whose model on this provider it does not list
  // The ids it listed, within en-llm's limits, and those a local server holds loaded, for the pages' model pickers alone
  // (EldenNet's space leaves out any that look like a path, PV5): never logged, and never in the report's words.
  std::vector<std::string> models;
  std::vector<std::string> loaded;
};

struct JobCheck {
  std::string_view slot;    // one of kTriedJobs
  CheckState state = CheckState::Waiting;
  ErrorClass error = ErrorClass::None;  // why it failed; None with Failed: it answered, but not in the form asked for
  int status = 0;           // the HTTP status of the failure, 0 when none came
  std::string provider;     // the job's model and its provider as the configuration names them, then those that answered
  std::string model;
  bool stood_in = false;    // the job's fallback answered, not its model
  Millis first_token{-1};
  Millis total{0};
  // Conversation's alone:
  int tokens = 0;           // as the provider reported them, else estimated from the text (four bytes a token)
  double tokens_per_second = 0;
  Millis first_page{0};
  Verdict verdict = Verdict::None;
};

struct SelfTestReport {
  bool lists_only = false;  // the model list alone (the pages' "Look again")
  std::vector<ListCheck> lists;
  std::vector<JobCheck> jobs;  // kTriedJobs' order; none in a model list

  [[nodiscard]] bool done() const noexcept;
  [[nodiscard]] bool passed() const noexcept;  // every step it ran passed
  [[nodiscard]] const JobCheck* job(std::string_view slot) const noexcept;
};

class SelfTest {
 public:
  // The plan, from the configuration the handle runs. Its requests take the ids `first_id` to `first_id + kSelfTestIds -
  // 1`: the caller keeps them apart from its own. A model list asks `only` that provider, when it names one.
  SelfTest(const Config& config, bool lists_only, RequestId first_id, std::string_view only = {});

  // Starts what comes next on the handle; never blocks.
  void step(Service& service);
  // One of the handle's events: true when it was this run's, and then taken.
  bool take(const LlmEvent& event);
  // Stops what runs; the report's unfinished steps read Skipped.
  void cancel(Service& service);

  [[nodiscard]] const SelfTestReport& report() const noexcept { return report_; }
  [[nodiscard]] bool done() const noexcept { return report_.done(); }
  // The job a request of this run was for; empty for another's id.
  [[nodiscard]] std::string_view job_of(RequestId id) const noexcept;

  // The requests, for the tests: our own words, no player text.
  [[nodiscard]] static ChatRequest talk_request();     // Conversation
  [[nodiscard]] static DecisionCall pick_request();    // Who is meant
  [[nodiscard]] static ChatRequest call_out_request();  // Quick lines
  [[nodiscard]] static ChatRequest json_request(std::string_view slot);  // the background jobs
  // Whether a JSON check's answer is the object it asked for.
  [[nodiscard]] static bool json_answer_ok(std::string_view text);

 private:
  struct Want {
    std::string slot;
    std::string model;
  };
  void send(Service& service, std::size_t job);
  void finish(JobCheck& c, const LlmEvent& event);
  void share(std::size_t job);
  void skip_rest();

  std::vector<std::vector<Want>> wants_;  // per list check: the slots' models that provider must list
  std::vector<std::optional<RequestId>> list_ids_;
  std::size_t next_list_ = 0;
  RequestId first_id_ = 0;
  std::vector<std::vector<ModelRef>> models_;  // each job's, as the configuration gave them when the run was made
  SelfTestReport report_;
};

}  // namespace en::llm
