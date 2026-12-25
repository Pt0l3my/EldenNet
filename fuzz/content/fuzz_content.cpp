// en_fuzz_content: a file a player may write into the overrides folder, or a plugin's author later, through the
// content's whole load (Core::load_content's make_content): the pack and its layers, the prompts and the lexicon, quest
// and world awareness, the cards and the types. The input is a byte for the file (from 224 on the cast's and the player's
// own), a byte for how its text is made, then the text: the text itself, or a shipped file's with a stretch of it
// replaced (two bytes for the place, one for the stretch's length, in 256ths of the file), which reaches the checks past
// the reading. Of what loads, every persona is read at each of its stages, and past the last, as a prompt would. A
// finding is an exception, a refusal with no error or with more than the list's cap, or any sanitizer report. The
// shipped cast is cut to one persona and no lore, so that a load takes milliseconds.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/content_parts.hpp"
#include "en/core/core.hpp"

namespace {

using en::core::ContentFile;
using en::core::ContentOrigin;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

constexpr std::string_view kIndex = R"toml(schema = 1
[[persona]]
id = "heron"
file = "personas/heron.toml"
npc_params = [ { param = 4100, form = "default", verified = true } ]
)toml";
constexpr std::string_view kHeron = R"toml(id = "heron"
schema = 1
display_name_fallback = "Heron"
register = "colloquial"
pronouns = "she"
drafted = "hand"
review = "reviewed"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[[stages]]
id = "base"
when = "true"
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
)toml";

struct Base {
  std::vector<ContentFile> files;            // the shipped content, cut down
  // The files the input may write, with the text it splices: the shipped ones, and the cast's and the player's own.
  std::vector<std::pair<std::string, std::string>> texts, own;
  Base() {
    for (ContentFile& f : en::core::builtin_content()) {
      const auto in = [&](std::string_view folder) { return f.path.rfind(folder, 0) == 0; };
      if (in("characters/") || in("personas/") || in("knowledge/npcs/") || in("knowledge/lore/") || in("encyclopedia/") ||
          f.path == "identity/characters.toml" || f.path == "identity/personas.toml") {
        continue;
      }
      texts.emplace_back(f.path, f.text);
      files.push_back(std::move(f));
    }
    files.push_back(ContentFile{"identity/personas.toml", std::string(kIndex), ContentOrigin::Shipped});
    files.push_back(ContentFile{"personas/heron.toml", std::string(kHeron), ContentOrigin::Shipped});
    own.emplace_back("identity/personas.toml", kIndex);
    own.emplace_back("personas/heron.toml", kHeron);
    // What the player's folder alone holds: a character of their own, layers on the shipped, the Tarnished's bio, and
    // what is turned off.
    own.emplace_back("characters/p70100.toml", R"toml(schema = 1
id = "p70100"
rev = 3
seen = [{ param = 70100, name_id = 1201, entity = 55, bar = 0 }]
identity = "You cut reeds by the lake, as your mother did."
)toml");
    own.emplace_back("layers/persona-heron.toml",
                       "schema = 1\ntarget = \"persona:heron\"\nrev = 1\ninstructions = \"Hums while mending.\"\n");
    own.emplace_back("layers/card-godrick_soldier.toml", "schema = 1\ntarget = \"card:godrick_soldier\"\nrev = 1\n");
    own.emplace_back("tarnished.toml", "schema = 1\nrev = 1\n[public]\nsummary = \"A wanderer.\"\nappearance = \"Tall.\"\n");
    own.emplace_back("disable.toml", "schema = 1\npersonas = [\"heron\"]\n");
    const auto loads = en::core::make_content(files, en::core::Realm::Game);
    if (!loads) {
      for (const en::core::ContentError& e : loads.error()) std::fprintf(stderr, "%s\n", describe(e).c_str());
      fail("the shipped files themselves");
    }
  }
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  static const Base base;
  if (size < 2) return 0;
  // From 224 on, the cast's and the player's own files, whose seeds then hold when a shipped file is added.
  const auto& [path, shipped] = data[0] >= 224 ? base.own[(data[0] - 224u) % base.own.size()]
                                               : base.texts[data[0] % base.texts.size()];
  const bool splice = (data[1] & 1) != 0;
  std::string_view rest(reinterpret_cast<const char*>(data) + 2, size - 2);
  std::string text;
  if (splice) {
    if (rest.size() < 3) return 0;
    const auto at = [&](std::size_t i) { return static_cast<std::size_t>(static_cast<std::uint8_t>(rest[i])); };
    const std::size_t from = (at(0) << 8 | at(1)) * shipped.size() / 65536;
    const std::size_t n = std::min(shipped.size() - from, at(2) * shipped.size() / 256 / 4);
    text = std::string(shipped.substr(0, from)) + std::string(rest.substr(3)) + std::string(shipped.substr(from + n));
  } else {
    text = std::string(rest);
  }
  std::vector<ContentFile> files = base.files;
  files.push_back(ContentFile{path, std::move(text), ContentOrigin::Override});
  const auto parts = en::core::make_content(files, en::core::Realm::Game);
  if (!parts && parts.error().empty()) fail("a refusal with no error");
  if (!parts) {
    for (const en::core::ContentError& e : parts.error()) {
      if (e.problem.empty() || e.problem.size() > 1024) fail("an error that says nothing, or too much");
    }
    return 0;
  }
  for (const en::core::Persona& p : parts->pack.personas) {
    for (std::size_t i = 0; i <= p.stages.size(); ++i) {
      const bool objects = p.resolved(i).is_object() && p.resolved(i, false, "limgrave").is_object();
      if (!objects || p.name_at(i).empty() || p.words_at(i) == 0) fail("a persona that can't be read at a stage");
      (void)p.summary_at(i), (void)p.seen_as_at(i), (void)p.forbid_at(i);
      (void)p.deflections_at(i), (void)p.openers_at(i), (void)p.tics_at(i);
      (void)p.seed_at(i, "greet"), (void)p.away_at(i, "limgrave");
    }
  }
  return 0;
}
