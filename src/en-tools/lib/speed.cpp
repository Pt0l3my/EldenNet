#include "speed.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "en/llm/edit.hpp"
#include "en/proto/llm.hpp"

namespace en::tools {
namespace {

using nlohmann::json;
using proto::ErrorClass;

constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();

bool word_char(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80;
}

// The value `part` hundredths of the way up, by the nearest rank; -1 where that is a call with no answer.
std::int64_t rank_of(std::vector<std::int64_t> values, std::size_t part) {
  if (values.empty()) return -1;
  std::sort(values.begin(), values.end());
  const std::size_t rank = (values.size() * part + 99) / 100;
  const std::int64_t v = values[std::max<std::size_t>(rank, 1) - 1];
  return v == kNever ? -1 : v;
}

bool within(std::int64_t ms, std::int64_t aim) { return ms >= 0 && ms <= aim; }

// "1.84 s", or "none".
std::string seconds(std::int64_t ms) {
  if (ms < 0) return "none";
  const std::int64_t hundredths = (ms + 5) / 10;
  const std::string rest = std::to_string(hundredths % 100);
  return std::to_string(hundredths / 100) + "." + (rest.size() < 2 ? "0" + rest : rest) + " s";
}

std::string_view slot_words(std::string_view slot) {
  if (slot == proto::kDialogue) return "Replies";
  if (slot == proto::kBarkLive) return "Answers to a shout";
  return slot;
}

json ms_or_null(std::int64_t ms) { return ms < 0 ? json(nullptr) : json(ms); }
json count_or_null(int n) { return n < 0 ? json(nullptr) : json(n); }

}  // namespace

std::vector<SpeedItem> speed_items(const json& jobpack, std::string_view slot, std::size_t count) {
  if (!jobpack.is_object() || jobpack.value("format", json()) != json("jobpack/1")) {
    throw std::runtime_error("not a jobpack");
  }
  const auto items = jobpack.find("items");
  if (items == jobpack.end() || !items->is_array() || items->empty()) throw std::runtime_error("the jobpack is empty");
  en::llm::ChatRequest base;
  base.slot = std::string(slot);
  base.purpose = proto::Purpose::Reply;  // a player waits for both (NPC §9.7)
  if (const auto d = jobpack.find("defaults"); d != jobpack.end() && d->is_object()) {
    if (const auto v = d->find("max_tokens"); v != d->end() && v->is_number_integer()) base.max_tokens = v->get<int>();
    if (const auto v = d->find("temperature"); v != d->end() && v->is_number()) base.temperature = v->get<double>();
    if (const auto v = d->find("stop"); v != d->end() && v->is_array()) {
      for (const json& s : *v) {
        if (s.is_string()) base.stop.push_back(s.get<std::string>());
      }
    }
  }
  const std::size_t n = std::min({count, items->size(), kSpeedCountMax});
  std::vector<SpeedItem> out;
  out.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t at = i * items->size() / n;
    SpeedItem item{std::string(slot), base};
    try {
      item.request.messages = en::llm::parse_messages(items->at(at).at("messages"));
    } catch (const std::exception&) {
      throw std::runtime_error("item " + std::to_string(at + 1) + " has no messages this tool can read");
    }
    out.push_back(std::move(item));
  }
  return out;
}

void SentenceClock::on_delta(std::string_view text) {
  if (at_ >= 0) return;
  for (const char ch : text) {
    const auto c = static_cast<unsigned char>(ch);
    if (c == '.' || c == '!' || c == '?') {
      stop_ = words_;
    } else if (stop_ && (c == ' ' || c == '\n' || c == '\r' || c == '\t')) {
      at_ = now_ms_();
      return;
    } else if (stop_ && (c == '"' || c == '\'' || c == ')' || c == '*' || c >= 0x80)) {
      // a closing mark: the sentence is still at its end
    } else {
      stop_ = false;
      words_ = words_ || word_char(c);
    }
  }
}

void SentenceClock::on_reset() {
  at_ = -1;
  words_ = false;
  stop_ = false;
}

SpeedCall speed_call(const SpeedItem& item, const SpeedSend& send, const std::function<std::int64_t()>& now_ms) {
  const std::int64_t start = now_ms();
  SentenceClock clock([&] { return now_ms() - start; });
  const en::llm::ChatResult r = send(item.request, &clock);
  SpeedCall c;
  c.slot = item.slot;
  c.model = r.model;
  c.error = r.error;
  c.total_ms = r.total.count();
  c.tokens_in = r.usage.prompt_tokens;
  c.tokens_cached = r.usage.cached_tokens;
  c.tokens_out = r.usage.completion_tokens;
  if (!r.attempts.empty()) {
    c.http_status = r.attempts.back().http_status;
    const std::string& first = r.attempts.front().model;
    c.second_sent = std::any_of(r.attempts.begin(), r.attempts.end(), [&](const auto& a) { return a.model != first; });
    c.second_won = r.ok() && r.model != first;
  }
  if (r.ok()) {
    c.first_ms = r.first_token.count();
    c.sentence_ms = clock.sentence_ms() >= 0 ? clock.sentence_ms() : c.total_ms;
  }
  return c;
}

bool speed_stops(const SpeedCall& call) noexcept {
  return call.error == ErrorClass::Auth || call.error == ErrorClass::BadRequest ||
         call.error == ErrorClass::NoHealthyProvider;
}

std::vector<SpeedSummary> summarise(std::span<const SpeedCall> calls) {
  std::vector<SpeedSummary> out;
  for (const SpeedCall& c : calls) {
    if (std::none_of(out.begin(), out.end(), [&](const SpeedSummary& s) { return s.slot == c.slot; })) {
      out.push_back(SpeedSummary{});
      out.back().slot = c.slot;
    }
  }
  for (SpeedSummary& s : out) {
    const bool shout = s.slot == proto::kBarkLive;
    std::vector<std::int64_t> first, shown;
    for (const SpeedCall& c : calls) {
      if (c.slot != s.slot) continue;
      ++s.calls;
      if (c.error == ErrorClass::None) ++s.answered;
      if (c.second_sent) ++s.second_sent;
      if (c.second_won) ++s.second_won;
      const bool came = c.first_ms >= 0;
      first.push_back(came ? c.first_ms : kNever);
      shown.push_back(!came ? kNever : shout ? c.total_ms : c.sentence_ms);
    }
    s.first_median = rank_of(first, 50);
    s.first_late = rank_of(first, 90);
    s.shown_median = rank_of(shown, 50);
    s.shown_late = rank_of(shown, 90);
    s.meets = shout ? within(s.first_late, kShoutFirstMs) && within(s.shown_median, kShoutMedianMs) &&
                          within(s.shown_late, kShoutLateMs)
                    : within(s.shown_median, kPageMedianMs) && within(s.shown_late, kPageLateMs);
  }
  return out;
}

std::string speed_text(std::span<const SpeedSummary> summaries) {
  std::string out;
  for (const SpeedSummary& s : summaries) {
    const bool shout = s.slot == proto::kBarkLive;
    out += std::string(slot_words(s.slot)) + ": " + std::to_string(s.answered) + " of " + std::to_string(s.calls) +
           " answered\n";
    out += "  first word:     " + seconds(s.first_median) + " in the middle, " + seconds(s.first_late) +
           " for 9 in 10\n";
    out += (shout ? "  whole answer:   " : "  first sentence: ") + seconds(s.shown_median) + " in the middle, " +
           seconds(s.shown_late) + " for 9 in 10\n";
    if (s.second_sent > 0) {
      out += "  the second model was asked too in " + std::to_string(s.second_sent) + ", and answered first in " +
             std::to_string(s.second_won) + "\n";
    }
    out += shout ? "  wanted: the first word within " + seconds(kShoutFirstMs) +
                       " for 9 in 10, and the whole answer within " + seconds(kShoutMedianMs) + " in the middle and " +
                       seconds(kShoutLateMs) + " for 9 in 10"
                 : "  wanted: the first sentence within " + seconds(kPageMedianMs) + " in the middle and " +
                       seconds(kPageLateMs) + " for 9 in 10";
    out += s.meets ? ": met\n" : ": NOT met\n";
  }
  return out;
}

json speed_report(std::span<const SpeedCall> calls, std::string_view engine_version, std::string_view preset) {
  json j = {{"speed", 1}, {"engine", engine_version}, {"preset", preset}};
  j["late_is_percent"] = 90;
  j["aims_ms"] = {{"page_median", kPageMedianMs},   {"page_late", kPageLateMs},  {"shout_first_late", kShoutFirstMs},
                  {"shout_median", kShoutMedianMs}, {"shout_late", kShoutLateMs}};
  j["summary"] = json::array();
  for (const SpeedSummary& s : summarise(calls)) {
    j["summary"].push_back({{"slot", s.slot},
                            {"calls", s.calls},
                            {"answered", s.answered},
                            {"second_sent", s.second_sent},
                            {"second_won", s.second_won},
                            {"first_median_ms", ms_or_null(s.first_median)},
                            {"first_late_ms", ms_or_null(s.first_late)},
                            {"shown_median_ms", ms_or_null(s.shown_median)},
                            {"shown_late_ms", ms_or_null(s.shown_late)},
                            {"meets", s.meets}});
  }
  j["calls"] = json::array();
  for (const SpeedCall& c : calls) {
    j["calls"].push_back({{"slot", c.slot},
                          {"model", c.model},
                          {"error", c.error == ErrorClass::None ? json(nullptr) : json(en::llm::to_string(c.error))},
                          {"http_status", c.http_status},
                          {"first_ms", ms_or_null(c.first_ms)},
                          {"sentence_ms", ms_or_null(c.sentence_ms)},
                          {"total_ms", c.total_ms},
                          {"tokens_in", count_or_null(c.tokens_in)},
                          {"tokens_cached", count_or_null(c.tokens_cached)},
                          {"tokens_out", count_or_null(c.tokens_out)},
                          {"second_sent", c.second_sent},
                          {"second_won", c.second_won}});
  }
  return j;
}

en::llm::Config speed_config(std::string_view models_text, std::string_view preset,
                             const std::function<en::llm::Secret(const std::string&)>& key_of) {
  en::llm::ProvidersEdit edit;
  edit.preset = std::string(preset);
  edit.add = en::llm::preset_providers(models_text, preset, {});
  // Each key by a name of the environment's form, answered by the look-up below: no file or variable ever holds one.
  for (en::llm::ProviderEntry& p : edit.add) {
    if (!p.key_ref.empty()) p.key_ref = "env:" + p.id;
  }
  const en::llm::EditedText providers = en::llm::edit_providers({}, edit);
  if (!providers.ok) throw en::llm::ConfigError("providers.toml", "the preset's providers: " + providers.why);
  en::llm::ConfigTexts texts;
  texts.providers = providers.text;
  texts.models = std::string(models_text);
  return en::llm::parse_config(texts, [&](const std::string& name) -> std::optional<std::string> {
    const en::llm::Secret key = key_of(name);
    if (key.empty()) return std::nullopt;
    return key.reveal();
  });
}

}  // namespace en::tools
