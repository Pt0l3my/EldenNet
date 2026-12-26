// en_fuzz_answers: what a model server sends besides a streamed reply (en_fuzz_sse has that): its list of models and
// which are loaded, what the look at this PC's usual ports finds, a decision's typed answer (System One's), and one in
// plain words or as a JSON object. The first byte picks one of the four by its lowest two bits; 0x04 makes the decision
// one of yes and no, 0x08 the provider one of the player's own. For the first two the second byte is how the bodies are
// cut, and then come the server's answers (scripted_server.hpp); else the rest is the answer. A finding, besides an
// exception and any sanitizer report: a request to another place than the server; more models than are kept, or a
// model's name past its size or with a control character; one called loaded that the list doesn't have; a pick that the
// call doesn't offer; or a probability that is none.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/llm/config.hpp"
#include "en/llm/decision.hpp"
#include "en/llm/probe.hpp"
#include "en/llm/system_one.hpp"
#include "scripted_server.hpp"

namespace {

using namespace en::llm;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

void names(const std::vector<std::string>& models, const ModelListLimits& limits) {
  if (models.size() > limits.max_models) fail("more models than are kept");
  for (const std::string& m : models) {
    if (m.empty() || m.size() > limits.max_id_bytes) fail("a model's name of no size, or past its size");
    if (std::ranges::any_of(m, [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; })) {
      fail("a model's name with a control character");
    }
  }
}

std::shared_ptr<en::fuzz::Answers> server(std::string_view rest, std::uint8_t cut, std::string base) {
  auto out = std::make_shared<en::fuzz::Answers>();
  out->rest = rest;
  out->cut = cut;
  out->look = [base = std::move(base)](const HttpRequest& r) {
    if (!r.url.starts_with(base)) fail("a request to another place than the server");
  };
  return out;
}

void list(std::string_view rest, std::uint8_t cut, bool own) {
  const auto answers = server(rest, cut, "http://localhost:8080/");
  ProviderConfig p;
  p.id = "invented";
  p.kind = own ? ProviderKind::Local : ProviderKind::Cloud;
  p.base_url = "http://localhost:8080/v1";
  ListModelsOptions options;
  options.limits.max_models = 5;
  options.limits.max_id_bytes = 24;
  options.clock = answers->clock;
  en::fuzz::Wires wires(answers);
  const ModelsResult r = list_models(wires, p, options);
  names(r.models, options.limits);
  if (!r.ok() && !r.models.empty()) fail("a failure with models");
  for (const std::string& m : r.loaded) {
    if (std::ranges::find(r.models, m) == r.models.end()) fail("a loaded model that the list doesn't have");
  }
}

void ports(std::string_view rest, std::uint8_t cut) {
  const auto answers = server(rest, cut, "http://127.0.0.1:");
  ProbeOptions options;
  options.clock = answers->clock;
  en::fuzz::Wires wires(answers);
  for (const LocalEndpoint& e : probe_local(wires, options)) {
    names(e.models, options.limits);
    if (e.confirmed != (e.flavor != Flavor::OpenAI)) fail("a kind of server that nothing confirmed");
  }
}

DecisionCall call(bool yes_no) {
  DecisionCall c;
  c.task = "next_speaker";
  c.question = "Who speaks next?";
  if (yes_no) {
    c.kind = DecisionKind::YesNo;
    c.rule = "no";
  } else {
    c.options = {{"A", "the smith"}, {"B", "a guard at the gate"}, {"none", "nobody"}};
    c.rule = "none";
  }
  return c;
}

void picks(const std::optional<std::string>& key, const DecisionCall& c) {
  const std::vector<std::string> keys = legal_keys(c);
  if (key && std::ranges::find(keys, *key) == keys.end()) fail("a pick that the call doesn't offer");
}

void typed(std::string_view body, const DecisionCall& c) {
  const SystemOneAnswer a = read_system_one_answer(body, c);
  picks(a.key, c);
  if (!a.key && a.problem.empty()) fail("no pick, and no word why");
  for (const auto& p : a.probabilities) {
    if (!(p.probability >= 0.0 && p.probability <= 1.0)) fail("a probability that is none");
  }
}

void plain(std::string_view text, const DecisionCall& c) {
  picks(read_schema_answer(text, c), c);
  const AnswerRead r = read_by_meaning(text, c);
  picks(r.key, c);
  if (r.key && r.ambiguous) fail("a pick that is two");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 2) return 0;
  const std::string_view text(reinterpret_cast<const char*>(data) + 1, size - 1);
  static const DecisionCall choice = call(false), yes_no = call(true);
  const DecisionCall& c = (data[0] & 0x04u) != 0 ? yes_no : choice;
  switch (data[0] & 3u) {
    case 0: list(text.substr(1), data[1], (data[0] & 0x08u) != 0); break;
    case 1: ports(text.substr(1), data[1]); break;
    case 2: typed(text, c); break;
    default: plain(text, c); break;
  }
  return 0;
}
