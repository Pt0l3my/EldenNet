// The AI pages' self-test and model list (selftest.hpp).
#include "en/llm/selftest.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <nlohmann/json.hpp>

namespace en::llm {

namespace {

using nlohmann::json;

bool failed_to_answer(const ListCheck& c) { return c.state == CheckState::Failed && c.error != ErrorClass::None; }

}  // namespace

const char* to_string(CheckState s) noexcept {
  switch (s) {
    case CheckState::Waiting: return "waiting";
    case CheckState::Running: return "running";
    case CheckState::Passed: return "passed";
    case CheckState::Failed: return "failed";
    case CheckState::Skipped: return "skipped";
  }
  return "waiting";
}

const char* to_string(Verdict v) noexcept {
  switch (v) {
    case Verdict::None: return "none";
    case Verdict::Quick: return "quick";
    case Verdict::Acceptable: return "acceptable";
    case Verdict::Slow: return "slow";
  }
  return "none";
}

Verdict verdict_of(Millis first_page) noexcept {
  if (first_page <= kQuickPage) return Verdict::Quick;
  if (first_page <= kAcceptablePage) return Verdict::Acceptable;
  return Verdict::Slow;
}

bool SelfTestReport::done() const noexcept {
  const auto over = [](CheckState s) { return s != CheckState::Waiting && s != CheckState::Running; };
  return std::all_of(lists.begin(), lists.end(), [&](const ListCheck& c) { return over(c.state); }) &&
         std::all_of(jobs.begin(), jobs.end(), [&](const JobCheck& c) { return over(c.state); });
}

bool SelfTestReport::passed() const noexcept {
  return std::all_of(lists.begin(), lists.end(), [](const ListCheck& c) { return c.state == CheckState::Passed; }) &&
         std::all_of(jobs.begin(), jobs.end(), [](const JobCheck& c) { return c.state == CheckState::Passed; });
}

const JobCheck* SelfTestReport::job(std::string_view slot) const noexcept {
  const auto at = std::find_if(jobs.begin(), jobs.end(), [&](const JobCheck& c) { return c.slot == slot; });
  return at != jobs.end() ? &*at : nullptr;
}

SelfTest::SelfTest(const Config& config, bool lists_only, RequestId first_id, std::string_view only)
    : first_id_(first_id) {
  report_.lists_only = lists_only;
  // Each provider a slot in use names, in the slots' order; a slot that borrows another's models adds nothing of its
  // own (its models are that slot's).
  for (const std::string_view name : known_slots()) {
    const auto it = config.slots.find(name);
    if (it == config.slots.end()) continue;
    const bool borrowed = config.borrowed.count(name) != 0;
    for (const ModelRef& m : it->second.models) {
      auto at = std::find_if(report_.lists.begin(), report_.lists.end(),
                             [&](const ListCheck& c) { return c.provider == m.provider; });
      if (at == report_.lists.end()) {
        ListCheck c;
        c.provider = m.provider;
        report_.lists.push_back(std::move(c));
        wants_.emplace_back();
        at = report_.lists.end() - 1;
      }
      if (borrowed) continue;
      std::vector<Want>& want = wants_[static_cast<std::size_t>(at - report_.lists.begin())];
      if (std::none_of(want.begin(), want.end(), [&](const Want& w) { return w.slot == name && w.model == m.model; })) {
        want.push_back(Want{std::string(name), m.model});
      }
    }
  }
  // The model list (the pages' "Look again") asks every provider, those no job uses after: whether a provider of the
  // player's own answers, and what it lists for the pages' model pickers.
  if (lists_only) {
    for (const ProviderConfig& p : config.providers) {
      if (std::any_of(report_.lists.begin(), report_.lists.end(), [&](const ListCheck& c) { return c.provider == p.id; })) {
        continue;
      }
      ListCheck c;
      c.provider = p.id;
      report_.lists.push_back(std::move(c));
      wants_.emplace_back();
    }
  }
  if (lists_only && !only.empty()) {
    for (std::size_t i = report_.lists.size(); i-- > 0;) {
      if (report_.lists[i].provider == only) continue;
      report_.lists.erase(report_.lists.begin() + static_cast<std::ptrdiff_t>(i));
      wants_.erase(wants_.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  list_ids_.resize(report_.lists.size());
  if (lists_only) return;
  for (const std::string_view slot : kTriedJobs) {
    JobCheck c;
    c.slot = slot;
    if (const SlotConfig& sc = config.slot(slot); !sc.models.empty()) {
      c.provider = sc.models.front().provider;
      c.model = sc.models.front().model;
    }
    report_.jobs.push_back(std::move(c));
    models_.push_back(config.slot(slot).models);
  }
}

ChatRequest SelfTest::talk_request() {
  ChatRequest r;
  r.slot = std::string(kDialogue);
  r.purpose = Purpose::Reply;  // the player asked for it
  r.messages = {Message::system("You answer a test of a connection. Answer in one short sentence of plain words."),
                Message::user("Describe a lantern beside a quiet road at dusk.")};
  return r;
}

DecisionCall SelfTest::pick_request() {
  DecisionCall c;
  c.task = "selftest";
  c.question = "Whom does the traveller speak to?";
  c.state = {DecisionRecord{"words", "Miller, is the wheel turning today?"}};
  c.options = {DecisionOption{"A", "the fisher"}, DecisionOption{"B", "the miller"}};
  c.rule = "A";
  return c;
}

ChatRequest SelfTest::call_out_request() {
  ChatRequest r;
  r.slot = std::string(kBarkLive);
  r.purpose = Purpose::Reply;
  r.messages = {Message::system("You answer a test of a connection. Answer with one line of at most six words."),
                Message::user("Call out a greeting to someone passing on the road.")};
  return r;
}

ChatRequest SelfTest::json_request(std::string_view slot) {
  ChatRequest r;
  r.slot = std::string(slot);
  r.purpose = Purpose::Background;
  r.messages = {Message::system("You answer a test of a connection with one JSON object and nothing else."),
                Message::user("Give an object with two fields: \"place\", one word naming a quiet place, and "
                              "\"count\", a whole number from 1 to 9.")};
  r.json_schema = json{{"type", "object"},
                       {"properties", {{"place", {{"type", "string"}}}, {"count", {{"type", "integer"}}}}},
                       {"required", {"place", "count"}},
                       {"additionalProperties", false}};
  return r;
}

bool SelfTest::json_answer_ok(std::string_view text) {
  // A model may wrap the object in a code fence; nothing else is taken off.
  auto trim = [](std::string_view& t) {
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.front())) != 0) t.remove_prefix(1);
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())) != 0) t.remove_suffix(1);
  };
  trim(text);
  if (text.rfind("```", 0) == 0) {
    const std::size_t line = text.find('\n');
    if (line == std::string_view::npos || text.size() < 6 || text.substr(text.size() - 3) != "```") return false;
    text = text.substr(line + 1, text.size() - line - 4);
    trim(text);
  }
  if (text.size() > (16u << 10)) return false;
  const json j = json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object() || j.size() != 2) return false;
  const auto place = j.find("place");
  const auto count = j.find("count");
  return place != j.end() && place->is_string() && !place->get_ref<const std::string&>().empty() &&
         count != j.end() && count->is_number_integer();
}

void SelfTest::step(Service& service) {
  // 4a: every list at once, each on a worker of its own as they come free.
  for (; next_list_ < report_.lists.size(); ++next_list_) {
    ListCheck& c = report_.lists[next_list_];
    list_ids_[next_list_] = service.list_models(c.provider);
    if (list_ids_[next_list_]) {
      c.state = CheckState::Running;
    } else {
      c.state = CheckState::Failed;
      c.error = ErrorClass::NoHealthyProvider;
    }
  }
  const auto over = [](CheckState c) { return c != CheckState::Waiting && c != CheckState::Running; };
  if (!std::all_of(report_.lists.begin(), report_.lists.end(), [&](const ListCheck& c) { return over(c.state); })) return;
  // The jobs, one at a time.
  for (std::size_t i = 0; i < report_.jobs.size(); ++i) {
    if (report_.jobs[i].state == CheckState::Running) return;
    if (report_.jobs[i].state != CheckState::Waiting) continue;
    send(service, i);
    if (report_.jobs[i].state == CheckState::Running) return;
  }
}

// One job's request, unless it has no model, or no provider of its models answered its list.
void SelfTest::send(Service& service, std::size_t job) {
  JobCheck& c = report_.jobs[job];
  const SlotConfig& slot = service.client().config()->slot(c.slot);
  const bool reachable = std::any_of(slot.models.begin(), slot.models.end(), [&](const ModelRef& m) {
    return std::none_of(report_.lists.begin(), report_.lists.end(),
                        [&](const ListCheck& l) { return l.provider == m.provider && failed_to_answer(l); });
  });
  if (!reachable) {
    c.state = CheckState::Skipped;
    return;
  }
  const RequestId id = first_id_ + job;
  LlmRequest request = c.slot == kDialogue    ? LlmRequest::chat(id, talk_request())
                       : c.slot == kDecisions ? LlmRequest::decision(id, pick_request(), std::nullopt)
                       : c.slot == kBarkLive  ? LlmRequest::chat(id, call_out_request())
                                              : LlmRequest::chat(id, json_request(c.slot));
  if (service.submit(std::move(request)) == SubmitResult::Accepted) {
    c.state = CheckState::Running;
  } else {
    c.state = CheckState::Failed;
    c.error = ErrorClass::Busy;
  }
}

std::string_view SelfTest::job_of(RequestId id) const noexcept {
  if (id < first_id_ || id - first_id_ >= report_.jobs.size()) return {};
  return report_.jobs[id - first_id_].slot;
}

bool SelfTest::take(const LlmEvent& event) {
  if (event.kind == EventKind::ModelsEnded) {
    for (std::size_t i = 0; i < report_.lists.size(); ++i) {
      if (!list_ids_[i] || *list_ids_[i] != event.id) continue;
      ListCheck& c = report_.lists[i];
      if (c.state != CheckState::Running) return true;
      const ModelsOutcome& m = event.models;
      c.error = m.error;
      c.status = m.status;
      c.listed = static_cast<int>(m.models.size());
      c.models = m.models;
      c.loaded = m.loaded;
      c.time = m.time;
      if (m.error != ErrorClass::None) {
        c.state = CheckState::Failed;
        return true;
      }
      for (const Want& w : wants_[i]) {
        const bool listed = std::find(m.models.begin(), m.models.end(), w.model) != m.models.end();
        if (!listed && std::find(c.missing.begin(), c.missing.end(), w.slot) == c.missing.end()) {
          c.missing.push_back(w.slot);
        }
      }
      c.state = c.missing.empty() ? CheckState::Passed : CheckState::Failed;
      return true;
    }
    return false;
  }
  if (job_of(event.id).empty()) return false;
  // The run's own Started, Delta and Reset events are taken too: its text is never kept.
  const std::size_t job = static_cast<std::size_t>(event.id - first_id_);
  JobCheck& c = report_.jobs[job];
  if (event.kind == EventKind::Ended && c.state == CheckState::Running) {
    finish(c, event);
    share(job);
  }
  return true;
}

void SelfTest::finish(JobCheck& c, const LlmEvent& event) {
  const auto by = [&](const std::string& provider, const std::string& model) {
    if (model.empty()) return;
    c.stood_in = model != c.model || provider != c.provider;
    c.provider = provider;
    c.model = model;
  };
  if (event.pick) {
    const DecisionPick& p = *event.pick;
    c.error = p.error;
    c.total = p.latency;
    c.first_token = p.latency;  // a pick is one word: its first token is its answer
    if (p.by == DecidedBy::Model) by(p.provider, p.model);
    c.state = p.by == DecidedBy::Model ? CheckState::Passed : CheckState::Failed;
    return;
  }
  if (!event.chat) {
    c.state = CheckState::Failed;
    c.error = ErrorClass::Server;
    return;
  }
  const ChatResult& r = *event.chat;
  c.error = r.error;
  c.total = r.total;
  c.first_token = r.first_token;
  for (auto it = r.attempts.rbegin(); it != r.attempts.rend() && c.status == 0; ++it) c.status = it->http_status;
  if (!r.ok()) {
    c.state = CheckState::Failed;
    return;
  }
  by(r.provider, r.model);
  if (r.first_token.count() < 0 || r.text.empty()) {
    c.state = CheckState::Failed;
    c.error = ErrorClass::Empty;
    return;
  }
  if (c.slot != kDialogue) {
    // An answer that is not the object asked for fails with no error class: the provider answered, wrongly.
    c.state = c.slot == kBarkLive || json_answer_ok(r.text) ? CheckState::Passed : CheckState::Failed;
    return;
  }
  c.state = CheckState::Passed;
  c.tokens = r.usage.completion_tokens > 0 ? r.usage.completion_tokens
                                           : std::max(1, static_cast<int>((r.text.size() + 3) / 4));
  // The rate over the time the reply streamed, at least 50 ms, so that a reply sent in one piece does not read as
  // infinitely fast.
  const double streamed_s = static_cast<double>(std::max<std::int64_t>((r.total - r.first_token).count(), 50)) / 1000.0;
  c.tokens_per_second = static_cast<double>(c.tokens) / streamed_s;
  const double page_ms = static_cast<double>(r.first_token.count()) +
                         1000.0 * static_cast<double>(kPageTokens) / c.tokens_per_second;
  c.first_page = Millis(static_cast<std::int64_t>(std::llround(page_ms)));
  c.verdict = verdict_of(c.first_page);
}

// A background job's result stands for the others that still wait on the same models: the same words would go to them.
void SelfTest::share(std::size_t job) {
  const auto background = [](std::string_view s) { return s == kBarkPool || s == kMemory || s == kDraft; };
  const JobCheck& c = report_.jobs[job];
  if (!background(c.slot)) return;
  const auto same = [](const ModelRef& a, const ModelRef& b) { return a.provider == b.provider && a.model == b.model; };
  for (std::size_t i = 0; i < report_.jobs.size(); ++i) {
    JobCheck& o = report_.jobs[i];
    if (o.state != CheckState::Waiting || !background(o.slot) ||
        !std::equal(models_[i].begin(), models_[i].end(), models_[job].begin(), models_[job].end(), same)) {
      continue;
    }
    const std::string_view slot = o.slot;
    o = c;
    o.slot = slot;
  }
}

void SelfTest::skip_rest() {
  for (ListCheck& c : report_.lists) {
    if (c.state == CheckState::Waiting || c.state == CheckState::Running) c.state = CheckState::Skipped;
  }
  for (JobCheck& c : report_.jobs) {
    if (c.state == CheckState::Waiting || c.state == CheckState::Running) c.state = CheckState::Skipped;
  }
  next_list_ = report_.lists.size();
}

void SelfTest::cancel(Service& service) {
  for (std::size_t i = 0; i < report_.jobs.size(); ++i) {
    if (report_.jobs[i].state == CheckState::Running) service.cancel(first_id_ + i);
  }
  skip_rest();
}

}  // namespace en::llm
