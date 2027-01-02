// EldenNet's space (space.hpp), in every build: its page data as generated, its topics from invented facts, its one
// command path (settings.set and settings.reset, each refusal named), what it publishes and when (nothing unwatched, a
// state when watched and when it changes, at its rate; the logs stream from its oldest row, in batches), its words
// (no lamp while starting, the banner's own words, absence silent) and, in the Linux builds, the fixture states'
// topics.json, which grace-dev previews (tests/pages; EN_UPDATE_FIXTURES=1 writes them anew).
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "calls_fixture.hpp"
#include "characters_fixture.hpp"
#include "types_fixture.hpp"
#include "samples_fixture.hpp"
#include "search_fixture.hpp"
#include "voice_fixture.hpp"
#include "memory_fixture.hpp"
#include "saved_fixture.hpp"
#include "content_fixture.hpp"
#include "devkit_fixture.hpp"
#include "en/overlay/docs.hpp"
#include "en/overlay/space.hpp"
#include "graceui.h"
#include "system_fixture.hpp"
#include "workshop_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;
namespace pw = en::proto::watch;

namespace {

// ---- Invented facts: the fixture states (PAGES §5), with our own numbers and no game text.

SpaceFacts base() {
  SpaceFacts f;
  f.version = {0, 1, 0};
  f.label = "0.1.0";  // the build's label (EN_VERSION_LABEL)
  f.graceui = GRACEUI_VERSION_PACK(0, 2, 12);  // the GraceUI vendored (third_party/graceui-sys)
  f.floor = {0, 2, 12};
  f.build_known = true;
  f.build = {3, 14, 15, 0};
  f.build_supported = true;
  f.watcher = true;
  f.logger = true;
  f.launcher = true;
  f.session_ms = 754'000;
  f.today = "2026-11-25";
  return f;
}

SpaceFacts starting() {
  SpaceFacts f = base();
  f.init = pw::InitState::Discover;
  f.session_ms = 3'000;
  return f;
}

SpaceFacts title() {
  SpaceFacts f = base();
  f.init = pw::InitState::Ready;
  f.level = Level::Observing;
  f.where = Where::Title;
  f.gate_open = true;
  f.gate_why = Unclean::None;
  f.dormant = true;
  f.reading = Reading::Running;
  f.snapshots = 1200;
  f.task_p99_us = 140;
  f.have_health = true;
  for (auto& g : f.health.groups) g.state = en::proto::GroupState::Ok;
  f.health.of(en::proto::Group::Combat).state = en::proto::GroupState::Untested;
  f.health.of(en::proto::Group::Status).state = en::proto::GroupState::Untested;
  return f;
}

SpaceFacts world() {
  SpaceFacts f = title();
  f.where = Where::World;
  f.dormant = false;
  f.snapshots = 9600;
  f.health.of(en::proto::Group::Combat).state = en::proto::GroupState::Ok;
  f.health.of(en::proto::Group::Camera).state = en::proto::GroupState::Tripped;
  f.tripped = 1ull << static_cast<unsigned>(en::proto::Group::Camera);
  f.recording_asked = true;
  f.recording = true;
  f.recorded = 2400;
  f.session_ms = 3'930'000;
  f.ai_paused = true;  // Pause AI for this session (D15): the ladder at L2 for it, its calls made before it
  return f;
}

SpaceFacts multiplayer() {
  SpaceFacts f = world();
  f.tripped = 0;
  f.health.of(en::proto::Group::Camera).state = en::proto::GroupState::Ok;
  f.gate_open = false;
  f.gate_why = Unclean::NotSolo;
  f.dormant = true;
  f.badge = true;
  f.recording_asked = false;
  f.recording = false;
  f.ai_paused = false;
  return f;
}

// Each job's fixed budgets as the DLL fills them, from en-llm's slot table (ARCH §11.4).
std::vector<AiBudget> budgets() {
  return {AiBudget{en::proto::kDialogue, 180, 0.8, 6000, 10000, 20000, 0},
          AiBudget{en::proto::kBarkPool, 600, 1.0, 15000, 15000, 60000, 1},
          AiBudget{en::proto::kDecisions, 100, 0.0, 1500, 3000, 5000, 0},
          AiBudget{en::proto::kMemory, 500, 0.3, 20000, 20000, 60000, 2}};
}

// A job as the try-out left it: answered by its own model in so many milliseconds.
AiJob tried(std::string_view slot, std::string provider, std::string model, std::int64_t first_ms, std::int64_t total_ms) {
  AiJob j;
  j.slot = slot;
  j.state = AiStep::Passed;
  j.provider = std::move(provider);
  j.model = std::move(model);
  j.first_token_ms = first_ms;
  j.total_ms = total_ms;
  return j;
}

// The AI pages' facts (invented ids, models and an invented address; the service's name is the shipped preset's).
AiFacts ai_ready() {
  AiFacts ai;
  ai.files = AiFiles::Ready;
  ai.where = AiWhere::Cloud;
  ai.keys_set = {"openrouter"};
  AiProvider p;
  p.id = "openrouter";
  p.name = "OpenRouter";
  p.cloud = true;
  p.suggests = true;
  p.base_url = "https://router.example.invalid/api/v1";
  p.key = AiKey::Set;
  p.key_place = AiKeyPlace::Secrets;
  p.key_name = "openrouter";
  p.answered_ms = 700'000;
  p.asked = AiStep::Passed;
  p.listed = 214;
  p.list_ms = 640;
  p.slots = {en::proto::kDialogue, en::proto::kBarkPool, en::proto::kDecisions, en::proto::kActions, en::proto::kMemory};
  ai.providers.push_back(p);
  // As the DLL fills them: a slot that borrows another's models has that slot's provider and models too.
  auto slot = [](std::string_view name, std::string model, std::string fallback, std::string_view same) {
    AiSlot s;
    s.slot = name;
    s.provider = "openrouter";
    s.model = std::move(model);
    if (!fallback.empty()) {
      s.fallback_provider = "openrouter";
      s.fallback = std::move(fallback);
    }
    s.same_as = same;
    return s;
  };
  ai.slots = {slot(en::proto::kDialogue, "talker-small", "talker-large", ""),
              slot(en::proto::kBarkPool, "pool-flash", "", ""),
              slot(en::proto::kDecisions, "talker-small", "", en::proto::kBarkLive),
              slot(en::proto::kActions, "talker-small", "talker-large", en::proto::kDialogue),
              slot(en::proto::kMemory, "keeper-large", "", "")};
  ai.budgets = budgets();
  ai.revision = 3;
  // What the service listed (invented ids; one shaped like a local server's model file, which no picker shows).
  ai.models = {AiModels{"openrouter", {"talker-small", "talker-large", "pool-flash", "keeper-large", "keeper-small",
                                        "C:\\Users\\someone\\models\\invented.gguf"}}};
  AiSelfTest& st = ai.selftest;
  st.ran = true;
  st.at_ms = 690'000;
  AiList l;
  l.provider = "openrouter";
  l.state = AiStep::Passed;
  l.listed = 214;
  st.lists = {l};
  st.jobs = {tried(en::proto::kDialogue, "openrouter", "talker-small", 420, 1900),
             tried(en::proto::kBarkPool, "openrouter", "pool-flash", 900, 2400),
             tried(en::proto::kDecisions, "openrouter", "talker-small", 420, 610),
             tried(en::proto::kMemory, "openrouter", "keeper-large", 1200, 4100)};
  st.jobs[0].first_page_ms = 666;
  st.jobs[0].tokens_per_second = 61;
  st.jobs[0].verdict = AiVerdict::Quick;
  return ai;
}

// The service EldenNet knows, offered with a key's field before the player has one.
AiProvider offer() {
  AiProvider p;
  p.id = "openrouter";
  p.name = "OpenRouter";
  p.cloud = true;
  p.offered = true;
  p.suggests = true;
  p.base_url = "https://router.example.invalid/api/v1";
  p.key = AiKey::Missing;
  p.key_place = AiKeyPlace::Secrets;
  p.key_name = "openrouter";
  return p;
}

// A first run: no providers.toml yet, so nothing set up but the budgets, which are code.
AiFacts ai_first_run() {
  AiFacts ai;
  ai.files = AiFiles::Missing;
  ai.budgets = budgets();
  ai.offered = {offer()};
  return ai;
}

// A server of the player's own on this PC, with no key's place, listing invented models, one of them loaded.
AiProvider lantern() {
  AiProvider p;
  p.id = "lantern-box";
  p.name = "Lantern box";
  p.cloud = false;
  p.base_url = "http://127.0.0.1:1234/v1";
  p.key = AiKey::NotNeeded;
  p.asked = AiStep::Passed;
  p.listed = 2;
  p.list_ms = 12;
  p.loaded = {"lantern-keeper"};
  return p;
}

// The title screen's: ai_ready with that server added, Memory's pick on it (providers.toml's [slots.memory]) with a name
// the player typed, and models run on both sides.
AiFacts ai_own() {
  AiFacts ai = ai_ready();
  ai.where = AiWhere::Both;
  AiProvider own = lantern();
  own.slots = {en::proto::kMemory};
  own.answered_ms = 705'000;
  ai.providers[0].slots = {en::proto::kDialogue, en::proto::kBarkPool, en::proto::kDecisions, en::proto::kActions};
  ai.providers.push_back(own);
  ai.slots[4].provider = "lantern-box";
  ai.slots[4].model = "lantern-keeper";
  ai.slots[4].picked = true;
  ai.models.push_back(AiModels{"lantern-box", {"lantern-keeper", "lantern-talker"}});
  AiList l = ai.selftest.lists[0];
  l.provider = "lantern-box";
  l.listed = 2;
  ai.selftest.lists.push_back(l);
  ai.selftest.jobs[3] = tried(en::proto::kMemory, "lantern-box", "lantern-keeper", 900, 21'000);
  return ai;
}

// Servers of the player's own alone, a first one just found: nothing in the cloud, and every job on it, by itself alone.
AiFacts ai_home() {
  AiFacts ai;
  ai.files = AiFiles::Ready;
  ai.where = AiWhere::Own;
  ai.budgets = budgets();
  ai.offered = {offer()};
  AiProvider p = lantern();
  p.slots = {en::proto::kDialogue, en::proto::kBarkPool, en::proto::kDecisions, en::proto::kActions, en::proto::kMemory};
  ai.providers = {p};
  for (const std::string_view name : p.slots) {
    AiSlot s;
    s.slot = name;
    s.provider = p.id;
    s.model = name == en::proto::kDecisions ? "target-selector" : name == en::proto::kBarkPool ? "combat" : name;
    s.titled = true;
    s.same_as = name == en::proto::kDialogue ? std::string_view() : en::proto::kDialogue;
    s.picked = name == en::proto::kDialogue;
    ai.slots.push_back(s);
  }
  ai.models = {AiModels{"lantern-box", {"lantern-talker", "lantern-keeper"}}};
  ai.revision = 2;
  return ai;
}

// What the fixture states point at (the facts hold a pointer).
const AiFacts& ai_fixture(std::string_view state) {
  static const AiFacts own = ai_own();
  static const AiFacts first = ai_first_run();
  static const AiFacts resting = [] {
    AiFacts ai = ai_ready();
    ai.providers[0].cooling_s = 42;
    ai.providers[0].pairs_cooling = 1;
    ai.slots[1].healthy = false;
    // A second service whose key its model list refused.
    AiProvider spare;
    spare.id = "spare-cloud";
    spare.name = "Spare cloud";
    spare.base_url = "https://spare.example.invalid/v1";
    spare.key = AiKey::Rejected;
    spare.key_place = AiKeyPlace::Secrets;
    spare.key_name = "spare-cloud";
    spare.asked = AiStep::Failed;
    spare.why = AiFailure::KeyRefused;
    ai.providers.push_back(spare);
    return ai;
  }();
  if (state == "title") return own;
  if (state == "world" || state == "multiplayer") return resting;
  return first;
}

SpaceFacts banner() {
  SpaceFacts f = base();
  f.init = pw::InitState::Banner;
  f.level = Level::Inactive;
  f.stop = Stop::UnknownBuild;
  f.stop_text = "EldenNet inactive: game build 3.14.15.0 not supported yet";
  f.where = Where::Stopped;
  f.build_supported = false;
  f.launcher = false;
  f.settings_refused = true;
  f.session_ms = 41'000;
  return f;
}

// A fixture state: the dashboard with the game closed (off_game.toml), over pages of its own.
const char* const kClosed = "off_game";

// The log lines a state's session wrote, invented in the log's own vocabulary, each at the level the DLL writes it
// (the fixtures': their topics.json, compared in the Linux builds alone, and invariant 1's check, in every build).
void feed(Space& s, std::string_view state) {
  if (const auto* f = en::overlay::test::search_fixture(state); f != nullptr && f->picked) {
    s.set_value(en::overlay::kSearchModelKey, "bigger");
  }
  constexpr LogLevel info = LogLevel::Info;
  constexpr LogLevel warning = LogLevel::Warning;
  if (state == kClosed) {
    s.log_line("safety off_game=1 anticheat=0 protected_parent=0 modules=31 logging=1", 6, info);
    s.log_line("off_game state=open ms=95", 95, info);
    return;
  }
  s.log_line("boot pid=4242 dll=eldennet.dll probe_build=0 version_minor=1 version=dev", 3, info);
  s.log_line("gate result=" + std::string(state == "banner" ? "unknown_build" : "passed") + " ms=11", 11, info);
  s.log_line("init state=settings", 14, info);
  if (state == "banner") {
    s.log_line("settings_problem where=debug.log_level", 15, warning);
    s.log_line("banner reason=unknown_build detail=unknown_build", 1210, warning);
    return;
  }
  s.log_line("connect ok=1 outcome=connected path=main how=path looks=1 installed=1 graceui=0.2.12", 1830, info);
  if (state == "starting") return;
  s.log_line("init state=ready", 6120, info);
  s.log_line("change what=phase to=title", 6140, info);
  if (state == "world" || state == "multiplayer") {
    s.log_line("change what=phase to=in_world", 61200, info);
    s.log_line("tripped group=camera", 1200400, warning);
  }
  if (state == "multiplayer") s.log_line("change what=badge to=up", 1300800, info);
}

const char* const kStates[] = {"starting", "title", "world", "multiplayer", "banner"};

// AI › Models and servers' Combat lines card (en-proto's pools.hpp): three invented kinds of character; closed while
// starting and under the banner, away at the title (none met yet), a batch in flight in the world, held in multiplayer.
const en::proto::PoolsView* pools_fixture(std::string_view state) {
  using en::proto::PoolCardRow;
  using en::proto::PoolState;
  using en::proto::PoolsView;
  const auto cards = [](bool met) {
    return std::vector<PoolCardRow>{{"Gate warden", met, met ? 2u : 0u, met ? 18u : 0u},
                                    {"Lamp pilgrim", met, met ? 1u : 0u, met ? 9u : 0u},
                                    {"Reed scavenger", false, 0, 0}};
  };
  static const PoolsView closed = [] {
    PoolsView p;
    p.max_jobs = 60;
    return p;
  }();
  static const PoolsView title = [&] {
    PoolsView p = closed;
    p.state = PoolState::Away;
    p.cards = cards(false);
    return p;
  }();
  static const PoolsView world = [&] {
    PoolsView p = closed;
    p.state = PoolState::Preparing;
    p.preparing = "Lamp pilgrim";
    p.jobs = 4;
    p.filled = 3;
    p.failed = 1;
    p.cards = cards(true);
    return p;
  }();
  static const PoolsView multiplayer = [&] {
    PoolsView p = world;
    p.state = PoolState::Held;
    p.preparing.clear();
    return p;
  }();
  if (state == "title") return &title;
  if (state == "world") return &world;
  if (state == "multiplayer") return &multiplayer;
  return &closed;
}

SpaceFacts facts_of(std::string_view state) {
  if (state == kClosed) {  // as the DLL fills them: the core never leaves its start, and no build is known
    SpaceFacts f = base();
    f.init = pw::InitState::Ready;
    f.build_known = f.build_supported = f.launcher = false;
    f.gate_open = true;
    f.ai = &ai_fixture("title");
    f.characters = en::overlay::test::characters_fixture("title");
    f.types = en::overlay::test::types_fixture("title");
    f.content = en::overlay::test::content_fixture("title");
    f.calls = en::overlay::test::calls_fixture("title");
    f.payloads = en::overlay::test::payloads_fixture("title");
    f.voice = en::overlay::test::voice_fixture("title");
    f.samples = en::overlay::test::samples_fixture("title");
    f.search_model = en::overlay::test::search_fixture("title");
    f.memory = en::overlay::test::saved_memory_fixture();
    f.saved = &en::overlay::test::saved_fixture();
    static const en::overlay::DevkitFacts devkit = en::overlay::test::devkit_fixture();
    f.devkit = &devkit;  // Tools › Devkit (devkit_fixture.hpp)
    return f;
  }
  SpaceFacts f = state == "starting" ? starting()
                 : state == "title"  ? title()
                 : state == "world"  ? world()
                 : state == "multiplayer" ? multiplayer()
                                          : banner();
  f.ai = &ai_fixture(state);
  f.characters = en::overlay::test::characters_fixture(state);  // Characters › Named NPCs (characters_fixture.hpp)
  f.types = en::overlay::test::types_fixture(state);            // Characters › NPC types (types_fixture.hpp)
  f.content = en::overlay::test::content_fixture(state);        // Content packs (content_fixture.hpp)
  f.calls = en::overlay::test::calls_fixture(state);            // the session's model calls (calls_fixture.hpp)
  f.payloads = en::overlay::test::payloads_fixture(state);      // AI › Payloads (calls_fixture.hpp)
  f.perf = en::overlay::test::perf_fixture(state);              // System › Performance (system_fixture.hpp)
  f.traces = en::overlay::test::traces_fixture(state);          // System › Traces (system_fixture.hpp)
  f.workshop = en::overlay::test::workshop_fixture(state);      // Tools › Workshop (workshop_fixture.hpp)
  f.memory = en::overlay::test::memory_fixture(state);          // the memory pages (memory_fixture.hpp)
  f.pools = pools_fixture(state);                               // AI › Models and servers' Combat lines card
  f.voice = en::overlay::test::voice_fixture(state);            // Voice › Text-to-speech (voice_fixture.hpp)
  f.samples = en::overlay::test::samples_fixture(state);        // Voice › Voice samples (samples_fixture.hpp)
  f.search_model = en::overlay::test::search_fixture(state);    // Behaviour › Awareness' search model
  return f;
}

const char* const kAiTopics[] = {"ai.status",
                                 "providers",
                                 "ai.where",
                                 "ai.budgets",
                                 "ai.pools",
                                 "selftest",
                                 "space.state",
                                 "ai.choices.providers",
                                 "usage"};

json frame(const std::string& text) { return json::parse(text); }

std::string cmd(const json& args, std::string_view name = "settings.set", int id = 7) {
  return json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", id}, {"name", name}, {"args", args}}.dump();
}

std::string sub(std::string_view topic) {
  return json{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
}

std::vector<json> collect(Space& s, const SpaceFacts& f, std::uint64_t now) {
  std::vector<std::string> frames;
  s.collect(f, now, frames);
  std::vector<json> out;
  for (const std::string& t : frames) out.push_back(json::parse(t));
  return out;
}

// Every string in a body: none holds a path's or an address's marks (PV1 to PV8, PAGES §4.9).
bool clean(const json& j) {
  if (j.is_string()) {
    const std::string s = j.get<std::string>();
    return s.find('\\') == std::string::npos && s.find(":/") == std::string::npos &&
           s.find("127.0.0.1") == std::string::npos && s.find("AppData") == std::string::npos;
  }
  if (j.is_array() || j.is_object()) {
    for (const json& v : j) {
      if (!clean(v)) return false;
    }
  }
  return true;
}

}  // namespace

TEST_CASE("space: a switch is on the pages of a build that does something with it, and there alone (O261, O267, O286)") {
  const auto row = [](const Described& d, const std::string& key) {
    const json settings = json::parse(d.settings);
    for (const json& s : settings["settings"]) {
      if (s["key"] == key) return s["help"].get<std::string>();
    }
    return std::string();
  };
  // The pages without one switch's row, and without a section that held nothing else.
  const auto without = [](const std::string& pages, const std::string& key) {
    json whole = json::parse(pages);
    std::size_t taken = 0;
    for (json& p : whole["pages"]) {
      if (!p.contains("sections")) continue;
      json& sections = p["sections"];
      for (std::size_t i = sections.size(); i-- > 0;) {
        if (!sections[i].contains("blocks")) continue;
        json& blocks = sections[i]["blocks"];
        const std::size_t before = taken;
        for (std::size_t b = blocks.size(); b-- > 0;) {
          if (blocks[b].value("kind", "") != "settings") continue;
          json& keys = blocks[b]["keys"];
          for (std::size_t k = keys.size(); k-- > 0;) {
            if (keys[k] == key) keys.erase(k), ++taken;
          }
          if (keys.empty()) blocks.erase(b);
        }
        if (taken != before && blocks.empty()) sections.erase(i);
      }
    }
    CHECK(taken == 1);
    return whole;
  };
  // What the page Acts says of the cost of what is said; `put` in its place, where given.
  const auto cost = [](json& pages, const char* put = nullptr) {
    for (json& p : pages["pages"]) {
      if (p["id"] != "behaviour.acts") continue;
      for (json& section : p["sections"]) {
        if (section["id"] != "now") continue;
        json& text = section["blocks"][0]["props"]["text"];
        if (put != nullptr) text = put;
        return text.get<std::string>();
      }
    }
    return std::string();
  };
  const Does all{.talk = GameTalk::Speaks, .turns = true, .answers = true, .buys = true};
  struct One {
    const char* key;
    Does lacks;
  };
  const One ones[] = {{"features.game_talks", {.talk = GameTalk::None, .turns = true, .answers = true, .buys = true}},
                      {"features.turns", {.talk = GameTalk::Speaks, .answers = true, .buys = true}},
                      {"features.game_answers", {.talk = GameTalk::Speaks, .turns = true, .buys = true}},
                      {"features.buy_here", {.talk = GameTalk::Speaks, .turns = true, .answers = true}}};
  for (const bool closed : {false, true}) {
    CAPTURE(closed);
    const Described whole = described(closed, all), none = described(closed, Does{});
    CHECK(whole.pages == std::string(closed ? off_game_pages() : space_pages()));
    CHECK(whole.settings == std::string(settings_description()));
    CHECK(json::parse(none.settings)["settings"].size() + std::size(ones) ==
          json::parse(whole.settings)["settings"].size());
    for (const One& one : ones) {
      const std::string key = one.key;
      CAPTURE(key);
      // A build that leaves the thing alone names it nowhere, and lacks nothing else.
      const Described lacks = described(closed, one.lacks);
      CHECK(row(lacks, key).empty());
      CHECK(lacks.pages.find(key) == std::string::npos);
      CHECK_FALSE(Space(lacks.settings).has_setting(key));
      json rest = without(whole.pages, key), said = json::parse(lacks.pages);
      // Only a build that can choose in the game for the player says what that may cost them.
      const std::string costs = cost(said);
      CHECK((costs.find("for good") != std::string::npos) == one.lacks.answers);
      CHECK((costs.find("nothing you say can cost you") != std::string::npos) == !one.lacks.answers);
      if (!one.lacks.answers) cost(rest, costs.c_str());
      CHECK(said == rest);
      CHECK(json::parse(lacks.settings)["settings"].size() + 1 == json::parse(whole.settings)["settings"].size());
      CHECK(row(none, key).empty());
      CHECK(none.pages.find(key) == std::string::npos);
      CHECK(Space(whole.settings).values().at(key) == false);  // off until the player turns it on
    }
    // The one that chooses says beforehand that it doesn't ask again.
    CHECK(row(whole, "features.game_answers").find("some choices are for good") != std::string::npos);
    // And so does the one that buys; with it off, what "Buy" does then is told too.
    CHECK(row(whole, "features.buy_here").find("doesn't ask again") != std::string::npos);
    CHECK(row(whole, "features.buy_here").find("Off, the button opens the shop") != std::string::npos);
    // One that only tries the game's own talk says so, and what goes to the model all the same.
    Does tries = all;
    tries.talk = GameTalk::Tries;
    const Described dry = described(closed, tries);
    CHECK(dry.pages == whole.pages);
    CHECK(row(dry, ones[0].key).find("only tries") != std::string::npos);
    for (const Described* d : {&dry, &whole}) {
      CHECK(row(*d, ones[0].key).find("go to the AI model you use for dialogue") != std::string::npos);
    }
  }
}

TEST_CASE("space: the page data as generated: EldenNet's id, the slice's increment, every topic built here") {
  const json pages = json::parse(space_pages());
  const json settings = json::parse(settings_description());
  CHECK(pages["space"] == "eldennet");
  CHECK(settings["schema"]["number"] == 2);
  CHECK(settings["schema"]["hash"].get<std::string>().size() == 16);
  std::vector<std::string> ids;
  for (const json& p : pages["pages"]) {
    ids.push_back(p["id"].get<std::string>());
    // Every page ships in the increment registered or an earlier one (D173): Home and System in 0.1, AI in 0.2, the
    // memory pages in 0.3. A page for a later version is tagged instead, and there from the start.
    if (!p.contains("tag")) CHECK(p["increment"].get<std::string>() <= std::string(kIncrement));
  }
  CHECK(ids == std::vector<std::string>{"home", "system.status", "system.performance", "system.traces", "system.logs",
                                        "settings.general", "settings.interface", "setup", "settings.developer", "ai.models",
                                        "ai.payloads", "characters.journey", "characters.named",
                                        "characters.types", "history.events",
                                        "history.conversations", "history.memories", "history.world",
                                        "encyclopedia",
                                        "content", "behaviour.conversation", "behaviour.speaking",
                                        "behaviour.awareness", "behaviour.reactions", "behaviour.pacing",
                                        "tools.monitor", "tools.report", "tools.workshop", "docs", "ai.director",
                                        "voice.tts", "voice.samples", "voice.custom", "voice.stt", "map",
                                        "behaviour.acts"});
  // The pages for later versions (the owner's G7): tagged, and with no control of any kind, only words and links.
  std::vector<std::string> later;
  for (const json& p : pages["pages"]) {
    if (!p.contains("tag")) continue;
    later.push_back(p["id"].get<std::string>());
    CHECK(p["tag"] == "wip");
    CHECK_FALSE(p.contains("increment"));  // GraceUI: one or the other
    CHECK(p.value("actions", json::array()).empty());
    CHECK_FALSE(p.contains("tabs"));
    CHECK(p["description"].get<std::string>().find("version") != std::string::npos);  // says when
    for (const json& sec : p["sections"]) {
      for (const json& b : sec["blocks"]) CHECK(b.value("component", std::string()) == "statement");
    }
  }
  CHECK(later == std::vector<std::string>{"ai.director", "voice.stt", "map", "behaviour.acts"});
  // The rail holds PAGES §4.2.1's categories in their order, the slice's pages in theirs.
  std::vector<std::string> rail;
  for (const json& c : pages["categories"]) rail.push_back(c["id"].get<std::string>());
  CHECK(rail == std::vector<std::string>{"home", "ai", "voice", "characters", "map", "history", "encyclopedia", "behaviour",
                                         "system", "tools", "settings", "docs", "content"});
  // Its foot (protocol 1.10, GraceUI D248): Settings, Docs and Content packs, after every other category.
  std::vector<std::string> foot;
  for (const json& c : pages["categories"]) {
    if (c.value("foot", false)) foot.push_back(c["id"].get<std::string>());
  }
  CHECK(foot == std::vector<std::string>{"settings", "docs", "content"});
  const Space s;
  REQUIRE(s.valid());
  for (const json& t : pages["topics"]) {
    const std::string id = t["id"].get<std::string>();
    if (t["shape"] == "stream") {
      CHECK((id == "logs" || id == "workshop.events"));
    } else if (id.rfind("workshop.", 0) == 0) {
      CHECK(s.body(id, facts_of("title")).empty());  // Tools › Workshop's: nothing while Developer views are off
    } else if (t.value("family", false)) {
      CHECK(s.body(id, facts_of("title")).empty());  // a family is never published itself, only its members (D215)
    } else if (id == "encyclopedia.state") {
      CHECK(s.body(id, facts_of("title")).empty());  // no journey, so no book to open whole
      CHECK_FALSE(s.body(id, facts_of("world")).empty());
    } else {
      CHECK(s.body(id, facts_of("title")).is_object());
      CHECK_FALSE(s.body(id, facts_of("title")).empty());
    }
  }
  CHECK(pages["commands"] == json::array({"settings.set", "settings.reset", "selftest.run", "models.list",
                                          "providers.add", "providers.remove", "providers.key", "providers.use",
                                          "profile.check", "profile.save", "profile.reset", "profile.restore", "profile.draft",
                                          "report.build", "report.part", "report.save", "ai.pause", "recording.set",
                                          "memory.forget_npc", "memory.forget_journey", "memory.edit", "memory.delete", "memory.weigh",
                                          "chat.reset",
                                          "pools.prebake", "pacing.quiet", "pacing.default", "pacing.lively",
                                          "allow.save", "allow.reset", "wizard.step", "wizard.restart",
                                          "encyclopedia.whole", "logs.open", "logs.pack", "voice.try",
                                          "voice.folder", "voice.hear", "voice.use", "voice.back", "voice.again",
                                          "voice.choose", "voice.turn", "voice.take_off", "voice.part",
                                          "voice.words", "voice.remove", "voice.add", "search.fetch", "search.stop",
                                          "search.remove"}));
  // The floor's minor, GraceUI 0.2.201's (D264: register_pages refuses a newer one): 1.45's picture of a size (D543),
  // on 1.44's window for a row's words (D511), on 1.43's own things in the search at
  // the top (D508), on 1.41's window to choose from (D502), 1.40's chosen row in a form and in a drop zone (D499),
  // on 1.39's file for the browser (D464), on 1.38's example in a text setting's empty field (D448), 1.37's section
  // shown with a topic, picker on a picker's row and form field's example (D443 to D445), on 1.36's families of a row
  // and a scope (D429 to D432), 1.35's setting beside its switch (D425 to D427), 1.34's list under headings and switch
  // that asks (D409, D410), 1.33's row that opens a document (D400), 1.32's 128 topics a space (D379), 1.31's node
  // image (D370), 1.30's chains and private detail family (D368), 1.29's graph in parts (D363 to D365), 1.22's category
  // icons (D277), on 1.21's confirm_after_ms and private topics (D274), 1.20's pc_only, 1.19's share (D263), 1.18's
  // filter's own choices (D262), 1.17's browser-only page (D258), 1.16's stream's filter bar (D257), 1.15's header
  // switch (D256), 1.13's quick switches and live pages (D252), 1.12's document block, prose field and preview
  // (D251), 1.11's filter bar (D250), 1.10's foot (D248) and 1.8's sensitive marks (D221); and since the journey graph
  // (S14.3.b), 1.29's graph in parts, scoped graph and icons (D363 to D365) and 1.28's graphs (D361).
  CHECK(pages["minor"] == 45);
  CHECK(pages["finds"] == json{{"topic", "search.people"}, {"hint", "Search pages, settings and people"}});
  // GraceUI turns the whole space away when a page names that topic, and takes any word of a page's data for its name, a
  // field's too: the page lint looks at topics alone and passes such a space.
  const std::function<bool(const json&)> names_it = [&](const json& node) {
    if (node.is_structured()) return std::any_of(node.begin(), node.end(), names_it);
    return node == pages["finds"]["topic"];
  };
  CHECK_FALSE(names_it(pages["pages"]));
  // Pause AI for this session, the one quick switch of its own (GraceUI §78's form), and not sensitive: a paired device
  // may pause. The others are shortcuts to settings (PAGES §4.5), by their keys alone.
  json quick = json::array({{{"id", "pause"}, {"label", "Pause AI for this session"},
                             {"command", "ai.pause"},
                             {"state", {{"topic", "status"}, {"field", "ai_paused"}}}, {"home", "home"}}});
  for (const char* key : {"features.chat", "features.callout", "features.speak_up", "features.barks",
                          "features.npc_to_npc", "autonomy.enabled", "features.self_awareness", "features.memory",
                          "features.labels", "enabled"}) {
    quick.push_back({{"key", key}});
  }
  CHECK(pages["quick"] == quick);
  CHECK(std::find(pages["sensitive_commands"].begin(), pages["sensitive_commands"].end(), "ai.pause") ==
        pages["sensitive_commands"].end());
  // Home, Performance, Traces, Requests, Payloads, Event monitor, Workshop, the memory pages and Voice samples are live
  // (D252): their topics move by themselves; no other page is.
  std::vector<std::string> live;
  for (const json& p : pages["pages"]) {
    if (p.value("live", false)) live.push_back(p["id"].get<std::string>());
  }
  CHECK(live == std::vector<std::string>{"home", "system.performance", "system.traces", "ai.payloads",
                                         "characters.journey", "characters.named", "history.events",
                                         "history.conversations", "history.memories", "history.world",
                                         "encyclopedia", "tools.monitor", "tools.workshop", "voice.samples",
                                         "voice.custom"});
  // System's pages in PAGES §4.2.1's order, Performance and Traces after Status.
  for (const json& c : pages["categories"]) {
    if (c["id"] == "system") {
      CHECK(c["pages"] == json::array({"system.status", "system.performance", "system.traces", "system.logs"}));
    }
  }
  // GraceUI 0.2.5's checks (D183, eldennet-changes §36), met already: no topic is the server's own "pages", the id is
  // not GraceUI's reserved one, and every destructive action, a row's included, has its confirmation's text.
  CHECK(pages["space"] != "graceui");
  for (const json& t : pages["topics"]) CHECK(t["id"] != "pages");
  int uploads = 0, row_actions = 0;
  int forms = 0;
  for (const json& p : pages["pages"]) {
    for (const json& a : p.value("actions", json::array())) {
      if (a["tone"] == "destructive") CHECK_FALSE(a.value("confirm", std::string()).empty());
    }
    for (const json& sec : p.value("sections", json::array())) {
      for (const json& b : sec["blocks"]) {
        for (const json& a : b.value("row_actions", json::array())) {
          ++row_actions;
          const std::string command = a["command"].get<std::string>();
          CHECK((command == "providers.remove" || command == "providers.use" || command == "models.list" ||
                 command.starts_with("memory.") || command.starts_with("voice.") || command.starts_with("search.")));
          CHECK((a["tone"] == "destructive") == (command == "providers.remove" || command == "memory.forget_npc" ||
                                                 command == "memory.delete" || command == "voice.remove" ||
                                                 command == "search.remove"));
          CHECK(a.value("confirm", std::string()).empty() ==
                (command == "models.list" || command == "memory.edit" || command == "memory.weigh" ||
                 command == "search.fetch" || command == "search.stop" ||
                 (command.starts_with("voice.") && command != "voice.remove")));
        }
        if (b.contains("row_secret")) CHECK(b["row_secret"] == json{{"column", "key"}, {"command", "providers.key"},
                                                                    {"key", "id"}});
        if (b["kind"] == "form") {
          ++forms;
          const std::string command = b["command"].get<std::string>();
          CHECK((command == "providers.add" || command == "report.build" || command.starts_with("voice.")));
          CHECK(b.contains("key") == command.starts_with("voice."));  // about the character who is chosen
        }
        if (b["kind"] == "upload") {
          ++uploads;
          CHECK(b["command"] == "voice.add");
          CHECK_FALSE(b.contains("key"));  // for nobody yet: a voice is given to them on their own page
          CHECK(b["file_name"] == "name");
          CHECK(b["several"] == true);
        }
      }
    }
  }
  // Three on each of the two tables of Models and servers, Memories' Edit, Delete and Forget this character, eight on Voice
  // samples and four on Custom voice samples.
  CHECK(row_actions == 25);  // and three on the search model's
  CHECK(forms == 5);  // two of Voice samples: Say it, and what a file says
  CHECK(uploads == 1);
  // Home's and System's blocks on GraceUI 0.2.7's props (D185 to D187): one topic for System › Status, its own words
  // for an empty list, the log newest first.
  std::vector<std::string> topics;
  for (const json& t : pages["topics"]) topics.push_back(t["id"].get<std::string>());
  CHECK(std::find(topics.begin(), topics.end(), "system.compatibility") == topics.end());
  const auto block_of = [&](std::string_view page, std::string_view section) {
    for (const json& p : pages["pages"]) {
      if (p["id"].get<std::string>() != page) continue;
      std::vector<json> all = p.value("sections", json::array());
      for (const json& tab : p.value("tabs", json::array())) {
        for (const json& sec : tab["sections"]) all.push_back(sec);
      }
      for (const json& sec : all) {
        if (sec["id"].get<std::string>() == section) return sec["blocks"][0];
      }
    }
    return json();
  };
  CHECK(block_of("home", "problems")["props"]["empty"] == "No problems.");
  CHECK(block_of("system.logs", "log")["props"]["newest_first"] == true);
  CHECK(block_of("system.status", "versions")["props"]["field"] == "compatibility");
  CHECK(block_of("system.status", "versions")["topic"] == "system.status");
  // Each job's provider is a picker on a topic of the space's own (D193); its model's name is typed, and may stay empty.
  for (const json& s : settings["settings"]) {
    const std::string key = s["key"].get<std::string>();
    if (key.rfind("slots.", 0) != 0) continue;
    CHECK(s["type"] == "text");
    CHECK(s["default"] == "");
    CHECK(s["home"] == "ai.models");
    if (key.substr(key.rfind('.') + 1) == "provider") {
      CHECK(s["choices_from"] == "ai.choices.providers");
    } else {
      CHECK(key.substr(key.rfind('.') + 1) == "model");
      CHECK_FALSE(s.contains("choices_from"));
      CHECK(s["help"].get<std::string>().rfind("Optional: ", 0) == 0);
    }
  }
  // The cards of the side that runs the models, on the page and in First light alike: there while the player runs models
  // on it (D443); where the choice is made, and who does what, always.
  for (const char* id : {"ai.models", "setup"}) {
    std::map<std::string, json> shown;
    for (const json& p : pages["pages"]) {
      if (p["id"] != id) continue;
      std::vector<json> all = p.value("sections", json::array());
      for (const json& tab : p.value("tabs", json::array())) {
        for (const json& sec : tab["sections"]) all.push_back(sec);
      }
      for (const json& sec : all) shown[sec["id"].get<std::string>()] = sec.value("shown_with", json());
    }
    CHECK_MESSAGE((shown["cloud"] == json{{"topic", "ai.where"}, {"field", "cloud"}}), id);
    CHECK_MESSAGE((shown["another"] == json{{"topic", "ai.where"}, {"field", "cloud"}}), id);
    CHECK_MESSAGE((shown["own"] == json{{"topic", "ai.where"}, {"field", "own"}}), id);
    CHECK_MESSAGE((shown.count("where") == 1 && shown["where"].is_null()), id);
    CHECK_MESSAGE((shown.count("jobs") == 1 && shown["jobs"].is_null()), id);
  }
  // The settings topic sends the description and schema as registered, and no other.
  const json body = s.settings_body();
  CHECK(body["schema"] == settings["schema"]);
  CHECK(body["description"] == settings["settings"]);
}

TEST_CASE("space: a start stopped by EldenNet's own files asks for a fresh copy, and never blames the game's build") {
  Space s;
  REQUIRE(s.valid());
  SpaceFacts f = banner();
  f.stop = Stop::DiscoveryFailed;
  f.stop_text = "EldenNet inactive: its files for game build 3.14.15.0 are incomplete. Reinstall EldenNet, or look for "
                "an update.";
  f.settings_refused = false;
  f.stop_own_files = true;
  const json told = s.body("errors", f);
  REQUIRE(told["checks"].size() == 1);
  CHECK(told["checks"][0]["label"].get<std::string>() == f.stop_text);
  CHECK(told["checks"][0]["detail"].get<std::string>() ==
        "Close the game, start EldenNet.exe in the folder you unpacked and press Launch: it puts back what is missing.");
  const json status = s.body("system.status", f);
  CHECK(status.dump().find("not supported yet") == std::string::npos);
  CHECK(status["compatibility"]["checks"][0]["detail"].get<std::string>() == "EldenNet's files for it are incomplete");
  f.stop_own_files = false;  // it knows the build and cannot read it yet: an update mends that
  const json waits = s.body("errors", f);
  CHECK(waits["checks"][0]["detail"].get<std::string>() ==
        "Look for an update of EldenNet for this build. The game itself runs as usual.");
}

TEST_CASE("space: what is wrong with the memory is told on Home, and the memory pages say why they are empty") {
  Space s;
  REQUIRE(s.valid());
  SpaceFacts f = world();
  f.memory = nullptr;
  const auto greyed = [&](const char* page) {
    const json body = s.body("space.state", f);
    return body["greyed"].value(page, std::string());
  };
  const auto told = [&](std::string_view label) {
    const json errors = s.body("errors", f);
    for (const json& c : errors["checks"]) {
      if (c["label"].get<std::string>() == label) return c["detail"].get<std::string>();
    }
    return std::string();
  };
  const std::string off = "Memory is off for this session: the disk is full.";
  f.memory_troubles = {{off, "Free some space on the disk, then start the game again.", true}};
  CHECK(told(off) == "Free some space on the disk, then start the game again.");
  CHECK(greyed("history.memories") == off);
  CHECK(greyed("history.conversations") == off);
  // What was wrong as the file opened leaves the pages as they are.
  const std::string restored = "EldenNet's memory file was damaged, so its newest backup was restored.";
  f.memory_troubles = {{restored, "What came after that backup is lost.", false}};
  CHECK(told(restored) == "What came after that backup is lost.");
  CHECK(greyed("history.memories") == "Load a character to see this.");
  f.memory_troubles.clear();
  CHECK(told(restored).empty());
}

TEST_CASE("space: a change the config folder's files don't hold is told until they do") {
  Space s;
  REQUIRE(s.valid());
  SpaceFacts f = title();
  const auto told = [&] {
    std::vector<std::pair<std::string, std::string>> out;
    const json errors = s.body("errors", f);
    for (const json& c : errors["checks"]) {
      const std::string text = c["label"].get<std::string>();
      if (text.find("not saved") != std::string::npos) out.emplace_back(text, c["detail"].get<std::string>());
    }
    return out;
  };
  CHECK(told().empty());
  f.unsaved_keys = true;
  REQUIRE(told().size() == 1);
  CHECK(told()[0].first == "Your key is not saved: it works now, and is gone at the next start.");
  CHECK(told()[0].second == "EldenNet can't write secrets.toml: another program may hold it, or it is read-only. "
                            "EldenNet keeps trying, and this line goes once it has.");
  f.unsaved_settings = f.unsaved_providers = true;
  REQUIRE(told().size() == 1);
  CHECK(told()[0].first == "Your last changes are not saved: they work now, and are gone at the next start.");
  CHECK(told()[0].second.find("can't write settings.toml, providers.toml and secrets.toml: another program may hold "
                              "them, or they are read-only.") != std::string::npos);
  // A settings file with a problem of its own has its own line, and takes no change.
  f.unsaved_providers = f.unsaved_keys = false;
  f.settings_refused = true;
  CHECK(told().empty());
}

TEST_CASE("space: settings start at their defaults; settings.set validated at its one entry point") {
  Space s;
  REQUIRE(s.valid());
  json defaults{{"enabled", true},
                {"debug.panel", false},
                {"debug.record_sessions", false},
                {"debug.log_level", "info"},
                {"journey.pictures", 300},
                {"memory.search_model", "small"},
                {"chat.size", 100},
                {"chat.width", 35},
                {"chat.rows", 6},
                {"chat.text_size", 10},
                {"chat.opacity", 80},
                {"chat.times", true},
                {"chat.stay", false},
                {"pools.max_jobs_per_session", 0},
                {"pacing.gap_s", 2.5},
                {"pacing.group_gap_s", 8},
                {"pacing.fight_max", 6},
                {"pacing.idle_max", 2},
                {"pacing.talk_max", 4},
                {"range.talk_m", 25},
                {"range.hear_m", 20},
                {"range.fight_m", 40},
                {"features.speak_up", true},
                {"features.barks", true},
                {"features.npc_to_npc", true},
                {"autonomy.enabled", true},
                {"autonomy.period_s", 120},
                {"autonomy.with_you_s", 600},
                {"features.chat", true},
                {"features.callout", true},
                {"features.at_graces", true},
                {"features.in_doll", true},
                {"features.in_ashes", true},
                {"features.in_stone", true},
                {"features.fight_lines", true},
                {"features.game_talks", false},
                {"features.offers", true},
                {"offers.screen", "key"},
                {"offers.size", 100},
                {"offers.faces_me", true},
                {"features.game_answers", false},
                {"features.buy_here", false},
                {"features.turns", false},
                {"replies.words_max", 60},
                {"knowledge.lines", 10},
                {"features.self_awareness", true},
                {"features.status_awareness", true},
                {"features.memory", true},
                {"memory.lines", 8},
                {"features.labels", true},
                {"floating.size", 100},
                {"floating.height", 0},
                {"floating.name", false},
                {"floating.bold", false},
                {"voice.on", true},
                {"voice.volume", 80},
                {"voice.server", ""},
                {"voice.everyone", ""},
                {"voice.model", ""},
                {"voice.own", true}};
  // Reactions' forty as described: en_shell_tests holds each to the core's own default and bounds.
  const json described = json::parse(settings_description());
  int forty = 0;
  for (const json& d : described["settings"]) {
    if (d["home"] != "behaviour.reactions") continue;
    CHECK(d["key"].get<std::string>().rfind("reactions.", 0) == 0);
    defaults[d["key"].get<std::string>()] = d["default"];
    ++forty;
  }
  CHECK(forty == 40);
  defaults["ai.where"] = "cloud";
  for (const char* slot : {"dialogue", "bark_pool", "decisions", "actions", "memory"}) {
    for (const char* row : {"provider", "model"}) {
      defaults[std::string("slots.") + slot + "." + row] = "";  // each job's two rows: EldenNet's choice (GraceUI D199)
    }
  }
  CHECK(s.values() == defaults);
  s.set_value("debug.panel", true);  // as settings.toml had it at the start
  s.set_value("debug.unknown", 3);   // not one it describes: ignored
  CHECK(s.values().size() == 110);
  json body = s.settings_body();
  CHECK(body["values"]["debug.panel"] == true);
  CHECK(body["changed"] == json::array({"debug.panel"}));
  CHECK(body["description"].size() == 110);
  CHECK(body["schema"]["number"] == 2);

  const SpaceFacts f = title();
  json r = frame(s.command(cmd({{"key", "debug.log_level"}, {"value", "debug"}}), f));
  CHECK(r["t"] == "result");
  CHECK(r["space"] == "eldennet");
  CHECK(r["id"] == 7);
  CHECK(r["ok"] == true);
  CHECK_FALSE(r.contains("error"));
  auto changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "debug.log_level");
  CHECK(changes[0].value == "debug");
  CHECK(s.take_changes().empty());
  // The same value again changes nothing.
  CHECK(frame(s.command(cmd({{"key", "debug.log_level"}, {"value", "debug"}}), f))["ok"] == true);
  CHECK(s.take_changes().empty());

  const auto error_of = [&](const json& args, std::string_view name = "settings.set") {
    const json a = frame(s.command(cmd(args, name), f));
    return a.value("error", std::string("none"));
  };
  CHECK(error_of({{"key", "debug.log_level"}, {"value", "trace"}}) == "invalid_value");  // not one of its choices
  CHECK(error_of({{"key", "debug.panel"}, {"value", 1}}) == "invalid_value");           // not true or false
  CHECK(error_of({{"key", "debug.panel"}}) == "invalid_value");
  CHECK(error_of({{"key", "voice.lips"}, {"value", 80}}) == "unknown_key");  // no setting of ours
  CHECK(error_of({{"key", "debug.panel"}, {"value", true}}, "voice.sample") == "unknown_command");
  CHECK(frame(s.command("not json", f))["error"] == "bad_message");
  CHECK(s.take_changes().empty());
  auto notes = s.take_notes();
  REQUIRE(notes.size() == 8);
  CHECK(notes[0].what == SpaceNote::What::Command);
  CHECK(notes[0].topic == "settings.set");
  CHECK(notes[0].key == "debug.log_level");
  CHECK(notes[0].result == "ok");
  CHECK(notes[2].result == "invalid_value");
  CHECK(notes[5].result == "unknown_key");
  CHECK(notes[6].topic == "voice.sample");
  CHECK(notes[7].result == "bad_message");

  // While the settings file the player wrote is refused, nothing writes over it: not now, in words.
  SpaceFacts refused = f;
  refused.settings_refused = true;
  r = frame(s.command(cmd({{"key", "debug.panel"}, {"value", false}}), refused));
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"].get<std::string>().find("settings file") != std::string::npos);
  CHECK(r["detail"].get<std::string>().size() <= 256);
  CHECK(s.take_changes().empty());
}

TEST_CASE("space: a secret is held and published as its status alone, set or empty (invariant 5, PV2)") {
  const std::string description = R"({"schema":{"number":1,"hash":"0000000000000000"},"settings":[)"
                                   R"({"key":"keys.test","type":"secret","default":"","label":"A key","help":"An )"
                                   R"(invented key.","synonyms":[],"home":"home","effect":"now","availability":"live",)"
                                   R"("locked":false}]})";
  Space s(description);
  REQUIRE(s.valid());
  CHECK(s.values()["keys.test"] == "");
  CHECK(frame(s.command(cmd({{"key", "keys.test"}, {"value", "an-invented-value"}}), facts_of("title")))["ok"] == true);
  CHECK(s.values()["keys.test"] == "set");
  CHECK(s.settings_body().dump().find("an-invented-value") == std::string::npos);
  const auto changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].value == "an-invented-value");  // for the DLL to store, never to publish
  s.set_value("keys.test", "another-invented-value");
  CHECK(s.values()["keys.test"] == "set");
}

// GraceUI refuses a whole space for one number whose default is off its step (its settings store), and its page lint
// does not look; so ours is looked at here, before a preview or the game would say it.
TEST_CASE("space: every number setting's default and most are on its step, from its least") {
  const auto described = nlohmann::json::parse(en::overlay::settings_description());
  std::size_t numbers = 0;
  for (const auto& d : described.at("settings")) {
    if (!d.contains("step")) continue;
    CAPTURE(d.at("key").get<std::string>());
    ++numbers;
    const double lo = d.at("min").get<double>(), step = d.at("step").get<double>();
    const auto on_step = [&](double v) { return std::abs((v - lo) / step - std::round((v - lo) / step)) < 1e-6; };
    CHECK(step > 0.0);
    CHECK(on_step(d.at("default").get<double>()));
    CHECK(on_step(d.at("max").get<double>()));
  }
  CHECK(numbers >= 30);
}

TEST_CASE("space: settings.reset: a key at once; a page or every setting only once confirmed (D173)") {
  Space s;
  const SpaceFacts f = title();
  s.set_value("debug.panel", true);
  s.set_value("debug.record_sessions", true);
  s.set_value("debug.log_level", "debug");
  json r = frame(s.command(cmd({{"scope", "key"}, {"target", "debug.panel"}}, "settings.reset"), f));
  CHECK(r["ok"] == true);
  CHECK(s.values()["debug.panel"] == false);
  r = frame(s.command(cmd({{"scope", "page"}, {"target", "settings.developer"}}, "settings.reset"), f));
  CHECK(r["error"] == "confirm_required");
  CHECK(s.values()["debug.record_sessions"] == true);
  r = frame(s.command(cmd({{"scope", "page"}, {"target", "settings.developer"}, {"confirm", true}}, "settings.reset"),
                      f));
  CHECK(r["ok"] == true);
  CHECK(s.values()["debug.record_sessions"] == false);
  CHECK(s.values()["debug.log_level"] == "info");
  CHECK(s.take_changes().size() == 3);
  s.set_value("debug.panel", true);
  CHECK(frame(s.command(cmd({{"scope", "all"}}, "settings.reset"), f))["error"] == "confirm_required");
  CHECK(frame(s.command(cmd({{"scope", "all"}, {"confirm", true}}, "settings.reset"), f))["ok"] == true);
  CHECK(s.values()["debug.panel"] == false);
  CHECK(frame(s.command(cmd({{"scope", "key"}, {"target", "debug.none"}}, "settings.reset"), f))["error"] ==
        "unknown_key");
  CHECK(frame(s.command(cmd({{"scope", "page"}, {"target", "home"}, {"confirm", true}}, "settings.reset"), f))
            ["error"] == "invalid_value");  // a page that homes no setting
  CHECK(frame(s.command(cmd({{"scope", "everything"}}, "settings.reset"), f))["error"] == "invalid_value");
}

TEST_CASE("space: nothing is published unwatched; a state when watched, when it changes, and at its rate") {
  Space s;
  SpaceFacts f = title();
  CHECK(collect(s, f, 1000).empty());
  s.watched(sub("settings"));
  s.watched(sub("status"));
  CHECK(s.watching("status"));
  auto out = collect(s, f, 1000);
  REQUIRE(out.size() == 2);
  CHECK(out[0]["t"] == "state");
  CHECK(out[0]["topic"] == "settings");
  CHECK(out[0]["rev"] == 1);
  CHECK(out[0]["body"]["values"]["debug.log_level"] == "info");
  CHECK(out[1]["topic"] == "status");
  CHECK(out[1]["body"]["word"] == "Waiting for a character");
  CHECK(collect(s, f, 1100).empty());  // nothing changed

  // A command's change: the settings again at once, at the next revision.
  (void)s.command(cmd({{"key", "debug.log_level"}, {"value", "warn"}}), f);
  out = collect(s, f, 1150);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["topic"] == "settings");
  CHECK(out[0]["rev"] == 2);
  CHECK(out[0]["body"]["changed"] == json::array({"debug.log_level"}));

  // The status at most four times a second (GraceUI DESIGN §6.5): a change 100 ms after its last waits.
  f = world();
  CHECK(collect(s, f, 1100).empty());
  out = collect(s, f, 1260);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["body"]["word"] == "AI paused");  // the world fixture's switch
  CHECK(out[0]["rev"] == 2);

  // Watched again (another view): the newest state at once, changed or not. Unwatched: nothing more.
  s.watched(sub("status"));
  out = collect(s, f, 1300);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["rev"] == 3);
  s.unwatched(json{{"v", 1}, {"t", "unsub"}, {"space", "eldennet"}, {"id", 0}, {"topic", "status"}}.dump());
  CHECK_FALSE(s.watching("status"));
  CHECK(collect(s, banner(), 5000).empty());
  const auto notes = s.take_notes();
  REQUIRE(notes.size() == 5);
  CHECK(notes[0].what == SpaceNote::What::Watched);
  CHECK(notes[4].what == SpaceNote::What::Unwatched);
  CHECK(notes[4].topic == "status");
  s.watched("not a frame");  // a frame with no topic is passed over
  CHECK(s.take_notes().empty());
}

TEST_CASE("space: the logs stream from its oldest row held, in batches of 100, then each new row; its ring of 500") {
  Space s;
  const SpaceFacts f = title();
  for (int i = 0; i < 520; ++i) s.log_line("line n=" + std::to_string(i), 1000u * i, LogLevel::Info);
  CHECK(s.log_rows().size() == 500);
  CHECK(s.log_rows()[0]["seq"] == 21);
  CHECK(collect(s, f, 0).empty());  // unwatched
  s.watched(sub("logs"));
  auto out = collect(s, f, 600'000);
  REQUIRE(out.size() == 5);
  CHECK(out[0]["t"] == "rows");
  CHECK(out[0]["topic"] == "logs");
  CHECK(out[0]["from_seq"] == 21);
  CHECK(out[0]["dropped"] == 20);  // lost to the ring before the view watched
  CHECK(out[0]["rows"].size() == 100);
  CHECK(out[0]["rows"][0]["line"] == "line n=20");
  CHECK(out[0]["rows"][0]["time"] == "0:00:20");
  CHECK(out[0]["rows"][0]["level"] == "info");
  CHECK(out[4]["from_seq"] == 421);
  CHECK(out[4]["dropped"] == 0);
  CHECK(out[4]["rows"].back()["seq"] == 520);
  s.log_line("line n=520", 700'000, LogLevel::Info);
  CHECK(collect(s, f, 600'500).empty());  // within its second
  out = collect(s, f, 601'100);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["from_seq"] == 521);
  CHECK(out[0]["rows"].size() == 1);
  // A view that watches again gets the stream from the oldest row held.
  s.watched(sub("logs"));
  out = collect(s, f, 601'200);
  REQUIRE(out.size() == 5);
  CHECK(out[0]["from_seq"] == 22);
}

TEST_CASE("space: the words: no lamp while starting, the banner's own words, absence silent, nothing personal") {
  Space s;
  json b = s.body("status", starting());
  CHECK_FALSE(b.contains("word"));  // no lamp before EldenNet has a level (GraceUI §24 item 1)
  CHECK(b["sentence"] == "EldenNet is starting: finding what it reads in the game.");
  SpaceFacts early = starting();
  early.init = pw::InitState::None;
  CHECK(s.body("status", early)["sentence"] == "EldenNet is starting.");  // no step to name yet

  b = s.body("status", banner());
  CHECK(b["word"] == "Inactive");
  CHECK(b["tone"] == "rot");
  CHECK(b["reason"] == "EldenNet inactive: game build 3.14.15.0 not supported yet");
  CHECK(b["sentence"] == b["reason"]);  // Home says it whole; the lamp has it too
  CHECK(b["page"] == "system.status");
  const json errors = s.body("errors", banner());
  REQUIRE(errors["checks"].size() == 2);  // the failed start, and the settings file
  CHECK(errors["checks"][0]["label"] == "EldenNet inactive: game build 3.14.15.0 not supported yet");
  CHECK(errors["checks"][0]["state"] == "fail");
  CHECK(errors["checks"][1]["state"] == "warn");

  b = s.body("status", multiplayer());
  CHECK(b["word"] == "Paused online");
  CHECK(b["reason"].get<std::string>().find("online") != std::string::npos);
  SpaceFacts coop = multiplayer();  // a co-op mod loaded, the player alone: the mod is named as the cause (O230)
  coop.badge = false;
  coop.gate_why = Unclean::CoopMod;
  CHECK(s.body("status", coop)["word"] == "Off for now");  // for as long as the mod is loaded, alone or not
  CHECK(s.body("status", coop)["reason"] == "EldenNet stays off while a co-op mod is loaded.");
  CHECK(s.body("status", world())["word"] == "AI paused");
  // The lamp says what EldenNet waits for (GR89's point 7), a word each, and never "dormant".
  SpaceFacts waits = world();
  waits.ai_paused = false;
  CHECK(s.body("status", waits)["word"] == "Waiting for a model");
  CHECK(s.body("status", waits)["tone"] == "ember");
  waits.dormant = true;
  waits.where = Where::Title;
  CHECK(s.body("status", waits)["word"] == "Waiting for a character");
  waits.where = Where::Loading;
  CHECK(s.body("status", waits)["word"] == "Loading");
  waits.where = Where::World;
  waits.gate_why = Unclean::Gap;
  CHECK(s.body("status", waits)["word"] == "Checking");
  waits.gate_why = Unclean::Unread;
  CHECK(s.body("status", waits)["word"] == "Checking");
  // A world has stood for half a minute with a part of it not read: the pages say so, unless they have a surer reason.
  waits.waits_long = true;
  CHECK(s.body("status", waits)["word"] == "Still waiting");
  CHECK(s.body("status", waits)["sentence"].get<std::string>().find("System › Status says which") != std::string::npos);
  waits.dormant = false;  // the gate is open, and the clock (say) is still missing: no character can answer yet
  CHECK(s.body("status", waits)["word"] == "Still waiting");
  waits.waits_long = false;  // everything was read, and then no reading came at all
  CHECK(s.body("status", waits)["word"] != "Still waiting");
  waits.no_reading = true;
  CHECK(s.body("status", waits)["word"] == "Still waiting");
  CHECK(s.body("status", waits)["sentence"].get<std::string>().starts_with("EldenNet has had no reading of the game"));
  waits.gate_why = Unclean::NotSolo;
  waits.dormant = true;
  CHECK(s.body("status", waits)["word"] == "Paused online");
  waits.gate_why = Unclean::AntiCheat;
  CHECK(s.body("status", waits)["word"] == "Off for now");
  // A group that is off: what goes on without it, and what does not.
  SpaceFacts lost = world();
  const auto detail = [&](en::proto::Group g) {
    lost.tripped = 1ull << static_cast<unsigned>(g);
    const json b = s.body("errors", lost);
    return b["checks"][0]["detail"].get<std::string>();
  };
  CHECK(detail(en::proto::Group::Camera).starts_with("Everything else goes on."));
  CHECK(detail(en::proto::Group::Place).starts_with("No character can answer without it."));

  // Absence is silent: no GraceUI version before one is known, no build that was not read, no read groups before a
  // snapshot, no recording that was not asked for, no problems when there are none.
  SpaceFacts bare = starting();
  bare.graceui = 0;
  bare.build_known = false;
  CHECK_FALSE(s.body("status", bare).contains("items"));  // Home's is one sentence: the versions are System › Status's
  const json bare_status = s.body("system.status", bare);  // held: a range over a temporary's member would dangle
  for (const json& i : bare_status["items"]) {
    CHECK(i["label"] != "GraceUI");
    CHECK(i["label"] != "Game build");
  }
  const json title_system = s.body("system.status", title());
  CHECK(title_system.dump().find("\"Recording\"") == std::string::npos);
  CHECK(s.body("errors", title())["checks"].empty());
  // The parts and what is read of the game, one list: what stopped, what waits, then how many pass; those are folded.
  const json world_system = s.body("system.status", world());
  const json& first = world_system["checks"];
  const json& passed = world_system["passed"]["checks"];
  REQUIRE(first.size() >= 2);
  CHECK(first[0]["state"] == "fail");
  CHECK(first.back() == json{{"label", std::to_string(passed.size()) + " others pass"}, {"state", "pass"}});
  for (std::size_t i = 0; i + 1 < first.size(); ++i) CHECK(first[i]["state"] != "pass");
  // A warning is no pass: it stands with what wants a look, and nothing of the list is lost.
  SpaceFacts dropping = world();
  dropping.log_dropped = 12;
  const json warned = s.body("system.status", dropping);
  CHECK(std::count_if(warned["checks"].begin(), warned["checks"].end(), [](const json& c) {
          return c["label"] == "The log" && c["state"] == "warn" && c["detail"] == "12 lines dropped";
        }) == 1);
  CHECK(warned["passed"]["checks"].size() + 1 == passed.size());
  CHECK(warned["checks"].size() == first.size() + 1);
  std::size_t groups = 0;
  for (const json& c : passed) {
    CHECK(c["state"] == "pass");
    groups += c["detail"] == "Read, its self-test passed" ? 1 : 0;
  }
  CHECK(groups > 0);
  // A group whose place in this build was never found is off with no fault, and is not called stopped.
  SpaceFacts absent = world();
  absent.health.of(en::proto::Group::Place).state = en::proto::GroupState::Tripped;
  const json without = s.body("system.status", absent)["checks"];
  CHECK(without[0]["detail"] == "Stopped after faults");
  CHECK(without[1] == json{{"label", "Place"}, {"state", "warn"}, {"detail", "Not read on this game build"}});
  CHECK(s.body("errors", absent)["checks"] == s.body("errors", world())["checks"]);
  SpaceFacts fine = world();
  fine.tripped = 0;
  for (en::proto::GroupHealth& g : fine.health.groups) g.state = en::proto::GroupState::Ok;
  const json all = s.body("system.status", fine);
  if (all["checks"].size() == 1) CHECK(all["checks"][0]["label"].get<std::string>().rfind("All ", 0) == 0);
  // The Compatibility tab reads the same topic's `compatibility` member (GraceUI D185).
  const json compatibility = s.body("system.status", title())["compatibility"]["checks"];
  REQUIRE(compatibility.size() == 3);
  CHECK(compatibility[0]["label"] == "Game build 3.14.15.0");
  CHECK(compatibility[2]["detail"] == "EldenNet needs GraceUI 0.2.12 or later");

  for (const char* state : kStates) {
    for (const char* topic : {"status", "errors", "system.status"}) CHECK(clean(s.body(topic, facts_of(state))));
  }
}

TEST_CASE("space: L3 and L4 show as ready to talk, in their own words, not as L2 (WHY§422, §442)") {
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = world();
  f.ai = &ai;
  f.ai_paused = false;  // the world fixture's pause holds the ladder at L2: off here, as it must be to speak
  f.level = Level::Speaking;
  json b = s.body("status", f);
  CHECK(b["word"] == "Ready to talk");
  CHECK(b["tone"] == "moss");
  CHECK(b["reason"] == "EldenNet is ready: characters answer when you speak to them.");
  CHECK(b["sentence"] == b["reason"]);
  // Nothing in the way: the AI page leads with that, never with an empty line.
  CHECK(s.body("ai.status", f)["sentence"] == "Dialogue is ready: characters answer when you speak to them.");
  bool solo = false;
  const json system = s.body("system.status", f);  // held: a range over a temporary's member would dangle
  for (const json& i : system["items"]) solo = solo || i["label"] == "Offline and solo";
  CHECK(solo);

  f.level = Level::SpeakingInPart;
  b = s.body("status", f);
  CHECK(b["word"] == "Ready to talk, in part");
  CHECK(b["tone"] == "ember");
  CHECK(b["reason"] == "Characters answer when you speak to them, but part of the game EldenNet reads has stopped: System "
                       "› Status says which.");
  CHECK(s.body("ai.status", f)["sentence"] == "Dialogue is ready: characters answer when you speak to them.");

  // A part of EldenNet's own off after internal errors (ARCH R8): said on Home, and its words among the problems; with
  // conversations off nobody answers, whatever the lamp would say of the rest.
  {
    SpaceFacts p = f;
    p.part_troubles = {{"Characters form no new memories this session, after an internal error.", "Restart the game.", true}};
    CHECK(s.body("status", p)["word"] == "Ready to talk, in part");
    CHECK(s.body("status", p)["reason"] == "Characters answer when you speak to them, but part of EldenNet is off after an "
                                           "internal error: Problems, on Home, says which.");
    const auto holds = [&](const char* topic, std::string_view name, std::string_view state) {
      const json b = s.body(topic, p);  // held, for the range is over its member
      for (const json& c : b["checks"]) {
        if (c["label"] == std::string(name) && c["state"] == std::string(state)) return true;
      }
      return false;
    };
    CHECK(holds("errors", p.part_troubles[0].words, "warn"));
    CHECK(holds("system.status", "The core", "warn"));
    p.talk_off = true;
    p.part_troubles = {{"Conversations are off for this session after an internal error.", "Restart the game.", true}};
    CHECK(s.body("status", p)["word"] == "Conversations off");
    CHECK(s.body("status", p)["tone"] == "rot");
    CHECK(s.body("status", p)["reason"] ==
          "Conversations are off for this session after an internal error. Restart the game to try again.");
    CHECK(s.body("ai.status", p)["sentence"] ==
          "Dialogue is ready, but conversations are off for this session after an internal error.");
    // The core stopped whole: its banner, what to do, and the part's lamp.
    p = f;
    p.level = Level::Inactive;
    p.stop = Stop::CoreFault;
    p.stop_text = "EldenNet stopped after an internal error. Your game is not affected.";
    CHECK(s.body("status", p)["word"] == "Inactive");
    CHECK(s.body("status", p)["reason"] == std::string(p.stop_text));
    CHECK(holds("errors", p.stop_text, "fail"));
    CHECK(holds("system.status", "The core", "fail"));
  }

  // Dormant over either speaking level, as over L2; the AI pages lead with the gate's cause, not with speech.
  for (const Level l : {Level::SpeakingInPart, Level::Speaking}) {
    SpaceFacts m = multiplayer();
    m.ai = &ai;
    m.level = l;
    CHECK(s.body("status", m)["word"] == "Paused online");
    CHECK(s.body("ai.status", m)["sentence"] == "Model calls wait while you play with others online.");
  }
  // L2 keeps its words.
  f.level = Level::Observing;
  CHECK(s.body("status", f)["word"] == "Waiting for a model");
  CHECK(clean(s.body("status", f)));
}

// Every string of a body that holds `needle`, for the checks that a key, an address or a listed id is nowhere.
bool holds(const json& j, std::string_view needle) {
  if (j.is_string()) return j.get<std::string>().find(needle) != std::string::npos;
  if (j.is_array() || j.is_object()) {
    for (const json& v : j) {
      if (holds(v, needle)) return true;
    }
  }
  return false;
}

TEST_CASE("space: AI › Models and servers' topics: projections only, an address in its tables alone, absence silent") {
  const Space s;
  const SpaceFacts f = facts_of("title");
  const json providers = s.body("providers", f);
  // Two tables: the services in the cloud, and the player's own servers.
  REQUIRE(providers["services"]["rows"].size() == 1);
  REQUIRE(providers["own"]["rows"].size() == 1);
  const json& row = providers["services"]["rows"][0];
  CHECK(row["id"] == "openrouter");  // the row's key, no column of its own
  CHECK(row["name"] == "OpenRouter");
  CHECK(row["address"] == "https://router.example.invalid/api/v1");  // on this page alone (PV2)
  CHECK(row["key"] == "set");  // the row's secret (GraceUI D194): its status alone
  CHECK(row["state"] == "Answers in 0.6 s");
  CHECK(row["state_tone"] == "moss");
  CHECK(row["models"] == "214 models");
  CHECK(row["answered"] == "0:11:40");
  CHECK(row["jobs"] == "Dialogue, Combat, Target selector, Actions");
  const auto columns = [](const json& table, bool drawer) {
    std::vector<std::string> out;
    for (const json& c : table["columns"]) {
      if (c.value("drawer", false) == drawer) out.push_back(c["id"].get<std::string>());
    }
    return out;
  };
  CHECK(columns(providers["services"], false) == std::vector<std::string>{"name", "key", "state", "models"});
  CHECK(columns(providers["services"], true) == std::vector<std::string>{"address", "jobs", "answered"});
  // A server of the player's own shows its address and what it holds loaded, and no key's column while none needs one.
  const json& own = providers["own"]["rows"][0];
  CHECK(own["id"] == "lantern-box");
  CHECK(own["name"] == "Lantern box");
  CHECK(own["address"] == "http://127.0.0.1:1234/v1");
  CHECK(own["state"] == "Answers at once");
  CHECK(own["models"] == "lantern-keeper loaded, 1 more");
  CHECK(own["jobs"] == "Memory");
  CHECK(own["key"] == "none");
  CHECK(columns(providers["own"], false) == std::vector<std::string>{"name", "address", "state", "models"});
  for (const char* topic : {"ai.status", "ai.where", "ai.budgets", "selftest", "ai.choices.providers"}) {
    CHECK_FALSE(holds(s.body(topic, f), "example.invalid"));
    CHECK_FALSE(holds(s.body(topic, f), "://"));
  }
  // Which cards there are for where the player has models run.
  CHECK(s.body("ai.where", f) == json{{"cloud", true}, {"own", true}});
  CHECK(s.body("ai.where", facts_of("starting")) == json{{"cloud", true}, {"own", false}});
  // Every job's provider picker: the providers by their names, in providers.toml's order, those of the side chosen.
  CHECK(s.body("ai.choices.providers", f)["choices"] ==
        json::array({json{{"value", "openrouter"}, {"label", "OpenRouter"}},
                     json{{"value", "lantern-box"}, {"label", "Lantern box"}}}));
  AiFacts side = ai_own();
  SpaceFacts one_side = title();
  one_side.ai = &side;
  side.where = AiWhere::Own;
  CHECK(s.body("ai.choices.providers", one_side)["choices"] ==
        json::array({json{{"value", "lantern-box"}, {"label", "Lantern box"}}}));
  side.where = AiWhere::Cloud;
  CHECK(s.body("ai.choices.providers", one_side)["choices"].size() == 1);
  // A picker with nothing to choose from says what to do (GraceUI 1.37's `empty`).
  CHECK(s.body("ai.choices.providers", facts_of("starting")) ==
        json{{"choices", json::array()}, {"empty", "Paste a service's key first"}});
  side = ai_first_run();
  side.where = AiWhere::Own;
  CHECK(s.body("ai.choices.providers", one_side)["empty"] == "Add a server first");
  // The limits, every job's in one table (GR89's point 26), its rows in the jobs' order.
  const json budgets = s.body("ai.budgets", f);
  REQUIRE(budgets["rows"].size() == 4);
  CHECK(budgets["columns"].size() == 6);
  CHECK(budgets["rows"][0] == json{{"id", "dialogue"}, {"job", "Dialogue"}, {"longest", "180 tokens"},
                                   {"temperature", "0.8"}, {"first", "6 s, 10 s on a local server"}, {"whole", "20 s"},
                                   {"retries", "None"}});
  CHECK(budgets["rows"][1]["job"] == "Combat");
  CHECK(budgets["rows"][1]["first"] == "15 s");
  CHECK(budgets["rows"][2]["job"] == "Target selector");
  CHECK(budgets["rows"][2]["temperature"] == "0");
  CHECK(budgets["rows"][3]["job"] == "Memory");
  CHECK(budgets["rows"][3]["retries"] == "2");

  // GraceUI's space.state (D188): nothing greyed but at L1, where the AI pages carry the banner's words, and the memory
  // pages before a playthrough ("Load a character to see this.").
  CHECK(s.body("space.state", facts_of("world")) == json{{"greyed", json::object()}});
  CHECK(s.body("space.state", f)["greyed"].size() == 5);  // the title: the memory pages and the Encyclopedia alone
  const json greyed = s.body("space.state", facts_of("banner"))["greyed"];
  CHECK(greyed.size() == 8);  // Home and AI (PAGES §4.4), and a journey's pages: System and Settings stay usable
  CHECK(greyed["ai.models"] == "EldenNet inactive: game build 3.14.15.0 not supported yet");
  CHECK(greyed["home"] == greyed["ai.models"]);
  CHECK(greyed["ai.payloads"] == greyed["ai.models"]);
  CHECK_FALSE(greyed.contains("system.status"));
  CHECK_FALSE(greyed.contains("settings.developer"));
  SpaceFacts long_banner = facts_of("banner");
  const std::string words(300, 'w');
  long_banner.stop_text = words;
  CHECK(s.body("space.state", long_banner)["greyed"]["ai.models"].get<std::string>().size() == 200);

  // Resting models, a key refused, the gate closed online, a first run, the banner.
  const json world = s.body("providers", facts_of("world"));
  CHECK(world["services"]["rows"][0]["state"] == "Cooling down, 42 s left");
  CHECK(world["services"]["rows"][0]["state_tone"] == "ember");
  CHECK(world["services"]["rows"][1]["state"] == "Refused its key");
  CHECK(world["services"]["rows"][1]["state_tone"] == "rot");
  CHECK(world["services"]["rows"][1]["key"] == "refused");
  CHECK(s.body("ai.choices.providers", facts_of("world"))["choices"].size() == 1);  // no job's choice while refused
  CHECK(s.body("ai.status", facts_of("multiplayer"))["sentence"] ==
        "Model calls wait while you play with others online.");
  // At L1 the lead takes the banner's own words, the greyed page's one form (O95).
  CHECK(s.body("ai.status", facts_of("banner"))["sentence"] ==
        "EldenNet inactive: game build 3.14.15.0 not supported yet");
  // A first run: the service EldenNet knows waits for its key on its own row, before there is a providers file.
  const json first = s.body("providers", facts_of("starting"));
  REQUIRE(first["services"]["rows"].size() == 1);
  CHECK(first["services"]["rows"][0]["key"] == "");
  CHECK(first["services"]["rows"][0]["state"] == "Waits for its key");
  CHECK(first["services"]["rows"][0]["state_tone"] == "ember");
  CHECK(first["services"]["rows"][0]["jobs"] == "None");
  CHECK(first["own"]["rows"].empty());
  // Absence is silent: no try-out before one runs, and nothing without facts.
  CHECK(s.body("selftest", facts_of("starting")).empty());
  for (const char* topic : {"ai.status", "providers", "ai.where", "ai.budgets", "selftest"}) {
    CHECK(s.body(topic, title()).empty());
  }
}

TEST_CASE("space: how a service or a server stands, in words and the lamp's tones; the lead says what to do") {
  const Space s;
  AiFacts ai = ai_home();
  SpaceFacts f = title();
  f.ai = &ai;
  AiProvider& own = ai.providers[0];
  const auto row = [&]() {
    const json body = s.body("providers", f);  // bound first: a member of a temporary dangles (WHY§269)
    return json(body["own"]["rows"][0]);
  };
  const auto lead = [&]() { return s.body("ai.status", f)["sentence"].get<std::string>(); };
  using Stands = std::pair<std::string, std::string>;
  const auto stands = [&]() { return Stands{row()["state"].get<std::string>(), row()["state_tone"].get<std::string>()}; };
  CHECK(stands() == Stands{"Answers at once", "moss"});
  own.list_ms = 1240;
  CHECK(stands() == Stands{"Answers in 1.2 s", "moss"});
  own.asked = AiStep::Running;
  CHECK(stands() == Stands{"Asking for its models", "glint"});
  own.asked = AiStep::Failed;
  own.why = AiFailure::Unreachable;
  CHECK(stands() == Stands{"Does not answer: is it switched on?", "rot"});
  CHECK(lead() == "Lantern box does not answer: is it switched on?");
  own.why = AiFailure::None;
  CHECK(stands().second == "rot");
  own.asked = AiStep::Passed;
  own.listed = 0;  // it lists nothing, and needs to list nothing
  CHECK(stands() == Stands{"Answers in 1.2 s", "moss"});
  CHECK(row()["models"] == "");
  const std::string address = own.base_url;
  own.base_url = "http://127.0.0.1:11434/v1";  // Ollama's place: it answers to the names it lists alone
  CHECK(stands() == Stands{"Answers, but it has no model yet", "ember"});
  own.base_url = address;
  own.listed = 3;
  own.loaded.clear();
  CHECK(row()["models"] == "3 models");
  own.listed = 1;
  CHECK(row()["models"] == "1 model");
  own.loaded = {"C:\\Users\\someone\\models\\invented.gguf"};  // an id with a path in it is not shown (PV5)
  CHECK(row()["models"] == "1 model");
  own.pairs_cooling = 1;
  CHECK(stands() == Stands{"A model of it is resting after failures", "ember"});
  own.pairs_cooling = 2;
  CHECK(stands().first == "2 of its models are resting after failures");
  own.pairs_cooling = 0;
  own.asked = AiStep::Waiting;
  own.answered_ms = 700'000;
  CHECK(stands() == Stands{"Answers", "moss"});  // not asked for its models, but a call of the game's got an answer
  own.answered_ms = -1;
  CHECK(stands() == Stands{"Not asked yet", "glint"});
  CHECK(row()["answered"] == "Not this session");
  // One that asks for a key: its table has the key's column from then on.
  own.key = AiKey::Rejected;
  own.key_place = AiKeyPlace::None;
  CHECK(stands() == Stands{"Asks for a key", "rot"});
  CHECK(row()["key"] == "refused");  // GraceUI D197: the field is there for one
  CHECK(s.body("providers", f)["own"]["columns"][2]["id"] == "key");
  CHECK(lead() == "Lantern box asks for a key: paste it on its row.");
  CHECK(s.body("ai.choices.providers", f)["choices"].empty());
  // A service's key, none yet or refused.
  ai = ai_ready();
  ai.providers[0].key = AiKey::Missing;
  CHECK(lead() == "OpenRouter waits for its key: paste it on its row.");
  ai.providers[0].key = AiKey::Rejected;
  CHECK(lead() == "OpenRouter refused its key: paste it again on its row.");
  ai.providers[0].key = AiKey::Set;
  ai.providers[0].asked = AiStep::Failed;
  ai.providers[0].why = AiFailure::Unreachable;
  CHECK(lead() == "OpenRouter cannot be reached: is this PC online?");

  // Nothing set up yet, on each side.
  ai = ai_first_run();
  CHECK(lead() == "Nobody can answer you yet: paste the key of a service below.");
  ai.where = AiWhere::Both;
  CHECK(lead() == "Nothing runs the models yet: paste a service's key, or add a server of your own.");
  ai.where = AiWhere::Own;
  CHECK(lead() == "No server yet: start one on this PC and it shows here, or add its address below.");
  ai.searching = true;
  CHECK(lead() == "Looking for a server on this PC.");
  // A player who turned from the cloud to their own servers: the service answers until one of theirs does.
  ai = ai_ready();
  ai.where = AiWhere::Own;
  CHECK(lead() == "No server yet: start one on this PC and it shows here, or add its address below. Until then OpenRouter answers.");
  ai.providers.push_back(lantern());
  ai.providers[1].asked = AiStep::Running;
  CHECK(lead() == "Asking Lantern box for its models. Until then OpenRouter answers.");
  // A server that answers, and nobody chosen for Dialogue.
  ai = ai_home();
  for (AiSlot& slot : ai.slots) slot.model.clear();
  CHECK(lead() == "Lantern box answers. Choose it for Dialogue under Who does what.");
  f.gate_open = false;
  ai.providers[0].asked = AiStep::Waiting;
  CHECK(lead().rfind("Your servers are asked for their models once", 0) == 0);
  // A service of the player's own, added and with no key yet; then beside a server that answers, which leads.
  f.gate_open = true;
  ai = ai_ready();
  for (AiSlot& slot : ai.slots) slot.model.clear();
  ai.providers[0].key = AiKey::Missing;
  CHECK(lead() == "OpenRouter waits for its key: paste it on its row.");
  ai.where = AiWhere::Both;
  ai.providers.push_back(lantern());
  CHECK(lead() == "Lantern box answers. Choose it for Dialogue under Who does what.");
}

TEST_CASE("space: with Dialogue ready, the lead names another job that nothing answers for, else that it is ready") {
  const Space s;
  AiFacts ai = ai_own();
  SpaceFacts f = facts_of("world");
  f.ai = &ai;
  f.level = Level::Speaking;
  f.dormant = false;
  f.ai_paused = false;
  const auto lead = [&]() { return s.body("ai.status", f)["sentence"].get<std::string>(); };
  CHECK(lead() == "Dialogue is ready: characters answer when you speak to them.");
  ai.providers[1].asked = AiStep::Failed;
  ai.providers[1].why = AiFailure::Unreachable;
  CHECK(lead() == "Lantern box does not answer: is it switched on? It does Memory.");
  ai.slots[4].fallback = "talker-small";
  ai.slots[4].fallback_provider = "openrouter";
  CHECK(lead() == "Lantern box does not answer: is it switched on? A stand-in does Memory until then.");
  ai = ai_own();
  ai.slots[1].healthy = false;
  CHECK(lead() == "Combat's provider rests after failures, and is tried again within a minute.");
  // Two jobs of one server, each named; Dialogue itself is ready.
  ai = ai_own();
  ai.slots[1].provider = "lantern-box";
  ai.slots[1].model = "combat";
  ai.slots[1].titled = true;
  ai.providers[1].key = AiKey::Rejected;
  CHECK(lead() == "Lantern box asks for a key: paste it on its row. It does Combat and Memory.");
  // A provider that refused a job's title: said with the way to give it a name, for the jobs that have none alone.
  ai.providers[1].key = AiKey::NotNeeded;
  ai.providers[1].wants_name = true;
  CHECK(lead() == "Lantern box wants a model's name: type one for Combat on AI › Models and servers, under Advanced.");
  const auto stands = [&]() { return s.body("providers", f)["own"]["rows"][0]["state"]; };
  CHECK(stands() == "Wants a model's name");
  ai.slots[1].titled = false;
  CHECK(lead() == "Dialogue is ready: characters answer when you speak to them.");
  ai.slots[0].provider = "lantern-box";
  ai.slots[0].titled = true;
  CHECK(lead() == "Lantern box wants a model's name: type one for Dialogue on AI › Models and servers, under Advanced.");
}

TEST_CASE("space: Try every job says one line for each, in seconds and in words") {
  const Space s;
  AiFacts ai = ai_own();
  SpaceFacts f = title();
  f.ai = &ai;
  const auto body = [&]() { return s.body("selftest", f); };
  const auto line = [&](std::size_t n) {
    const json b = body();
    return std::pair<std::string, std::string>{b["checks"][n]["state"].get<std::string>(),
                                               b["checks"][n]["detail"].get<std::string>()};
  };
  using Line = std::pair<std::string, std::string>;
  json b = body();
  CHECK(b["sentence"] == "Every job gets an answer.");
  REQUIRE(b["checks"].size() == 4);
  std::vector<std::string> labels;
  for (const json& c : b["checks"]) labels.push_back(c["label"].get<std::string>());
  CHECK(labels == std::vector<std::string>{"Dialogue", "Combat", "Target selector", "Memory"});
  CHECK(line(0) == Line{"pass", "First words after 0.7 s: quick enough for a conversation."});
  CHECK(line(1) == Line{"pass", "Works. These lines are written ahead, so their speed does not matter."});
  CHECK(line(2) == Line{"pass", "Answers in 0.6 s."});
  CHECK(line(3) == Line{"warn",
                        "Works, but slowly: 21 s for a few words. Characters may remember a talk late."});
  // Slow ones, a stand-in, one that failed, one that wants a model's name, one that could not be asked, one with nobody.
  std::vector<AiJob>& jobs = ai.selftest.jobs;
  jobs[0].verdict = AiVerdict::Slow;
  jobs[0].first_page_ms = 11'400;
  CHECK(line(0) == Line{"warn",
                        "First words after 11 s: replies will feel late. A smaller model or a faster server helps."});
  jobs[0].verdict = AiVerdict::Acceptable;
  jobs[0].first_page_ms = 2'100;
  CHECK(line(0) == Line{"warn", "First words after 2.1 s: a little late for a conversation."});
  jobs[2].total_ms = 2'600;
  CHECK(line(2) == Line{"warn", "Answers in 2.6 s: people wait that long before anybody answers."});
  jobs[1].stood_in = true;
  CHECK(line(1).first == "warn");
  CHECK(line(1).second.rfind("Its stand-in answered, not its model. Works.", 0) == 0);
  jobs[3].state = AiStep::Failed;
  jobs[3].why = AiFailure::None;
  CHECK(line(3) == Line{"fail",
                        "lantern-keeper answered, but not in the form asked for: choose another model for it."});
  jobs[3].model = "C:\\Users\\someone\\models\\invented.gguf";  // never shown (PV5)
  CHECK(line(3).second.rfind("Its model answered", 0) == 0);
  jobs[3].why = AiFailure::TimedOut;
  CHECK(line(3).first == "fail");
  CHECK(line(3).second.rfind("Lantern box: ", 0) == 0);
  jobs[3].why = AiFailure::BadRequest;
  CHECK(line(3).second.rfind("Lantern box: ", 0) == 0);  // its name is one the player typed
  ai.slots[4].titled = true;
  CHECK(line(3) == Line{"fail", "Lantern box wants a model's name: type one for Memory on AI › Models and servers, under "
                                "Advanced."});
  ai.slots[4].titled = false;
  jobs[2].state = AiStep::Skipped;
  jobs[2].model.clear();
  CHECK(line(2) == Line{"warn", "Has no provider yet."});
  jobs[2].model = "talker-small";
  jobs[2].provider = "openrouter";
  ai.selftest.lists[0].state = AiStep::Failed;
  ai.selftest.lists[0].why = AiFailure::KeyRefused;
  CHECK(line(2).first == "fail");
  CHECK(line(2).second.rfind("OpenRouter: ", 0) == 0);
  CHECK(body()["sentence"] == "2 of 4 jobs get an answer.");
  // While it runs.
  ai.selftest.running = true;
  jobs[3].state = AiStep::Running;
  jobs[2].state = AiStep::Waiting;
  CHECK(body()["sentence"] == "Trying every job: it takes about ten seconds.");
  CHECK(line(3) == Line{"wait", "Asking Lantern box."});
  CHECK(line(2) == Line{"wait", "Waiting for its turn."});
}

namespace {

AiRequest request(AiRequest::Kind kind, std::string id = {}) {
  AiRequest r;
  r.kind = kind;
  r.id = std::move(id);
  return r;
}

}  // namespace

TEST_CASE("space: a refused providers file says why on System › Status and Home, by its line, never its text") {
  const Space s;
  AiFacts ai = ai_ready();
  ai.files = AiFiles::Refused;
  ai.refusal = AiRefusal::PlainKey;
  ai.refusal_line = 7;
  SpaceFacts f = title();
  f.ai = &ai;
  const auto part = [&]() {  // refused, so among what stands first
    const json body = s.body("system.status", f);  // bound first: a member of a temporary dangles (WHY§269)
    for (const json& c : body["checks"]) {
      if (c["label"] == "The providers file") return c;
    }
    return json();
  };
  REQUIRE(part().is_object());
  CHECK(part()["state"] == "fail");
  CHECK(part()["detail"] == "A provider with a key uses http:// to another computer, where its key would cross the "
                            "network unencrypted: use https://, or remove its key. Correct providers.toml at line 7: "
                            "EldenNet reads it again by itself.");
  const json problems = s.body("errors", f)["checks"];
  REQUIRE(problems.size() == 1);
  CHECK(problems[0]["label"] == "Your providers file has a problem, so EldenNet calls no model.");
  CHECK(problems[0]["detail"] == part()["detail"]);
  CHECK(s.body("ai.status", f)["sentence"] ==
        "Your providers file has a problem, so EldenNet calls no model: System › Status says what.");
  const std::pair<AiRefusal, const char*> words[] = {
      {AiRefusal::Scheme, "starts with neither https:// nor http://"},
      {AiRefusal::Credentials, "holds a name or password"},
      {AiRefusal::QueryOrFragment, "has a ? or # in it"},
      {AiRefusal::PlainPublic, "neither this PC nor a private address"},
      {AiRefusal::PlainCloud, "A cloud provider's base_url uses http://"},
      {AiRefusal::Other, "something EldenNet cannot use"}};
  for (const auto& [refusal, said] : words) {
    ai.refusal = refusal;
    CHECK(part()["detail"].get<std::string>().find(said) != std::string::npos);
  }
  ai.refusal_line = 0;
  CHECK(part()["detail"].get<std::string>().find("Correct providers.toml: EldenNet reads") != std::string::npos);
  // Refused after a hand edit while the game runs: the providers as they were stay in use, and the AI pages say what
  // the AI can do with them, as before.
  ai.kept = true;
  CHECK(s.body("errors", f)["checks"][0]["label"] ==
        "Your providers file has a problem, so EldenNet keeps the providers it had.");
  CHECK(s.body("ai.status", f)["sentence"].get<std::string>().find("providers file") == std::string::npos);
  // A file read: nothing to say.
  ai.files = AiFiles::Ready;
  CHECK_FALSE(part().is_object());
  CHECK(s.body("errors", f)["checks"].empty());
}

TEST_CASE("space: the AI page's commands, each answered at once; the long ones handed to the DLL") {
  Space s;
  AiFacts ai = ai_own();
  SpaceFacts f = title();
  f.ai = &ai;
  const auto answer_of = [&](std::string_view name, const json& args = json::object()) {
    return frame(s.command(cmd(args, name), f));
  };
  using K = AiRequest::Kind;
  CHECK(answer_of("selftest.run")["ok"] == true);
  CHECK(answer_of("models.list")["ok"] == true);  // every provider
  CHECK(answer_of("models.list", {{"id", "lantern-box"}})["ok"] == true);  // Look again, on one's row
  CHECK(s.take_requests() ==
        std::vector<AiRequest>{request(K::SelfTest), request(K::ListModels), request(K::ListModels, "lantern-box")});
  // A server being asked already is no reason to refuse: the DLL lets the two of them meet.
  ai.providers[1].asked = AiStep::Running;
  CHECK(answer_of("models.list", {{"id", "lantern-box"}})["ok"] == true);
  CHECK(answer_of("selftest.run")["ok"] == true);
  (void)s.take_requests();
  ai.selftest.running = true;
  CHECK(answer_of("selftest.run")["error"] == "busy");
  CHECK(answer_of("models.list")["detail"] == "The jobs are being tried: a few seconds more.");
  ai.selftest.running = false;
  f.gate_open = false;  // only while the gate allows network (GraceUI DESIGN §6.6)
  CHECK(answer_of("selftest.run")["error"] == "not_now");
  CHECK(answer_of("models.list")["error"] == "not_now");
  f.gate_open = true;
  ai.providers[0].key = AiKey::Missing;
  CHECK(answer_of("models.list", {{"id", "openrouter"}})["detail"] == "OpenRouter waits for its key: paste it first.");
  CHECK(answer_of("models.list", {{"id", "nobody"}})["detail"] == "It can be asked once it has its key.");
  ai.providers.clear();
  CHECK(answer_of("selftest.run")["detail"] == "Paste a service's key, or add a server, first.");
  ai.where = AiWhere::Own;
  CHECK(answer_of("selftest.run")["detail"] == "Add a server first.");
  ai.files = AiFiles::Refused;
  CHECK(answer_of("models.list")["detail"].get<std::string>().find("providers file") != std::string::npos);
  CHECK(s.take_requests().empty());

  // Use for every job: any provider in the list, whatever it listed, but one that waits for its key or refused it.
  ai = ai_own();
  ai.models.clear();
  ai.providers[0].suggests = false;
  CHECK(answer_of("providers.use", {{"id", "lantern-box"}})["ok"] == true);
  CHECK(answer_of("providers.use", {{"id", "openrouter"}})["ok"] == true);
  CHECK(s.take_requests() == std::vector<AiRequest>{request(K::UseForAll, "lantern-box"), request(K::UseForAll, "openrouter")});
  ai.providers[0].key = AiKey::Rejected;
  CHECK(answer_of("providers.use", {{"id", "openrouter"}})["detail"] ==
        "OpenRouter refused its key: paste it again on its row first.");
  CHECK(answer_of("providers.use", {{"id", "nobody"}})["error"] == "not_now");
  ai.selftest.running = true;
  CHECK(answer_of("providers.use", {{"id", "lantern-box"}})["detail"] == "The jobs are being tried: a few seconds more.");
  CHECK(s.take_requests().empty());

  // Remove on a row: destructive, so confirmed (D173, D192); also one that jobs use, which then go to another.
  ai = ai_own();
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}})["error"] == "confirm_required");
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}, {"confirm", "yes"}})["error"] == "confirm_required");
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}, {"confirm", true}})["ok"] == true);
  CHECK(s.take_requests() == std::vector<AiRequest>{request(K::Remove, "openrouter")});
  CHECK(answer_of("providers.remove", {{"id", "nobody"}, {"confirm", true}})["detail"] == "It is not in your list any more.");
  CHECK(answer_of("providers.remove", {{"confirm", true}})["error"] == "not_now");
  ai.selftest.running = true;
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}, {"confirm", true}})["error"] == "not_now");
  ai = ai_first_run();
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}, {"confirm", true}})["detail"] ==
        "There is nothing to remove: it has no key yet.");
  ai = ai_own();

  // Inactive, no call goes out, in the banner's own words; what only changes the player's own files is taken, and while
  // EldenNet starts too, once it has read them (the owner's first evening: Add did nothing).
  f.level = Level::Inactive;
  f.gate_open = false;
  f.stop_text = "EldenNet inactive: an invented reason";
  CHECK(answer_of("selftest.run")["detail"] == "EldenNet inactive: an invented reason");
  CHECK(answer_of("models.list")["detail"] == "EldenNet inactive: an invented reason");
  CHECK(s.take_requests().empty());
  f.level = Level::Starting;
  CHECK(answer_of("selftest.run")["detail"] == "EldenNet is still starting.");
  for (const Level level : {Level::Inactive, Level::Starting}) {
    CAPTURE(static_cast<int>(level));
    f.level = level;
    CHECK(answer_of("providers.add", {{"base_url", "http://127.0.0.1:8080/v1/chat/completions"}})["ok"] == true);
    CHECK(answer_of("providers.use", {{"id", "lantern-box"}})["ok"] == true);
    CHECK(answer_of("providers.remove", {{"id", "lantern-box"}, {"confirm", true}})["ok"] == true);
    CHECK(answer_of("providers.key", {{"id", "openrouter"}, {"value", "invented"}})["ok"] == true);
    const std::vector<AiRequest> taken = s.take_requests();
    REQUIRE(taken.size() == 4);
    CHECK(taken[0].base_url == "http://127.0.0.1:8080/v1");
  }
  f.ai = nullptr;
  f.level = Level::Observing;
  CHECK(answer_of("providers.add")["error"] == "not_now");
  CHECK(s.take_requests().empty());

  // An argument of the wrong type is refused, and changes nothing.
  f.ai = &ai;
  CHECK(answer_of("settings.set", {{"key", 3}, {"value", "x"}})["error"] == "invalid_value");
  CHECK(answer_of("providers.key", {{"id", 3}, {"value", 4}})["error"] == "invalid_value");
  CHECK(s.take_requests().empty());
  CHECK(s.take_changes().empty());
}

TEST_CASE("space: a provider of one's own from the form: its name and base URL checked here, refusals in words") {
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = title();
  f.ai = &ai;
  const auto add = [&](const json& name, const json& url) {
    return frame(s.command(cmd({{"name", name}, {"base_url", url}}, "providers.add"), f));
  };
  json r = add(" Lantern box ", " http://127.0.0.1:1234/v1/ ");
  CHECK(r["ok"] == true);
  std::vector<AiRequest> taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::AddOwn);
  CHECK(taken[0].name == "Lantern box");
  CHECK(taken[0].id.empty());  // the DLL makes it, never of the address
  CHECK(taken[0].base_url == "http://127.0.0.1:1234/v1");
  CHECK(taken[0].local);
  // An address as the player has it, and no name: the DLL gives it one.
  CHECK(frame(s.command(cmd({{"base_url", "127.0.0.1:1234"}}, "providers.add"), f))["ok"] == true);
  CHECK(add("", "http://127.0.0.1:11434/api/chat")["ok"] == true);
  CHECK(add("", "https://models.example.invalid/v1/chat/completions")["ok"] == true);
  taken = s.take_requests();
  REQUIRE(taken.size() == 3);
  CHECK(taken[0].base_url == "http://127.0.0.1:1234/v1");
  CHECK(taken[0].name.empty());
  CHECK(taken[1].base_url == "http://127.0.0.1:11434/v1");
  CHECK(taken[2].base_url == "https://models.example.invalid/v1");
  r = add("far.cloud", "https://models.example.invalid/api/v1");
  CHECK(r["ok"] == true);
  taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK_FALSE(taken[0].local);
  // A server on another PC of the home network, by its private address (O98 (a)): a local one, which takes no key.
  // The IPv4 one is built from its numbers, so that no file holds a home network's address as text (the sweep).
  CHECK(add("other-pc", "http://[fd00::20]:1234/v1")["ok"] == true);
  const std::string home_v4 = "http://" + std::to_string(192) + "." + std::to_string(168) + ".1.20:1234/v1";
  CHECK(add("other-pc-2", home_v4)["ok"] == true);
  taken = s.take_requests();
  REQUIRE(taken.size() == 2);
  CHECK(taken[0].local);
  CHECK(taken[0].base_url == "http://[fd00::20]:1234/v1");
  CHECK(taken[1].local);

  const auto refusal = [&](const json& name, const json& url) {
    const json a = add(name, url);
    CHECK(a["error"] == "invalid_value");
    return a.value("detail", std::string());
  };
  CHECK(refusal(std::string(41, 'a'), "https://models.example.invalid/v1") == "A name is at most 40 letters long.");
  CHECK(refusal("openrouter", "https://models.example.invalid/v1") == "One is already called that: choose another name.");
  CHECK(refusal("Mine", "https://router.example.invalid/api/v1/") == "OpenRouter is at that address already.");
  CHECK(refusal("box", "") == "Give its address, such as 127.0.0.1:1234 or https://api.example.com/v1.");
  CHECK(refusal("box", "ftp://models.example.invalid/v1").rfind("An address starts with https://", 0) == 0);
  CHECK(refusal("box", "https://someone:secret@models.example.invalid/v1").rfind("An address holds no name", 0) == 0);
  CHECK(refusal("box", "https://models.example.invalid/v1?key=1") ==
        "An address ends before any ? or #.");
  CHECK(refusal("box", "https://models.example.invalid:99999/v1").find("port") != std::string::npos);
  CHECK(refusal("box", "https://models example/v1").find("character") != std::string::npos);
  CHECK(refusal("box", "http://192.0.2.7:1234/v1") ==
        "http:// goes only to this PC, or to another PC of your home by its numbers (such as those your router shows), "
        "not its name. For a service on the internet, give its https:// address.");
  CHECK(refusal("box", "http://storeroom.invalid:1234/v1").rfind("http:// goes only to this PC", 0) == 0);  // a name
  CHECK(refusal("box", "http://127.example.invalid/v1").rfind("http:// goes only to this PC", 0) == 0);
  CHECK(refusal("box", 12).rfind("Give its address", 0) == 0);
  AiFacts first = ai_first_run();  // a service EldenNet knows: its row is there for the key
  f.ai = &first;
  CHECK(refusal("", "https://router.example.invalid/api/v1") == "OpenRouter is in the list above: paste its key there.");
  f.ai = &ai;
  CHECK(s.take_requests().empty());
  // No typed name or address reaches a note (the log): only the command and its result.
  for (const SpaceNote& n : s.take_notes()) {
    CHECK(n.key.empty());
    CHECK(n.result.find("example") == std::string::npos);
  }
  // While a run goes on, not now.
  ai.selftest.running = true;
  CHECK(add("box", "https://models.example.invalid/v1")["error"] == "not_now");
}

TEST_CASE("space: a key on a provider's row: write-only, never echoed, never published; where no key may go, words") {
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = title();
  f.ai = &ai;
  // A made-up key, split so that the privacy sweep's key rule does not read the source as a real one.
  const std::string key = std::string("sk-") + "invented-0123456789abcdef";
  const auto put = [&](const std::string& id, const json& value) {
    return frame(s.command(cmd({{"id", id}, {"value", value}}, "providers.key"), f));
  };
  json r = put("openrouter", "  " + key + "\n");
  CHECK(r["ok"] == true);
  CHECK_FALSE(r.contains("body"));
  std::vector<AiRequest> taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::SetKey);
  CHECK(taken[0].id == "openrouter");
  CHECK(taken[0].key == key);  // for the DLL to store and overwrite, never to publish
  // Cleared with an empty value.
  CHECK(put("openrouter", "")["ok"] == true);
  CHECK(s.take_requests() == std::vector<AiRequest>{request(AiRequest::Kind::ClearKey, "openrouter")});
  // A service EldenNet offers takes its key before it is in the player's file: the DLL adds it with it.
  AiFacts first = ai_first_run();
  f.ai = &first;
  CHECK(put("openrouter", key)["ok"] == true);
  CHECK(put("openrouter", "")["ok"] == true);  // none to clear
  taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::SetKey);
  CHECK(taken[0].id == "openrouter");
  f.ai = &ai;
  // Refused, in words that never echo it.
  r = put("openrouter", "two words");
  CHECK(r["error"] == "invalid_value");
  CHECK(r["detail"].get<std::string>().find("two words") == std::string::npos);
  CHECK(put("openrouter", std::string(1025, 'k'))["error"] == "invalid_value");
  CHECK(put("nobody", key)["error"] == "invalid_value");
  CHECK(put("openrouter", 5)["error"] == "invalid_value");
  // Never to an address a key would reach in clear text, nor where the file keeps it in the environment.
  ai.providers[0].plain = true;
  r = put("openrouter", key);
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"].get<std::string>().find("no key") != std::string::npos);
  ai.providers[0].plain = false;
  ai.providers[0].key_place = AiKeyPlace::Env;
  CHECK(put("openrouter", key)["detail"].get<std::string>().find("environment variable") != std::string::npos);
  // A provider with no key's place (a server of one's own on this PC) takes none while its row reads Not needed
  // (GraceUI D197), and one once a call was refused for want of it; clearing none is no request.
  ai.providers[0].key_place = AiKeyPlace::None;
  ai.providers[0].key = AiKey::NotNeeded;
  r = put("openrouter", key);
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"] == "This one takes no key. If it asks for one, its row says so after Look again.");
  ai.providers[0].key = AiKey::Rejected;
  CHECK(put("openrouter", key)["ok"] == true);
  CHECK(put("openrouter", "")["ok"] == true);
  taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::SetKey);
  ai.files = AiFiles::Refused;
  CHECK(put("openrouter", key)["error"] == "not_now");
  // The key is in no frame published, no answer, no note.
  std::vector<std::string> frames;
  s.watched(sub("settings"));
  for (const char* topic : kAiTopics) s.watched(sub(topic));
  ai.files = AiFiles::Ready;
  s.collect(f, 1000, frames);
  CHECK(frames.size() == 1 + std::size(kAiTopics));
  for (const std::string& text : frames) CHECK(text.find(key) == std::string::npos);
  for (const SpaceNote& n : s.take_notes()) {
    CHECK(n.key.find(key) == std::string::npos);
    CHECK(n.result.find(key) == std::string::npos);
  }
}

TEST_CASE("space: a job's provider through settings.set is written at once, and its model's name may stay empty") {
  Space s;
  AiFacts ai = ai_own();
  SpaceFacts f = title();
  f.ai = &ai;
  std::vector<std::string> frames;
  s.collect(f, 0, frames);
  // The rows follow the facts: each job's provider now, and its model's name; the changed ones are Memory's, its pick.
  CHECK(s.values()["slots.dialogue.provider"] == "openrouter");
  CHECK(s.values()["slots.dialogue.model"] == "talker-small");  // the preset's, a real name
  CHECK(s.values()["slots.actions.provider"] == "openrouter");  // borrowed from Dialogue
  CHECK(s.values()["slots.memory.provider"] == "lantern-box");
  CHECK(s.values()["slots.memory.model"] == "lantern-keeper");
  CHECK(s.values()["ai.where"] == "both");
  const json memory_only = json::array({"ai.where", "slots.memory.provider", "slots.memory.model"});
  CHECK(s.settings_body()["changed"] == memory_only);
  const auto set = [&](const std::string& key, const json& value) {
    return frame(s.command(cmd({{"key", key}, {"value", value}}), f));
  };
  const auto reset = [&](const char* scope, const char* target) {
    return frame(s.command(cmd({{"scope", scope}, {"target", target}, {"confirm", true}}, "settings.reset"), f));
  };
  using Changes = std::vector<std::array<std::string, 3>>;
  const auto changes = [&] {  // each its key, its value and its provider
    Changes out;
    for (const Space::Change& c : s.take_changes()) out.push_back({c.key, c.value.get<std::string>(), c.provider});
    return out;
  };

  // Not one of the providers, or one whose key was refused: refused, in words. The jobs with no row have none.
  CHECK(set("slots.bark_pool.provider", "invented-nowhere")["detail"] == "That provider is not in your list: add it first.");
  CHECK(set("slots.bark_pool.provider", 5)["error"] == "invalid_value");
  ai.providers[1].key = AiKey::Rejected;
  CHECK(set("slots.bark_pool.provider", "lantern-box")["detail"] ==
        "Lantern box asks for a key: paste it on its row first.");
  ai.providers[1].key = AiKey::NotNeeded;
  for (const char* gone : {"slots.vision.provider", "slots.bark_live.provider", "slots.draft.model",
                           "slots.dialogue.fallback", "slots.dialogue.fallback_provider"}) {
    CHECK(set(gone, "openrouter")["error"] == "unknown_key");
  }
  CHECK(changes().empty());

  // A provider is all a job needs: written at once, whether or not it has listed a model, the name typed before it gone.
  ai.models.clear();
  ai.providers[1].asked = AiStep::Failed;
  CHECK(set("slots.bark_pool.provider", "lantern-box")["ok"] == true);
  CHECK(changes() == Changes{{"slots.bark_pool.model", "", "lantern-box"}});
  CHECK(s.values()["slots.bark_pool.provider"] == "lantern-box");
  CHECK(s.values()["slots.bark_pool.model"] == "");
  CHECK(set("slots.actions.provider", "lantern-box")["ok"] == true);
  CHECK(changes() == Changes{{"slots.actions.model", "", "lantern-box"}});
  // The one the job has already: nothing to write.
  CHECK(set("slots.dialogue.provider", "openrouter")["ok"] == true);
  CHECK(changes().empty());
  // The DLL takes them (a new revision): the title is no value of the row's, and the job counts as changed.
  ai.slots[1].provider = "lantern-box";
  ai.slots[1].model = "combat";
  ai.slots[1].titled = true;
  ai.slots[1].picked = true;
  ai.revision = 4;
  s.collect(f, 10, frames);
  CHECK(s.values()["slots.bark_pool.provider"] == "lantern-box");
  CHECK(s.values()["slots.bark_pool.model"] == "");
  CHECK(s.values()["slots.actions.provider"] == "openrouter");  // the facts', as long as the DLL has it so
  CHECK(s.settings_body()["changed"] == json::array({"ai.where", "slots.bark_pool.provider", "slots.memory.provider",
                                                     "slots.bark_pool.model", "slots.memory.model"}));

  // A name of the player's own, whatever the provider listed: written with the job's provider; never one like a path.
  CHECK(set("slots.bark_pool.model", "My fighters")["ok"] == true);
  CHECK(changes() == Changes{{"slots.bark_pool.model", "My fighters", "lantern-box"}});
  CHECK(set("slots.memory.model", "lantern-keeper")["ok"] == true);  // as it is
  CHECK(changes().empty());
  CHECK(set("slots.memory.model", "C:\\Users\\someone\\models\\invented.gguf")["error"] == "invalid_value");
  CHECK(set("slots.memory.model", 4)["error"] == "invalid_value");
  CHECK(set("slots.memory.model", std::string(201, 'm'))["error"] == "invalid_value");
  CHECK(changes().empty());
  // Emptied, it is the job's own title again, and the provider stays.
  CHECK(set("slots.memory.model", "")["ok"] == true);
  CHECK(changes() == Changes{{"slots.memory.model", "", "lantern-box"}});
  CHECK(s.values()["slots.memory.model"] == "");
  CHECK(s.values()["slots.memory.provider"] == "lantern-box");

  // A reset of either row, or the picker's Default, takes the job's pick away: one change, neither provider nor name. A
  // job with no pick has nothing to write.
  CHECK(reset("key", "slots.bark_pool.provider")["ok"] == true);
  CHECK(changes() == Changes{{"slots.bark_pool.model", "", ""}});
  CHECK(set("slots.memory.provider", "")["ok"] == true);
  CHECK(changes() == Changes{{"slots.memory.model", "", ""}});
  CHECK(reset("key", "slots.dialogue.model")["ok"] == true);
  CHECK(changes().empty());
  CHECK(reset("page", "ai.models")["ok"] == true);  // each job's once
  Changes all = changes();
  std::sort(all.begin(), all.end());
  CHECK(all == Changes{{"slots.bark_pool.model", "", ""}, {"slots.memory.model", "", ""}});
  ai.slots[1] = ai_ready().slots[1];
  ai.revision = 5;
  s.collect(f, 20, frames);
  CHECK(s.values()["slots.bark_pool.provider"] == "openrouter");
  CHECK(s.settings_body()["changed"] == memory_only);

  // With nobody on it, a job takes a provider first; with no provider at all, the words say to add one.
  for (AiSlot& slot : ai.slots) {
    slot.provider.clear();
    slot.model.clear();
    slot.titled = slot.picked = false;
  }
  CHECK(set("slots.dialogue.model", "My talker")["detail"] == "Choose a provider for Dialogue first.");
  ai.providers.clear();
  CHECK(set("slots.memory.model", "My keeper")["detail"] == "Add a provider first.");
  CHECK(changes().empty());
}

TEST_CASE("space: where models run through settings.set, and what a refused file holds") {
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = title();
  f.ai = &ai;
  std::vector<std::string> frames;
  s.collect(f, 0, frames);
  CHECK(s.values()["ai.where"] == "cloud");
  const auto set = [&](const std::string& key, const json& value) {
    return frame(s.command(cmd({{"key", key}, {"value", value}}), f));
  };
  std::vector<Space::Change> changes;
  // A refused settings.toml does not hold the jobs' rows; a refused providers.toml does.
  f.settings_refused = true;
  CHECK(set("slots.memory.model", "keeper-small")["ok"] == true);
  CHECK(s.take_changes().size() == 1);
  ai.files = AiFiles::Refused;
  CHECK(set("slots.memory.model", "talker-small")["error"] == "not_now");
  CHECK(frame(s.command(cmd({{"scope", "key"}, {"target", "slots.memory.model"}}, "settings.reset"), f))["error"] ==
        "not_now");
  ai.files = AiFiles::Ready;
  // Where models run: one of its three, written to providers.toml; the row then follows what the DLL has read.
  CHECK(set("ai.where", "own")["ok"] == true);
  CHECK(set("ai.where", "both")["ok"] == true);
  CHECK(set("ai.where", "elsewhere")["error"] == "invalid_value");
  CHECK(s.take_changes().size() == 2);
  f.settings_refused = false;
  ai.where = AiWhere::Own;
  ai.revision = 6;
  s.collect(f, 20, frames);
  CHECK(s.values()["ai.where"] == "own");
  ai.files = AiFiles::Refused;
  CHECK(set("ai.where", "cloud")["error"] == "not_now");
  ai.files = AiFiles::Ready;
  // A page's reset leaves it: it is the player's set-up, and only its own row's Default changes it.
  CHECK(frame(s.command(cmd({{"scope", "page"}, {"target", "ai.models"}, {"confirm", true}}, "settings.reset"), f))["ok"] ==
        true);
  for (const Space::Change& c : s.take_changes()) CHECK(c.key != "ai.where");
  CHECK(frame(s.command(cmd({{"scope", "key"}, {"target", "ai.where"}}, "settings.reset"), f))["ok"] == true);
  changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "ai.where");
  CHECK(changes[0].value == "cloud");
}

TEST_CASE("space: AI › Models and servers sets everything up on one page, and First light shows its cards again") {
  const json pages = json::parse(space_pages());
  const json settings = json::parse(settings_description());
  json models, setup;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "ai.models") models = p;
    if (p["id"] == "setup") setup = p;
  }
  REQUIRE(models.is_object());
  CHECK(models["name"] == "Models and servers");
  std::vector<std::string> ids, folded;
  for (const json& sec : models["sections"]) {
    ids.push_back(sec["id"].get<std::string>());
    if (sec.value("collapsed", false)) folded.push_back(ids.back());
  }
  CHECK(ids == std::vector<std::string>{"where", "cloud", "another", "own", "jobs", "try", "pools", "limits"});
  CHECK(folded == std::vector<std::string>{"another", "pools", "limits"});
  const auto section = [](const json& all, std::string_view id) {
    for (const json& sec : all) {
      if (sec["id"] == std::string(id)) return sec;
    }
    return json();
  };
  // Where they run, and what the AI can do now, first.
  const json where = section(models["sections"], "where");
  CHECK(where["blocks"][0] == json{{"kind", "settings"}, {"keys", json::array({"ai.where"})}});
  CHECK(where["blocks"][1]["topic"] == "ai.status");
  // The two tables: a key on its row, and what a row's buttons do.
  for (const auto& [id, field] : {std::pair{"cloud", "services"}, std::pair{"own", "own"}}) {
    const json table = section(models["sections"], id)["blocks"][0];
    CHECK(table["topic"] == "providers");
    CHECK(table["props"]["field"] == field);
    CHECK(table["row_secret"] == json{{"column", "key"}, {"command", "providers.key"}, {"key", "id"}});
    std::vector<std::string> commands;
    for (const json& a : table["row_actions"]) {
      commands.push_back(a["command"].get<std::string>());
      CHECK(a.contains("confirm") == (a["command"] != "models.list"));
    }
    CHECK(commands == std::vector<std::string>{"models.list", "providers.use", "providers.remove"});
  }
  for (const char* id : {"another", "own"}) {
    const json form = section(models["sections"], id)["blocks"].back();
    CHECK(form["kind"] == "form");
    CHECK(form["command"] == "providers.add");
    CHECK(form["fields"][0]["id"] == "base_url");  // the address alone will do
    CHECK(form["fields"][1]["id"] == "name");
  }
  // Five jobs, each its provider, in the jobs' order; the names their models may have, behind Advanced.
  json providers = json::array(), names = json::array();
  for (const char* slot : {"dialogue", "bark_pool", "decisions", "actions", "memory"}) {
    providers.push_back(std::string("slots.") + slot + ".provider");
    names.push_back(std::string("slots.") + slot + ".model");
  }
  const json jobs = section(models["sections"], "jobs");
  CHECK(jobs["blocks"] == json::array({json{{"kind", "settings"}, {"keys", providers}}}));
  CHECK(jobs["advanced"] == json::array({json{{"kind", "settings"}, {"keys", names}}}));
  const json tried_out = section(models["sections"], "try");
  CHECK(tried_out["actions"][0]["command"] == "selftest.run");
  CHECK(tried_out["blocks"][1] == json{{"kind", "component"}, {"component", "check_list"}, {"topic", "selftest"},
                                       {"props", tried_out["blocks"][1]["props"]}});
  // Combat lines: its batches per session, the pools' state and kinds, and "Write lines now" (PAGES §4.6.2), its
  // confirmation saying what it costs.
  const json pools = section(models["sections"], "pools");
  CHECK(pools["blocks"][0] == json{{"kind", "settings"}, {"keys", json::array({"features.fight_lines", "pools.max_jobs_per_session"})}});
  CHECK(pools["blocks"][1]["topic"] == "ai.pools");
  CHECK(pools["blocks"][2]["component"] == "table");
  REQUIRE(pools["actions"].size() == 1);
  CHECK(pools["actions"][0]["command"] == "pools.prebake");
  CHECK(pools["actions"][0]["confirm"].get<std::string>().find("about 200 model calls") != std::string::npos);
  CHECK(section(models["sections"], "limits")["blocks"][0]["topic"] == "ai.budgets");
  // First light's third and fourth steps are the same cards, their settings as shortcuts.
  const auto shown = [&](const json& tab, const char* id) {
    json want = section(models["sections"], id);
    for (json& b : want["blocks"]) {
      if (b["kind"] == "settings") b["kind"] = "shortcuts";
    }
    want.erase("advanced");
    CHECK_MESSAGE(section(tab["sections"], id) == want, id);
  };
  for (const char* id : {"where", "cloud", "another", "own"}) shown(setup["tabs"][2], id);
  for (const char* id : {"jobs", "try"}) shown(setup["tabs"][3], id);
  // One home per setting: every setting is in exactly one settings block of one page, and that page is its
  // home.
  std::map<std::string, int> homes;
  std::map<std::string, std::string> section_of;
  for (const json& p : pages["pages"]) {
    std::vector<json> all = p.value("sections", json::array());
    for (const json& tab : p.value("tabs", json::array())) {
      for (const json& sec : tab["sections"]) all.push_back(sec);
    }
    for (const json& sec : all) {
      std::vector<json> blocks = sec["blocks"];
      for (const json& b : sec.value("advanced", json::array())) blocks.push_back(b);
      for (const json& b : blocks) {
        if (b["kind"] != "settings") continue;
        for (const json& k : b["keys"]) {
          ++homes[k.get<std::string>()];
          section_of[k.get<std::string>()] = p["id"].get<std::string>() + "/" + sec["id"].get<std::string>();
        }
      }
    }
  }
  for (const json& s : settings["settings"]) {
    const std::string key = s["key"].get<std::string>();
    CHECK_MESSAGE(homes[key] == 1, key);
    CHECK(section_of[key].rfind(s["home"].get<std::string>() + "/", 0) == 0);
    if (key.rfind("slots.", 0) == 0) CHECK(section_of[key] == "ai.models/jobs");
  }
  CHECK(homes.size() == settings["settings"].size());
}

TEST_CASE("space: Content packs: one topic, a member per section; relative paths, lines and fixed words alone") {
  namespace pr = en::proto;
  Space s;
  // Before the first load nothing (absence is silent): an empty body, so each section shows its own words.
  CHECK(s.body("content", facts_of("starting")).empty());
  s.watched(sub("content"));
  const std::vector<json> first = collect(s, facts_of("starting"), 0);
  REQUIRE(first.size() == 1);
  CHECK(first[0]["topic"] == "content");
  CHECK(first[0]["body"] == json::object());

  const SpaceFacts title = facts_of("title");
  const json b = s.body("content", title);
  CHECK(clean(b));
  // Shipped content in one sentence: the version, the cast's counts; knowledge and rules named, never counted (SP5).
  CHECK(b["shipped"]["sentence"] == "EldenNet 0.1.0 brings 2 personas, 3 cards, what characters know and the event rules, "
                                    "written for it in its own words.");
  // Your overrides: a row a file, or a row a problem with its line and the content layer's words; the refused first.
  const json& rows = b["overrides"]["rows"];
  REQUIRE(rows.size() == 3);
  CHECK(rows[0]["file"] == "layers/persona-ferryman.toml");
  CHECK(rows[0]["state"] == "Refused");
  CHECK(rows[0]["line"] == "");  // the whole file
  CHECK(rows[1] == json{{"file", "disable.toml"}, {"state", "Loaded"}, {"line", "Line 3"},
                        {"problem", "cards[1] names no shipped card, so nothing is turned off."}});
  CHECK(rows[2] == json{{"file", "layers/persona-weaver.toml"}, {"state", "Loaded"}, {"line", ""}, {"problem", ""}});
  CHECK(b["overrides"]["columns"].size() == 4);
  // Turned off: personas and cards by id.
  CHECK(b["off"]["items"] == json::array({json{{"label", "Personas"}, {"value", "heron_watcher"}},
                                          json{{"label", "Cards"}, {"value", "salt_crier"}}}));
  // The character profiles (NPC §4.5), counted beside the personas and named when turned off; with none, no row.
  pr::ContentView cast = *title.content;
  cast.characters = 4;
  cast.off_characters = {"toll_keeper"};
  SpaceFacts with_cast = title;
  with_cast.content = &cast;
  const json wc = s.body("content", with_cast);
  CHECK(wc["shipped"]["sentence"].get<std::string>().find("2 personas, 4 character profiles, 3 cards") !=
        std::string::npos);
  CHECK(wc["off"]["items"][1] == json{{"label", "Character profiles"}, {"value", "toll_keeper"}});
  // Reloads: time, what it read, the result.
  CHECK(b["reloads"]["rows"] == json::array({json{{"time", "0:00:06"}, {"layer", "Shipped content and your overrides"},
                                                  {"result", "Loaded, with 2 warnings"}}}));

  // In the world: a reload refused, the content of the start still in use; the files waiting; one left out.
  const json w = s.body("content", facts_of("world"));
  CHECK(w["reloads"]["rows"][0] == json{{"time", "0:21:15"}, {"layer", "Your overrides"},
                                        {"result", "Refused for a problem: the content loaded before stays in use"}});
  const json& wrows = w["overrides"]["rows"];
  REQUIRE(wrows.size() == 5);
  CHECK(wrows[0] == json{{"file", "personas/ferryman.toml"}, {"state", "Refused"}, {"line", "Line 12"},
                         {"problem", "voice.cadence is longer than 60 words."}});
  CHECK(wrows[1]["state"] == "Not loaded: another file was refused");
  CHECK(wrows[4]["file"] == "drafts/old/a/b/c");
  CHECK(wrows[4]["state"] == "Not read");
  CHECK(wrows[4]["problem"] == "This folder is nested too deep: four levels are read.");
  // Every problem reads as a whole sentence, a key by its name, the file itself where no key is named.
  const auto said = [&](const char* words) {
    pr::ContentView v;
    v.revision = 1;
    v.overrides = {pr::OverrideFile{"a.toml", pr::OverrideState::Refused, {pr::ContentProblem{1, true, words}}}};
    SpaceFacts f = title;
    f.content = &v;
    return s.body("content", f)["overrides"]["rows"][0]["problem"].get<std::string>();
  };
  CHECK(said("could not be read") == "This file could not be read.");
  CHECK(said("(top): has an unknown key `x`") == "This file has an unknown key `x`.");
  CHECK(said("persona.id: must be a slug of at most 32 characters") ==
        "persona.id must be a slug of at most 32 characters.");
  CHECK(said("persona.npc_params: a param row is bound to two personas") ==
        "persona.npc_params: a param row is bound to two personas.");
  CHECK(said("is refused before it is parsed: it is too large") == "This file is refused before it is parsed: it is too large.");

  // Absence is silent: no count of nothing, no empty list; a refused start says no content is in use.
  pr::ContentView v;
  v.revision = 1;
  v.reloads = {pr::ContentReload{1'000, pr::ReloadLayer::All, false, false, 3, 0}};
  SpaceFacts f = title;
  f.content = &v;
  const json e = s.body("content", f);
  CHECK(e["shipped"]["sentence"] == "EldenNet 0.1.0 has loaded no content of its own.");
  CHECK(e["off"]["items"].empty());
  CHECK(e["overrides"]["rows"].empty());
  CHECK(e["reloads"]["rows"][0]["result"] == "Refused for 3 problems: no content is in use");
  // PV5: a path that is not relative to the folder is never shown, on any row.
  for (const char* bad : {"C:/Users/someone/x.toml", "/home/someone/x.toml", "../outside.toml", "a/../../b.toml",
                          "~/x.toml", "a\\b.toml", "personas//x.toml", "./x.toml"}) {
    CAPTURE(bad);
    CHECK_FALSE(pr::shown_path(bad));
    v.overrides = {pr::OverrideFile{bad, pr::OverrideState::Loaded, {}}};
    v.left_out = {pr::OverrideFile{bad, pr::OverrideState::LeftOut, {}}};
    const json r = s.body("content", f);
    CHECK(r["overrides"]["rows"][0]["file"] == "Other files");
    CHECK(r["overrides"]["rows"][1]["file"] == "Other files");
  }
  CHECK(pr::shown_path("layers/persona-weaver.toml"));
  CHECK(pr::shown_path("disable.toml"));
  // Read-only: the page sends no command, and its topic is the only one it reads.
  const json pages = json::parse(space_pages());
  for (const json& p : pages["pages"]) {
    if (p["id"] != "content") continue;
    CHECK_FALSE(p.contains("actions"));
    CHECK(p["category"] == "content");
    CHECK(p["increment"] == "0.2");
    for (const json& sec : p["sections"]) {
      for (const json& blk : sec["blocks"]) {
        CHECK(blk["topic"] == "content");
        CHECK_FALSE(blk.contains("row_actions"));
      }
    }
  }
}

TEST_CASE("space: the log's rows are scrubbed of a SteamID64's shape; the clock") {
  CHECK(scrubbed("steam id=76561197960287930 n=12") == "steam id=redacted n=12");
  CHECK(scrubbed("n=765611979602879301") == "n=765611979602879301");  // 18 digits: not the shape
  CHECK(scrubbed("frames=12345678901234567") == "frames=12345678901234567");
  CHECK(clock_of(0) == "0:00:00");
  CHECK(clock_of(3'723'000) == "1:02:03");
  Space s;
  s.log_line("x id=76561197960287930", 5, LogLevel::Info);
  CHECK(s.log_rows()[0]["line"] == "x id=redacted");
}

TEST_CASE("space: each log row's level is the logger's, in GraceUI D257's words, never read from its text") {
  Space s;
  s.log_line("ai_fail slot=dialogue class=server", 10, LogLevel::Error);
  s.log_line("tripped group=camera", 20, LogLevel::Warning);
  s.log_line("init state=ready", 30, LogLevel::Info);
  s.log_line("watch n=3", 40, LogLevel::Debug);
  s.log_line("step n=9", 50, LogLevel::Trace);
  // A line whose words name a level keeps the level it was written at.
  s.log_line("error warning level=error", 60, LogLevel::Info);
  s.log_line("info only", 70, LogLevel::Error);
  const json rows = s.log_rows();
  REQUIRE(rows.size() == 7);
  std::vector<std::string> levels;
  for (const json& r : rows) levels.push_back(r["level"].get<std::string>());
  CHECK(levels == std::vector<std::string>{"error", "warning", "info", "debug", "trace", "info", "error"});
  // The stream's frames carry it, with each row's seq, time and scrubbed line: what both views filter.
  s.watched(sub("logs"));
  const auto out = collect(s, title(), 1000);
  REQUIRE(out.size() == 1);
  REQUIRE(out[0]["rows"].size() == 7);
  for (std::size_t i = 0; i < 7; ++i) {
    const json& row = out[0]["rows"][i];
    CHECK(row == rows[i]);
    CHECK(row.size() == 4);  // seq, time, line, level
    CHECK(row["level"] == levels[i]);
  }
  // And the page data: Logs' log tail has the bar GraceUI D257 gives, a level filter and a search in the lines, and no
  // sort (the rows come in time's order). The filter's own choices (GraceUI D262) word the four levels v0.2 logs in the
  // owner's words (O133), in their order; a trace row, never written in v0.2, would show under All alone.
  const json pages = json::parse(space_pages());
  json tail;
  for (const json& page : pages["pages"]) {
    if (page["id"] != "system.logs") continue;
    for (const json& sec : page["sections"]) {
      for (const json& b : sec["blocks"]) {
        if (b.value("component", "") == "log_tail") tail = b;
      }
    }
  }
  CHECK(tail["topic"] == "logs");
  CHECK(tail["props"]["newest_first"] == true);
  const json choices = json::array({{{"value", "error"}, {"label", "Errors"}},
                                     {{"value", "warning"}, {"label", "Warnings"}},
                                     {{"value", "info"}, {"label", "Information"}},
                                     {{"value", "debug"}, {"label", "Details"}}});
  CHECK(tail["filter_bar"] == json{{"filters", json::array({{{"column", "level"}, {"label", "Level"},
                                                             {"choices", choices}}})},
                                   {"search", {{"columns", json::array({"line"})}, {"label", "Find in the log"}}}});
}

// ---- Docs (PAGES §4.6.9; GraceUI D251): what tools/docs/build.py bundled, checked again as GraceUI's reader checks
// it.

namespace {

std::size_t code_points(const std::string& s) {
  std::size_t n = 0;
  for (const char c : s) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
  return n;
}

// A paragraph's, an item's or a note's spans: each a {text} with one mark at most, under 2000 characters in all; each
// link's document one of the list's and its heading one of that document's (GraceUI D251's rules, and the README's).
void check_spans(const json& spans, const std::map<std::string, std::vector<std::string>>& headings) {
  REQUIRE(spans.is_array());
  REQUIRE_FALSE(spans.empty());
  std::size_t total = 0;
  for (const json& s : spans) {
    REQUIRE(s.is_object());
    const std::string text = s.at("text").get<std::string>();
    CHECK_FALSE(text.empty());
    total += code_points(text);
    CHECK(static_cast<int>(s.value("strong", false)) + static_cast<int>(s.value("code", false)) +
              static_cast<int>(s.contains("doc")) <= 1);
    if (s.contains("doc")) {
      const auto d = headings.find(s["doc"].get<std::string>());
      REQUIRE(d != headings.end());
      if (s.contains("heading")) {
        CHECK(std::find(d->second.begin(), d->second.end(), s["heading"].get<std::string>()) != d->second.end());
      }
    }
  }
  CHECK(total < 2000);
}

}  // namespace

TEST_CASE("space: Docs: a master page, its list, and each document bundled within GraceUI's limits") {
  const json pages = json::parse(space_pages());
  const json* page = nullptr;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "docs") page = &p;
  }
  REQUIRE(page != nullptr);
  CHECK((*page)["category"] == "docs");
  CHECK((*page)["increment"] == "0.2");
  CHECK((*page)["master"]["topic"] == std::string(kDocsList));
  CHECK((*page)["master"]["detail"] == std::string(kDocsFamily));
  // The list's own search, on its rows' titles and headings alone (D250): never a document's body.
  CHECK((*page)["master"]["filter_bar"] == json{{"search", {{"columns", {"title", "headings"}},
                                                             {"label", "Find a document"}}}});
  REQUIRE((*page)["sections"].size() == 1);
  CHECK((*page)["sections"][0]["blocks"] == json::array({json{{"kind", "document"}, {"topic", "docs"}}}));

  const Space s;
  const SpaceFacts f = facts_of("title");
  const json list = s.body(kDocsList, f);
  CHECK(list["columns"] == json::array({json{{"id", "title"}, {"label", "Document"}},
                                        json{{"id", "about"}, {"label", "What it is for"}}}));
  for (const json& r : list["rows"]) CHECK_FALSE(r["about"].get<std::string>().empty());
  std::vector<std::string> ids;
  for (const json& r : list["rows"]) ids.push_back(r["id"].get<std::string>());
  // PAGES §4.6.9's documents, in its order.
  CHECK(ids == std::vector<std::string>{"getting-started", "installing", "provider", "privacy", "spoilers", "keys", "voices",
                                        "troubleshooting", "writing-character", "writing-content",
                                        "licences", "about"});
  std::map<std::string, std::vector<std::string>> headings;
  for (const BundledDoc& d : bundled_docs()) {
    const json body = json::parse(d.body);
    for (const json& b : body["blocks"]) {
      if (b.contains("heading")) headings[std::string(d.id)].push_back(b["heading"].get<std::string>());
    }
    headings[std::string(d.id)];
  }
  REQUIRE(bundled_docs().size() == list["rows"].size());
  for (std::size_t i = 0; i < bundled_docs().size(); ++i) {
    const BundledDoc& d = bundled_docs()[i];
    INFO("docs/" << d.id);
    const json& row = list["rows"][i];
    CHECK(row["title"] == std::string(d.title));
    CHECK(row["headings"] == std::string(d.headings));
    // The bundled text is the body as the space writes it: nlohmann/json's form, keys sorted.
    const json body = s.body(std::string(kDocsFamily) + "/" + std::string(d.id), f);
    CHECK(body["title"] == std::string(d.title));
    if (d.id != kDocsAbout) CHECK(body.dump() == std::string(d.body));
    CHECK(d.body.size() < 64u * 1024);
    REQUIRE(body["blocks"].is_array());
    CHECK(body["blocks"].size() <= 400);
    std::vector<std::string> joined;
    for (const json& b : body["blocks"]) {
      REQUIRE(b.is_object());
      int kinds = 0;
      for (const char* k : {"heading", "paragraph", "list", "note", "code", "table"}) kinds += b.contains(k) ? 1 : 0;
      CHECK(kinds == 1);
      if (b.contains("heading")) {
        CHECK((b["level"] == 2 || b["level"] == 3));
        CHECK(code_points(b["heading"].get<std::string>()) <= 120);
        joined.push_back(b["heading"].get<std::string>());
      }
      if (b.contains("paragraph")) check_spans(b["paragraph"], headings);
      if (b.contains("note")) check_spans(b["note"], headings);
      if (b.contains("list")) {
        CHECK(b["list"].size() <= 100);
        for (const json& item : b["list"]) check_spans(item, headings);
      }
      if (b.contains("code")) CHECK(b["code"].get<std::string>().size() < 16u * 1024);
      if (b.contains("table")) {
        CHECK(b["table"]["columns"].size() <= 8);
        CHECK(b["table"]["rows"].size() <= 200);
      }
    }
    std::string words;
    for (const std::string& h : joined) words += (words.empty() ? "" : " · ") + h;
    CHECK(words == d.headings);
    // No address of any kind (PV6, invariant 6): a scheme is named ("https://"), never followed by a host; and no
    // slot left unfilled.
    const std::string text = body.dump();
    for (std::size_t at = text.find("://"); at != std::string::npos; at = text.find("://", at + 3)) {
      CHECK(std::isalnum(static_cast<unsigned char>(text[at + 3])) == 0);
    }
    CHECK(text.find("{eldennet_version}") == std::string::npos);
    CHECK(text.find("{graceui_version}") == std::string::npos);
    CHECK(text.find("{build}") == std::string::npos);
  }
  CHECK(s.body("docs/none", f).empty());  // no such document: no body
}

TEST_CASE("space: Docs: About's slots from what EldenNet knows, a row left out without its value; published once") {
  const auto about_rows = [](const json& body) {
    std::map<std::string, std::string> rows;
    for (const json& b : body["blocks"]) {
      if (!b.contains("table")) continue;
      for (const json& r : b["table"]["rows"]) rows[r["part"].get<std::string>()] = r["version"].get<std::string>();
    }
    return rows;
  };
  Space s;
  SpaceFacts f = facts_of("title");
  f.label = "0.1.0-test.1";
  CHECK(about_rows(s.body("docs/about", f)) == std::map<std::string, std::string>{
                                                   {"EldenNet", "0.1.0-test.1"}, {"GraceUI", "0.2.12"}});
  SpaceFacts unknown = f;
  unknown.graceui = 0;
  unknown.label = {};
  CHECK(about_rows(s.body("docs/about", unknown)) == std::map<std::string, std::string>{{"EldenNet", "0.1.0"}});

  // The list and a document when watched, and not again: they are bundled. About again when its slots change.
  s.watched(sub("docs.list"));
  s.watched(sub("docs/keys"));
  s.watched(sub("docs/about"));
  s.watched(sub("docs/none"));
  auto out = collect(s, f, 1000);
  std::vector<std::string> topics;
  for (const json& o : out) topics.push_back(o["topic"].get<std::string>());
  std::sort(topics.begin(), topics.end());
  CHECK(topics == std::vector<std::string>{"docs.list", "docs/about", "docs/keys"});  // never docs/none
  CHECK(collect(s, f, 2000).empty());
  f.graceui = GRACEUI_VERSION_PACK(0, 2, 44);
  out = collect(s, f, 3000);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["topic"] == "docs/about");
  CHECK(out[0]["rev"] == 2);
  CHECK(about_rows(out[0]["body"])["GraceUI"] == "0.2.44");
}

// ---- Tools › Bug report (PAGES §4.6.8; GraceUI D251; space.hpp).

TEST_CASE("space: Bug report: a form with one prose field, the preview with its command; parts in plain data") {
  const json pages = json::parse(space_pages());
  const json* page = nullptr;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "tools.report") page = &p;
  }
  REQUIRE(page != nullptr);
  CHECK((*page)["category"] == "tools");
  CHECK((*page)["increment"] == "0.2");
  REQUIRE((*page)["sections"].size() == 3);
  CHECK_FALSE((*page)["sections"][0]["description"].get<std::string>().empty());  // the caution
  CHECK((*page)["sections"][0]["blocks"][0] ==
        json{{"kind", "form"}, {"command", "report.build"}, {"submit", "Add to the report"},
             {"fields", {{{"id", "what"}, {"label", "What happened"}, {"max", 2000}, {"prose", true}}}}});
  CHECK((*page)["sections"][1]["blocks"][0] == json{{"kind", "component"}, {"component", "report_preview"},
                                                    {"topic", "report"}, {"command", "report.part"},
                                                    {"share", {{"copy", true}, {"save", "report.save"}}}});
  // GraceUI's own log files (GraceUI D282), in the owner's words (O154 (a)), with no block of their own.
  CHECK((*page)["sections"][2]["id"] == "graceui_log");
  CHECK((*page)["sections"][2]["description"] ==
        "GraceUI keeps its own log in the game's GraceUI\\user folder: graceui.log for this session and "
        "graceui-previous.log for the one before. Send them too when the menu went wrong, in game or in your browser.");
  CHECK((*page)["sections"][2]["blocks"].empty());
  // GraceUI copies by itself (D263): no command for it; its Save in game is one a paired device may never send.
  for (const json& c : pages["commands"]) CHECK(c != "report.copy");
  const json& sensitive = pages["sensitive_commands"];
  CHECK(std::find(sensitive.begin(), sensitive.end(), json("report.save")) != sensitive.end());

  Space s;
  s.log_line("boot pid=4242 dll=eldennet.dll probe_build=0 version_minor=1 version=dev", 3, LogLevel::Info);
  s.log_line("tripped group=camera", 1200400, LogLevel::Warning);
  const SpaceFacts f = facts_of("world");
  const json body = s.body("report", f);
  std::vector<std::string> ids;
  std::map<std::string, json> parts;
  for (const json& p : body["parts"]) {
    ids.push_back(p["id"].get<std::string>());
    parts[p["id"].get<std::string>()] = p;
    CHECK(p["included"] == true);
  }
  CHECK(ids == std::vector<std::string>{"versions", "state", "settings", "content", "log"});  // nothing typed yet
  CHECK(parts["versions"]["optional"] == false);
  CHECK(parts["state"]["optional"] == false);
  for (const char* id : {"settings", "content", "log"}) CHECK(parts[id]["optional"] == true);
  const auto value = [&](const std::string& part, const std::string& label) {
    for (const json& field : parts[part]["fields"]) {
      if (field["label"] == label) return field["value"].get<std::string>();
    }
    return std::string("(none)");
  };
  CHECK(value("versions", "EldenNet") == "0.1.0");
  CHECK(value("versions", "GraceUI") == "0.2.12");
  CHECK(value("versions", "Game build") == "3.14.15.0, supported");
  CHECK(value("state", "State") == "AI paused");
  CHECK(value("state", "Stopped after faults") == "The camera");
  CHECK(value("state", "Recording") == "On");
  // The settings: only those the player changed, and how many are as shipped.
  CHECK(value("settings", "Changed by you") == "(none)");
  CHECK(value("settings", "All " + std::to_string(s.values().size())) == "As shipped");
  // A text value shaped like a local address or a path is left out, as the log's are (PV5): an invented one here.
  AiFacts own = *f.ai;
  for (AiSlot& slot : own.slots) slot.picked = slot.slot == "dialogue" || slot.slot == "memory";
  SpaceFacts mine = f;
  mine.ai = &own;
  s.sync(mine);
  s.set_value("debug.log_level", "debug");
  s.set_value("slots.dialogue.model", "http://192.0.2.7:8080/v1");
  s.set_value("slots.memory.model", "C:\\models\\invented.gguf");
  const json again = s.body("report", mine);
  std::string values_now;
  for (const json& p : again["parts"]) {
    if (p["id"] != "settings") continue;
    for (const json& field : p["fields"]) {
      if (field["label"] == "Changed by you") values_now = field["value"].get<std::string>();
    }
  }
  CHECK(values_now.find("debug.log_level = \"debug\"") != std::string::npos);
  CHECK(values_now.find("chat.width") == std::string::npos);  // as shipped: counted, never listed
  CHECK(values_now.find("slots.dialogue.model = (left out)") != std::string::npos);
  CHECK(values_now.find("slots.memory.model = (left out)") != std::string::npos);
  CHECK(values_now.find("192.0.2.7") == std::string::npos);
  CHECK(values_now.find("invented.gguf") == std::string::npos);
  CHECK(value("content", "Personas") != "(none)");
  // The log's newest lines, its clock before each, in the mono face with its line breaks.
  CHECK(parts["log"]["fields"][0]["code"] == true);
  CHECK(value("log", "Newest lines").rfind("0:00:00  boot pid=4242", 0) == 0);
  CHECK(value("log", "Newest lines").find("\n0:20:00  tripped group=camera") != std::string::npos);
  CHECK(clean(body));
}

TEST_CASE("space: Bug report: what happened is kept for the preview alone; the switches; refusals in words") {
  Space s;
  s.log_line("boot pid=4242 dll=eldennet.dll probe_build=0 version_minor=1 version=dev", 3, LogLevel::Info);
  const SpaceFacts f = facts_of("title");
  for (const std::string_view topic : {"report", "status", "errors", "system.status", "settings", "content"}) {
    s.watched(sub(topic));
  }
  s.watched(sub("logs"));
  (void)collect(s, f, 1000);
  (void)s.take_notes();

  const std::string typed =
      "  The lantern keeper stopped mid-line, and the box stayed open.\r\nPressing Esc closed it. ";
  const std::string answer = s.command(cmd({{"what", typed}}, "report.build"), f);
  CHECK(frame(answer)["ok"] == true);
  CHECK(answer.find("lantern keeper") == std::string::npos);  // the answer never echoes it
  const std::vector<SpaceNote> notes = s.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].topic == "report.build");
  CHECK(notes[0].key.empty());
  CHECK(notes[0].result == "ok");
  // At once, not at the preview's rate: its words, the spaces round them taken off and the line break kept.
  auto out = collect(s, f, 1100);
  bool published = false;
  for (const json& o : out) {
    const std::string text = o.dump();
    if (o["topic"] == "report") {
      published = true;
      CHECK(o["body"]["parts"][0] ==
            json{{"id", "happened"}, {"label", "What happened"}, {"optional", false}, {"included", true},
                 {"fields", {{{"label", "In your words"},
                              {"value", "The lantern keeper stopped mid-line, and the box stayed open.\n"
                                        "Pressing Esc closed it."}}}}});
    } else {
      CHECK(text.find("lantern keeper") == std::string::npos);  // in no other topic
    }
  }
  CHECK(published);
  for (const std::string_view topic : {"status", "errors", "system.status", "settings", "content", "ai.status"}) {
    CHECK(s.body(topic, f).dump().find("lantern keeper") == std::string::npos);
  }
  CHECK(s.log_rows().dump().find("lantern keeper") == std::string::npos);

  // Scrubbed as the log is (PV5): a SteamID64's shape, a path, an address (a documentation range's, invented).
  CHECK(frame(s.command(cmd({{"what", "My id 76561197960287930, my save in C:\\Users\\Someone\\Saves, "
                                      "my server at 192.0.2.20:8080."}},
                            "report.build"),
                        f))["ok"] == true);
  const std::string shown = s.body("report", f)["parts"][0]["fields"][0]["value"].get<std::string>();
  CHECK(shown == "My id redacted, my save in redacted my server at redacted");
  // Refused, in words, the words kept as they were: over 2000 characters, or a control character.
  const json over = frame(s.command(cmd({{"what", std::string(2001, 'a')}}, "report.build"), f));
  CHECK(over["error"] == "invalid_value");
  CHECK(over["detail"] == "That is over 2000 characters: shorten it.");
  CHECK(frame(s.command(cmd({{"what", std::string(2000, 'a')}}, "report.build"), f))["ok"] == true);
  CHECK(frame(s.command(cmd({{"what", std::string("a\x01")}}, "report.build"), f))["error"] == "invalid_value");
  CHECK(frame(s.command(cmd({{"what", 12}}, "report.build"), f))["error"] == "invalid_value");
  CHECK(s.body("report", f)["parts"][0]["fields"][0]["value"] == std::string(2000, 'a'));
  // Every field sent, an empty one as "" (D251): the words cleared, the part gone.
  CHECK(frame(s.command(cmd({{"what", ""}}, "report.build"), f))["ok"] == true);
  CHECK(s.body("report", f)["parts"][0]["id"] == "versions");

  // An optional part's switch (D251): left out, then in again; the others are always in.
  CHECK(frame(s.command(cmd({{"id", "log"}, {"on", false}}, "report.part"), f))["ok"] == true);
  json parts = s.body("report", f)["parts"];
  for (const json& p : parts) CHECK(p["included"] == (p["id"] != "log"));
  const json always = frame(s.command(cmd({{"id", "versions"}, {"on", false}}, "report.part"), f));
  CHECK(always["error"] == "invalid_value");
  CHECK(always["detail"] == "That part is always in the report.");
  CHECK(frame(s.command(cmd({{"id", "log"}, {"on", "no"}}, "report.part"), f))["error"] == "invalid_value");
  CHECK(frame(s.command(cmd({{"id", "log"}, {"on", true}}, "report.part"), f))["ok"] == true);
  const json after = s.body("report", f);  // held by name: a range over a temporary's member outlives it (WHY§1212)
  for (const json& p : after["parts"]) CHECK(p["included"] == true);
  for (const SpaceNote& n : s.take_notes()) {
    CHECK(n.topic.rfind("report.", 0) == 0);
    CHECK((n.key.empty() || n.key == "log" || n.key == "versions"));
  }
}

TEST_CASE("space: Bug report: the log's tail scrubbed again, settings without secrets or paths") {
  Space s(R"({"schema": {"number": 1, "hash": "0"}, "settings": [
    {"key": "a.key", "type": "secret", "default": "", "home": "settings.developer"},
    {"key": "a.model", "type": "text", "default": "", "home": "settings.developer"},
    {"key": "a.flag", "type": "bool", "default": true, "home": "settings.developer"}]})");
  REQUIRE(s.valid());
  s.set_value("a.key", "an invented key");
  s.set_value("a.model", "C:\\Users\\Someone\\models\\lamp.gguf");
  for (int i = 0; i < 40; ++i) {
    s.log_line("tick n=" + std::to_string(i), 1000u * static_cast<unsigned>(i), LogLevel::Debug);
  }
  s.log_line("ai_change what=key name=76561197960287930 host=198.51.100.7", 50000, LogLevel::Info);
  const json parts = s.body("report", facts_of("title"))["parts"];
  std::string values, lines;
  for (const json& p : parts) {
    for (const json& field : p["fields"]) {
      if (field["label"] == "Changed by you") values = field["value"].get<std::string>();
      if (field["label"] == "Newest lines") lines = field["value"].get<std::string>();
    }
  }
  CHECK(values == "a.model = (left out)");  // never a secret, nor its status; the flag is as shipped
  CHECK(std::count(lines.begin(), lines.end(), '\n') == 29);  // the newest 30
  CHECK(lines.rfind("0:00:11  tick n=11", 0) == 0);
  CHECK(lines.substr(lines.rfind('\n') + 1) == "0:00:50  ai_change what=key name=redacted host=redacted");
  CHECK(parts.dump().find("invented key") == std::string::npos);
}

namespace {

// What the DLL knows in the tests: an invented key, name, playthrough's name and server.
class TestGuard final : public en::overlay::ReportGuard {
 public:
  [[nodiscard]] std::string masked(std::string_view text, bool typed) const override {
    std::string out(text);
    for (const auto& [word, mask] : {std::pair<std::string, std::string>{"kettle-4471-teal", "[key]"},
                                     {"Wick Lanternson", "redacted"},
                                     {"Emberly", "[the Tarnished's name]"},
                                     {"llm.lantern.example", "redacted"}}) {
      for (std::size_t at = out.find(word); at != std::string::npos; at = out.find(word)) {
        out.replace(at, word.size(), mask);
      }
    }
    typed_ = typed_ || typed;
    return out;
  }
  [[nodiscard]] bool holds_key(std::string_view text) const override {
    return text.find("kettle-4471-teal") != std::string_view::npos;
  }
  mutable bool typed_ = false;  // the player's own words were asked for as such
};

std::string share_text(const json& body) { return body.at("share").value("text", std::string()); }

}  // namespace

TEST_CASE("space: Bug report: what is shared is the parts that are in, as text; nothing before a word is typed") {
  Space s;
  s.log_line("boot pid=4242 dll=eldennet.dll probe_build=0 version_minor=1 version=dev", 3, LogLevel::Info);
  s.log_line("tripped group=camera", 1200400, LogLevel::Warning);
  SpaceFacts f = facts_of("world");
  CHECK(s.body("report", f)["share"] ==
        json{{"blocked", "Say what happened first: write it above, then press Add to the report."}});
  CHECK(frame(s.command(cmd({{"what", "The lantern keeper stopped.\nEsc closed it."}}, "report.build"), f))["ok"] == true);
  const json body = s.body("report", f);
  CHECK(body["share"]["file"] == "eldennet-report-2026-11-25.txt");
  const std::string text = share_text(body);
  CHECK(text.rfind("EldenNet bug report, 2026-11-25\n\nWhat happened\nIn your words:\nThe lantern keeper stopped.\n"
                   "Esc closed it.\n\nVersions\nEldenNet: 0.1.0\n",
                   0) == 0);
  CHECK(text.find("\nGame build: 3.14.15.0, supported\n") != std::string::npos);
  CHECK(text.find("\nSettings\nSettings file: Read\nAll ") != std::string::npos);
  CHECK(text.find("\nRecent log\nNewest lines:\n0:00:00  boot pid=4242") != std::string::npos);
  CHECK(text.substr(text.size() - 30) == "0:20:00  tripped group=camera\n");
  // Every field of the preview stands in it, and nothing else does: its lines are the title's, the labels' and theirs.
  std::size_t shown = std::string("EldenNet bug report, 2026-11-25\n").size();
  for (const json& p : body["parts"]) {
    shown += 1 + p["label"].get<std::string>().size() + 1;
    for (const json& field : p["fields"]) {
      const std::string value = field["value"].get<std::string>();
      CHECK(text.find(value + "\n") != std::string::npos);
      shown += field["label"].get<std::string>().size() + 2 + value.size() + 1;
    }
  }
  CHECK(text.size() == shown);
  CHECK(en::overlay::report_never(text).empty());
  // A part switched off is not in it.
  (void)s.command(cmd({{"id", "log"}, {"on", false}}, "report.part"), f);
  (void)s.command(cmd({{"id", "settings"}, {"on", false}}, "report.part"), f);
  const std::string less = share_text(s.body("report", f));
  CHECK(less.find("Recent log") == std::string::npos);
  CHECK(less.find("boot pid") == std::string::npos);
  CHECK(less.find("Settings") == std::string::npos);
  CHECK(less.find("\nContent\n") != std::string::npos);
  // The words cleared: nothing to share again. And without a day, as before the DLL gives one, no share at all.
  (void)s.command(cmd({{"what", ""}}, "report.build"), f);
  CHECK(s.body("report", f)["share"].contains("blocked"));
  f.today = {};
  CHECK_FALSE(s.body("report", f).contains("share"));
}

TEST_CASE("space: Bug report: Save in game goes to the DLL, one at a time, and is answered with the file's name") {
  Space s;
  const SpaceFacts f = facts_of("title");
  const json early = frame(s.command(cmd(json::object(), "report.save"), f, 7));
  CHECK(early["error"] == "not_now");
  CHECK(early["detail"] == "Say what happened first: write it above, then press Add to the report.");
  CHECK_FALSE(s.take_report_save().has_value());
  (void)s.command(cmd({{"what", "The lantern went out."}}, "report.build"), f);
  (void)s.take_notes();
  CHECK(s.command(cmd(json::object(), "report.save"), f, 8).empty());  // answered later
  const auto notes = s.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].topic == "report.save");
  CHECK(notes[0].result == "ok");
  CHECK(frame(s.command(cmd(json::object(), "report.save"), f, 9))["error"] == "busy");
  const auto save = s.take_report_save();
  REQUIRE(save.has_value());
  CHECK(save->file == "eldennet-report-2026-11-25.txt");
  CHECK(save->text == share_text(s.body("report", f)));
  CHECK_FALSE(s.take_report_save().has_value());
  CHECK(s.take_answers().empty());
  s.report_saved("eldennet-report-2026-11-25-2.txt");
  auto answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(answers[0].first == 8);
  CHECK(frame(answers[0].second)["ok"] == true);
  CHECK(frame(answers[0].second)["detail"] ==
        "Saved as eldennet-report-2026-11-25-2.txt in %APPDATA%\\EldenNet\\reports.");
  s.report_saved("again.txt");  // nothing waits: nothing said
  CHECK(s.take_answers().empty());
  // One that could not be written says so, and what to do instead.
  CHECK(s.command(cmd(json::object(), "report.save"), f, 10).empty());
  s.report_saved({});
  answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(frame(answers[0].second)["error"] == "internal");
  CHECK(frame(answers[0].second)["detail"] ==
        "It could not be saved: EldenNet cannot write to its folder. Copy the report instead.");
}

TEST_CASE("space: Logs: every log in one file through the DLL, one at a time, and what became of it") {
  Space s;
  const SpaceFacts f = facts_of("title");
  const auto said = [&s] {
    const auto answers = s.take_answers();
    REQUIRE(answers.size() == 1);
    CHECK(answers[0].first == 7);
    return frame(answers[0].second);
  };
  CHECK_FALSE(s.take_logs_pack());
  CHECK(s.command(cmd(json::object(), "logs.pack"), f, 7).empty());  // answered later
  CHECK(frame(s.command(cmd(json::object(), "logs.pack"), f, 8))["error"] == "busy");
  CHECK(s.take_logs_pack());
  CHECK_FALSE(s.take_logs_pack());
  CHECK_FALSE(s.take_folder());  // the two buttons are two
  CHECK(s.take_answers().empty());
  s.logs_packed("EldenNet-logs-0.1.0-2026-12-25-013000.7z", 9, 4'760'000);
  json r = said();
  CHECK(r["ok"] == true);
  CHECK(r["detail"] == "EldenNet-logs-0.1.0-2026-12-25-013000.7z holds 9 files, 4.5 MB packed. It is in the logs folder, "
                       "which opened on this PC.");
  s.logs_packed("EldenNet-logs-0.1.0-2026-12-25-013000.7z", 9, 1);  // nothing waits: nothing said
  CHECK(s.take_answers().empty());
  // A small one is told in KB, one file as one, and one that failed says where the logs are.
  CHECK(s.command(cmd(json::object(), "logs.pack"), f, 7).empty());
  CHECK(s.take_logs_pack());
  s.logs_packed("a.7z", 1, 900);
  CHECK(said()["detail"] == "a.7z holds 1 file, 1 KB packed. It is in the logs folder, which opened on this PC.");
  // With a test's pictures (O265): how many, and how many had no room.
  const auto of = [&](std::size_t pictures, std::size_t left) {
    CHECK(s.command(cmd(json::object(), "logs.pack"), f, 7).empty());
    CHECK(s.take_logs_pack());
    s.logs_packed("a.7z", 20, 3 << 20, {}, pictures, left);
    return said()["detail"].get<std::string>();
  };
  CHECK(of(12, 0) == "a.7z holds 20 files, 12 of them pictures from your test, 3.0 MB packed. It is in the logs folder, "
                     "which opened on this PC.");
  CHECK(of(1, 1) == "a.7z holds 20 files, 1 of them a picture from your test, 3.0 MB packed. It is in the logs folder, "
                    "which opened on this PC. 1 older picture had no room, and is in the steps folder, beside the logs "
                    "folder.");
  CHECK(s.command(cmd(json::object(), "logs.pack"), f, 7).empty());
  CHECK(s.take_logs_pack());
  s.logs_packed({}, 0, 0);
  r = said();
  CHECK(r["error"] == "internal");
  CHECK(r["detail"] == "The logs could not be packed. They are in %APPDATA%\\EldenNet\\logs.");
}

TEST_CASE("space: Logs: a page in the browser gets the archive itself, where GraceUI hands over files (D464)") {
  Space s;
  SpaceFacts f = facts_of("title");
  const auto press = [&](const char* view) {
    json c = json::parse(cmd(json::object(), "logs.pack"));
    if (view != nullptr) c["view"] = view;
    CHECK(s.command(c.dump(), f, 7).empty());
    const auto to = s.take_logs_pack();
    REQUIRE(to);
    return *to;
  };
  // The browser's alone, and with a GraceUI that has answer_file alone: else the folder, as before.
  CHECK(press("browser") == LogsTo::Folder);
  s.logs_packed({}, 0, 0);
  f.files = true;
  CHECK(press("game") == LogsTo::Folder);
  s.logs_packed({}, 0, 0);
  CHECK(press(nullptr) == LogsTo::Folder);
  s.logs_packed({}, 0, 0);
  CHECK(s.take_answers().size() == 3);
  CHECK_FALSE(s.take_file_answer());
  CHECK(press("browser") == LogsTo::Browser);
  s.logs_packed("EldenNet-logs-0.1.0-2026-12-25-013000.7z", 9, 5, {1, 2, 3, 4, 5});
  CHECK(s.take_answers().empty());  // the file carries the answer
  const auto a = s.take_file_answer();
  REQUIRE(a);
  CHECK_FALSE(s.take_file_answer());
  CHECK(a->reply == 7);
  CHECK(a->name == "EldenNet-logs-0.1.0-2026-12-25-013000.7z");
  CHECK(a->bytes == std::vector<std::uint8_t>{1, 2, 3, 4, 5});
  CHECK(frame(a->frame)["ok"] == true);
  CHECK(frame(a->frame)["detail"] ==
        "EldenNet-logs-0.1.0-2026-12-25-013000.7z holds 9 files, 1 KB packed. Your browser saves it with its downloads.");
  CHECK(frame(a->refused)["error"] == "internal");  // in its place, should GraceUI take no such file
  // One past GraceUI's bound stands in the folder, and says so; one that failed is answered as ever.
  CHECK(press("browser") == LogsTo::Browser);
  s.logs_packed("a.7z", 9, 70'000'000);
  CHECK_FALSE(s.take_file_answer());
  const auto later = s.take_answers();
  REQUIRE(later.size() == 1);
  CHECK(frame(later[0].second)["detail"] ==
        "a.7z holds 9 files, 66.7 MB packed. It is in the logs folder, which opened on this PC.");
}

TEST_CASE("space: Logs: the button opens the folder through the DLL, one at a time, and says what to send") {
  Space s;
  const SpaceFacts f = facts_of("title");
  CHECK_FALSE(s.take_folder());
  CHECK(s.command(cmd(json::object(), "logs.open"), f, 7).empty());  // answered later
  const auto notes = s.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].topic == "logs.open");
  CHECK(notes[0].result == "ok");
  CHECK(frame(s.command(cmd(json::object(), "logs.open"), f, 8))["error"] == "busy");
  CHECK(s.take_folder().value_or(FolderAsk{Folder::Voices, {}}).which == Folder::Logs);
  CHECK_FALSE(s.take_folder());
  CHECK(s.take_answers().empty());
  s.folder_opened(true);
  auto answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(answers[0].first == 7);
  CHECK(frame(answers[0].second)["ok"] == true);
  CHECK(frame(answers[0].second)["detail"] == "Opened on this PC. Send eldennet.log and launcher.log.");
  s.folder_opened(true);  // nothing waits: nothing said
  CHECK(s.take_answers().empty());
  // One that did not open says where the folder is.
  CHECK(s.command(cmd(json::object(), "logs.open"), f, 9).empty());
  CHECK(s.take_folder().value_or(FolderAsk{Folder::Voices, {}}).which == Folder::Logs);
  s.folder_opened(false);
  answers = s.take_answers();
  REQUIRE(answers.size() == 1);
  CHECK(frame(answers[0].second)["error"] == "internal");
  CHECK(frame(answers[0].second)["detail"] == "The folder didn't open. It is %APPDATA%\\EldenNet\\logs.");
}

TEST_CASE("space: Bug report: what the DLL knows is masked wherever a foreign text comes in; the last look refuses") {
  Space s;
  const TestGuard guard;
  SpaceFacts f = facts_of("world");
  f.report = &guard;
  s.log_line("ai_change what=key name=kettle-4471-teal", 50000, LogLevel::Info);
  s.log_line("ai_test host=llm.lantern.example who=Emberly", 51000, LogLevel::Info);
  s.set_value("slots.dialogue.model", "kettle-4471-teal");
  (void)s.command(cmd({{"what", "Emberly met the keeper. I am Wick Lanternson, my server llm.lantern.example, my key "
                                "kettle-4471-teal, my save \\\\nas\\Wick Lanternson\\Saves."}},
                      "report.build"),
                  f);
  CHECK(guard.typed_);
  const json body = s.body("report", f);
  const std::string all = body.dump();
  for (const char* never : {"kettle-4471", "Lanternson", "Emberly", "lantern.example", "Users"}) {
    CHECK_MESSAGE(all.find(never) == std::string::npos, never);
  }
  CHECK(share_text(body).find("[the Tarnished's name] met the keeper. I am redacted, my server redacted, my key [key],") !=
        std::string::npos);
  // The last look at the whole text, for a mistake of ours: a text of ours that holds what it never may. A part that
  // may be left out can be; one that is always in stops the report.
  f.label = "0.1.0 of C:\\build";
  CHECK(s.body("report", f)["share"] ==
        json{{"blocked", "This report cannot be shared: Versions holds a path."}});
  CHECK(frame(s.command(cmd(json::object(), "report.save"), f, 3))["detail"] ==
        "This report cannot be shared: Versions holds a path.");
  f.label = "0.1.0 at http://llm.lantern.example/v1";
  CHECK(s.body("report", f)["share"]["blocked"] == "This report cannot be shared: Versions holds an address.");
  f.label = "0.1.0 kettle-4471-teal";
  CHECK(s.body("report", f)["share"]["blocked"] == "This report cannot be shared: Versions holds a key.");
}

TEST_CASE("space: Bug report: the shapes a shared report never holds, and EldenNet's own words beside them") {
  using en::overlay::report_never;
  for (const char* path : {"C:\\Users\\Someone", "at D:/Games", "\\\\nas\\share", "/home/someone/x", "x=C:\\a",
                           "/Users/someone"}) {
    CHECK_MESSAGE(report_never(path) == "path", path);
  }
  for (const char* address : {"http://a.example", "127.0.0.1", "at 127.0.0.1:8080", "host=127.8.9.10"}) {
    CHECK_MESSAGE(report_never(address) == "address", address);
  }
  // A home network's address, by the first two of its four numbers: each range at both its ends, and what lies beside
  // it.
  const auto host = [](int a, int b) { return std::to_string(a) + "." + std::to_string(b) + ".4.21"; };
  using Two = std::pair<int, int>;
  for (const auto& [a, b] : {Two{10, 0}, Two{10, 255}, Two{172, 16}, Two{172, 31}, Two{192, 168}, Two{169, 254}}) {
    CHECK_MESSAGE(report_never("at " + host(a, b) + ":8080") == "address", host(a, b));
    CHECK_MESSAGE(report_never(host(a, b) + "00").empty(), host(a, b));  // with a last number no address has
    CHECK_MESSAGE(report_never("x" + host(a, b)).empty(), host(a, b));   // at the end of a word
  }
  for (const auto& [a, b] : {Two{9, 255}, Two{11, 0}, Two{172, 15}, Two{172, 32}, Two{192, 167}, Two{192, 169}, Two{169, 253}}) {
    CHECK_MESSAGE(report_never(host(a, b)).empty(), host(a, b));
  }
  CHECK(report_never("id 76561197960287930") == "Steam account number");
  CHECK(report_never("key sk-invented-0123456789") == "key");
  for (const char* ours : {"3.14.15.0, supported", "1.10.0.0", "1.16.1.0", "0.2.166 or later", "10.0.0", "Saved: yes",
                           "ai.models/prebake", "GraceUI\\user", "a/b", "task-force", "sk-1", "7656119796028793", ""}) {
    CHECK_MESSAGE(report_never(ours).empty(), ours);
  }
}

TEST_CASE("space: the session's model calls in figures, over Payloads' list and on Home (O239): PV4 and PV5") {
  const Space s;
  const SpaceFacts f = facts_of("world");
  // The page data: AI › Payloads has the tiles and the hour's line, then the list, whose filter bar sorts on the rows'
  // hidden keys, newest first, with no search (PV4). No page is left for the figures alone.
  const json pages = json::parse(space_pages());
  json payloads;
  for (const json& page : pages["pages"]) {
    CHECK(page["id"] != "ai.requests");
    if (page["id"] == "ai.payloads") payloads = page;
  }
  REQUIRE(payloads["sections"].size() == 2);
  CHECK(payloads["sections"][0]["blocks"] ==
        json::array({{{"kind", "component"}, {"component", "stat_tiles"}, {"topic", "usage"}},
                     {{"kind", "component"}, {"component", "computed_sentence"}, {"topic", "usage"}}}));
  const json& table = payloads["sections"][1]["blocks"][0];
  CHECK(table["topic"] == "payloads");
  CHECK(table["filter_bar"]["filters"] == json::array({{{"column", "job"}, {"label", "Job"}},
                                                       {{"column", "ended"}, {"label", "How it ended"}}}));
  std::vector<std::string> keys;
  for (const json& o : table["filter_bar"]["sort"]) keys.push_back(o["key"].get<std::string>());
  CHECK(keys == std::vector<std::string>{"at_ms", "total_ms", "first_ms", "tokens_sum"});
  CHECK_FALSE(table["filter_bar"].contains("search"));

  // The tiles, and the hour's line against the bound; cost only where a provider reported one (D18).
  const json usage = s.body("usage", f);
  REQUIRE(usage["tiles"].size() == 5);  // the hour's unasked lines are in the sentence, beside the bound
  CHECK(usage["tiles"][0] == json{{"label", "Calls"}, {"value", "31"}});
  CHECK(usage["tiles"][1] == json{{"label", "Tokens in"}, {"value", "21,480"}});
  CHECK(usage["tiles"][2] == json{{"label", "Tokens out"}, {"value", "1,322"}});
  CHECK(usage["tiles"][3] == json{{"label", "Failures"}, {"value", "3"}});
  CHECK(usage["tiles"][4] ==
        json{{"label", "Cost"}, {"value", "0.0187"}, {"unit", "for 19 calls"}});
  CHECK(usage["sentence"] ==
        "In the last hour: no calls for unasked lines, and 24 of the 600 requests EldenNet may send in an hour. The "
        "cost is in the provider's own unit.");
  // Home's one line: how many calls, and whether any failed.
  CHECK(usage["home"]["sentence"] == "31 calls to a model this session, 3 failed.");
  const auto home_of = [&](std::uint64_t made, std::uint64_t failed) {
    en::proto::CallsView v;
    v.usage.calls = made;
    v.usage.failures = failed;
    SpaceFacts x = f;
    x.calls = &v;
    return s.body("usage", x)["home"]["sentence"].get<std::string>();
  };
  CHECK(home_of(0, 0) == "No call to a model yet this session.");
  CHECK(home_of(1, 0) == "1 call to a model this session, and it worked.");
  CHECK(home_of(1, 1) == "1 call to a model this session, and it failed.");
  CHECK(home_of(2400, 0) == "2,400 calls to a model this session, none failed.");
  CHECK(home_of(4, 4) == "4 calls to a model this session, and all failed.");
  const json title_usage = s.body("usage", facts_of("title"));
  CHECK(title_usage["tiles"].size() == 4);  // no cost reported: no cost tile
  en::proto::CallsView one;
  one.usage.own_initiative_hour = 1;
  one.usage.requests_hour = 1;
  SpaceFacts g = f;
  g.calls = &one;
  CHECK(s.body("usage", g)["sentence"] == "In the last hour: 1 call for unasked lines, and 1 request sent.");  // no bound

  // No call yet (starting, at L1): an empty list, the tiles at nought, the hour's line with no bound before the
  // providers are read; and with no record at all, nothing (absence is silent).
  CHECK(s.body("payloads", facts_of("starting"))["rows"].empty());
  CHECK(s.body("payloads", facts_of("banner"))["rows"].empty());
  CHECK(s.body("usage", facts_of("banner"))["sentence"] ==
        "In the last hour: no calls for unasked lines, and no requests sent.");
  SpaceFacts bare = f;
  bare.calls = nullptr;
  CHECK(s.body("usage", bare).empty());

  // PV4 and PV5: no base URL, key, path or address in any frame, and no word of a line in the list.
  en::proto::CallsView odd = *f.calls;
  odd.rows[1].model = "C:\\Users\\someone\\models\\invented.gguf";
  odd.rows[2].model = "/home/someone/invented.gguf";
  g.calls = &odd;
  Space watching;
  watching.watched(sub("payloads"));
  watching.watched(sub("usage"));
  for (const json& out : collect(watching, g, 0)) {
    CHECK(clean(out["body"]));
    for (const char* bit : {"example.invalid", "someone", "fk-", "Recall", "The Tarnished:", "Two coins"}) {
      CHECK_FALSE(holds(out["body"], bit));
    }
  }
}

TEST_CASE("space: an opened call's payload follows the payload and the record's row of it") {
  // A page shown moves the record alone: what reached the screen joins the document then.
  en::proto::CallsView calls = *facts_of("world").calls;
  calls.rows[1].text.clear();
  SpaceFacts f = facts_of("world");
  f.calls = &calls;
  Space watching;
  watching.watched(sub("payload/18"));
  const std::vector<json> before = collect(watching, f, 0);
  REQUIRE(before.size() == 1);
  CHECK_FALSE(holds(before[0]["body"], "Shown on the screen"));
  CHECK(collect(watching, f, 1000).empty());  // nothing moved
  calls.rows[1].text = "Two coins for the crossing.";
  CHECK(collect(watching, f, 2000).empty());  // the record says so by its revision
  ++calls.revision;
  const std::vector<json> after = collect(watching, f, 3000);
  REQUIRE(after.size() == 1);
  CHECK(holds(after[0]["body"], "Shown on the screen"));
}

TEST_CASE("space: Payloads' list of the longest record fits GraceUI's frame to a page") {
  en::proto::CallsView big;
  for (std::uint64_t i = 0; i < en::proto::kCallsKeptDeveloper; ++i) {
    en::proto::CallRow r;
    r.id = 1000 - i;
    r.at_ms = 9'000'000 - i * 1000;
    r.slot = en::proto::kDialogue;
    r.speaker = std::string(64, 'b');
    r.provider = std::string(32, 'p');
    r.model = std::string(190, 'm');
    r.first_token_ms = 500;
    r.total_ms = 1500;
    r.tokens_in = 900;
    r.tokens_out = 120;
    r.outcome = en::proto::CallOutcome::Shown;
    r.text = std::string(en::proto::kCallTextMaxBytes, 't');
    big.rows.push_back(r);
  }
  SpaceFacts f = facts_of("world");
  f.calls = &big;
  Space watching;
  watching.watched(sub("payloads"));
  std::vector<std::string> frames;
  watching.collect(f, 0, frames);
  REQUIRE(frames.size() == 1);
  CHECK(frames[0].size() <= GRACEUI_FRAME_TO_PAGE_MAX);
  CHECK(frame(frames[0])["body"]["rows"].size() == en::proto::kCallsKeptDeveloper);
}

TEST_CASE("space: Pause AI: ai.pause {on} handed to the DLL at once; status.ai_paused; model calls refused while on") {
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = title();
  f.ai = &ai;
  const auto answer_of = [&](std::string_view name, const json& args = json::object()) {
    return frame(s.command(cmd(args, name), f));
  };
  // The quick switch's command (GraceUI D252): {"on": bool}, answered at once; the state follows on `status`.
  CHECK(answer_of("ai.pause", {{"on", true}})["ok"] == true);
  std::vector<AiRequest> taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::Pause);
  CHECK(taken[0].on);
  const std::vector<SpaceNote> notes = s.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].topic == "ai.pause");
  CHECK(notes[0].key == "on");
  CHECK(notes[0].result == "ok");
  // Anything but a boolean `on` is refused, {} among them (what a plain header button would send: a GraceUI before
  // 0.2.49 reads Home's header switch as one, D256).
  for (const json& bad : {json::object(), json{{"on", "yes"}}, json{{"on", 1}}, json{{"off", true}}}) {
    CHECK(answer_of("ai.pause", bad)["error"] == "invalid_value");
  }
  CHECK(s.take_requests().empty());

  // Home's header switch (GraceUI D256; eldennet-changes §82, PAGES §4.6.1's chip): the quick switch's command and
  // state, beside the quick switch, which stays; secondary, not destructive, no confirmation. Its state topic is a
  // state topic of the space's own, not a family, and its command a declared one, neither sensitive nor slow.
  const json pages = json::parse(space_pages());
  json home_page;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "home") home_page = p;
  }
  CHECK(home_page["actions"] == json::array({{{"id", "pause"}, {"label", "Pause AI"}, {"command", "ai.pause"},
                                              {"tone", "secondary"},
                                              {"state", {{"topic", "status"}, {"field", "ai_paused"}}}}}));
  CHECK(pages["quick"][0]["command"] == home_page["actions"][0]["command"]);
  CHECK(pages["quick"][0]["state"] == home_page["actions"][0]["state"]);
  for (const json& topic : pages["topics"]) {
    if (topic["id"] == "status") CHECK(topic["shape"] == "state");
  }
  for (const char* list : {"sensitive_commands", "slow_commands"}) {
    const json& names = pages[list];
    CHECK(std::find(names.begin(), names.end(), "ai.pause") == names.end());
  }
  // The switch sends {"on": ...} flipped from what `status` says: the space's answers to both, as the quick switch's.
  CHECK(s.body("status", f)["ai_paused"].is_boolean());

  // Off: the status says so, and its member is false from the first body, starting or not.
  json status = s.body("status", f);
  CHECK(status["ai_paused"] == false);
  CHECK(status["sentence"] == "At the title screen: EldenNet waits until a character is loaded.");
  CHECK(s.body("status", starting())["ai_paused"] == false);
  CHECK_FALSE(s.body("status", starting()).contains("word"));

  // On, as the core holds it: the member true; at the title the dormant words lead still, with the pause after them on
  // Home; in the world (L2 for it, not dormant) the pause is the reason, Home saying how to end it, and the AI pages
  // lead with it (PAGES §4.4).
  f.ai_paused = true;
  status = s.body("status", f);
  CHECK(status["ai_paused"] == true);
  CHECK(status["sentence"] == "At the title screen: EldenNet waits until a character is loaded. " +
                                  std::string(en::proto::kAiPausedStatus));
  CHECK(status["reason"] == "At the title screen: EldenNet waits until a character is loaded.");
  SpaceFacts w = facts_of("world");
  CHECK(s.body("status", w)["word"] == "AI paused");
  CHECK(s.body("status", w)["reason"] == std::string(en::proto::kAiPausedStatus));
  CHECK(s.body("status", w)["sentence"] ==
        std::string(en::proto::kAiPausedStatus) + " No model is called until you turn Pause AI off.");
  CHECK(s.body("ai.status", w)["sentence"] ==
        "AI is paused for this session, so EldenNet calls no model. Turn Pause AI off in the quick switches to call "
        "one again.");
  CHECK(s.body("ai.status", f)["sentence"] == s.body("ai.status", w)["sentence"]);
  // The self-test and the model list are refused in en-proto's words, and nothing goes to the DLL.
  json r = answer_of("selftest.run");
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"] == std::string(en::proto::kAiPausedSelfTest));
  r = answer_of("models.list");
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"] == std::string(en::proto::kAiPausedModelList));
  CHECK(s.take_requests().empty());
  // The rest of the AI pages' commands are no model call: they stay open.
  CHECK(answer_of("providers.remove", {{"id", "openrouter"}})["error"] == "confirm_required");
  // Off again: handed to the DLL the same way.
  CHECK(answer_of("ai.pause", {{"on", false}})["ok"] == true);
  taken = s.take_requests();
  REQUIRE(taken.size() == 1);
  CHECK(taken[0].kind == AiRequest::Kind::Pause);
  CHECK_FALSE(taken[0].on);

  // Published: the watched status changes with the facts, at its rate.
  Space watching;
  watching.watched(sub("status"));
  f.ai_paused = false;
  std::vector<json> out = collect(watching, f, 0);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["body"]["ai_paused"] == false);
  f.ai_paused = true;
  out = collect(watching, f, 300);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["body"]["ai_paused"] == true);
}

// ---- System › Performance and System › Traces (PAGES §4.6.7)

namespace {

// Every frame a watcher of the topic gets over a session's facts, as text: what the privacy checks read.
std::vector<std::string> frames_of(std::string_view topic, const SpaceFacts& f) {
  Space s;
  s.watched(sub(topic));
  std::vector<std::string> frames;
  s.collect(f, 0, frames);
  return frames;
}

// Nothing of any text a call or a line had, no address, no path and nothing shaped like a SteamID64 (PV1 to PV8).
void check_no_text(const std::string& text) {
  for (const char* never : {"Old Bram", "Ysolde", "river", "lamps are lit", "openrouter", "talker", "router.example",
                            "\\", ":/", "127.0.0.1", "AppData", "Users", "7656119"}) {
    CHECK_MESSAGE(text.find(never) == std::string::npos, never);
  }
}

}  // namespace

TEST_CASE("space: System › Performance: its tiles, C3's limits beside the figures, its tasks, its storage in words") {
  const Space s;
  // The page data: live, in System after Status, its blocks on the topic's members; Related as PAGES gives them.
  const json pages = json::parse(space_pages());
  json page;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "system.performance") page = p;
  }
  REQUIRE(page.is_object());
  CHECK(page["live"] == true);
  CHECK(page["increment"] == "0.2");
  CHECK(page["related"] == json::array({"system.status", "system.traces"}));
  std::vector<std::string> fields;
  for (const json& sec : page["sections"]) {
    for (const json& b : sec["blocks"]) {
      CHECK(b["topic"] == "system.performance");
      fields.push_back(b.contains("props") ? b["props"].value("field", "") : "");
    }
  }
  CHECK(fields == std::vector<std::string>{"", "budgets", "tasks", "storage"});

  // The title: the core's and the reader's p99, each within C3's limits, every kind of step, the log empty.
  json b = s.body("system.performance", facts_of("title"));
  CHECK(b["tiles"] == json::array({{{"label", "99 in 100 core steps within"}, {"value", "0.06 ms"}},
                                   {{"label", "99 in 100 game readings within"}, {"value", "0.13 ms"}}}));
  CHECK(b["budgets"]["checks"] ==
        json::array({{{"label", "Reading the game: the mean step"}, {"state", "pass"},
                      {"detail", "0.04 ms, within its 0.15 ms limit"}},
                     {{"label", "Reading the game: 99 steps in 100"}, {"state", "pass"},
                      {"detail", "0.13 ms, within its 0.50 ms limit"}}}));
  const json& tasks = b["tasks"];
  CHECK(tasks["columns"].size() == 5);
  REQUIRE(tasks["rows"].size() == 3);
  CHECK(tasks["rows"][0] == json{{"task", "Reading the game: each step"}, {"steps", "22,410"}, {"mean", "0.04 ms"},
                                 {"p99", "0.13 ms"}, {"longest", "0.91 ms"}});
  CHECK(tasks["rows"][1]["task"] == "Reading the game: each reading built");
  CHECK(tasks["rows"][1]["longest"] == "1.45 ms");
  CHECK(tasks["rows"][2] == json{{"task", "The core: each step"}, {"steps", "15,300"}, {"mean", "0.02 ms"},
                                 {"p99", "0.06 ms"}, {"longest", "2.90 ms"}});
  CHECK(b["storage"]["items"] ==
        json::array({{{"label", "Memories"},
                      {"value", "No file is open: each character's are in a file of its own, opened as you play it"}},
                     {{"label", "Kept in memory"},
                      {"value", "0 entries from this session's conversations, 4,096 at most"}}}));

  // The world: the reader's p99 over its limit, a warning; the log's entries.
  b = s.body("system.performance", facts_of("world"));
  CHECK(b["budgets"]["checks"][0]["state"] == "pass");
  CHECK(b["budgets"]["checks"][0]["detail"] == "0.12 ms, within its 0.15 ms limit");
  CHECK(b["budgets"]["checks"][1]["state"] == "warn");
  CHECK(b["budgets"]["checks"][1]["detail"] == "0.64 ms, over its 0.50 ms limit");
  // The words over people's heads, in the game's own frame (Floating Text): a limit and a row of their own.
  REQUIRE(b["budgets"]["checks"].size() == 3);
  CHECK(b["budgets"]["checks"][2] == json{{"label", "Words over heads: 99 frames in 100"}, {"state", "pass"},
                                          {"detail", "0.03 ms, within its 0.50 ms limit"}});
  REQUIRE(b["tasks"]["rows"].size() == 4);
  CHECK(b["tasks"]["rows"][3] == json{{"task", "Words over heads: each frame"}, {"steps", "5,240"}, {"mean", "0.01 ms"},
                                      {"p99", "0.03 ms"}, {"longest", "0.18 ms"}});
  // The played character's file by its size, its backups by count and newest time; never a path.
  REQUIRE(b["storage"]["items"].size() == 3);
  CHECK(b["storage"]["items"][0] ==
        json{{"label", "Memories"}, {"value", "Kept in a file of this character's own, 3.4 MB"}});
  CHECK(b["storage"]["items"][1] ==
        json{{"label", "Backups"}, {"value", "3, the newest from 27 November 2026, 14:05"}});
  CHECK(b["storage"]["items"][2]["value"] == "37 entries from this session's conversations, 4,096 at most");
  b = s.body("system.performance", facts_of("multiplayer"));
  CHECK(b["storage"]["items"][1]["value"] ==
        "4,096 entries from this session's conversations, 4,096 at most; the 212 oldest gave way to newer ones");

  // Absence is silent: before the reader's first step no reader tile, budget or row; the core's alone.
  b = s.body("system.performance", facts_of("starting"));
  CHECK(b["tiles"] == json::array({{{"label", "99 in 100 core steps within"}, {"value", "0.05 ms"}}}));
  CHECK(b["budgets"]["checks"].empty());
  REQUIRE(b["tasks"]["rows"].size() == 1);
  CHECK(b["tasks"]["rows"][0]["task"] == "The core: each step");
  // Before the DLL fills any, nothing; and no figure of memory or of the frame rate, which EldenNet has no source for,
  // nor of a frame before words have stood over a head in one.
  SpaceFacts none = facts_of("title");
  none.perf = nullptr;
  CHECK(s.body("system.performance", none) == json::object());
  for (const char* state : kStates) {
    const SpaceFacts f = facts_of(state);
    const std::string text = s.body("system.performance", f).dump();
    CHECK((text.find("frame") != std::string::npos) == (f.perf != nullptr && f.perf->frame.steps != 0));
    for (const char* never : {"frame rate", "Frame rate", "memory use", "FPS"}) {
      CHECK_MESSAGE(text.find(never) == std::string::npos, never);
    }
  }
  // A small file, with no backup yet.
  SpaceFacts fresh = facts_of("title");
  MemoryFacts kept;
  kept.loaded = true;
  kept.bytes = 135'169;
  fresh.memory = &kept;
  const json stored = s.body("system.performance", fresh)["storage"]["items"];
  CHECK(stored[0]["value"] == "Kept in a file of this character's own, 136 KB");
  CHECK(stored[1]["value"] == "None yet");
  // A long step reads in its unit: tenths of a millisecond from 10 ms, seconds from one.
  en::proto::PerfView slow;
  slow.core = en::proto::StepTimes{1, 25'000, 25'000, 1'500'000};
  none.perf = &slow;
  b = s.body("system.performance", none);
  CHECK(b["tasks"]["rows"][0]["p99"] == "25.0 ms");
  CHECK(b["tasks"]["rows"][0]["longest"] == "1.50 s");
  CHECK(b["storage"]["items"].size() == 1);  // the log not known: its row left out

  // Published when watched and as the figures move, no oftener than once a second; every frame clean.
  Space watching;
  watching.watched(sub("system.performance"));
  SpaceFacts f = facts_of("title");
  std::vector<json> out = collect(watching, f, 0);
  REQUIRE(out.size() == 1);
  CHECK(out[0]["topic"] == "system.performance");
  en::proto::PerfView moved = *f.perf;
  moved.core.steps += 40;
  f.perf = &moved;
  CHECK(collect(watching, f, 500).empty());
  CHECK(collect(watching, f, 1000).size() == 1);
  for (const char* state : kStates) {
    for (const std::string& text : frames_of("system.performance", facts_of(state))) check_no_text(text);
  }
}

TEST_CASE("space: System › Traces: tiles against C5's targets, the table in PAGES' columns, and no text at all") {
  const Space s;
  const json pages = json::parse(space_pages());
  json page;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "system.traces") page = p;
  }
  REQUIRE(page.is_object());
  CHECK(page["live"] == true);
  CHECK(page["related"] == json::array({"ai.payloads", "ai.models", "settings.developer"}));
  // Requests and Self-test name Traces among their Related now that it exists, as PAGES gives them.
  for (const json& p : pages["pages"]) {
    if (p["id"] == "ai.payloads" || p["id"] == "ai.selftest") {
      CHECK(std::find(p["related"].begin(), p["related"].end(), "system.traces") != p["related"].end());
    }
  }

  // The world: the conversation's lines; 21 shown, so the 90th percentile too, over its 3.0 s target.
  const SpaceFacts f = facts_of("world");
  json b = s.body("traces", f);
  CHECK(b["tiles"] == json::array({{{"label", "Half the lines show within"}, {"value", "1.24 s"}},
                                   {{"label", "9 in 10 lines show within"}, {"value", "3.18 s"}},
                                   {{"label", "Half the answers start within"}, {"value", "0.66 s"}},
                                   {{"label", "Lines this session"}, {"value", "21"}, {"unit", "of 24 shown"}}}));
  // The figures against C5's targets for a cloud model.
  CHECK(b["sentence"] == "With a cloud model EldenNet aims to show half the lines within 1.6 s, and 9 in 10 within 3.0 s. "
                         "It does the first, not the second.");
  std::vector<std::string> ids;
  for (const json& c : b["columns"]) ids.push_back(c["id"].get<std::string>());
  CHECK(ids == std::vector<std::string>{"time", "kind", "slot", "queue", "first_token", "first_page", "total",
                                        "verdict"});
  const json& rows = b["rows"];
  REQUIRE(rows.size() == 7);
  CHECK(rows[0] == json{{"time", "1:05:05"}, {"kind", "reply"}, {"slot", "Dialogue"}});  // still waiting
  CHECK(rows[1] == json{{"time", "1:00:55"}, {"kind", "reply"}, {"slot", "Dialogue"}, {"queue", "0.04 s"},
                        {"first_token", "0.64 s"}, {"first_page", "1.18 s"}, {"total", "1.72 s"},
                        {"verdict", "quick"}, {"verdict_tone", "moss"}});
  CHECK(rows[2]["verdict"] == "slow");
  CHECK(rows[2]["verdict_tone"] == "rot");
  CHECK(rows[3]["verdict"] == "quick");  // withheld: the persona's own line was its first page
  CHECK_FALSE(rows[4].contains("first_page"));  // timed out: no page, so no verdict
  CHECK_FALSE(rows[4].contains("verdict"));
  CHECK_FALSE(rows[4].contains("verdict_tone"));
  CHECK_FALSE(rows[4].contains("first_token"));
  CHECK(rows[4]["total"] == "6.00 s");

  // On a local model C5's local targets: the median within 2.5 s, the 90th within 4.5 s.
  AiFacts local = *f.ai;
  local.providers.push_back(lantern());
  local.slots[0].provider = "lantern-box";
  SpaceFacts on_local = f;
  on_local.ai = &local;
  CHECK(s.body("traces", on_local)["sentence"] == "With a local model EldenNet aims to show half the lines within 2.5 s, "
                                                  "and 9 in 10 within 4.5 s. It does both.");

  // Fewer than 10 lines: no 90th percentile, its tile and its clause left out; one quick line.
  en::proto::TracesView few;
  few.summary.calls = 1;
  few.summary.lines = 1;
  few.summary.first_page_median_ms = 980;
  few.summary.first_token_median_ms = 420;
  SpaceFacts one = f;
  one.traces = &few;
  b = s.body("traces", one);
  CHECK(b["tiles"] == json::array({{{"label", "Half the lines show within"}, {"value", "0.98 s"}},
                                   {{"label", "Half the answers start within"}, {"value", "0.42 s"}},
                                   {{"label", "Lines this session"}, {"value", "1"}}}));
  CHECK(b["sentence"] == "With a cloud model EldenNet aims to show half the lines within 1.6 s, and does.");
  CHECK(b["rows"].empty());

  // No line yet: the lines' tile alone, at 0; and the words for calls that ended with nothing shown.
  b = s.body("traces", facts_of("title"));
  CHECK(b["tiles"] == json::array({{{"label", "Lines this session"}, {"value", "0"}}}));
  CHECK(b["sentence"] == "No line has reached the screen yet this session.");
  en::proto::TracesView failed;
  failed.summary.calls = 1;
  failed.summary.unshown = 1;
  one.traces = &failed;
  b = s.body("traces", one);
  CHECK(b["sentence"] == "No line has reached the screen yet this session: 1 call for a line ended with no page "
                         "shown. AI › Payloads says why.");
  CHECK(b["tiles"] == json::array({{{"label", "Lines this session"}, {"value", "0"}, {"unit", "of 1 shown"}}}));
  one.traces = nullptr;
  CHECK(s.body("traces", one) == json::object());

  // Published when watched; no frame in any state holds a line's text, a speaker, a provider, a model or a path.
  for (const char* state : kStates) {
    const std::vector<std::string> frames = frames_of("traces", facts_of(state));
    REQUIRE(frames.size() == 1);
    check_no_text(frames[0]);
  }
}

namespace {

// Every topic a fixture state publishes, by name, as the space builds it: what tests/pages/<state>/topics.json holds.
json fixture_topics(const char* state) {
  Space s;
  feed(s, state);
  const SpaceFacts f = facts_of(state);
  json topics = json::object();
  for (const char* topic : {"status", "errors", "system.status", "system.performance", "traces"}) {
    topics[topic] = s.body(topic, f);
  }
  for (const char* topic : kAiTopics) topics[topic] = s.body(topic, f);  // calls and usage among them
  for (const std::string& topic : en::overlay::test::characters_topics(f.characters)) topics[topic] = s.body(topic, f);
  for (const std::string& topic : en::overlay::test::types_topics(f.types)) topics[topic] = s.body(topic, f);
  topics["content"] = s.body("content", f);
  topics["voice"] = s.body("voice", f);
  for (const char* topic :
       {"voice.people", "voice.custom", "voice.library", "search.people", "search.model", "memory.weights"}) {
    topics[topic] = s.body(topic, f);
  }
  if (f.samples->lines_there) {
    const std::string member = "voice.person/" + f.samples->open;
    topics[member] = s.body(member, f);
    SampleFacts you = *f.samples;  // the row that the page opens on
    you.open = kVoiceYou, you.lines.clear();
    topics["voice.person/" + you.open] = samples_person_body(you, you.open);
  }
  // AI › Payloads (calls_fixture.hpp): the master list, and each call's member.
  topics["payloads"] = s.body("payloads", f);
  for (const en::proto::PayloadCall& c : f.payloads->calls) {
    const std::string member = "payload/" + std::to_string(c.row);
    topics[member] = s.body(member, f);
  }
  // The memory pages (memory_fixture.hpp): two journeys in the world, the first read only; nothing at the title. The
  // Journey's step family has a member of each shape: a person's card, a talk, and a step that is no talk.
  for (const char* topic : {"journeys", "nearby", "shortlived", "events.recent", "monitor.decisions", "world",
                            "memory.state", "named.journey/1", "named.journey/2", "met/1.met.ferry_warden",
                            "met/1.persona.lantern_keeper", "met/2.persona.lantern_keeper",
                            "events/1", "events/2", "conversations/1", "conversations/2", "conversation/12",
                            "memories/1", "memories/2",
                            "journal/1.ferry_warden", "journal/1.lantern_keeper", "journal/2.lantern_keeper",
                            "memory.one/1.lantern_keeper.summary", "memory.one/1.lantern_keeper.k1",
                            "memory.one/1.lantern_keeper.feeling", "memory.one/1.lantern_keeper.t1",
                            "memory.one/1.lantern_keeper.t2", "memory.one/1.lantern_keeper.a1",
                            "memory.one/2.lantern_keeper.summary", "memory.one/2.lantern_keeper.k1",
                            "memory.one/2.lantern_keeper.talk", "journey.graph/1", "journey.graph/2", "journey.step/1.p.ferry_warden",
                            "journey.step/1.e.105", "journey.step/1.e.103"}) {
    const json b = s.body(topic, f);
    if (!b.empty()) topics[topic] = b;
  }
  // Nobody has met the player's own row, or most of the others: the game answers an empty body for them, so the page
  // knows at once that the tab is not theirs.
  if (topics.contains("journeys")) {
    for (const auto& row : topics["named.list"]["rows"]) {
      for (const char* journey : {"1", "2"}) {
        const std::string member = "met/" + std::string(journey) + "." + row["id"].get<std::string>();
        if (!topics.contains(member)) topics[member] = json::object();
      }
    }
  }
  // The Encyclopedia (memory_fixture.hpp's book): each journey's list, and each record that is open there. With the
  // game closed the player has the whole book on, so that both states of the switch are drawn.
  s.set_book_whole(std::string_view(state) == kClosed);
  topics["encyclopedia.state"] = s.body("encyclopedia.state", f);
  for (const char* journey : {"1", "2"}) {
    const std::string list = "encyclopedia/" + std::string(journey);
    const json rows = s.body(list, f);
    if (rows.empty()) continue;
    topics[list] = rows;
    for (const json& row : rows["rows"]) {
      const std::string member = "encyclopedia.record/" + row["id"].get<std::string>();
      topics[member] = s.body(member, f);
    }
  }
  // Docs (bundled): the list, the first document, which a page's dump shows, and About, its slots filled.
  topics["docs.list"] = s.body("docs.list", f);
  topics["docs/getting-started"] = s.body("docs/getting-started", f);
  topics["docs/about"] = s.body("docs/about", f);
  // Behaviour › Pacing: the values in words, from the settings alone.
  topics["pacing.words"] = s.body("pacing.words", f);
  // First light: a step of its own in each state, so that the previews draw several (setup.hpp), each step that may
  // wait skipped on the way.
  const std::string_view at = state;
  const std::size_t steps = at == kClosed ? 0
                            : at == "starting" ? 0 : at == "banner" ? 1 : at == "title" ? 2 : at == "world" ? 6 : 3;
  for (std::size_t i = 0; i < steps; ++i) {
    const std::string_view step = en::overlay::kSetupSteps[i];
    const bool wait = step == "provider" || step == "selftest" || step == "lines";
    (void)s.command(cmd({{"step", step}, {"go", wait ? "skip" : "next"}}, "wizard.step"), f);
  }
  topics["wizard"] = s.body("wizard", f);
  // Bug report: in the world, words of the player's own (invented) and the content left out.
  if (std::string_view(state) == "world") {
    (void)s.command(cmd({{"what", "The lantern keeper stopped mid-line, and the box stayed open.\nPressing Esc "
                                  "closed it."}},
                        "report.build"),
                    f);
    (void)s.command(cmd({{"id", "content"}, {"on", false}}, "report.part"), f);
  }
  topics["report"] = s.body("report", f);
  topics["logs"] = s.log_rows();
  if (at == kClosed) {
    topics[std::string(en::overlay::kSavedTopic)] = s.body(en::overlay::kSavedTopic, f);
    // Tools › Devkit: Developer views on and Safe use agreed to, and the self-test's answer.
    s.set_value("debug.panel", true);
    (void)s.command(cmd({{"on", true}}, en::overlay::kDevkitAgree), f);
    for (const std::string_view topic :
         {en::overlay::kDevkitTopic, en::overlay::kDevkitTexts, en::overlay::kDevkitMap,
          en::overlay::kDevkitPictures, en::overlay::kDevkitModels}) {
      topics[std::string(topic)] = s.body(topic, f);
    }
    // Its own pages' topics alone; each that is not a family's has a body, or a page would stand empty. The revisions
    // of the game's maps are left out: a preview has no reader to draw their tiles, and without one no tile is asked
    // for.
    std::set<std::string> declared;
    const json pages = json::parse(en::overlay::off_game_pages());
    for (const json& t : pages["topics"]) declared.insert(t["id"].get<std::string>());
    for (auto it = topics.begin(); it != topics.end();) {
      it = declared.contains(it.key().substr(0, it.key().find('/'))) ? std::next(it) : topics.erase(it);
    }
    return topics;
  }
  // Tools › Workshop: in the world, with Developer views on, its topics from the fixture's facts and three events.
  if (std::string_view(state) == "world") {
    s.set_value("debug.panel", true);
    for (const char* topic : {"workshop.exchange", "workshop.world", "workshop.known", "workshop.unknown",
                              "workshop.status", "workshop.kinds"}) {
      topics[topic] = s.body(topic, f);
    }
    s.workshop_event(en::overlay::test::workshop_event_of(
        61'250, "LoadingEnded", "T", "lifecycle",
        R"({"seq":[402,0],"t":61250,"t_play":0,"kind":"LoadingEnded","class":"T","rule":null,"source":"lifecycle",)"
        R"("subject":null,"object":null,"key":null,"conf":1.0,"audience":[],"count":1,"merged":false,)"
        R"("interrupts":[],"payload":{}})"));
    s.workshop_event(en::overlay::test::workshop_event_of(
        1'200'400, "GroupTripped", "T", "lifecycle",
        R"({"seq":[9811,0],"t":1200400,"t_play":1140000,"kind":"GroupTripped","class":"T","rule":null,)"
        R"("source":"lifecycle","subject":null,"object":null,"key":null,"conf":1.0,"audience":[],"count":1,)"
        R"("merged":false,"interrupts":[],"payload":{"group":"camera"}})"));
    s.workshop_event(en::overlay::test::workshop_event_of(
        1'203'900, "Struck", "K", "snapshot_diff",
        R"({"seq":[9840,1],"t":1203900,"t_play":1143500,"kind":"Struck","class":"K","rule":"struck.player",)"
        R"("source":"snapshot_diff","subject":"mute#h1","object":null,"key":"struck:h1","conf":1.0,)"
        R"("audience":[[0,"witnessed"]],"count":1,"merged":false,"interrupts":["ambient"],)"
        R"("payload":{"att":"mute#h1","vic":"player","hard":false,"unseen":false,"count":1,"frac_total":0.12,)"
        R"("dmg_type":0}})"));
    topics["workshop.events"] = s.workshop_rows();
  }
  return topics;
}

}  // namespace

TEST_CASE("space: the fixture states' topics.json, which grace-dev previews (tests/pages)") {
#if defined(_WIN32)
  // The Windows builds run under Wine, outside the source tree's drive: the Linux builds compare the files.
  CHECK(true);
#else
  const bool update = std::getenv("EN_UPDATE_FIXTURES") != nullptr;
  for (const char* state : {kStates[0], kStates[1], kStates[2], kStates[3], kStates[4], kClosed}) {
    const json topics = fixture_topics(state);
    const std::string text = topics.dump(2) + "\n";
    const std::string path = std::string(EN_PAGES_FIXTURES) + "/" + state + "/topics.json";
    if (update) {
      std::ofstream(path, std::ios::binary) << text;
    }
    std::ifstream in(path, std::ios::binary);
    std::stringstream have;
    have << in.rdbuf();
    INFO("tests/pages/" << state << "/topics.json is not what the space builds: EN_UPDATE_FIXTURES=1 writes it");
    CHECK(have.str() == text);
  }
#endif
}

// Every button and form of the pages, pressed as GraceUI presses it: a row's action sends the row's own member under
// its `key`, a section's and a form's the chosen row's id, a destructive one `confirm`, a choice its `value`. In the
// owner's prealpha.19 Forget this character sent its row as `id` while the command read `key`, so it was refused each
// time; the tests sent the command's word, and passed. What a page sends is read from the page here.
TEST_CASE("space: every button and form of the pages is taken by its command, sent as the page sends it") {
  const json pages = json::parse(en::overlay::space_pages());
  // In the world first, then at the title, where a server of the player's own stands on the list, and with others,
  // where the bigger search model is on its way.
  const std::array<std::pair<const char*, json>, 3> at_states = {{{"world", fixture_topics("world")},
                                                                  {"title", fixture_topics("title")},
                                                                  {"multiplayer", fixture_topics("multiplayer")}}};
  struct Row {
    const char* state;
    json row;
  };
  struct Try {
    const char* state;
    json args;
  };
  struct Body {
    const char* state;
    json body;
  };
  // A topic's bodies: its own, or its family's members.
  const auto bodies = [&](const std::string& topic) {
    std::vector<Body> out;
    for (const auto& [state, topics] : at_states) {
      for (const auto& [name, body] : topics.items()) {
        if (name == topic || name.starts_with(topic + "/")) out.push_back(Body{state, body});
      }
    }
    return out;
  };
  const auto rows_of = [&](const std::string& topic, const std::string& field) {
    std::vector<Row> out;
    for (const Body& b : bodies(topic)) {
      if (!field.empty() && (!b.body.is_object() || !b.body.contains(field))) continue;
      const json& table = field.empty() ? b.body : b.body[field];
      const json none = json::array();
      const json rows = table.is_object() ? table.value("rows", none) : table.is_array() ? table : none;
      for (const json& row : rows) out.push_back(Row{b.state, row});
    }
    return out;
  };
  int pressed = 0;
  // One press after another, each on a space of its own, until one is taken: a row of an earlier journey, or one that
  // has nothing to give, may be refused, though never for how it was asked.
  const auto press = [&](const std::string& where, const std::string& command, const std::vector<Try>& tries) {
    INFO(where << " · " << command);
    CHECK_FALSE(tries.empty());
    bool taken = false;
    std::string refusals;
    for (const auto& [state, args] : tries) {
      Space s;
      feed(s, state);
      s.set_value("debug.panel", true);
      SpaceFacts f = facts_of(state);
      f.ai_paused = false;
      s.sync(f);
      (void)s.take_notes();
      const std::string said = s.command(cmd(args, command), f);
      const std::vector<SpaceNote> notes = s.take_notes();
      const std::string result = notes.empty() ? std::string() : notes.back().result;
      INFO(state << ": sent " << args.dump() << ", answered " << said);
      CHECK_FALSE(result.empty());  // the log tells how each ended
      CHECK(result != "unknown_command");
      CHECK(result != "invalid_value");
      CHECK(result != "not_found");
      CHECK(result != "confirm_required");
      if (result == "ok") taken = true;
      else refusals.append(" ").append(result);
      if (taken) break;
    }
    INFO("refused:" << refusals);
    CHECK(taken);
    ++pressed;
  };
  const auto given = [&](const json& action, const char* state, json args) {
    if (action.value("tone", std::string()) == "destructive") args["confirm"] = true;
    if (action.contains("words")) args["value"] = "They asked after the lamp.";  // typed into its window
    if (!action.contains("choices_from")) return std::vector<Try>{Try{state, args}};
    std::vector<Try> out;
    for (const Body& b : bodies(action["choices_from"].get<std::string>())) {
      if (b.state != state) continue;
      for (const json& c : b.body["choices"]) {
        out.push_back(Try{state, args});
        out.back().args["value"] = c["value"];
      }
    }
    return out;
  };
  const auto chosen = [&](const json& page) {  // the ids a master list's rows have
    std::vector<std::pair<const char*, std::string>> out;
    if (!page.contains("master")) return out;
    for (const char* topic : {"topic", "unscoped"}) {
      const auto at = page["master"].find(topic);
      if (at == page["master"].end() || !at->is_string()) continue;
      for (const auto& [state, row] : rows_of(at->get<std::string>(), {})) {
        out.emplace_back(state, row["id"].get<std::string>());
      }
    }
    return out;
  };
  const auto one = [&](const json& page, const std::string& where, const json& action) {
    if (action.contains("place") || action.contains("state")) return;  // settings of the player's own
    std::vector<Try> tries;
    if (action.contains("key")) {
      const std::string key = action["key"].get<std::string>();
      for (const auto& [state, row] : chosen(page)) {
        for (Try& a : given(action, state, json{{key, row}})) tries.push_back(std::move(a));
      }
    } else {
      tries = given(action, "world", json::object());
    }
    press(where, action["command"].get<std::string>(), tries);
  };
  std::function<void(const json&, const std::string&, const json&)> sections =
      [&](const json& page, const std::string& at, const json& of) {
        for (const json& a : of.value("actions", json::array())) one(page, at, a);
        for (const json& tab : of.value("tabs", json::array())) sections(page, at + " / " + tab.value("id", ""), tab);
        for (const json& sec : of.value("sections", json::array())) {
          const std::string where = at + " / " + sec.value("id", "");
          for (const json& a : sec.value("actions", json::array())) one(page, where, a);
          for (const char* list : {"blocks", "advanced"}) {
            for (const json& b : sec.value(list, json::array())) {
              for (const json& a : b.value("row_actions", json::array())) {
                const std::string key = a["key"].get<std::string>();
                std::vector<Try> tries;
                for (const auto& [state, row] :
                     rows_of(b["topic"].get<std::string>(), b.value("props", json::object()).value("field", ""))) {
                  if (!row.contains(key) || row[key] == "") continue;  // no button on such a row (GraceUI D209)
                  for (Try& t : given(a, state, json{{key, row[key]}})) tries.push_back(std::move(t));
                }
                press(where, a["command"].get<std::string>(), tries);
              }
              if (b["kind"] != "form") continue;
              json args = json::object();
              for (const json& field : b["fields"]) {
                args[field["id"].get<std::string>()] = field.value("example", std::string("A lamp by the ferry."));
              }
              std::vector<Try> tries;
              if (b.contains("key")) {
                for (const auto& [state, row] : chosen(page)) {
                  tries.push_back(Try{state, args});
                  tries.back().args[b["key"].get<std::string>()] = row;
                }
              } else {
                tries.push_back(Try{"world", args});
              }
              press(where, b["command"].get<std::string>(), tries);
            }
          }
        }
      };
  for (const json& page : pages["pages"]) sections(page, page["id"].get<std::string>(), page);
  CHECK(pressed >= 40);
}

// Invariant 1 (PAGES §3) and its one exception (O183): a prompt as sent, a reasoning and a Recall line, which no view
// shows anywhere else, reach a view in AI › Payloads' members alone, payload/<row>; not even its master list holds
// them. Each needle is a line of the payloads fixture's own (calls_fixture.hpp). A reply's text that reached the screen
// is no needle: History shows it by right.
TEST_CASE("space: whatever name a view asks a family's member by, the answer is a frame of JSON with that name in it") {
  for (const std::string& member : {std::string("a\":\"b"), std::string("\\"), std::string("a\nb"), std::string("\xff")}) {
    Space s;
    const SpaceFacts f = world();
    s.sync(f);
    std::vector<std::string> frames;
    for (const char* family : {"payload/", "character/", "memory/"}) {
      const json sub{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"id", 0}, {"topic", std::string(family).append(member)}};
      s.watched(sub.dump(-1, ' ', false, json::error_handler_t::replace));
    }
    for (std::uint64_t at = 1000; at < 6000; at += 500) s.collect(f, at, frames);
    REQUIRE_FALSE(frames.empty());
    for (const std::string& frame : frames) CHECK(json::accept(frame));
  }
}

TEST_CASE("space: a prompt and an unshown answer reach payload/<row> and no other topic (invariant 1, O183)") {
  for (const char* state : kStates) {
    INFO(state);
    const json topics = fixture_topics(state);
    std::vector<std::string> needles;
    const auto add = [&](std::string_view text, bool recall_only) {
      std::size_t at = 0;
      while (at <= text.size()) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        const std::string_view line = text.substr(at, end - at);
        if (line.size() >= 12 && (!recall_only || line.rfind("Recall:", 0) == 0)) needles.emplace_back(line);
        at = end + 1;
      }
    };
    const en::proto::PayloadsView* view = facts_of(state).payloads;
    for (const en::proto::PayloadCall& c : view == nullptr ? std::vector<en::proto::PayloadCall>{} : view->calls) {
      for (const en::proto::PayloadRequest& r : c.requests) {
        for (const en::proto::PayloadMessage& m : r.messages) add(m.text, false);
        add(r.reasoning, false);
        add(r.content, true);
      }
    }
    if (std::string_view(state) == "title" || std::string_view(state) == "world") CHECK_FALSE(needles.empty());
    for (const std::string& needle : needles) {
      INFO(needle);
      bool shown = false;
      for (auto it = topics.begin(); it != topics.end(); ++it) {
        INFO(it.key());
        if (it.key().rfind("payload/", 0) == 0) {
          shown = shown || holds(it.value(), needle);
          continue;
        }
        CHECK_FALSE(holds(it.value(), needle));  // the master list "payloads" among them
      }
      CHECK(shown);  // and the exception is used: the call's member shows it
    }
  }
}

// DESIGN §18's row on the bug report: whatever the session holds of the player's, none of it is in what a report
// shares. Every line of words that the pages about people, journeys, prompts and replies show in a fixture state is
// looked for.
TEST_CASE("space: a bug report shares no chat, prompt, model text, profile text or memory of any fixture state") {
  for (const char* state : {kStates[0], kStates[1], kStates[2], kStates[3], kStates[4], kClosed}) {
    INFO(state);
    Space s;
    const SpaceFacts f = facts_of(state);
    (void)s.command(cmd({{"what", "It stopped."}}, "report.build"), f);
    const json share = s.body("report", f)["share"];
    REQUIRE(share.contains("text"));  // and no word of EldenNet's own stops it
    const std::string text = share["text"].get<std::string>();
    const json topics = fixture_topics(state);
    std::size_t looked = 0;
    const std::function<void(const json&)> look = [&](const json& j) {
      if (j.is_string()) {
        const std::string words = j.get<std::string>();
        for (std::size_t at = 0; at <= words.size();) {
          const std::size_t end = std::min(words.find('\n', at), words.size());
          const std::string line = words.substr(at, end - at);
          at = end + 1;
          if (line.size() < 12 || line.find(' ') == std::string::npos) continue;
          if (line == "enabled = true") continue;  // Workshop's of a content file; a setting's line ends so as well
          ++looked;
          CHECK_MESSAGE(text.find(line) == std::string::npos, line);
        }
      } else if (j.is_structured()) {
        for (const json& v : j) look(v);
      }
    };
    for (auto it = topics.begin(); it != topics.end(); ++it) {
      for (const std::string_view family :
           {"payload/", "conversation", "workshop.", "memories/", "memory.one/", "journal/", "named", "profiles/", "met/", "journey",
            "world", "nearby", "events", "monitor", "encyclopedia"}) {
        if (it.key().rfind(family, 0) == 0) look(it.value());
      }
    }
    if (std::string_view(state) == "world") CHECK(looked > 300);
  }
}

TEST_CASE("space: Settings › Interface, the chat box's settings with Reset place and size (proposal 0012 §3.6), and "
          "Floating Text's (O257)") {
  Space s;
  REQUIRE(s.valid());
  const SpaceFacts f = title();
  // Their one home is Settings › Interface, each live and taking effect at once; none is sensitive.
  const json pages = json::parse(space_pages());
  const auto page = std::find_if(pages["pages"].begin(), pages["pages"].end(),
                                 [](const json& p) { return p["id"] == "settings.interface"; });
  REQUIRE(page != pages["pages"].end());
  CHECK((*page)["actions"][0]["command"] == "chat.reset");
  CHECK((*page)["sections"][0]["blocks"][0]["keys"] == json::array({"chat.stay", "chat.size", "chat.width", "chat.rows",
                                                                    "chat.text_size", "chat.opacity", "chat.times"}));
  CHECK((*page)["sections"][1]["blocks"][0]["keys"] ==
        json::array({"features.labels", "floating.size", "floating.height", "floating.name", "floating.bold"}));  // the box's focus unmoved
  // The body is held first: a loop over an element of the returned temporary would read it after it is gone.
  const json body = s.settings_body();
  for (const json& d : body.at("description")) {
    const auto key = d["key"].get<std::string>();
    if (key.rfind("chat.", 0) != 0 && key.rfind("floating.", 0) != 0) continue;
    CHECK(d["home"] == "settings.interface");
    CHECK(d["effect"] == "now");
    CHECK_FALSE(d.value("sensitive", false));
  }
  const auto error_of = [&](const json& args) {
    return frame(s.command(cmd(args), f)).value("error", std::string("none"));
  };
  // Within their bounds, the box's own (surfaces.hpp).
  CHECK(error_of({{"key", "chat.width"}, {"value", 71}}) == "invalid_value");
  CHECK(error_of({{"key", "chat.width"}, {"value", 19}}) == "invalid_value");
  CHECK(error_of({{"key", "chat.rows"}, {"value", 17}}) == "invalid_value");
  CHECK(error_of({{"key", "chat.rows"}, {"value", 2.5}}) == "invalid_value");
  CHECK(error_of({{"key", "chat.opacity"}, {"value", 96}}) == "invalid_value");
  for (const json& no : {json("large"), json(4), json(21), json(10.5)}) {
    CAPTURE(no.dump());
    CHECK(error_of({{"key", "chat.text_size"}, {"value", no}}) == "invalid_value");
  }
  CHECK(error_of({{"key", "chat.times"}, {"value", "off"}}) == "invalid_value");
  CHECK(error_of({{"key", "floating.size"}, {"value", 205}}) == "invalid_value");
  CHECK(error_of({{"key", "floating.size"}, {"value", 70}}) == "invalid_value");
  CHECK(error_of({{"key", "floating.height"}, {"value", -1.1}}) == "invalid_value");
  CHECK(error_of({{"key", "floating.height"}, {"value", 2.1}}) == "invalid_value");
  CHECK(error_of({{"key", "floating.name"}, {"value", 1}}) == "invalid_value");
  CHECK(s.take_changes().empty());
  CHECK(error_of({{"key", "floating.size"}, {"value", 150}}) == "none");
  CHECK(error_of({{"key", "floating.height"}, {"value", -0.5}}) == "none");
  CHECK(error_of({{"key", "floating.name"}, {"value", true}}) == "none");
  CHECK(s.take_changes().size() == 3);
  CHECK(error_of({{"key", "chat.width"}, {"value", 60}}) == "none");
  CHECK(error_of({{"key", "chat.rows"}, {"value", 12}}) == "none");
  CHECK(error_of({{"key", "chat.text_size"}, {"value", 12}}) == "none");
  CHECK(error_of({{"key", "chat.times"}, {"value", false}}) == "none");
  CHECK(s.take_changes().size() == 4);
  // Reset place and size: the width and rows back to their defaults, as two changes, and the place home for the DLL
  // (§3.9: settings.toml's alone, no row); the text size and times kept.
  json r = frame(s.command(cmd(json::object(), "chat.reset"), f));
  CHECK(r["ok"] == true);
  auto changes = s.take_changes();
  REQUIRE(changes.size() == 3);
  CHECK(changes[0].key == "chat.width");
  CHECK(changes[0].value == 35);
  CHECK(changes[1].key == "chat.rows");
  CHECK(changes[1].value == 6);
  CHECK(changes[2].key == "chat.place");
  CHECK(changes[2].value == "home");
  CHECK_FALSE(s.values().contains("chat.place"));
  CHECK(s.values()["chat.text_size"] == 12);
  CHECK(s.values()["chat.times"] == false);
  // Again: the size is home already, and the place, which the page does not know, goes home again; and while
  // settings.toml is refused, not now, in words.
  CHECK(frame(s.command(cmd(json::object(), "chat.reset"), f))["ok"] == true);
  changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "chat.place");
  SpaceFacts refused = f;
  refused.settings_refused = true;
  r = frame(s.command(cmd(json::object(), "chat.reset"), refused));
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"].get<std::string>().find("settings file") != std::string::npos);
  const auto notes = s.take_notes();
  REQUIRE_FALSE(notes.empty());
  CHECK(notes.back().topic == "chat.reset");
  CHECK(notes.back().result == "not_now");
}

TEST_CASE("space: First light, the setup's flow: its steps, what each waits for, once a session, kept at Done (D278)") {
  using en::overlay::kSetupSteps;
  const json pages = json::parse(space_pages());
  const auto page = std::find_if(pages["pages"].begin(), pages["pages"].end(),
                                 [](const json& p) { return p["id"] == "setup"; });
  REQUIRE(page != pages["pages"].end());
  // The page's tabs are the machine's steps, in its order, and what may be skipped agrees; no category lists it, and it
  // homes no setting.
  REQUIRE((*page)["tabs"].size() == kSetupSteps.size());
  for (std::size_t i = 0; i < kSetupSteps.size(); ++i) CHECK((*page)["tabs"][i]["id"] == std::string(kSetupSteps[i]));
  CHECK((*page)["flow"]["topic"] == "wizard");
  CHECK((*page)["flow"]["command"] == "wizard.step");
  CHECK((*page)["flow"]["optional"] == json::array({"provider", "selftest", "lines"}));
  for (const json& c : pages["categories"]) {
    for (const json& p : c["pages"]) CHECK(p != "setup");
  }
  const std::string text = (*page).dump();
  CHECK(text.find("\"kind\":\"settings\"") == std::string::npos);

  // A first run: no providers file, no mark. It asks once EldenNet knows its files, once, and lands on the first step.
  AiFacts ai = ai_first_run();
  SpaceFacts f = title();
  f.ai = nullptr;
  Space s;
  std::vector<std::string> frames;
  s.collect(f, 100, frames);
  CHECK_FALSE(s.take_setup_invite());  // not known yet
  CHECK(s.body("wizard", f)["start"] == false);
  f.ai = &ai;
  s.collect(f, 200, frames);
  CHECK(s.take_setup_invite());
  CHECK_FALSE(s.take_setup_invite());
  s.collect(f, 300, frames);
  CHECK_FALSE(s.take_setup_invite());
  json b = s.body("wizard", f);
  CHECK(b["start"] == true);
  CHECK(b["step"] == "notices");
  CHECK(b["done"] == json::array());
  CHECK_FALSE(b.contains("blocked"));

  const auto press = [&](std::string_view step, std::string_view go) {
    return frame(s.command(cmd({{"step", step}, {"go", go}}, "wizard.step"), f));
  };
  // Back from the first, Skip on a step that is not optional, Done before the last, an unknown word, and a step that is
  // not the one shown: refused, nothing moved.
  CHECK(press("notices", "back")["error"] == "invalid_value");
  CHECK(press("notices", "skip")["error"] == "invalid_value");
  CHECK(press("notices", "done")["error"] == "invalid_value");
  CHECK(press("notices", "jump")["error"] == "invalid_value");
  CHECK(press("status", "next")["error"] == "conflict");
  CHECK(frame(s.command(cmd(json::array(), "wizard.step"), f))["error"] == "conflict");  // names no step at all
  CHECK(s.body("wizard", f)["step"] == "notices");
  CHECK(press("notices", "next")["ok"] == true);
  CHECK(press("notices", "next")["error"] == "conflict");  // the same press twice moves once
  CHECK(press("status", "next")["ok"] == true);

  // The provider's step waits for a provider that may answer, in words, and Next says them too.
  b = s.body("wizard", f);
  CHECK(b["step"] == "provider");
  CHECK(b["done"] == json::array({"notices", "status"}));
  CHECK(b["blocked"] == "Paste your key first, or skip this step.");
  json r = press("provider", "next");
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"] == b["blocked"]);
  // A server of the player's own, just added: Conversation has no model of its list yet.
  ai.where = AiWhere::Both;
  CHECK(s.body("wizard", f)["blocked"] == "Paste a key, or add a server that answers, first; or skip this step.");
  ai.where = AiWhere::Own;
  CHECK(s.body("wizard", f)["blocked"] == "Add a server that answers first, or skip this step.");
  AiProvider home = lantern();
  home.asked = AiStep::Failed;
  home.why = AiFailure::Unreachable;
  ai.providers.push_back(home);
  ai.files = AiFiles::Ready;
  CHECK(s.body("wizard", f)["blocked"] == "Add a server that answers first, or skip this step.");
  ai.providers[0].asked = AiStep::Passed;  // it answers: this step is done, and the next one waits for the choice
  CHECK_FALSE(s.body("wizard", f).contains("blocked"));
  CHECK(s.body("wizard", f).dump().find("Nobody does Dialogue yet") != std::string::npos);
  CHECK(press("provider", "next")["ok"] == true);
  CHECK(s.body("wizard", f)["blocked"] == "Choose a provider for Dialogue first, or skip this step.");
  CHECK(press("selftest", "back")["ok"] == true);
  ai = ai_ready();
  ai.selftest = {};
  const std::string id = [&] {
    for (const AiSlot& a : ai.slots) {
      if (a.slot == "dialogue") return a.provider;
    }
    return std::string();
  }();
  REQUIRE_FALSE(id.empty());
  AiProvider* mine = nullptr;
  for (AiProvider& p : ai.providers) {
    if (p.id == id) mine = &p;
  }
  REQUIRE(mine != nullptr);
  mine->key = AiKey::Missing;
  CHECK(s.body("wizard", f)["blocked"] == "Paste your key first, or skip this step.");
  mine->key = AiKey::Set;
  CHECK_FALSE(s.body("wizard", f).contains("blocked"));
  CHECK(press("provider", "next")["ok"] == true);

  // Who does what waits for a try-out in which Conversation answered: none yet, running, failed; skipped, it is not
  // checked.
  CHECK(s.body("wizard", f)["blocked"] == "Press Try every job first, or skip this step.");
  ai.selftest.ran = true;
  ai.selftest.running = true;
  CHECK(s.body("wizard", f)["blocked"] == "The jobs are being tried: it takes about ten seconds.");
  ai.selftest.running = false;
  AiJob job;
  job.slot = en::proto::kDialogue;
  job.state = AiStep::Failed;
  ai.selftest.jobs = {job, tried(en::proto::kMemory, id, "keeper-large", 400, 900)};
  CHECK(s.body("wizard", f)["blocked"] ==
        "Dialogue got no answer: see its line, then try again or skip this step.");
  CHECK(press("selftest", "skip")["ok"] == true);
  b = s.body("wizard", f);
  CHECK(b["step"] == "lines");
  CHECK(b["done"] == json::array({"notices", "status", "provider"}));
  // Back to it, now passed: Next checks it.
  CHECK(press("lines", "back")["ok"] == true);
  ai.selftest.jobs[0].state = AiStep::Passed;
  ai.selftest.jobs[1].state = AiStep::Failed;  // a conversation is what the setup is for: Ready says the rest
  CHECK(press("selftest", "next")["ok"] == true);
  CHECK(s.body("wizard", f)["blocked"].get<std::string>().find("Press Write lines now") == 0);
  CHECK(press("lines", "skip")["ok"] == true);

  // The last step: what is ready, how to talk; Done is kept, once, and the setup asks no more.
  b = s.body("wizard", f);
  CHECK(b["step"] == "ready");
  CHECK(b["done"] == json::array({"notices", "status", "provider", "selftest"}));
  // It names the talk key as it is bound, and says so where it has none.
  CHECK(b["sentence"].get<std::string>().find("press B,") != std::string::npos);
  f.talk_key = "Mouse 4";
  CHECK(s.body("wizard", f)["sentence"].get<std::string>().find("press Mouse 4,") != std::string::npos);
  // The pad's way beside it where it is bound, and once where a chord is all there is.
  f.talk_pad = "D-pad Up, then View";
  CHECK(s.body("wizard", f)["sentence"].get<std::string>().find("press Mouse 4 (on a pad: D-pad Up, then View),") !=
        std::string::npos);
  f.talk_key = f.talk_pad;
  CHECK(s.body("wizard", f)["sentence"].get<std::string>().find("on a pad") == std::string::npos);
  // This game: one line when nothing is wrong, else the problems alone.
  const json game = s.body("wizard", f)["game"]["checks"];
  REQUIRE(game.size() == 1);
  CHECK(game[0]["label"] == "Everything is in place.");
  SpaceFacts refused = f;
  refused.settings_refused = true;
  const json wrong = s.body("wizard", refused)["game"]["checks"];
  CHECK(wrong == s.body("errors", refused)["checks"]);
  f.talk_pad = {};
  f.talk_key = {};
  CHECK(s.body("wizard", f)["sentence"].get<std::string>().find("The talk key has no key yet") == 0);
  REQUIRE(b["checks"].size() == 4);
  CHECK(b["checks"][1]["state"] == "pass");
  CHECK(b["checks"][1]["detail"] == "OpenRouter");
  CHECK(b["checks"][2]["detail"] == "1 of 2 jobs get an answer.");
  CHECK(b["checks"][2]["state"] != "pass");
  ai.selftest.jobs[1].state = AiStep::Passed;
  CHECK(s.body("wizard", f)["checks"][2]["state"] == "pass");
  CHECK(press("ready", "next")["error"] == "invalid_value");
  CHECK(press("ready", "skip")["error"] == "invalid_value");
  CHECK(s.take_changes().empty());
  CHECK(press("ready", "done")["ok"] == true);
  const auto changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == en::overlay::kSetupDone);
  CHECK(changes[0].value == true);
  CHECK(s.body("wizard", f)["start"] == false);
  CHECK(s.body("wizard", f)["done"].size() == 5);

  // Run setup again, on Settings › General: the first step, nothing checked, and it does not ask to be shown.
  CHECK(frame(s.command(cmd(json::object(), "wizard.restart"), f))["ok"] == true);
  b = s.body("wizard", f);
  CHECK(b["step"] == "notices");
  CHECK(b["done"] == json::array());
  CHECK(b["start"] == false);

  // No asking where it was done, where a provider is ready, under the banner, or while the mark could not be kept.
  AiFacts none = ai;
  none.providers.clear();
  const auto asks = [&](bool done, const AiFacts& a, bool refused, bool stopped) {
    Space one;
    one.set_setup_done(done);
    SpaceFacts g = f;
    g.ai = &a;
    g.settings_refused = refused;
    if (stopped) g.stop = Stop::UnknownBuild;
    std::vector<std::string> out;
    one.collect(g, 1, out);
    return one.take_setup_invite();
  };
  CHECK(asks(false, none, false, false));
  CHECK_FALSE(asks(true, none, false, false));
  CHECK_FALSE(asks(false, ai, false, false));
  CHECK_FALSE(asks(false, none, true, false));
  CHECK_FALSE(asks(false, none, false, true));
}

TEST_CASE("space: Behaviour > Pacing: nine settings in their bounds, three presets, and the values in words (O167)") {
  Space s;
  REQUIRE(s.valid());
  const SpaceFacts f = title();
  const json pages = json::parse(space_pages());
  const auto page = std::find_if(pages["pages"].begin(), pages["pages"].end(),
                                 [](const json& p) { return p["id"] == "behaviour.pacing"; });
  REQUIRE(page != pages["pages"].end());
  REQUIRE((*page)["actions"].size() == kPacingPresets.size());
  for (std::size_t i = 0; i < kPacingPresets.size(); ++i) {
    CHECK((*page)["actions"][i]["command"] == std::string(kPacingPresets[i].command));
  }
  // Each setting's one home, taking effect at the next moment.
  const json body = s.settings_body();
  int eight = 0;
  for (const json& d : body.at("description")) {
    const std::string key = d["key"].get<std::string>();
    if (key.rfind("pacing.", 0) != 0 && key.rfind("range.", 0) != 0) continue;
    ++eight;
    CHECK(d["home"] == "behaviour.pacing");
    CHECK(d["effect"] == "next_moment");  // PAGES §4.5
  }
  CHECK(eight == 8);
  const auto error_of = [&](const json& args) {
    return frame(s.command(cmd(args), f)).value("error", std::string("none"));
  };
  CHECK(error_of({{"key", "pacing.gap_s"}, {"value", 0.4}}) == "invalid_value");
  CHECK(error_of({{"key", "pacing.gap_s"}, {"value", 10.5}}) == "invalid_value");
  CHECK(error_of({{"key", "pacing.fight_max"}, {"value", 21}}) == "invalid_value");
  CHECK(error_of({{"key", "pacing.idle_max"}, {"value", 1.5}}) == "invalid_value");
  CHECK(error_of({{"key", "range.talk_m"}, {"value", 2.5}}) == "invalid_value");
  CHECK(s.take_changes().empty());
  // The preset in use, from the values alone.
  const auto words = [&] { return s.body(kPacingWords, f)["sentence"].get<std::string>(); };
  CHECK(words() == "Default, unchanged.");
  // Quiet: the five pacing keys, those that change; Reach is left alone.
  CHECK(error_of({{"key", "range.talk_m"}, {"value", 6}}) == "none");
  CHECK(s.take_changes().size() == 1);
  CHECK(frame(s.command(cmd(json::object(), "pacing.quiet"), f))["ok"] == true);
  auto changes = s.take_changes();
  REQUIRE(changes.size() == 5);
  CHECK(changes[0].key == "pacing.gap_s");
  CHECK(changes[0].value == 4.0);
  CHECK(s.values()["pacing.idle_max"] == 1);
  CHECK(s.values()["range.talk_m"] == 6);
  CHECK(words() == "Quiet, unchanged.");
  // Pressed again: nothing to write. Default: every key back to its default, so none is marked changed.
  CHECK(frame(s.command(cmd(json::object(), "pacing.quiet"), f))["ok"] == true);
  CHECK(s.take_changes().empty());
  CHECK(frame(s.command(cmd(json::object(), "pacing.default"), f))["ok"] == true);
  CHECK(s.take_changes().size() == 5);
  CHECK(s.settings_body()["changed"] == json::array({"range.talk_m"}));
  // The player's own changes, counted from the nearest preset; the Reach moved above is none of its values.
  const char* counts[] = {"Default, with one change of yours.", "Default, with two changes of yours.",
                          "Default, with three changes of yours.", "Default, with four changes of yours.",
                          "All your own: no preset's value is left."};
  std::size_t at = 0;
  for (const char* key : {"pacing.fight_max", "pacing.idle_max", "pacing.talk_max", "pacing.group_gap_s"}) {
    CHECK(error_of({{"key", key}, {"value", 0}}) == "none");
    CHECK(words() == counts[at++]);
  }
  CHECK(error_of({{"key", "pacing.gap_s"}, {"value", 7}}) == "none");
  CHECK(words() == counts[at]);
  CHECK(s.take_changes().size() == 5);
  // The window is a minute, and no setting any more.
  CHECK(error_of({{"key", "pacing.window_s"}, {"value", 90}}) != "none");
  // The player's own edit of settings.toml is shown as it stands in the file, and asks for no change to be written.
  CHECK(s.set_by_hand("pacing.fight_max", 15));
  CHECK(s.values()["pacing.fight_max"] == 15);
  CHECK_FALSE(s.set_by_hand("pacing.fight_max", 4'000'000));  // outside its bounds
  CHECK_FALSE(s.set_by_hand("pacing.fight_max", "15"));       // of another kind
  CHECK_FALSE(s.set_by_hand("pacing.no_such_key", 1));
  CHECK(s.values()["pacing.fight_max"] == 15);
  CHECK(s.take_changes().empty());
  // While settings.toml is refused, a preset is not now, in words, and changes nothing.
  SpaceFacts refused = f;
  refused.settings_refused = true;
  const json r = frame(s.command(cmd(json::object(), "pacing.lively"), refused));
  CHECK(r["error"] == "not_now");
  CHECK(r["detail"].get<std::string>().find("settings file") != std::string::npos);
  CHECK(s.take_changes().empty());
}

TEST_CASE("space: the Combat lines card's state in words and every kind counted, never a line (PAGES §4.6.2)") {
  using en::proto::PoolState;
  Space s;
  SpaceFacts f = facts_of("world");
  CHECK(s.body("ai.pools", title()).empty());  // nothing before the DLL fills the facts (absence is silent)
  en::proto::PoolsView p = *f.pools;
  f.pools = &p;
  const auto sentence = [&] { return s.body("ai.pools", f)["sentence"].get<std::string>(); };
  // A batch in flight, named by its kind; the session's batches and the moments that failed twice counted.
  CHECK(sentence() == "Writing lines for Lamp pilgrim. 4 of 60 batches used this session. 1 moment failed twice and "
                      "will be tried again in an hour.");
  // Every kind listed (G5), met or not, with counts alone: three columns, no line.
  const json b = s.body("ai.pools", f);
  REQUIRE(b["columns"].size() == 3);
  CHECK(b["columns"][1]["numeric"] == true);
  REQUIRE(b["rows"].size() == 3);
  CHECK(b["rows"][0] == json{{"kind", "Gate warden"}, {"moments", "2"}, {"lines", "18"}});
  CHECK(b["rows"][2] == json{{"kind", "Reed scavenger"}, {"moments", "Not met this session"}, {"lines", ""}});
  // "Write lines now" running: its own batches, outside the cap.
  p.prebake = true;
  p.prebake_jobs = 2;
  p.failed = 0;
  CHECK(sentence() == "Writing lines for Lamp pilgrim. Write lines now has started 2 batches so far. 4 of 60 "
                      "batches used this session.");
  p.prebake = false;
  // Each state in its own words, the first that holds (the core's order).
  const std::pair<PoolState, std::string_view> words[] = {
      {PoolState::Closed, "Combat lines start once EldenNet has found your saves."},
      {PoolState::Unavailable, "New combat lines are unavailable this session, and fighters say their written lines"},
      {PoolState::Off, "No lines are written in quiet moments."},
      {PoolState::Paused, "Paused with the AI: nothing is written until you resume it. 4 of 60"},
      {PoolState::Held, "Held: no model call may go out now."},
      {PoolState::Talk, "Waiting while you talk: your local model serves the conversation alone."},
      {PoolState::Fight, "Paused in a fight: writing resumes after a minute of calm."},
      {PoolState::Prebake, "Write lines now is running: each kind of character's lines are written in turn."},
      {PoolState::Ready, "Ready: everyone met so far has their lines."},
      {PoolState::Away, "Batches start in the world after a minute of calm, or at once with Write lines now."},
      {PoolState::Calming, "Waiting for a minute of calm before the next batch."},
  };
  for (const auto& [state, said] : words) {
    CAPTURE(static_cast<int>(state));
    p.state = state;
    CHECK(sentence().rfind(said, 0) == 0);
  }
  // Off and the file's states say nothing of batches; Spent says the cap once.
  p.state = PoolState::Off;
  CHECK(sentence().find("batches used") == std::string::npos);
  p.state = PoolState::Spent;
  p.jobs = 60;
  CHECK(sentence() == "This session's 60 batches are used: the rest wait for the next session, or for Write lines "
                      "now.");
  p.max_jobs = 1;
  p.jobs = 1;
  CHECK(sentence().rfind("This session's 1 batch is used", 0) == 0);
}

TEST_CASE("space: Write lines now, at the title or at rest, handed to the DLL (PAGES §4.6.2)") {
  using en::proto::PoolState;
  Space s;
  AiFacts ai = ai_ready();
  SpaceFacts f = title();
  f.ai = &ai;
  en::proto::PoolsView p = *pools_fixture("title");
  f.pools = &p;
  const auto answer_of = [&] { return frame(s.command(cmd(json::object(), "pools.prebake"), f)); };
  const auto detail = [&] {
    const json a = answer_of();
    CHECK(a["error"] == "not_now");
    return a["detail"].get<std::string>();
  };
  CHECK(answer_of()["ok"] == true);
  CHECK(s.take_requests() == std::vector<AiRequest>{request(AiRequest::Kind::Prebake)});
  // Already running: busy; at rest in the world, waiting for the minute, after the cap, or with a batch in flight:
  // taken.
  p.prebake = true;
  CHECK(answer_of()["error"] == "busy");
  p.prebake = false;
  for (const PoolState taken : {PoolState::Calming, PoolState::Spent, PoolState::Ready, PoolState::Preparing,
                                PoolState::Off}) {
    p.state = taken;
    CHECK(answer_of()["ok"] == true);
  }
  CHECK(s.take_requests().size() == 5);  // Off, no batches in quiet moments, is no bar: the player asks
  // Refused, each in its own words: not at rest, the pools shut, the AI paused, no provider, the gate shut.
  p.state = PoolState::Fight;
  CHECK(detail() == "Not in a fight: try again at rest, or at the title.");
  p.state = PoolState::Talk;
  CHECK(detail().rfind("Not while you talk on a local model", 0) == 0);
  p.state = PoolState::Held;
  CHECK(detail().rfind("No model call may go out now.", 0) == 0);
  p.state = PoolState::Unavailable;
  CHECK(detail().rfind("New combat lines are unavailable this session.", 0) == 0);
  p.state = PoolState::Closed;
  CHECK(detail() == "Combat lines start once EldenNet has found your saves.");
  f.pools = nullptr;
  CHECK(detail() == "Combat lines start once EldenNet has found your saves.");
  f.pools = &p;
  p.state = PoolState::Away;
  f.ai_paused = true;
  CHECK(detail() == "Pause AI is on: resume it to have lines written.");
  f.ai_paused = false;
  f.gate_open = false;
  CHECK(detail().rfind("Model calls wait until", 0) == 0);
  f.gate_open = true;
  ai.providers.clear();
  CHECK(detail() == "Paste a service's key, or add a server, first: AI › Models and servers.");
  CHECK(s.take_requests().empty());
  const auto notes = s.take_notes();
  REQUIRE_FALSE(notes.empty());
  CHECK(notes.back().topic == "pools.prebake");
  CHECK(notes.back().result == "not_now");
}
