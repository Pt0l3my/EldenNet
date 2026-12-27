// A reply on its way to the ear, as it goes in play: the sanitizer, the voice's requests, and what the speech server is
// asked for. Lore's pairs (tests/voice/said.toml, sheet B128) say what should come out.
#include <doctest.h>

#include <span>
#include <string>
#include <toml.hpp>
#include <utility>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "en/core/voiced.hpp"
#include "en/voice/voices.hpp"

using namespace en;

namespace en::shell::test {
std::span<const core::BuiltinFile> said_pairs() noexcept;  // the build's copy of tests/voice/said.toml
}

namespace {

toml::table pairs() {
  toml::parse_result r = toml::parse(shell::test::said_pairs().front().text);
  REQUIRE(r.succeeded());
  return std::move(r).table();
}

std::vector<std::string> strings(const toml::node_view<const toml::node>& v) {
  std::vector<std::string> out;
  if (const auto* a = v.as_array()) {
    for (const auto& s : *a) out.push_back(s.value_or(std::string()));
  }
  return out;
}

// The sentences of a reply that stand in the subtitle.
std::vector<std::string> shown(const std::vector<std::string>& written) {
  const core::SpeechSanitizer sanitizer;
  const auto stream = sanitizer.open({});
  std::vector<core::Sentence> out;
  for (const std::string& w : written) (void)stream->feed(w + " ", out);
  stream->finish(out);
  std::vector<std::string> texts;
  for (core::Sentence& s : out) texts.push_back(std::move(s.text));
  return texts;
}

// What the server is asked for when each sentence comes by itself, or the whole at once.
std::vector<std::string> asked(const std::vector<std::string>& sentences, bool whole) {
  proto::SpeechId next = 0;
  core::Voiced v(next, "wren", proto::ChrHandle{7});
  std::string text;
  for (const std::string& s : sentences) {
    text += (text.empty() ? "" : " ") + s;
    if (!whole) v.text(text, false);
  }
  v.text(text, true);
  std::vector<std::string> out;
  for (const proto::SpeechOrder& o : v.orders()) {
    if (o.what != proto::SpeechOrder::What::Make) continue;
    if (std::string say = voice::to_say(o.text); !say.empty()) out.push_back(std::move(say));
  }
  return out;
}

}  // namespace

TEST_CASE("said: a sentence as it is written, and as it goes to the speech server") {
  const toml::table t = pairs();
  const auto* said = t["said"].as_array();
  REQUIRE(said != nullptr);
  CHECK(said->size() >= 33);
  for (const auto& n : *said) {
    const toml::table& p = *n.as_table();
    const std::string written = p["written"].value_or(std::string());
    CAPTURE(p["why"].value_or(std::string()));
    CAPTURE(written);
    const bool gone = p["gone"].value_or(false);
    const std::vector<std::string> subtitle = shown({written});
    CHECK(subtitle.empty() == gone);
    if (gone) continue;
    const std::string said_as = p["said"].value_or(std::string("?"));
    CHECK(voice::to_say(written) == said_as);
    std::string requests;  // a sentence each, and the same words when they are put together
    for (const std::string& r : asked(subtitle, true)) requests += (requests.empty() ? "" : " ") + r;
    CHECK(requests == said_as);
  }
}

TEST_CASE("said: each sentence of a reply is one request") {
  const toml::table t = pairs();
  const auto* requests = t["requests"].as_array();
  REQUIRE(requests != nullptr);
  CHECK(requests->size() >= 8);
  for (const auto& n : *requests) {
    const toml::table& p = *n.as_table();
    CAPTURE(p["why"].value_or(std::string()));
    CHECK(asked(shown(strings(p["written"])), p["whole"].value_or(false)) == strings(p["said"]));
  }
}
