// AI › Payloads' keeping (payloads.hpp): the bodies and events of the model client's requests, joined to the calls
// record's rows. Every text is scrubbed of the configured keys' values before it is kept, then cut within its bound.
#include "en/shell/payloads.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::shell {

namespace pr = en::proto;
using ordered = nlohmann::ordered_json;

namespace {

// The longest prefix of `text` of at most `max` bytes that ends at a character's start.
std::size_t prefix_of(std::string_view text, std::size_t max) noexcept {
  if (text.size() <= max) return text.size();
  std::size_t cut = max;
  while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
  return cut;
}

// `text` kept within `room` bytes (which it uses up), the bytes left out added to `cut`.
std::string bounded(std::string_view text, std::size_t& room, std::size_t& cut) {
  const std::size_t n = prefix_of(text, room);
  room -= n;
  cut += text.size() - n;
  return std::string(text.substr(0, n));
}

// A message's text as it was sent: its content when a string, its parts' texts joined exactly (as en-llm joins them)
// when a list; anything else as compact JSON, so that nothing sent goes unshown.
std::string message_text(const ordered& content) {
  if (content.is_string()) return content.get<std::string>();
  if (!content.is_array()) return content.is_null() ? std::string() : content.dump();
  std::string out;
  for (const ordered& part : content) {
    if (part.is_object()) {
      if (auto t = part.find("text"); t != part.end() && t->is_string()) {
        out += t->get_ref<const std::string&>();
        continue;
      }
    }
    out += part.dump();
  }
  return out;
}

}  // namespace

std::string Payloads::scrubbed(std::string_view text) const { return scrub_ ? scrub_(text) : std::string(text); }

void Payloads::clear(const core::CallRecord& calls) {
  for (const pr::CallRow& row : calls.view().rows) forgotten_ = std::max(forgotten_, row.id);
  for (const pr::PayloadCall& c : view_.calls) forgotten_ = std::max(forgotten_, c.row);
  view_.calls.clear();
  pending_.clear();
  streams_.clear();
  dirty_.clear();
  record_.reset();
  view_.revision = ++revision_;
}

pr::PayloadRequest* Payloads::find(pr::RequestId id) {
  for (pr::PayloadCall& c : view_.calls) {
    for (pr::PayloadRequest& r : c.requests) {
      if (r.id == id) return &r;
    }
  }
  const auto it = pending_.find(id);
  return it == pending_.end() ? nullptr : &it->second;
}

pr::PayloadRequest* Payloads::take(pr::RequestId id) {
  if (pr::PayloadRequest* r = find(id); r != nullptr) return r;
  if (id == 0) return nullptr;
  while (pending_.size() >= pr::kPayloadPendingMax) {
    streams_.erase(pending_.begin()->first);
    pending_.erase(pending_.begin());  // the oldest request goes first
  }
  pr::PayloadRequest& r = pending_[id];
  r.id = id;
  return &r;
}

void Payloads::body(pr::RequestId id, std::size_t attempt, const pr::AttemptInfo& info, std::string_view body) {
  pr::PayloadRequest* r = take(id);
  if (r == nullptr) return;
  sent(*r, attempt, info, body);
  dirty_.insert(id);
}

void Payloads::sent(pr::PayloadRequest& r, std::size_t attempt, const pr::AttemptInfo& info, std::string_view body) {
  if (attempt >= pr::kPayloadAttemptsMax) {
    ++r.attempts_cut;
    return;
  }
  while (r.attempts.size() <= attempt) r.attempts.emplace_back();  // one whose body never came stays blank
  pr::PayloadAttempt& a = r.attempts[attempt];
  a = pr::PayloadAttempt{};
  a.provider = info.provider;
  a.model = pr::shown_model(info.model) ? info.model : std::string(pr::kPathMask);
  a.backup = info.backup;
  a.stripped = info.stripped;
  a.minimal_effort = info.minimal_effort;
  std::size_t room = pr::kPayloadParamsMax;
  const ordered parsed = ordered::parse(body.begin(), body.end(), nullptr, false);
  if (!parsed.is_object()) {  // never so for en-llm's own bodies: the whole of it, as one field
    a.params.push_back({"body", bounded(scrubbed(body), room, a.params_cut)});
    r.sent = true;
    return;
  }
  for (auto it = parsed.begin(); it != parsed.end(); ++it) {
    if (it.key() == "messages") continue;
    std::string value = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
    if (it.key() == "model" && !pr::shown_model(value)) value = std::string(pr::kPathMask);  // PV5
    a.params.push_back({it.key(), bounded(scrubbed(value), room, a.params_cut)});
  }
  if (r.sent) return;  // the messages are the first attempt's: every attempt carries the same words
  r.sent = true;
  room = pr::kPayloadMessagesMax;
  if (auto m = parsed.find("messages"); m != parsed.end() && m->is_array()) {
    for (const ordered& message : *m) {
      std::string role;
      std::string text;
      if (message.is_object()) {
        if (auto it = message.find("role"); it != message.end() && it->is_string()) role = it->get<std::string>();
        if (auto it = message.find("content"); it != message.end()) text = message_text(*it);
      } else {
        text = message.dump();
      }
      text = scrubbed(text);
      if (room == 0) {
        r.messages_cut += text.size();
        continue;
      }
      r.messages.push_back({std::move(role), bounded(text, room, r.messages_cut)});
    }
  }
}

void Payloads::set_response(pr::PayloadRequest& r, std::string_view content, std::string_view reasoning) const {
  std::size_t room = pr::kPayloadResponseMax;
  r.response_cut = 0;
  r.content = bounded(scrubbed(content), room, r.response_cut);
  r.reasoning = bounded(scrubbed(reasoning), room, r.response_cut);
}

void Payloads::ended(pr::PayloadRequest& r, const pr::LlmEvent& e) {
  r.ended = true;
  streams_.erase(r.id);
  if (e.pick) {  // a decision call: its pick carries no text
    r.error = e.pick->error;
    r.total_ms = e.pick->latency.count();
    return;
  }
  if (!e.chat) return;
  const pr::ChatResult& c = *e.chat;
  set_response(r, c.raw_text, c.reasoning);
  r.finish = c.finish_reason;
  r.served_model = pr::shown_model(c.served_model) ? c.served_model : std::string();
  r.error = c.error;
  r.http_status = 0;
  for (std::size_t i = 0; i < c.attempts.size(); ++i) {
    const pr::AttemptInfo& info = c.attempts[i];
    if (info.http_status != 0) r.http_status = info.http_status;
    if (i >= pr::kPayloadAttemptsMax) continue;
    if (i >= r.attempts.size()) r.attempts.resize(i + 1);
    pr::PayloadAttempt& a = r.attempts[i];
    if (a.provider.empty()) {  // its body never came: its provider and model at least
      a.provider = info.provider;
      a.model = pr::shown_model(info.model) ? info.model : std::string(pr::kPathMask);
    }
    a.error = info.error;
    a.http_status = info.http_status;
  }
  r.tokens_in = c.usage.prompt_tokens;
  r.tokens_out = c.usage.completion_tokens;
  r.tokens_cached = c.usage.cached_tokens;
  r.first_token_ms = c.first_token.count();
  r.total_ms = c.total.count();
}

void Payloads::event(const pr::LlmEvent& e) {
  if (e.kind != pr::EventKind::Delta && e.kind != pr::EventKind::Reset && e.kind != pr::EventKind::Ended) return;
  pr::PayloadRequest* r = take(e.id);
  if (r == nullptr || r->ended) return;
  switch (e.kind) {
    case pr::EventKind::Delta: {
      std::string& s = streams_[e.id];
      const std::size_t room = pr::kPayloadResponseMax - std::min(s.size(), pr::kPayloadResponseMax);
      s.append(e.text, 0, prefix_of(e.text, room));
      break;
    }
    case pr::EventKind::Reset:  // what streamed was reasoning after all: the end's content holds it, in its place
      streams_[e.id].clear();
      break;
    default:
      ended(*r, e);
      break;
  }
  dirty_.insert(e.id);
}

void Payloads::sync(const core::CallRecord& calls) {
  if (dirty_.empty() && record_ == calls.view().revision) return;  // nothing came, and the record stands
  record_ = calls.view().revision;
  // What streamed, into the view, scrubbed once a sync.
  for (const pr::RequestId id : dirty_) {
    const auto s = streams_.find(id);
    pr::PayloadRequest* r = find(id);
    if (s != streams_.end() && r != nullptr && !r->ended) set_response(*r, s->second, {});
  }
  std::vector<pr::PayloadCall> next;
  next.reserve(calls.view().rows.size());
  bool changed = false;
  for (const pr::CallRow& row : calls.view().rows) {
    if (row.id <= forgotten_) continue;
    const std::vector<pr::RequestId> ids = calls.requests(row.id);
    if (ids.empty()) continue;  // a model list: no payload
    const auto old = std::find_if(view_.calls.begin(), view_.calls.end(),
                                  [&](const pr::PayloadCall& c) { return c.row == row.id; });
    pr::PayloadCall c;
    bool dirty = old == view_.calls.end();
    if (!dirty) c = std::move(*old);
    if (c.row != row.id || c.at_ms != row.at_ms || c.slot != row.slot || c.purpose != row.purpose ||
        c.speaker != row.speaker || c.provider != row.provider || c.model != row.model || c.outcome != row.outcome) {
      c.row = row.id;
      c.at_ms = row.at_ms;
      c.slot = row.slot;
      c.purpose = row.purpose;
      c.speaker = row.speaker;
      c.provider = row.provider;
      c.model = row.model;
      c.outcome = row.outcome;
      dirty = true;
    }
    // Its requests in the row's order: those it holds, those kept pending, and a blank one for any not seen yet.
    std::vector<pr::PayloadRequest> requests;
    const std::size_t kept = std::min(ids.size(), pr::kPayloadRequestsMax);
    for (std::size_t i = 0; i < kept; ++i) {
      const pr::RequestId id = ids[i];
      dirty = dirty || dirty_.count(id) > 0;
      if (auto it = std::find_if(c.requests.begin(), c.requests.end(),
                                 [&](const pr::PayloadRequest& r) { return r.id == id; });
          it != c.requests.end()) {
        requests.push_back(std::move(*it));
      } else if (auto p = pending_.find(id); p != pending_.end()) {
        requests.push_back(std::move(p->second));
        pending_.erase(p);
        dirty = true;
      } else {
        pr::PayloadRequest blank;
        blank.id = id;
        requests.push_back(std::move(blank));
        dirty = true;
      }
    }
    dirty = dirty || c.requests.size() != requests.size() || c.requests_cut != ids.size() - kept;
    c.requests = std::move(requests);
    c.requests_cut = ids.size() - kept;
    if (dirty) {
      c.revision = ++revision_;
      changed = true;
    }
    next.push_back(std::move(c));
  }
  changed = changed || next.size() != view_.calls.size();
  view_.calls = std::move(next);  // the calls of rows gone, with their payloads, go here
  // Pending requests that ended and joined no row are no call's the record keeps (a forgotten row's, or past a call's
  // kPayloadRequestsMax): gone.
  for (auto it = pending_.begin(); it != pending_.end();) {
    if (it->second.ended) {
      streams_.erase(it->first);
      it = pending_.erase(it);
    } else {
      ++it;
    }
  }
  dirty_.clear();
  if (changed) view_.revision = ++revision_;
}

}  // namespace en::shell
