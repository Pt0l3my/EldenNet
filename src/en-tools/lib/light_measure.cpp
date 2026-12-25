// The light check measured offline (light_measure.hpp; O224, K286 i).
#include "light_measure.hpp"

#include <map>
#include <memory>
#include <stdexcept>
#include <utility>

#include "en/llm/message.hpp"
#include "eval_x1.hpp"

namespace en::tools {

namespace {

using nlohmann::json;

struct Count {
  std::size_t replies = 0, failures = 0, with_keys = 0, caught = 0;
  std::map<std::string, std::size_t> ids;  // among the caught replies: each short id's count

  void add(const Count& o) {
    replies += o.replies;
    failures += o.failures;
    with_keys += o.with_keys;
    caught += o.caught;
  }

  [[nodiscard]] json to_json() const {
    return {{"replies", replies}, {"failures", failures}, {"with_keys", with_keys}, {"caught_replies", caught}};
  }
};

// The reply without its Recall line (O181), which the sanitizer drops before the lint: the text the short ids come
// from.
std::string without_recall(std::string_view reply) {
  std::string out;
  std::size_t at = 0;
  while (at <= reply.size()) {
    const std::size_t end = reply.find('\n', at);
    const std::string_view line = reply.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
    if (line.substr(0, 7) != "Recall:") {
      if (!out.empty()) out += '\n';
      out += line;
    }
    if (end == std::string_view::npos) break;
    at = end + 1;
  }
  return out;
}

}  // namespace

std::string light_measure_persona(std::string_view id) {
  const std::size_t first = id.find('-');
  if (first == std::string_view::npos) return {};
  const std::size_t second = id.find('-', first + 1);
  const std::size_t length = second == std::string_view::npos ? std::string_view::npos : second - first - 1;
  return std::string(id.substr(first + 1, length));
}

LightMeasure light_measure(const core::LightList& list, const SpeechTap& tap, std::string_view results) {
  LightMeasure out;
  // (server, model) in the file's order of first sight, then persona -> counts.
  std::vector<std::pair<std::string, std::string>> order;
  std::map<std::pair<std::string, std::string>, std::map<std::string, Count>> by_model;
  std::size_t lines = 0;
  std::size_t number = 0;
  std::size_t at = 0;
  while (at < results.size()) {
    const std::size_t end = results.find('\n', at);
    const std::string_view text =
        results.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
    at = end == std::string_view::npos ? results.size() : end + 1;
    ++number;
    if (text.find_first_not_of(" \t\r") == std::string_view::npos) continue;
    ++lines;
    const json o = json::parse(text, nullptr, false);
    if (!o.is_object() || !o.contains("id") || !o["id"].is_string() || !o.contains("messages") ||
        !o["messages"].is_array() || (o.contains("reply") && !o["reply"].is_string()) ||
        (o.contains("ok") && !o["ok"].is_boolean())) {
      out.refused.push_back(number);
      continue;
    }
    std::vector<proto::Message> messages;
    try {
      messages = llm::parse_messages(o["messages"]);
    } catch (const std::invalid_argument&) {
      out.refused.push_back(number);
      continue;
    }
    const std::string server =
        bounded_server(o.value("server", std::string())).value_or(std::string("server"));
    const std::string model = bounded_model(o.value("model", std::string())).value_or(std::string("model"));
    const std::pair<std::string, std::string> key{server, model};
    if (!by_model.contains(key)) order.push_back(key);
    const std::string persona = light_measure_persona(o["id"].get<std::string>());
    Count& c = by_model[key][persona.empty() ? std::string("-") : persona];
    ++c.replies;
    const std::string reply = o.value("reply", std::string());
    if (!o.value("ok", true) || reply.empty()) {
      ++c.failures;
      continue;
    }
    const std::shared_ptr<const core::LightKeys> keys = core::light_for(list, persona, messages);
    if (!keys) continue;
    ++c.with_keys;
    ReplyContext context;
    context.light = keys;
    context.words_max = 1000;  // the measure is the lint's: no page's cap cuts the reply short
    const SpeechPass pass = run_speech(tap, context, reply);
    // The reply's hard hit is the light list's (the tap counts it again on each sentence after it, which the ended
    // reply never shows, so only whether it fired is read).
    if (pass.counts.hard[static_cast<std::size_t>(core::HardList::Light)] == 0) continue;
    ++c.caught;
    const std::string ids = core::light_catch(core::light_keys_in(without_recall(reply), *keys));
    std::size_t from = 0;
    while (from < ids.size()) {
      const std::size_t space = ids.find(' ', from);
      ++c.ids[ids.substr(from, space == std::string::npos ? std::string::npos : space - from)];
      from = space == std::string::npos ? ids.size() : space + 1;
    }
  }
  json models = json::array();
  for (const auto& key : order) {
    Count total;
    json personas = json::array();
    for (const auto& [persona, c] : by_model[key]) {
      total.add(c);
      json p = c.to_json();
      p["persona"] = persona;
      json ids = json::object();
      for (const auto& [id, n] : c.ids) ids[id] = n;
      p["keys"] = std::move(ids);
      personas.push_back(std::move(p));
    }
    json m = total.to_json();
    m["server"] = key.first;
    m["model"] = key.second;
    m["personas"] = std::move(personas);
    models.push_back(std::move(m));
  }
  out.summary = {{"kind", "light-measure"},
                 {"lines", lines},
                 {"refused", out.refused.size()},
                 {"models", std::move(models)}};
  return out;
}

}  // namespace en::tools
