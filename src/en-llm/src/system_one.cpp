// System One's typed question and its answer (system_one.hpp; ARCH §11.8; O96, O159).
#include "en/llm/system_one.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>

#include "en/llm/decision.hpp"
#include "en/llm/stream.hpp"
#include "en/proto/json.hpp"

namespace en::llm {

namespace {

using json = nlohmann::json;
using en::proto::DecisionKind;
using en::proto::KeyProbability;

std::string fnv_hex(std::string_view bytes) {
  std::uint64_t h = 1469598103934665603ULL;  // FNV-1a, 64 bits, as hash_messages
  for (const char c : bytes) {
    h ^= static_cast<unsigned char>(c);
    h *= 1099511628211ULL;
  }
  std::string hex(16, '0');
  for (int i = 15; i >= 0; --i, h >>= 4) hex[static_cast<std::size_t>(i)] = "0123456789abcdef"[h & 0xF];
  return hex;
}

double clamp01(double p) { return std::clamp(p, 0.0, 1.0); }

void sort_probabilities(std::vector<KeyProbability>& out) {
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.probability > b.probability; });
}

}  // namespace

json build_system_one_body(const DecisionCall& call, const std::string& model) {
  json state = json::object();
  std::map<std::string, int> seen;
  for (const DecisionRecord& r : call.state) {
    std::string name = r.name.empty() ? std::string("record") : r.name;
    if (const int n = ++seen[name]; n > 1) name += " (" + std::to_string(n) + ")";
    state[name] = r.text;
  }
  json question = {{"instructions", call.question}};
  if (call.kind == DecisionKind::YesNo) {
    question["type"] = "noul";
  } else {
    json criteria = json::object();
    for (const DecisionOption& o : call.options) criteria[o.key] = o.text;
    question["type"] = "choice";
    question["criteria"] = std::move(criteria);
  }
  return json{{"model", model}, {"state", std::move(state)}, {"questions", {{std::string(kSystemOneQuestion), question}}}};
}

HttpRequest build_system_one_request(const ProviderConfig& provider, const json& body) {
  HttpRequest request;
  request.url = provider.base_url + "/systemone";
  request.headers.push_back(HttpHeader{"Content-Type", "application/json"});
  request.headers.push_back(HttpHeader{"Accept", "application/json"});
  for (const HttpHeader& header : provider.headers) request.headers.push_back(header);
  if (provider.key) request.secret_headers.emplace_back("Authorization", Secret("Bearer " + provider.key->reveal()));
  for (const auto& [name, value] : provider.secret_headers) request.secret_headers.emplace_back(name, value);
  request.body = body.dump(-1, ' ', false, json::error_handler_t::replace);
  return request;
}

std::string hash_system_one(const json& body) {
  const json typed = {{"state", body.value("state", json::object())}, {"questions", body.value("questions", json::object())}};
  return fnv_hex(typed.dump(-1, ' ', false, json::error_handler_t::replace));
}

SystemOneAnswer read_system_one_answer(std::string_view body, const DecisionCall& call) {
  SystemOneAnswer out;
  if (body.size() > kMaxResponse) {
    out.problem = "the answer passed its size cap";
    return out;
  }
  // Its depth is held to en-proto's cap before the parser sees it, as every JSON's from outside is (ARCH §10.2).
  const json j = en::proto::within_depth(body, en::proto::kMaxJsonDepth) ? json::parse(body, nullptr, false) : json();
  if (j.is_discarded() || !j.is_object()) {
    out.problem = "the answer is not a JSON object";
    return out;
  }
  if (const auto m = j.find("model"); m != j.end() && m->is_string()) out.served_model = m->get<std::string>();
  if (const auto u = j.find("usage"); u != j.end() && u->is_object()) {
    if (const auto t = u->find("input_tokens"); t != u->end() && t->is_number_integer()) out.usage.prompt_tokens = t->get<int>();
    if (const auto t = u->find("output_tokens"); t != u->end() && t->is_number_integer()) {
      out.usage.completion_tokens = t->get<int>();
    }
    if (const auto c = u->find("cost"); c != u->end() && c->is_number()) out.usage.cost = c->get<double>();
  }
  const auto answers = j.find("answers");
  const json* a = nullptr;
  if (answers != j.end() && answers->is_object()) {
    if (const auto it = answers->find(std::string(kSystemOneQuestion)); it != answers->end() && it->is_object()) a = &*it;
  }
  if (a == nullptr) {
    out.problem = "the answer holds no answer to the question";
    return out;
  }
  const auto kind = a->find("type");
  const std::string type = kind != a->end() && kind->is_string() ? kind->get<std::string>() : std::string();
  if (type == "refusal") {
    out.refused = true;
    out.problem = "the provider declined the question";
    return out;
  }
  if (call.kind == DecisionKind::YesNo) {
    const auto p = a->find("noul");
    if (type != "noul" || p == a->end() || !p->is_number()) {
      out.problem = "the answer is not a yes-or-no answer";
      return out;
    }
    const double yes = clamp01(p->get<double>());
    out.probabilities = {KeyProbability{"yes", yes}, KeyProbability{"no", 1.0 - yes}};
    sort_probabilities(out.probabilities);
    if (yes == 0.5) {
      out.problem = "the answer is exactly even";
      return out;
    }
    out.key = yes > 0.5 ? "yes" : "no";
    return out;
  }
  const auto choice = a->find("choice");
  if (type != "choice" || choice == a->end() || !choice->is_string()) {
    out.problem = "the answer is not a choice";
    return out;
  }
  const std::vector<std::string> keys = legal_keys(call);
  const std::string picked = choice->get<std::string>();
  if (std::find(keys.begin(), keys.end(), picked) == keys.end()) {
    out.problem = "the answer names a key the call did not offer";
    return out;
  }
  if (const auto ps = a->find("probabilities"); ps != a->end() && ps->is_object()) {
    for (const std::string& k : keys) {
      if (const auto p = ps->find(k); p != ps->end() && p->is_number()) {
        out.probabilities.push_back(KeyProbability{k, clamp01(p->get<double>())});
      }
    }
    sort_probabilities(out.probabilities);
  }
  out.key = picked;
  return out;
}

}  // namespace en::llm
