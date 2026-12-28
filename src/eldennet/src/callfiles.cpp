// The entries of requests.log and replies.log (callfiles.hpp; O240).
#include "en/shell/callfiles.hpp"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/overlay/payloads.hpp"
#include "en/proto/calls.hpp"
#include "en/proto/payloads.hpp"

namespace en::shell {

namespace pr = en::proto;
using ordered = nlohmann::ordered_json;

namespace {

std::string masked(const CallScrub& scrub, std::string_view text) {
  return overlay::payload_scrubbed(scrub ? scrub(text) : std::string(text));
}

std::string model_shown(std::string_view id) { return std::string(pr::shown_model(id) ? id : pr::kPathMask); }

// Every string of `v` masked, a model's id as a whole.
void mask_all(const CallScrub& scrub, ordered& v) {
  if (v.is_string()) {
    v = masked(scrub, v.get_ref<const std::string&>());
  } else if (v.is_structured()) {
    for (auto it = v.begin(); it != v.end(); ++it) mask_all(scrub, it.value());
  }
}

// The strings of a request's messages without the game's own lines it carries (proposal 0017; `words` as the prompt's
// `quote` writes them): how often they stood there.
std::size_t leave_out(ordered& v, const std::string& words) {
  std::size_t found = 0;
  if (v.is_string()) {
    std::string& text = v.get_ref<std::string&>();
    for (std::size_t at = text.find(words); at != std::string::npos; at = text.find(words, at)) {
      text.replace(at, words.size(), kGameLinesLeftOut);
      at += kGameLinesLeftOut.size();
      ++found;
    }
  } else if (v.is_structured()) {
    for (auto it = v.begin(); it != v.end(); ++it) found += leave_out(it.value(), words);
  }
  return found;
}

// Where they don't stand as they were given, the last message, whose task they belong to, goes whole.
void leave_out_game_words(ordered& sent, std::string_view words) {
  std::string quoted(words);
  std::replace(quoted.begin(), quoted.end(), '"', '\'');
  const auto messages = sent.find("messages");
  if (messages == sent.end() || !messages->is_array() || messages->empty()) {
    sent = kGameLinesLeftOut;
    return;
  }
  if (leave_out(*messages, quoted) > 0) return;
  if (messages->back().is_object()) {
    messages->back()["content"] = kGameLinesLeftOut;
  } else {
    messages->back() = kGameLinesLeftOut;
  }
}

// The entries of a list of the game's own (O285): each stands in the prompt between quotation marks, as its `quote`
// writes them, or in what the model wrote of it, where only one long enough to be nothing else is looked for without.
constexpr std::size_t kTitleAloneBytes = 8;

void leave_out_titles(ordered& v, std::span<const std::string> titles) {
  for (const std::string& t : titles) {
    std::string quoted = t;
    std::replace(quoted.begin(), quoted.end(), '"', '\'');
    (void)leave_out(v, "\"" + quoted + "\"");
    if (quoted.size() < kTitleAloneBytes) continue;
    (void)leave_out(v, quoted);
    if (quoted != t) (void)leave_out(v, t);
  }
}

std::string entry(std::string_view when, const ordered& e) {
  return "[" + std::string(when) + "] " + e.dump(2, ' ', false, ordered::error_handler_t::replace) + "\n";
}

// What the call was, from the record's row of the request, when it has one.
void name_call(const core::CallRecord& calls, pr::RequestId id, ordered& e) {
  for (const pr::CallRow& row : calls.view().rows) {
    const std::vector<pr::RequestId> ids = calls.requests(row.id);
    if (std::find(ids.begin(), ids.end(), id) == ids.end()) continue;
    e["purpose"] = pr::to_string(row.purpose);
    if (!row.slot.empty()) e["slot"] = row.slot;
    if (!row.speaker.empty()) e["speaker"] = row.speaker;
    return;
  }
}

// The names read for what was typed in the line the request answers (Lore's B87): the player's own words, so masked as
// the request's are.
void put_names_read(const core::CallRecord& calls, const CallScrub& scrub, pr::RequestId id, ordered& e) {
  for (const pr::CallRow& row : calls.view().rows) {
    if (row.names_read.empty()) continue;
    const std::vector<pr::RequestId> ids = calls.requests(row.id);
    if (std::find(ids.begin(), ids.end(), id) == ids.end()) continue;
    ordered names = ordered::array();
    for (const pr::NameRead& n : row.names_read) {
      ordered one;
      one["typed"] = masked(scrub, n.typed);
      one["read_as"] = n.name;
      names.push_back(std::move(one));
    }
    e["names_read"] = std::move(names);
    return;
  }
}

void put_error(ordered& e, pr::ErrorClass error, int http_status) {
  if (error != pr::ErrorClass::None) e["error"] = pr::to_string(error);
  if (http_status != 0) e["http_status"] = http_status;
}

}  // namespace

std::string request_entry(const core::CallRecord& calls, const CallScrub& scrub, std::string_view version,
                          std::string_view when, std::uint64_t at_ms, pr::RequestId id, std::size_t attempt,
                          const pr::AttemptInfo& info, std::string_view body) {
  ordered e;
  e["eldennet"] = version;
  e["request"] = id;
  e["attempt"] = attempt + 1;
  e["t"] = at_ms;
  name_call(calls, id, e);
  put_names_read(calls, scrub, id, e);
  e["provider"] = info.provider;
  if (info.backup) e["backup"] = true;
  if (info.stripped) e["stripped"] = true;
  if (info.minimal_effort) e["minimal_effort"] = true;
  ordered sent = ordered::parse(body.begin(), body.end(), nullptr, false);
  const std::string_view game_words = calls.game_words(id);
  const std::span<const std::string> titles = calls.game_titles(id);
  if (!sent.is_object()) {  // never so for en-llm's own bodies: as it is, as one text
    e["body"] = game_words.empty() && titles.empty() ? masked(scrub, body) : std::string(kGameLinesLeftOut);
    return entry(when, e);
  }
  std::string model;
  if (const auto m = sent.find("model"); m != sent.end() && m->is_string()) model = model_shown(m->get<std::string>());
  if (!game_words.empty()) leave_out_game_words(sent, game_words);
  if (const auto m = sent.find("messages"); m != sent.end()) leave_out_titles(*m, titles);
  mask_all(scrub, sent);
  if (!sent.is_object()) {
    e["body"] = std::move(sent);
    return entry(when, e);
  }
  if (!model.empty()) sent["model"] = scrub ? scrub(model) : model;
  e["body"] = std::move(sent);
  return entry(when, e);
}

std::string reply_entry(const core::CallRecord& calls, const CallScrub& scrub, std::string_view version,
                        std::string_view when, std::uint64_t at_ms, const pr::LlmEvent& ev) {
  if (ev.kind != pr::EventKind::Ended || (!ev.chat && !ev.pick)) return {};
  ordered e;
  e["eldennet"] = version;
  e["request"] = ev.id;
  e["t"] = at_ms;
  name_call(calls, ev.id, e);
  if (ev.pick) {  // a decision call: which option was picked, and by whom; the model's words are not kept by the client
    const pr::DecisionPick& p = *ev.pick;
    e["provider"] = p.provider;
    e["model"] = p.model.empty() ? std::string() : model_shown(p.model);
    e["total_ms"] = p.latency.count();
    put_error(e, p.error, 0);
    if (!p.task.empty()) e["task"] = p.task;
    e["pick"] = masked(scrub, p.key);
    e["picked_by_rules"] = p.fallback || p.by == pr::DecidedBy::Rules;
    return entry(when, e);
  }
  const pr::ChatResult& c = *ev.chat;
  e["provider"] = c.provider;
  e["model"] = c.model.empty() ? std::string() : model_shown(c.model);
  if (!c.served_model.empty() && c.served_model != c.model) e["served_model"] = model_shown(c.served_model);
  put_error(e, c.error, 0);
  if (!c.finish_reason.empty()) e["finish_reason"] = c.finish_reason;
  if (c.usage.prompt_tokens >= 0) e["prompt_tokens"] = c.usage.prompt_tokens;
  if (c.usage.cached_tokens >= 0) e["cached_tokens"] = c.usage.cached_tokens;
  if (c.usage.completion_tokens >= 0) e["completion_tokens"] = c.usage.completion_tokens;
  if (c.usage.cost >= 0) e["cost"] = c.usage.cost;
  if (c.first_token.count() >= 0) e["first_token_ms"] = c.first_token.count();
  e["total_ms"] = c.total.count();
  ordered attempts = ordered::array();
  for (const pr::AttemptInfo& a : c.attempts) {
    ordered one;
    one["provider"] = a.provider;
    one["model"] = model_shown(a.model);
    put_error(one, a.error, a.http_status);
    if (a.lost_race) one["lost_race"] = true;
    attempts.push_back(std::move(one));
  }
  if (attempts.size() > 1 || c.error != pr::ErrorClass::None) e["attempts"] = std::move(attempts);
  const std::span<const std::string> titles = calls.game_titles(ev.id);
  const auto written = [&](const std::string& text) {
    ordered v = text;
    leave_out_titles(v, titles);
    return masked(scrub, v.get_ref<const std::string&>());
  };
  e["content"] = written(c.raw_text);
  if (!c.reasoning.empty()) e["reasoning"] = written(c.reasoning);
  return entry(when, e);
}

}  // namespace en::shell
