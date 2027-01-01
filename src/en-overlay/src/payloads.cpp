// AI › Payloads' topics (payloads.hpp). Every word a player reads here is a draft for the owner's review: the labels,
// the parts' names and the sentences that stand in for what is not there.
#include "en/overlay/payloads.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <utility>
#include <vector>

#include "call_tones.hpp"
#include "en/overlay/space.hpp"
#include "en/overlay/surfaces.hpp"
#include "en/proto/calls.hpp"

namespace en::overlay {

namespace {

using nlohmann::json;
namespace pr = en::proto;

// ---- Masks (PV5) ----

enum class Shape { None, Path, Address };

// A word's shape, its sentence's marks around it set aside: a path (a backslash, a leading '/' or "~/", a drive, the
// marks of a user's folder), or an address (a URL's scheme, an IPv4 address with a port or not, localhost).
Shape shape_of(std::string_view w) noexcept {
  while (!w.empty() && std::string_view(".,;:!?)]}\"'`").find(w.back()) != std::string_view::npos) w.remove_suffix(1);
  while (!w.empty() && std::string_view("([{\"'`").find(w.front()) != std::string_view::npos) w.remove_prefix(1);
  if (w.size() < 2) return Shape::None;
  if (w.find("://") != std::string_view::npos || w.rfind("localhost", 0) == 0) return Shape::Address;
  if (w.find('\\') != std::string_view::npos || w.front() == '/' || w.rfind("~/", 0) == 0 ||
      w.find("/Users/") != std::string_view::npos || w.find("/home/") != std::string_view::npos ||
      w.find("AppData") != std::string_view::npos) {
    return Shape::Path;
  }
  if (w.size() >= 3 && std::isalpha(static_cast<unsigned char>(w[0])) != 0 && w[1] == ':' && w[2] == '/') {
    return Shape::Path;  // a drive, with a forward slash
  }
  int groups = 0;
  std::size_t i = 0;
  while (i < w.size() && groups < 4) {
    std::size_t j = i;
    while (j < w.size() && std::isdigit(static_cast<unsigned char>(w[j])) != 0) ++j;
    if (j == i || j - i > 3) return Shape::None;
    ++groups;
    if (groups < 4) {
      if (j >= w.size() || w[j] != '.') return Shape::None;
      i = j + 1;
    } else {
      i = j;
    }
  }
  return groups == 4 && (i == w.size() || w[i] == ':') ? Shape::Address : Shape::None;
}

std::string_view mask_of(Shape s) noexcept { return s == Shape::Path ? pr::kPathMask : pr::kAddressMask; }

// A SteamID64's shape, 17 digits from 7656119, kSteamIdMask; everything else as it was.
std::string steam_masked(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  std::size_t i = 0;
  while (i < text.size()) {
    if (std::isdigit(static_cast<unsigned char>(text[i])) == 0) {
      out.push_back(text[i++]);
      continue;
    }
    std::size_t j = i;
    while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j])) != 0) ++j;
    const std::string_view run = text.substr(i, j - i);
    out += run.size() == 17 && run.substr(0, 7) == "7656119" ? pr::kSteamIdMask : run;
    i = j;
  }
  return out;
}

// ---- Words ----

std::string grouped(std::uint64_t n) {
  std::string digits = std::to_string(n);
  for (std::size_t at = digits.size(); at > 3; at -= 3) digits.insert(at - 3, ",");
  return digits;
}

std::string seconds(std::int64_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f s", static_cast<double>(ms) / 1000.0);
  return text;
}

std::string bytes_words(std::uint64_t n) { return grouped(n) + (n == 1 ? " byte" : " bytes"); }

std::string role_words(std::string_view role) {
  if (role == "system") return "System";
  if (role == "user") return "User";
  if (role == "assistant") return "Assistant";
  if (role.empty()) return "Message";
  return std::string(role);
}

// How an attempt went out, in words, where it differs from a plain request; empty otherwise.
std::string sent_as(const pr::PayloadAttempt& a) {
  std::string out;
  const auto add = [&out](std::string_view w) { out += (out.empty() ? "" : "; ") + std::string(w); };
  if (a.backup) add("sent as a backup, beside a late answer");
  if (a.stripped) add("sent without the optional fields");
  if (a.minimal_effort) add("sent at the lowest reasoning effort");
  return out;
}

std::string tokens_words(const pr::PayloadRequest& r) {
  std::string out;
  const auto add = [&out](std::int32_t n, std::string_view what) {
    if (n < 0) return;
    out += (out.empty() ? "" : ", ") + grouped(static_cast<std::uint64_t>(n)) + " " + std::string(what);
  };
  add(r.tokens_in, "in");
  add(r.tokens_out, "out");
  add(r.tokens_cached, "cached");
  return out;
}

std::string ended_words(pr::ErrorClass e, int status) {
  if (e == pr::ErrorClass::None) return "Answered.";
  std::string out = pr::error_words(e, status);
  if (status != 0) out += " HTTP " + std::to_string(status) + ".";
  return out;
}

// ---- The document's blocks, each within GraceUI's caps (payloads.hpp) ----

// The longest prefix of `text` of at most `max` bytes that ends at a character's start.
std::size_t prefix_of(std::string_view text, std::size_t max) noexcept {
  if (text.size() <= max) return text.size();
  std::size_t cut = max;
  while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
  return cut;
}

// `text` as GraceUI receives it: valid UTF-8, any invalid byte U+FFFD as the published JSON writes it, so that a code
// block's bytes are measured as GraceUI measures them.
std::string valid(std::string_view text) {
  const std::string once = json(std::string(text)).dump(-1, ' ', false, json::error_handler_t::replace);
  return json::parse(once).get<std::string>();
}

// `text` within `most` characters, an ellipsis ending one that was longer.
std::string within(std::string text, std::size_t most) {
  if (surfaces::chars(text) <= most) return text;
  std::size_t n = 0;
  std::size_t at = 0;
  while (at < text.size() && n + 1 < most) {
    ++at;
    while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
    ++n;
  }
  text.resize(at);
  return text + "…";
}

json heading(std::string text, int level) {
  return json{{"heading", within(std::move(text), kDocHeadingMax)}, {"level", level}};
}
json paragraph(std::string text) { return json{{"paragraph", within(std::move(text), kDocTextMax)}}; }
json note(std::string text) { return json{{"note", within(std::move(text), kDocTextMax)}}; }

// `text` (never empty) as code blocks of at most kPayloadCodeMax bytes each, line breaks kept: a block ends at the last
// line break in its second half where there is one (the break itself is the gap between the two blocks), else at a
// character's start.
void code(json& blocks, std::string_view text) {
  while (!text.empty()) {
    std::size_t n = prefix_of(text, kPayloadCodeMax);
    std::size_t next = n;
    if (n < text.size()) {
      const std::size_t nl = text.substr(0, n).rfind('\n');
      if (nl != std::string_view::npos && nl >= n / 2) {
        n = nl;
        next = nl + 1;
      }
    }
    if (n == 0) {  // never so: a character longer than a block
      n = next = std::min(text.size(), std::max<std::size_t>(1, prefix_of(text, kPayloadCodeMax)));
    }
    blocks.push_back(json{{"code", std::string(text.substr(0, n))}});
    text.remove_prefix(next);
  }
}

// ---- A call's texts, as the page shows them, and the cuts that keep its document within kPayloadDocMax ----

struct Shown {
  std::string text;      // masked and valid
  std::size_t keep = 0;  // its bytes the page shows
  int kind = 0;          // 0 what was sent (a message, an attempt's settings), 1 a reasoning, 2 an answer: the order
                         // they are cut in
};

struct CallTexts {
  std::vector<std::vector<Shown>> settings;  // a request's, an attempt's: "name: value" a line
  std::vector<std::vector<Shown>> messages;  // a request's
  std::vector<Shown> reasoning;              // a request's
  std::vector<Shown> answer;                 // a request's
};

Shown shown(std::string text, int kind) {
  Shown s;
  s.text = valid(text);
  s.keep = s.text.size();
  s.kind = kind;
  return s;
}

CallTexts texts_of(const pr::PayloadCall& c) {
  CallTexts t;
  for (const pr::PayloadRequest& r : c.requests) {
    std::vector<Shown> settings;
    for (const pr::PayloadAttempt& a : r.attempts) {
      std::string lines;  // the body's fields masked of a SteamID's shape alone: JSON's escapes look like paths
      for (const pr::PayloadParam& p : a.params) {
        lines += (lines.empty() ? "" : "\n") + p.name + ": " + steam_masked(p.value);
      }
      settings.push_back(shown(std::move(lines), 0));
    }
    t.settings.push_back(std::move(settings));
    std::vector<Shown> messages;
    for (const pr::PayloadMessage& m : r.messages) messages.push_back(shown(payload_scrubbed(m.text), 0));
    t.messages.push_back(std::move(messages));
    t.reasoning.push_back(shown(payload_scrubbed(r.reasoning), 1));
    t.answer.push_back(shown(payload_scrubbed(r.content), 2));
  }
  return t;
}

// A text's blocks: its kept bytes in code blocks, and a line saying how many the page left out of `what` ("this
// message"); `empty` for none, or nothing if it is empty too.
void text_blocks(json& blocks, const Shown& s, std::string_view empty, std::string_view what) {
  const std::string_view kept = std::string_view(s.text).substr(0, s.keep);
  if (!kept.empty()) {
    code(blocks, kept);
  } else if (s.text.empty() && !empty.empty()) {
    blocks.push_back(paragraph(std::string(empty)));
  }
  if (s.keep < s.text.size()) {
    blocks.push_back(note(bytes_words(s.text.size() - s.keep) + " of " + std::string(what) +
                          " left out, to fit the page."));
  }
}

// An attempt's settings: its provider and how it went out, then each field of its body as the body carried it, one a
// line ("name: value").
void attempt_blocks(json& blocks, const pr::PayloadAttempt& a, const Shown& settings, std::size_t index) {
  // The first attempt's stand at once under Sent: a heading of their own would say nothing more.
  if (index > 0) blocks.push_back(heading("Settings of attempt " + std::to_string(index + 1), 3));
  if (a.provider.empty() && a.params.empty()) {
    blocks.push_back(paragraph("Not kept: EldenNet had more bodies to keep at once than it holds."));
    return;
  }
  std::string provider = "Provider: " + (a.provider.empty() ? std::string("not known") : a.provider);
  if (const std::string how = sent_as(a); !how.empty()) provider += "; " + how;
  blocks.push_back(paragraph(provider + "."));
  text_blocks(blocks, settings, "", "these settings");
  if (a.params_cut > 0) blocks.push_back(note(bytes_words(a.params_cut) + " of these settings left out, past 8 KB."));
}

// What one request sent: its settings, then its messages, as many as `room` blocks hold (the rest counted).
void sent_blocks(json& blocks, const pr::PayloadRequest& r, const std::vector<Shown>& settings,
                 const std::vector<Shown>& messages, std::size_t index, bool several, std::size_t room) {
  blocks.push_back(heading(several ? "Sent · " + pr::request_words(index) : std::string("Sent"), 2));
  if (!r.sent) {
    blocks.push_back(
        paragraph(r.ended ? "Nothing went out: it ended before it was sent." : "Nothing has gone out yet."));
    return;
  }
  for (std::size_t i = 0; i < r.attempts.size(); ++i) attempt_blocks(blocks, r.attempts[i], settings[i], i);
  if (r.attempts_cut > 0) blocks.push_back(note("Later attempts not kept: " + std::to_string(r.attempts_cut) + "."));
  for (std::size_t i = 0; i < messages.size(); ++i) {
    const Shown& m = messages[i];
    // Its heading, its code blocks (a block ends at a line break in its second half, so twice as many at most) and a
    // line for a cut; then room for the line that would say the rest were left out.
    const std::size_t needs = 2 + 2 * ((m.keep + kPayloadCodeMax - 1) / kPayloadCodeMax) + 1;
    if (blocks.size() + needs + 1 > room) {
      const std::size_t rest = messages.size() - i;
      blocks.push_back(note(std::to_string(rest) + (rest == 1 ? " more message" : " more messages") +
                            " left out, to fit the page."));
      break;
    }
    blocks.push_back(heading(std::to_string(i + 1) + ". " + role_words(r.messages[i].role), 3));
    text_blocks(blocks, m, "No text.", "this message");
  }
  if (r.messages_cut > 0) {
    blocks.push_back(note(bytes_words(r.messages_cut) + " of the messages left out, past 64 KB."));
  }
}

// What came back for one request: the answer, the reasoning, then how it ended.
void received_blocks(json& blocks, const pr::PayloadRequest& r, const Shown& answer, const Shown& reasoning,
                     std::size_t index, bool several) {
  blocks.push_back(heading(several ? "Received · " + pr::request_words(index) : std::string("Received"), 2));
  blocks.push_back(heading("Answer", 3));
  const std::string_view none = !r.sent && !r.ended ? "Nothing yet: the request has not gone out."
                                : !r.sent           ? "Nothing: the request never went out."
                                : !r.ended          ? "No words yet."
                                                    : "Nothing.";
  text_blocks(blocks, answer, none, "this answer");
  if (!reasoning.text.empty()) {
    blocks.push_back(heading("Reasoning", 3));
    text_blocks(blocks, reasoning, "", "this reasoning");
  }
  if (r.response_cut > 0) {
    blocks.push_back(note(bytes_words(r.response_cut) + " of the answer and its reasoning left out, past 64 KB."));
  }
  json facts = json::array();
  const auto fact = [&facts](std::string text) {
    if (facts.size() < kDocItemsMax) facts.push_back(within(std::move(text), kDocTextMax));
  };
  if (!r.finish.empty()) fact("Finish reason: " + r.finish);
  if (!r.served_model.empty()) fact("Answered by: " + r.served_model);
  if (const std::string t = tokens_words(r); !t.empty()) fact("Tokens: " + t);
  std::string time;
  if (r.first_token_ms >= 0) time = "the answer began after " + seconds(r.first_token_ms);
  if (r.ended && r.total_ms >= 0) time += (time.empty() ? "" : "; ") + seconds(r.total_ms) + " in all";
  if (!time.empty()) fact("Time: " + time);
  if (r.sent || r.ended) {
    fact("Ended: " + (r.ended ? ended_words(r.error, r.http_status) : std::string("Not yet: waiting.")));
  }
  if (r.attempts.size() > 1) {
    for (std::size_t i = 0; i < r.attempts.size(); ++i) {
      const pr::PayloadAttempt& a = r.attempts[i];
      std::string how = a.provider.empty() ? std::string("not known") : a.provider;
      if (!a.model.empty()) how += " · " + a.model;
      if (r.ended) how += ": " + ended_words(a.error, a.http_status);
      fact("Attempt " + std::to_string(i + 1) + ": " + how);
    }
  }
  if (!facts.empty()) blocks.push_back(json{{"list", std::move(facts)}});
}

// The words of a text, whatever stands between them.
std::string words_of(std::string_view text) {
  std::string out;
  bool gap = false;
  for (const char c : text) {
    if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
      gap = !out.empty();
      continue;
    }
    if (gap) out.push_back(' ');
    gap = false;
    out.push_back(c);
  }
  return out;
}

// The light check's catches in one call (O224), by what came of each, with the keys' short ids, never a word; empty
// with none.
std::string light_words(const pr::CallRow& r) {
  std::string out;
  for (std::size_t i = 0; i < pr::kLightEnds; ++i) {
    if (r.light[i] == 0) continue;
    out += (out.empty() ? "" : ", ") + std::to_string(r.light[i]) + " " + pr::words(static_cast<pr::LightEnd>(i));
  }
  if (!out.empty() && !r.light_ids.empty()) {
    out += " (keys";
    for (const std::string& id : r.light_ids) out += " " + id;
    out += ")";
  }
  return out;
}

// The names EldenNet read for what the player typed in the line the call answers (Lore's B87), and the words typed with
// a slip (B200); nothing with none.
void read_blocks(json& blocks, const pr::CallRow& r) {
  const auto part = [&](const char* title, const std::vector<pr::NameRead>& read) {
    if (read.empty()) return;
    json items = json::array();
    for (const pr::NameRead& n : read) {
      items.push_back(within("\"" + payload_scrubbed(n.typed) + "\" was read as \"" + n.name + "\"", kDocTextMax));
    }
    blocks.push_back(heading(title, 3));
    blocks.push_back(json{{"list", std::move(items)}});
  };
  part("Names in your line", r.names_read);
  part("Words in your line", r.words_read);
}

// What EldenNet made of the answer, by the calls' record (O239): the words that reached the screen, unless they are the
// answer's own, and what the light check caught.
void made_blocks(json& blocks, const pr::PayloadCall& c, const pr::CallRow& r) {
  const std::string seen = words_of(r.text);
  const bool cut = r.text.size() + 4 >= pr::kCallTextMaxBytes;  // the record keeps no more of it than that
  const bool same = seen.empty() || std::ranges::any_of(c.requests, [&](const pr::PayloadRequest& q) {
                      const std::string answer = words_of(q.content);
                      return cut ? answer.starts_with(seen) : answer == seen;
                    });
  const std::string light = light_words(r);
  if (same && light.empty()) return;
  blocks.push_back(heading("What EldenNet made of it", 2));
  if (!same) {
    blocks.push_back(heading("Shown on the screen", 3));
    code(blocks, payload_scrubbed(r.text));
  }
  if (!light.empty()) blocks.push_back(json{{"list", json::array({"Light check: " + light})}});
}

// A call of the record's that kept no payload, a model list's always: its figures alone.
json figures_of(const pr::CallRow& r) {
  json blocks = json::array(
      {paragraph("Only this call's figures are kept, not what was sent and what came back.")});
  json facts = json::array();
  if (!r.provider.empty()) facts.push_back("Provider: " + r.provider);
  std::string time;
  if (r.first_token_ms >= 0) time = "the answer began after " + seconds(r.first_token_ms);
  if (r.total_ms >= 0) time += (time.empty() ? "" : "; ") + seconds(r.total_ms) + " in all";
  if (!time.empty()) facts.push_back("Time: " + time);
  facts.push_back("Ended: " + (r.outcome == pr::CallOutcome::Waiting ? std::string("Not yet: waiting.")
                                                                      : ended_words(r.error, r.http_status)));
  blocks.push_back(json{{"list", std::move(facts)}});
  return json{{"title", within(clock_of(r.at_ms) + " · " + std::string(pr::words(r.purpose)), kDocHeadingMax)},
              {"blocks", std::move(blocks)}};
}

// The call's document with its texts as `t` keeps them. Received is built first, so that the messages (the only
// blocks there can be many of) take only the blocks left, less kHeadRoom for each later request's settings.
json document_of(const pr::PayloadCall& c, const pr::CallRow* row, const CallTexts& t) {
  const bool several = c.requests.size() > 1;
  json received = json::array();
  for (std::size_t i = 0; i < c.requests.size(); ++i) {
    received_blocks(received, c.requests[i], t.answer[i], t.reasoning[i], i, several);
  }
  if (c.requests_cut > 0) {
    received.push_back(paragraph("Later requests not kept: " + std::to_string(c.requests_cut) + " more."));
  }
  if (row != nullptr) made_blocks(received, c, *row);
  constexpr std::size_t kHeadRoom = 24;  // a request's heading, its four attempts' settings and its notes
  json blocks = json::array();
  json read = json::array();
  if (row != nullptr) read_blocks(read, *row);
  for (std::size_t i = 0; i < c.requests.size(); ++i) {
    const std::size_t reserved = received.size() + read.size() + 1 + kHeadRoom * (c.requests.size() - i - 1);
    const std::size_t room = kPayloadBlocksMax > reserved ? kPayloadBlocksMax - reserved : 0;
    sent_blocks(blocks, c.requests[i], t.settings[i], t.messages[i], i, several, room);
  }
  for (json& b : read) blocks.push_back(std::move(b));
  blocks.push_back(json{{"column", true}});  // beside what was sent, where there is the width (GraceUI 0.2.149)
  for (json& b : received) blocks.push_back(std::move(b));
  return json{{"title", within(clock_of(c.at_ms) + " · " + std::string(pr::words(c.purpose)), kDocHeadingMax)},
              {"blocks", std::move(blocks)}};
}

std::size_t published_size(const json& doc) { return doc.dump(-1, ' ', false, json::error_handler_t::replace).size(); }

// The next text to cut: the longest of what was sent (a message, an attempt's settings) above the floor, else the
// longest reasoning, else the longest answer; past those, the same again down to nothing.
Shown* next_cut(CallTexts& t) {
  Shown* best = nullptr;
  for (const std::size_t floor : {kPayloadKeepFloor, std::size_t{0}}) {
    for (int kind = 0; kind < 3; ++kind) {
      const auto consider = [&](Shown& s) {
        if (s.kind == kind && s.keep > floor && (best == nullptr || s.keep > best->keep)) best = &s;
      };
      for (std::vector<Shown>& m : t.settings) {
        for (Shown& s : m) consider(s);
      }
      for (std::vector<Shown>& m : t.messages) {
        for (Shown& s : m) consider(s);
      }
      for (Shown& s : t.reasoning) consider(s);
      for (Shown& s : t.answer) consider(s);
      if (best != nullptr) return best;
    }
  }
  return nullptr;
}

}  // namespace

json payload_gone() { return json{{"blocks", json::array({paragraph("This call is no longer kept.")})}}; }

namespace {

// The call's document within kPayloadDocMax: cut, one text at a time, until it fits (payloads.hpp).
json payload_document(const pr::PayloadCall& c, const pr::CallRow* row) {
  CallTexts t = texts_of(c);
  for (int round = 0; round < 64; ++round) {
    json doc = document_of(c, row, t);
    const std::size_t size = published_size(doc);
    if (size <= kPayloadDocMax) return doc;
    Shown* s = next_cut(t);
    if (s == nullptr) break;
    const std::size_t floor = s->keep > kPayloadKeepFloor ? kPayloadKeepFloor : 0;
    const std::size_t excess = size - kPayloadDocMax + 256;  // and room for the line that says so
    std::size_t keep = s->keep - std::min(excess, s->keep - floor);
    keep = prefix_of(s->text, keep);
    if (keep >= s->keep) keep = prefix_of(s->text, s->keep - 1);  // a step at least: one character
    s->keep = keep;
  }
  // Never reached by a call within en-proto's bounds: a line saying so, rather than nothing at all.
  return json{{"title", within(clock_of(c.at_ms) + " · " + std::string(pr::words(c.purpose)), kDocHeadingMax)},
              {"blocks", json::array({paragraph("This call is too large to show here.")})}};
}

}  // namespace

std::string payload_scrubbed(std::string_view text) {
  const std::string once = steam_masked(text);
  std::string out;
  out.reserve(once.size());
  std::size_t i = 0;
  const auto space = [](char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; };
  while (i < once.size()) {
    if (space(once[i])) {
      out.push_back(once[i++]);
      continue;
    }
    std::size_t j = i;
    while (j < once.size() && !space(once[j])) ++j;
    const std::string_view word = std::string_view(once).substr(i, j - i);
    i = j;
    if (const std::size_t eq = word.find('='); eq != std::string_view::npos && eq > 0) {
      const Shape value = shape_of(word.substr(eq + 1));
      if (value != Shape::None && shape_of(word.substr(0, eq)) == Shape::None) {
        out.append(word.substr(0, eq + 1)).append(mask_of(value));  // a key=value: its value alone
        continue;
      }
    }
    const Shape s = shape_of(word);
    if (s == Shape::None) {
      out.append(word);
    } else {
      out.append(mask_of(s));
    }
  }
  return out;
}

std::uint64_t payload_row(std::string_view key) noexcept {
  if (key.empty() || key.size() > 19) return 0;
  std::uint64_t n = 0;
  for (const char c : key) {
    if (c < '0' || c > '9') return 0;
    n = n * 10 + static_cast<std::uint64_t>(c - '0');
  }
  return n;
}

namespace {

// ---- The list's row ----

// A call's line from what both of its records hold: Call is the calls' record's or the payloads'.
template <class Call>
json line_of(std::uint64_t id, const Call& c) {
  json row{{"id", std::to_string(id)},
           {"call", pr::words(c.purpose)},
           {"ended", pr::words(c.outcome)},
           {"time", clock_of(c.at_ms)},
           {"at_ms", c.at_ms}};
  if (const char* job = job_words(c.slot); *job != '\0') {
    row["job"] = job;
    tone(row, "job_tone", job_tone(c.slot));
  }
  if (!c.speaker.empty()) row["who"] = c.speaker;
  // A model list names no model: the provider asked stands there.
  if (!c.model.empty() && pr::shown_model(c.model)) {
    row["model"] = c.model;
  } else if (!c.provider.empty()) {
    row["model"] = c.provider;
  }
  tone(row, "ended_tone", outcome_tone(c.outcome));
  return row;
}

json payload_row(const pr::CallRow& c) {
  json row = line_of(c.id, c);
  // First words: how soon they were on the screen, or, for a call that shows none, how soon its answer began.
  if (const std::int64_t first = c.first_page_ms >= 0 ? c.first_page_ms : c.first_token_ms; first >= 0) {
    row["first"] = seconds(first);
    row["first_ms"] = first;
    tone(row, "first_tone", speed_tone(c));
  }
  if (c.total_ms >= 0) {
    row["total"] = seconds(c.total_ms);
    row["total_ms"] = c.total_ms;
  }
  if (c.tokens() >= 0) {
    row["tokens"] = grouped(static_cast<std::uint64_t>(c.tokens()));
    row["tokens_sum"] = c.tokens();
  }
  return row;
}

}  // namespace

json payloads_body(const proto::PayloadsView* view, const proto::CallsView* calls) {
  json rows = json::array();
  if (calls != nullptr) {
    for (const pr::CallRow& c : calls->rows) rows.push_back(payload_row(c));
  } else if (view != nullptr) {  // no record of the calls to hand: the payloads' own words
    for (const pr::PayloadCall& c : view->calls) rows.push_back(line_of(c.row, c));
  }
  const auto column = [](const char* id, const char* label, json more = json::object()) {
    json out{{"id", id}, {"label", label}};
    out.update(more);
    return out;
  };
  const json number{{"numeric", true}};
  return json{
      {"columns",
       json::array({column("call", "Call", {{"tag", "job"}, {"tag_tone", "job_tone"}, {"dot", "ended_tone"}}),
                    column("who", "Speaker"), column("model", "Model"),
                    column("first", "First words", {{"numeric", true}, {"tone", "first_tone"}}),
                    column("total", "In all", number), column("tokens", "Tokens", number),
                    column("ended", "Ended", {{"tone", "ended_tone"}}), column("time", "Time", number)})},
      {"rows", std::move(rows)}};
}

json payload_body(const proto::PayloadsView* view, const proto::CallsView* calls, std::string_view key) {
  const std::uint64_t id = payload_row(key);
  if (id == 0) return payload_gone();
  const pr::PayloadCall* c = view != nullptr ? view->find(id) : nullptr;
  const pr::CallRow* row = nullptr;
  if (calls != nullptr) {
    const auto it = std::ranges::find(calls->rows, id, &pr::CallRow::id);
    if (it != calls->rows.end()) row = &*it;
  }
  return c != nullptr ? payload_document(*c, row) : row != nullptr ? figures_of(*row) : payload_gone();
}

}  // namespace en::overlay
