// en_fuzz_command: what a view may send EldenNet's space (a browser is untrusted input: PAGES, GraceUI's invariant 3),
// as frames of the protocol, through Space::command, watched and unwatched, with what the space publishes made after
// each. The input is a byte for the state the space is in, then up to eight texts split at NUL bytes. A text that is no
// JSON object is read as a command's name, a space and its arguments, or as a topic to watch, so that the inputs spend
// their bytes past the frame. A finding: an exception, an answer that is no result frame of the command's own id, a
// published frame that is no JSON, an address taken that is none, or any sanitizer report.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/overlay/space.hpp"

// The fixture states' invented facts, as en-overlay's own tests have them.
#include "calls_fixture.hpp"
#include "characters_fixture.hpp"
#include "content_fixture.hpp"
#include "devkit_fixture.hpp"
#include "memory_fixture.hpp"
#include "samples_fixture.hpp"
#include "saved_fixture.hpp"
#include "search_fixture.hpp"
#include "system_fixture.hpp"
#include "types_fixture.hpp"
#include "voice_fixture.hpp"
#include "workshop_fixture.hpp"

namespace {

using nlohmann::json;
using namespace en::overlay;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

// The AI pages': a service with its key and a server of the player's own, each with a model listed; or a first run's.
AiFacts ai_facts(bool ready) {
  AiFacts ai;
  AiProvider service;
  service.id = "openrouter";
  service.name = "OpenRouter";
  service.cloud = true;
  service.base_url = "https://router.example.invalid/api/v1";
  service.key_place = AiKeyPlace::Secrets;
  service.key_name = "openrouter";
  if (!ready) {
    service.offered = true;
    service.key = AiKey::Missing;
    ai.offered = {service};
    return ai;
  }
  ai.files = AiFiles::Ready;
  ai.where = AiWhere::Both;
  service.key = AiKey::Set;
  ai.keys_set = {"openrouter"};
  AiProvider own;
  own.id = "lantern-box";
  own.name = "Lantern box";
  own.base_url = "http://127.0.0.1:1234/v1";
  own.key = AiKey::NotNeeded;
  ai.providers = {service, own};
  for (const std::string_view name :
       {en::proto::kDialogue, en::proto::kBarkPool, en::proto::kDecisions, en::proto::kActions, en::proto::kMemory}) {
    AiSlot s;
    s.slot = name;
    s.provider = "openrouter";
    s.model = "talker-small";
    ai.slots.push_back(s);
  }
  ai.models = {AiModels{"openrouter", {"talker-small", "talker-large"}}, AiModels{"lantern-box", {"lantern-keeper"}}};
  ai.revision = 2;
  return ai;
}

SpaceFacts facts_of(std::uint8_t byte) {
  static const AiFacts ready = ai_facts(true), first = ai_facts(false);
  static const DevkitFacts devkit = test::devkit_fixture();
  constexpr std::string_view kStates[] = {"world", "title", "multiplayer", "off_game"};
  const std::string_view state = kStates[byte & 3];
  SpaceFacts f;
  f.version = {0, 1, 0};
  f.label = "0.1.0";
  f.build_known = f.build_supported = true;
  f.build = {3, 14, 15, 0};
  f.session_ms = 754'000;
  f.today = "2026-11-25";
  f.init = en::proto::watch::InitState::Ready;
  f.level = Level::Observing;
  f.gate_open = true;
  f.where = state == "world" ? Where::World : Where::Title;
  f.settings_refused = (byte & 4) != 0;
  if ((byte & 8) != 0) return f;  // nothing of the rest known yet
  f.ai = (byte & 16) != 0 ? &first : &ready;
  const std::string_view of = state == "off_game" ? "title" : state;
  f.characters = test::characters_fixture(of);
  f.types = test::types_fixture(of);
  f.content = test::content_fixture(of);
  f.calls = test::calls_fixture(of);
  f.payloads = test::payloads_fixture(of);
  f.voice = test::voice_fixture(of);
  f.samples = test::samples_fixture(of);
  f.search_model = test::search_fixture(of);
  f.files = true;
  if (state == "off_game") {
    f.memory = test::saved_memory_fixture();
    f.saved = &test::saved_fixture();
    f.devkit = &devkit;
    return f;
  }
  f.perf = test::perf_fixture(of);
  f.traces = test::traces_fixture(of);
  f.workshop = test::workshop_fixture(of);
  f.memory = test::memory_fixture(of);
  return f;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 1) return 0;
  const SpaceFacts facts = facts_of(data[0]);
  std::string_view rest(reinterpret_cast<const char*>(data) + 1, size - 1);
  Space space;
  if (!space.valid()) fail("the space's own settings");
  space.sync(facts);
  std::uint64_t now = 1000;
  std::vector<std::string> frames;
  space.collect(facts, now, frames);
  for (int i = 0; i < 8 && !rest.empty(); ++i) {
    const std::size_t cut = rest.find('\0');
    const std::string text(rest.substr(0, cut));
    rest = cut == std::string_view::npos ? std::string_view{} : rest.substr(cut + 1);
    if (text.empty()) continue;
    if (text[0] == '+' || text[0] == '-') {  // a topic watched, or left
      json sub{{"v", 1}, {"t", text[0] == '+' ? "sub" : "unsub"}, {"space", "eldennet"}, {"id", 0}, {"topic", text.substr(1)}};
      const std::string frame = sub.dump(-1, ' ', false, json::error_handler_t::replace);
      text[0] == '+' ? space.watched(frame) : space.unwatched(frame);
    } else {
      std::string frame = text;
      const std::int64_t id = 7 + i;
      if (text[0] != '{') {
        const std::size_t space_at = text.find(' ');
        json args = space_at == std::string::npos ? json::object() : json::parse(text.substr(space_at + 1), nullptr, false);
        if (args.is_discarded()) args = text.substr(space_at + 1);  // words in the arguments' place
        frame = json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", id}, {"name", text.substr(0, space_at)},
                     {"args", args}}.dump(-1, ' ', false, json::error_handler_t::replace);
      }
      std::vector<std::uint8_t> file(64, 0x52);  // voice.add has a use for it
      const std::string answer = space.command(frame, facts, 1, &file);
      if (!answer.empty()) {
        const json a = json::parse(answer, nullptr, false);
        if (a.is_discarded() || !a.is_object() || a.value("t", "") != "result") fail("an answer that is no result");
        if (text[0] != '{' && a.value("id", std::int64_t{-1}) != id) fail("another command's id");
      }
      for (const Space::Change& c : space.take_changes()) {
        if (c.key.empty()) fail("a change of no setting");
      }
      // An address is taken only as en-proto's check writes it, and a key never goes where the browser reads.
      for (const AiRequest& r : space.take_requests()) {
        if (r.kind == AiRequest::Kind::AddOwn && r.base_url.rfind("http", 0) != 0) fail("an address that is none");
      }
      const auto notes = space.take_notes();
      const auto asked = space.take_profile_requests();
      for (const ProfileRequest& r : asked) space.answer_profile(r, ProfileAnswer{});
      if (answer.empty() && notes.empty()) fail("no answer and no word");  // answered later: the DLL has it, and the log says so
      // What goes to the DLL, each answered as the DLL does; and every answer that comes of it is a result frame too.
      const auto say = space.take_voice_try();
      if (say && say->say.size() > kVoiceTryMax) fail("words past their bound");
      for (const SampleRequest& r : space.take_sample_requests()) {
        const bool somebody = !r.person.empty() || r.file != 0 || r.voice != 0;
        if (!somebody && r.what != SampleRequest::What::Again) fail("nobody's voice");
      }
      if (const auto given = space.take_voice_file()) {
        if (given->bytes.empty() || given->name.size() > kFileNameMax) fail("a file that is none");
        space.voice_file_ended({});
      }
      if (space.take_folder()) space.folder_opened(true);
      if (const auto to = space.take_logs_pack()) {  // for a browser with the archive itself
        space.logs_packed("logs.7z", 3, 64, std::vector<std::uint8_t>(to == LogsTo::Browser ? 64 : 0, 0x37));
      }
      if (const auto handed = space.take_file_answer(); handed && handed->reply == 0) fail("a file for nobody");
      if (space.take_report_save()) space.report_saved("report.txt");
      for (const MemoryRequest& r : space.take_memory_requests()) space.forgotten(r.ask, Space::Forgot::Done);
      for (const auto& [reply, frame_of] : space.take_answers()) {
        const json a = json::parse(frame_of, nullptr, false);
        if (reply == 0 || !a.is_object() || a.value("t", "") != "result") fail("a later answer that is no result");
      }
      (void)space.take_pick();
      (void)space.take_search_ask();
      (void)space.take_setup_invite();
      (void)space.take_recording_requests();
      (void)space.take_devkit_check();
      (void)space.take_devkit_ask();
      (void)space.take_devkit_picture();
      (void)space.take_devkit_model();
      (void)space.take_devkit_tiles();
    }
    now += 700;
    frames.clear();
    space.collect(facts, now, frames);
    for (const std::string& f : frames) {
      if (!json::accept(f)) fail("a frame that is no JSON");
    }
  }
  return 0;
}
