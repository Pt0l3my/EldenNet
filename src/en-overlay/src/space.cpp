// EldenNet's space (space.hpp): its topics and its one command path, portable.
#include "en/overlay/space.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <optional>
#include <set>
#include <utility>

#include "call_tones.hpp"
#include "en/overlay/docs.hpp"
#include "en/overlay/encyclopedia.hpp"
#include "en/overlay/names.hpp"
#include "en/proto/base_url.hpp"
#include "graceui.h"

namespace en::overlay {

namespace {

using nlohmann::json;
namespace pw = proto::watch;

// ---- The words players read (drafts for the owner's review; PAGES §4.1 item 6: plain words, British spelling, "you").

struct Lamp {
  const char* word;  // GraceUI DESIGN §4.2.3's lamp words; null while EldenNet is starting (no lamp yet)
  const char* tone;  // GraceUI's web shell's tones (moss, ember, glint, rot)
};

const char* start_words(pw::InitState s) noexcept {
  switch (s) {
    case pw::InitState::None:
    case pw::InitState::Pin: return "Starting";
    case pw::InitState::Gate: return "Checking the game build";
    case pw::InitState::Safety: return "Checking for anti-cheat";
    case pw::InitState::Settings: return "Reading its settings";
    case pw::InitState::WaitWindow: return "Waiting for the game's window";
    case pw::InitState::Connect: return "Connecting to GraceUI";
    case pw::InitState::ReadyScan:
    case pw::InitState::WaitEngine: return "Waiting for the game to finish starting";
    case pw::InitState::Discover: return "Finding what it reads in the game";
    case pw::InitState::Register: return "Joining the game's frame";
    case pw::InitState::Reader: return "Starting its reader";
    case pw::InitState::FirstTick:
    case pw::InitState::FirstReading: return "Checking its first reading";
    case pw::InitState::Ready: return "Started";
    case pw::InitState::Inert: return "Stopped: its first reading failed its checks";
    case pw::InitState::Banner: return "Stopped (Home's Problems say why)";
    case pw::InitState::Exit: return "Off";
  }
  return "Starting";
}

const char* fix_words(Stop s) noexcept {
  switch (s) {
    case Stop::None: return "";
    case Stop::UnknownBuild:
      return "An update of EldenNet adds this build once it has been checked. The game itself runs as usual.";
    case Stop::AntiCheat: return "Start the game with the EldenNet launcher. The game itself runs as usual.";
    case Stop::NotStarted: return "Start the game again. If it happens every time, keep the log for a bug report.";
    case Stop::DiscoveryFailed:
    case Stop::RegisterFaulted:
    case Stop::Inert: return "Look for an update of EldenNet for this build. The game itself runs as usual.";
    case Stop::SessionFailed:
      return "Start the game offline with the EldenNet launcher. The game itself runs as usual.";
    case Stop::TaskTripped:
    case Stop::CoreFault: return "Restart the game to try again. If it happens again, keep the log for a bug report.";
    case Stop::SpikeRun: return "A test run: there is nothing to do.";
  }
  return "";
}

// A world has stood for half a minute, and a part of it that EldenNet needs is still not there: what the pages say until
// it is, unless they have something surer to say (other players, a co-op mod).
bool waits_long(const SpaceFacts& f) noexcept {
  return (f.waits_long || f.no_reading) && !f.badge && f.gate_why != Unclean::NotSolo && f.gate_why != Unclean::Lobby &&
         f.gate_why != Unclean::AntiCheat && f.gate_why != Unclean::CoopMod && f.gate_why != Unclean::SessionFailed;
}
constexpr const char* kWaitsLong =
    "EldenNet is still waiting for a part of the game, and goes on trying: System › Status says which. If this stays, "
    "send your logs: System › Logs opens their folder.";
// The same with no reading at all: what EldenNet reads never holds still, or its reader has stopped (WHY§1820).
constexpr const char* kNoReading =
    "EldenNet has had no reading of the game for half a minute, and goes on trying. If this stays, restart the game, and "
    "send your logs: System › Logs opens their folder.";
const char* waits_words(const SpaceFacts& f) noexcept { return f.no_reading ? kNoReading : kWaitsLong; }

// Why EldenNet is dormant, in the player's words.
const char* dormant_words(const SpaceFacts& f) noexcept {
  if (f.badge || f.gate_why == Unclean::NotSolo || f.gate_why == Unclean::Lobby) {
    return "EldenNet pauses while you play with others online.";
  }
  if (f.gate_why == Unclean::AntiCheat) return "EldenNet stays off while Easy Anti-Cheat runs.";
  if (f.gate_why == Unclean::CoopMod) return "EldenNet stays off while a co-op mod is loaded.";
  if (f.gate_why == Unclean::SessionFailed) return "EldenNet could not confirm that this session is offline and solo.";
  if (waits_long(f)) return waits_words(f);
  if (f.where == Where::Title) return "At the title screen: EldenNet waits until a character is loaded.";
  if (f.where == Where::Loading || f.gate_why == Unclean::Loading) return "Loading: EldenNet waits for the world.";
  if (f.gate_why == Unclean::Gap) return "EldenNet missed a reading of the game and waits for the next.";
  return "EldenNet checks that this session is offline and solo.";
}

// The lamp's word for the same: what EldenNet waits for, never that it is "dormant" (GR89's point 7).
Lamp dormant_lamp(const SpaceFacts& f) noexcept {
  if (f.badge || f.gate_why == Unclean::NotSolo || f.gate_why == Unclean::Lobby) return {"Paused online", "glint"};
  if (f.gate_why == Unclean::AntiCheat || f.gate_why == Unclean::CoopMod || f.gate_why == Unclean::SessionFailed) {
    return {"Off for now", "glint"};
  }
  if (waits_long(f)) return {"Still waiting", "glint"};
  if (f.where == Where::Title) return {"Waiting for a character", "glint"};
  if (f.where == Where::Loading || f.gate_why == Unclean::Loading) return {"Loading", "glint"};
  return {"Checking", "glint"};
}

// With the game closed (O76), EldenNet has no state of its own to show: it is neither starting nor dormant.
Lamp lamp_of(const SpaceFacts& f) noexcept {
  if (f.saved != nullptr) return {"Game closed", "glint"};
  switch (f.level) {
    case Level::Starting: return {nullptr, "glint"};
    case Level::Inactive: return {"Inactive", "rot"};
    default: break;
  }
  if (waits_long(f)) return {"Still waiting", "glint"};
  switch (f.level) {
    case Level::Starting:
    case Level::Inactive: break;
    case Level::Observing:
      if (f.dormant) return dormant_lamp(f);
      return f.ai_paused ? Lamp{"AI paused", "glint"} : Lamp{"Waiting for a model", "ember"};
    case Level::SpeakingInPart:
      if (f.dormant) return dormant_lamp(f);
      return f.talk_off ? Lamp{"Conversations off", "rot"} : Lamp{"Ready to talk, in part", "ember"};
    case Level::Speaking: return f.dormant ? dormant_lamp(f) : Lamp{"Ready to talk", "moss"};
  }
  return {nullptr, "glint"};
}

// While it starts, the step it is at: "EldenNet is starting: checking the game build."
std::string starting_words(pw::InitState s) {
  std::string step = start_words(s);
  if (s == pw::InitState::None || s == pw::InitState::Pin || s == pw::InitState::Ready) return "EldenNet is starting.";
  if (!step.empty() && step[0] >= 'A' && step[0] <= 'Z') step[0] = static_cast<char>(step[0] - 'A' + 'a');
  return "EldenNet is starting: " + step + ".";
}

std::string reason_of(const SpaceFacts& f) {
  if (f.saved != nullptr) return "Elden Ring is closed: these pages show what EldenNet has saved.";
  switch (f.level) {
    case Level::Starting: return starting_words(f.init);
    case Level::Inactive: return std::string(f.stop_text);
    default: break;
  }
  if (waits_long(f)) return waits_words(f);
  switch (f.level) {
    case Level::Starting:
    case Level::Inactive: break;
    case Level::Observing:
      if (f.dormant) return dormant_words(f);
      if (f.ai_paused) return std::string(proto::kAiPausedStatus);  // the ladder's reason (D15)
      return "EldenNet reads the game. Characters speak once a provider does Dialogue: AI › Models and servers says "
             "what is missing.";
    case Level::SpeakingInPart:
      if (f.dormant) return dormant_words(f);
      if (f.talk_off) return "Conversations are off for this session after an internal error. Restart the game to try again.";
      if (!f.part_troubles.empty()) {
        return "Characters answer when you speak to them, but part of EldenNet is off after an internal error: Problems, "
               "on Home, says which.";
      }
      return "Characters answer when you speak to them, but part of the game EldenNet reads has stopped: "
             "System › Status says which.";
    case Level::Speaking:
      return f.dormant ? dormant_words(f) : "EldenNet is ready: characters answer when you speak to them.";
  }
  return {};
}

const char* group_words(proto::Group g) noexcept {
  switch (g) {
    case proto::Group::Session: return "The session";
    case proto::Group::World: return "The world";
    case proto::Group::Combat: return "Combat";
    case proto::Group::Player: return "Your character";
    case proto::Group::Flags: return "Progress";
    case proto::Group::Text: return "The game's text";
    case proto::Group::Ui: return "The game's screens";
    case proto::Group::Place: return "Place";
    case proto::Group::Camera: return "The camera";
    case proto::Group::Params: return "The game's tables";
    case proto::Group::Status: return "Statuses";
  }
  return "";
}

std::string version_of(const std::array<std::uint16_t, 3>& v) {
  return std::to_string(v[0]) + "." + std::to_string(v[1]) + "." + std::to_string(v[2]);
}

// EldenNet's version as the pages show it: the build's label (0.1.0-prealpha.8 for a test build), else its three numbers.
std::string shown_version(const SpaceFacts& f) {
  return f.label.empty() || f.label == "dev" ? version_of(f.version) : std::string(f.label);
}

std::string packed_version(std::uint32_t v) {
  return std::to_string(GRACEUI_VERSION_MAJOR(v)) + "." + std::to_string(GRACEUI_VERSION_MINOR(v)) + "." +
         std::to_string(GRACEUI_VERSION_PATCH(v));
}

// The build's words beside its number (O114): supported only once EldenNet reads the game; a build in its table that
// it has not read (yet, or at all) is recognised, not readable yet.
std::string build_words(const SpaceFacts& f) {
  if (f.stop_own_files) return ", EldenNet's files for it are incomplete";
  if (!f.build_supported) return ", not supported yet";
  return f.reading != Reading::None ? ", supported" : ", recognised, not readable yet";
}

std::string build_of(const std::array<std::uint16_t, 4>& b) {
  return std::to_string(b[0]) + "." + std::to_string(b[1]) + "." + std::to_string(b[2]) + "." + std::to_string(b[3]);
}

std::string duration_of(std::uint64_t ms) {
  const std::uint64_t minutes = ms / 60000;
  if (minutes == 0) return "Under a minute";
  if (minutes < 60) return std::to_string(minutes) + " min";
  return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
}

// Why providers.toml was refused, in the player's words, with where (the file's line, never its text).
std::string refusal_words(AiRefusal r, std::uint32_t line) {
  std::string what;
  switch (r) {
    case AiRefusal::Scheme: what = "A provider's base_url starts with neither https:// nor http://."; break;
    case AiRefusal::Credentials:
      what = "A provider's base_url holds a name or password: its key goes in secrets.toml, named by key_ref.";
      break;
    case AiRefusal::QueryOrFragment: what = "A provider's base_url has a ? or # in it: it ends at its path."; break;
    case AiRefusal::PlainPublic:
      what = "A provider's base_url uses http:// to a host that is neither this PC nor a private address: use https://.";
      break;
    case AiRefusal::PlainCloud: what = "A cloud provider's base_url uses http://: use https://."; break;
    case AiRefusal::PlainKey:
      what = "A provider with a key uses http:// to another computer, where its key would cross the network "
             "unencrypted: use https://, or remove its key.";
      break;
    case AiRefusal::Other: what = "It holds something EldenNet cannot use."; break;
  }
  return what + " Correct providers.toml" + (line != 0 ? " at line " + std::to_string(line) : std::string()) +
         ": EldenNet reads it again by itself.";
}

json item(std::string_view label, std::string value) { return json{{"label", label}, {"value", std::move(value)}}; }

json check(std::string_view label, std::string_view state, std::string detail) {
  json c{{"label", label}, {"state", state}};
  if (!detail.empty()) c["detail"] = std::move(detail);
  return c;
}

std::string text_of(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }

// A state frame up to its revision. The topic is written as JSON: a family's member is whatever a view asked for.
std::string state_head(std::string_view topic) {
  return R"({"v":1,"t":"state","space":"eldennet","topic":)" + text_of(json(topic)) + R"(,"rev":)";
}

// The groups that a conversation needs (en-core's caps_conversation).
bool needed_to_talk(proto::Group g) noexcept {
  switch (g) {
    case proto::Group::Session:
    case proto::Group::World:
    case proto::Group::Player:
    case proto::Group::Flags:
    case proto::Group::Ui:
    case proto::Group::Place:
    case proto::Group::Params: return true;
    default: return false;
  }
}

// ---- Bodies.

// Home's How it stands: the lamp's reason in full, and what the player may do or know beside it. The versions, the
// build and the parts are on System › Status.
std::string standing_words(const SpaceFacts& f) {
  std::string out = reason_of(f);
  if (f.saved != nullptr) {  // whose memories the pages show, how old they are, and what there is to do here
    if (const std::string shown = saved_shown(*f.saved); !shown.empty()) out += " Shown now: " + shown + ".";
    return out + " Until you play again, you can read through History, set up your models, and write your notes on "
                 "characters.";
  }
  if (f.ai_paused && f.level == Level::Observing && !f.dormant) {
    return out + " No model is called until you turn Pause AI off.";
  }
  if (f.ai_paused && f.level >= Level::Observing) out += " " + std::string(proto::kAiPausedStatus);
  return out;
}

json status_body(const SpaceFacts& f) {
  const Lamp lamp = lamp_of(f);
  const std::string reason = reason_of(f);
  json b = json::object();
  if (lamp.word != nullptr) {
    b["word"] = lamp.word;
    b["tone"] = lamp.tone;
    if (!reason.empty()) b["reason"] = reason;
    b["page"] = "system.status";
  }
  b["sentence"] = standing_words(f);
  // The quick switch's state (GraceUI D252): published from the first body, starting or not; with the game closed there
  // is nothing to pause.
  if (f.saved == nullptr) b["ai_paused"] = f.ai_paused;
  return b;
}

json errors_body(const SpaceFacts& f) {
  json checks = json::array();
  if (f.stop != Stop::None && !f.stop_text.empty()) {
    checks.push_back(check(f.stop_text, f.stop == Stop::SpikeRun ? "warn" : "fail",
                           f.stop_own_files ? "Close the game, start EldenNet.exe in the folder you unpacked "
                                              "and press Launch: it puts back what is missing."
                                            : fix_words(f.stop)));
  }
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    if ((f.tripped & (1ull << g)) == 0 || f.stop == Stop::TaskTripped) continue;
    checks.push_back(check(std::string(group_words(static_cast<proto::Group>(g))) +
                               ": EldenNet stopped reading it after faults.",
                           "warn",
                           needed_to_talk(static_cast<proto::Group>(g))
                               ? "No character can answer without it. Restarting the game tries it again."
                               : "Everything else goes on. Restarting the game tries it again."));
  }
  if (f.settings_refused) {
    checks.push_back(check(f.settings_kept ? "Your settings file has a problem, so EldenNet keeps the settings it had."
                                           : "Your settings file has a problem, so EldenNet uses its defaults.",
                           "warn",
                           std::string("System › Logs names the setting. Correct it in settings.toml") +
                               (f.level == Level::Inactive ? ", then start the game again."
                                                           : ": EldenNet reads it again by itself.")));
  }
  // What the pages changed and the config folder's files don't hold: in use now, and gone at the next start. A file with
  // a problem of its own is told above and below.
  std::vector<std::string_view> unsaved;
  if (f.unsaved_settings && !f.settings_refused) unsaved.push_back("settings.toml");
  if (f.unsaved_providers) unsaved.push_back("providers.toml");
  if (f.unsaved_keys) unsaved.push_back("secrets.toml");
  if (!unsaved.empty()) {
    std::string files(unsaved.front());
    for (std::size_t i = 1; i < unsaved.size(); ++i) {
      files.append(i + 1 == unsaved.size() ? " and " : ", ").append(unsaved[i]);
    }
    const bool one = unsaved.size() == 1;
    checks.push_back(check(one && f.unsaved_keys
                               ? "Your key is not saved: it works now, and is gone at the next start."
                               : "Your last changes are not saved: they work now, and are gone at the next start.",
                           "warn",
                           "EldenNet can't write " + files + ": another program may hold " + (one ? "it" : "them") +
                               ", or " + (one ? "it is" : "they are") + " read-only. EldenNet keeps trying, and this "
                               "line goes once it has."));
  }
  for (const SpaceFacts::MemoryTrouble& t : f.part_troubles) checks.push_back(check(t.words, "warn", t.fix));
  for (const SpaceFacts::MemoryTrouble& t : f.memory_troubles) checks.push_back(check(t.words, "warn", t.fix));
  if (f.ai != nullptr && f.ai->files == AiFiles::Refused) {
    checks.push_back(check(f.ai->kept ? "Your providers file has a problem, so EldenNet keeps the providers it had."
                                      : "Your providers file has a problem, so EldenNet calls no model.",
                           "warn",
                           refusal_words(f.ai->refusal, f.ai->refusal_line)));
  }
  return json{{"checks", std::move(checks)}};
}

// First light's step for this game: the problems, or one line that there is none.
json setup_game_body(const SpaceFacts& f) {
  json b = errors_body(f);
  if (!b["checks"].empty()) return b;
  const bool ready = f.init == pw::InitState::Ready;
  b["checks"].push_back(check(ready ? "Everything is in place." : "EldenNet is still getting ready.",
                              ready ? "pass" : "warn",
                              ready && f.dormant ? "EldenNet wakes when you load a character." : reason_of(f)));
  return b;
}

json compatibility_body(const SpaceFacts& f);

json log_check(const SpaceFacts& f) {
  if (!f.logger) return check("The log", "fail", "Not writing");
  if (f.log_dropped != 0) return check("The log", "warn", std::to_string(f.log_dropped) + " lines dropped");
  return check("The log", "pass", "Writing");
}

// EldenNet's parts, one check each, as System › Status shows them: what stopped first, then what wants a look, then
// what waits, then one line that counts the rest, which stand in the folded section below (`passed`).
void put_parts(json& body, json parts) {
  json checks = json::array(), passed = json::array();
  for (const char* state : {"fail", "warn", "wait"}) {
    for (const json& c : parts) {
      if (c["state"] == state) checks.push_back(c);
    }
  }
  for (json& c : parts) {
    if (c["state"] == "pass") passed.push_back(std::move(c));
  }
  if (!passed.empty()) {
    const std::string n = std::to_string(passed.size());
    const bool one = passed.size() == 1;
    checks.push_back(check(checks.empty() ? (one ? "Its one part passes" : "All " + n + " parts pass")
                                          : (one ? "1 other passes" : n + " others pass"),
                           "pass", ""));
  }
  body["checks"] = std::move(checks);
  body["passed"] = json{{"checks", std::move(passed)}};
}

// System › Status with the game closed: what there is to say of EldenNet's own files, and the build it last ran on.
json closed_status_body(const SpaceFacts& f) {
  json items = json::array({item("State", lamp_of(f).word), item("Why", reason_of(f))});
  if (!f.saved->last.build.empty()) items.push_back(item("Game build, last played", f.saved->last.build));
  json checks = json::array();
  if (f.ai != nullptr && f.ai->files == AiFiles::Refused) {
    checks.push_back(check("The providers file", "fail", refusal_words(f.ai->refusal, f.ai->refusal_line)));
  }
  checks.push_back(log_check(f));
  if (f.graceui != 0) checks.push_back(check("GraceUI", "pass", "Connected, version " + packed_version(f.graceui)));
  json body{{"items", std::move(items)}, {"compatibility", compatibility_body(f)}};
  put_parts(body, std::move(checks));
  return body;
}

json system_status_body(const SpaceFacts& f) {
  if (f.saved != nullptr) return closed_status_body(f);
  const Lamp lamp = lamp_of(f);
  const std::string reason = reason_of(f);
  json items = json::array();
  items.push_back(item("State", lamp.word != nullptr ? lamp.word : "Starting"));
  if (!reason.empty()) items.push_back(item("Why", reason));
  if (f.build_known) {
    items.push_back(item("Game build", build_of(f.build) + build_words(f)));
  }
  items.push_back(item("This session", duration_of(f.session_ms)));
  if (f.level >= Level::Observing) {
    items.push_back(item("Offline and solo", f.gate_open ? "Confirmed" : dormant_words(f)));
  }

  // EldenNet's parts and each group of the game's state it reads, a lamp each.
  json checks = json::array();
  const bool started = f.init == pw::InitState::Ready;
  const bool stopped = f.init == pw::InitState::Banner || f.init == pw::InitState::Inert;
  checks.push_back(check("Start", started ? "pass" : stopped ? "fail" : "wait", start_words(f.init)));
  switch (f.reading) {
    case Reading::None:
      checks.push_back(check("Reading the game", stopped ? "fail" : "wait", stopped ? "Not started" : "Not yet"));
      break;
    case Reading::Registered:
    case Reading::PhaseA: checks.push_back(check("Reading the game", "wait", "Its first readings")); break;
    case Reading::Running:
      checks.push_back(check("Reading the game", "pass", std::to_string(f.snapshots) + " readings so far"));
      break;
    case Reading::Inert: checks.push_back(check("Reading the game", "fail", "Stopped")); break;
  }
  if (f.stop == Stop::CoreFault) {
    checks.push_back(check("The core", "fail", "Stopped after an internal error"));
  } else if (!f.part_troubles.empty()) {
    checks.push_back(check("The core", "warn", "Part of it is off after an internal error: Problems, on Home, says which"));
  } else {
    checks.push_back(check("The core", "pass", "Running"));
  }
  // The providers file, once read: refused, in words (its line, never its text); else nothing to say here.
  if (f.ai != nullptr && f.ai->files == AiFiles::Refused) {
    checks.push_back(check("The providers file", "fail", refusal_words(f.ai->refusal, f.ai->refusal_line)));
  }
  checks.push_back(check("Anti-cheat watch", f.watcher ? "pass" : "fail",
                         f.watcher ? "Checks the game's modules every minute" : "Not running"));
  checks.push_back(log_check(f));
  if (f.recording_asked) {
    checks.push_back(f.recording ? check("Recording", "pass", std::to_string(f.recorded) + " lines recorded")
                                 : check("Recording", "fail", "It could not start"));
  }
  if (f.graceui != 0) checks.push_back(check("GraceUI", "pass", "Connected, version " + packed_version(f.graceui)));

  // What it reads, once a snapshot has said: a lamp a group, those not tested yet on one line. A group its breaker
  // stopped this session (`tripped`) is Problems' too; one that is off with no such fault was never read here: its
  // place was not found in this build of the game.
  if (f.have_health) {
    std::string untested;
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      const proto::GroupHealth& h = f.health.groups[g];
      const char* name = group_words(static_cast<proto::Group>(g));
      if ((f.tripped & (1ull << g)) != 0) {
        checks.push_back(check(name, "fail", "Stopped after faults"));
      } else if (h.state == proto::GroupState::Tripped) {
        checks.push_back(check(name, "warn", "Not read on this game build"));
      } else if (h.state == proto::GroupState::Ok) {
        checks.push_back(check(name, "pass", "Read, its self-test passed"));
      } else {
        untested += (untested.empty() ? "" : "; ") + std::string(name);
      }
    }
    if (!untested.empty()) checks.push_back(check("Still to be tested", "wait", untested));
  }
  // The Compatibility tab's checks, a member of the same body (GraceUI D185's `props.field`): one topic for the page.
  json body{{"items", std::move(items)}, {"compatibility", compatibility_body(f)}};
  put_parts(body, std::move(checks));
  return body;
}

json compatibility_body(const SpaceFacts& f) {
  json checks = json::array();
  if (f.build_known) {
    // Supported once the game is read (O114); until then a start under way waits, and a stopped one fails.
    const bool read = f.build_supported && f.reading != Reading::None;
    const char* state = read ? "pass" : f.build_supported && f.stop_text.empty() ? "wait" : "fail";
    checks.push_back(check("Game build " + build_of(f.build), state,
                           read                ? "Supported"
                           : f.stop_own_files  ? "EldenNet's files for it are incomplete"
                           : f.build_supported ? "Recognised, not readable yet"
                                               : "Not supported yet"));
  }
  checks.push_back(check("EldenNet " + shown_version(f), "pass",
                         f.saved != nullptr ? ""
                         : f.launcher ? "Started by the EldenNet launcher"
                                    : "Started by another loader; EldenNet started its crash watch itself"));
  if (f.graceui != 0) {
    checks.push_back(check("GraceUI " + packed_version(f.graceui), "pass",
                           "EldenNet needs GraceUI " + version_of(f.floor) + " or later"));
  }
  return json{{"checks", std::move(checks)}};
}


// ---- AI (PAGES §4.6.2). Projections only: the configuration's ids, our words and numbers; a base URL on Providers
// alone (PV2); a key's status, never a key; never an id a server listed, never the model's text (PV4).

// 12345 as "12,345": a tile's number.
std::string grouped(std::uint64_t n) {
  std::string digits = std::to_string(n);
  for (std::size_t at = digits.size(); at > 3; at -= 3) digits.insert(at - 3, ",");
  return digits;
}

json column(std::string_view id, std::string_view label, bool numeric = false) {
  json c{{"id", id}, {"label", label}};
  if (numeric) c["numeric"] = true;
  return c;
}

// What went wrong, as the end of a sentence about a provider ("… could not be reached").
const char* failure_words(AiFailure f) noexcept {
  switch (f) {
    case AiFailure::None: return "";
    case AiFailure::Unreachable: return "Could not be reached.";
    case AiFailure::KeyRefused: return "Refused the key.";
    case AiFailure::RateLimited: return "Asked EldenNet to wait: too many requests.";
    case AiFailure::TimedOut: return "Took too long to answer.";
    case AiFailure::BadReply: return "Answered with something EldenNet could not read.";
    case AiFailure::BadRequest: return "Refused the request: the model may not exist there.";
    case AiFailure::Refused: return "Declined to answer.";
    case AiFailure::GateClosed: return "Not sent: model calls wait until this session is confirmed offline and solo.";
    case AiFailure::Busy: return "Not sent: the provider was busy with other calls.";
    case AiFailure::NoProvider: return "Not sent: no provider answers for it.";
    case AiFailure::Cancelled: return "Stopped before it finished.";
  }
  return "";
}

std::string seconds_of(std::int64_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%.2f s", static_cast<double>(ms) / 1000.0);
  return text;
}

const AiProvider* provider_of(const AiFacts& ai, std::string_view id) {
  for (const AiProvider& p : ai.providers) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

const AiSlot* slot_of(const AiFacts& ai, std::string_view slot) {
  for (const AiSlot& s : ai.slots) {
    if (s.slot == slot) return &s;
  }
  return nullptr;
}

// The banner's own words at L1 (en-core's, "EldenNet inactive: …", O95's one form), at most 200 bytes, cut at a
// character: the greyed pages' words, the AI pages' lead and their refusals alike.
std::string banner_words(const SpaceFacts& f) {
  std::string words = f.stop_text.empty() ? std::string("EldenNet inactive: Home's Problems say why.")
                                          : std::string(f.stop_text);
  if (words.size() > 200) {
    std::size_t cut = 200;
    while (cut > 0 && (static_cast<unsigned char>(words[cut]) & 0xC0) == 0x80) --cut;  // at a character
    words.resize(cut);
  }
  return words;
}

// The jobs a provider does, in the pages' order (the owner's five, 2026-12-24), each with its two rows on AI › Models and
// servers: its provider, which is all a job needs, and, for whoever wants one, its model's name.
struct Job {
  std::string_view slot;
  std::string_view key;  // the name's
  std::string_view provider_key;
};
constexpr std::array<Job, 5> kJobs = {{
    {proto::kDialogue, "slots.dialogue.model", "slots.dialogue.provider"},
    {proto::kBarkPool, "slots.bark_pool.model", "slots.bark_pool.provider"},
    {proto::kDecisions, "slots.decisions.model", "slots.decisions.provider"},
    {proto::kActions, "slots.actions.model", "slots.actions.provider"},
    {proto::kMemory, "slots.memory.model", "slots.memory.provider"},
}};
constexpr std::string_view kProviderChoices = "ai.choices.providers";
constexpr std::string_view kProviders = "providers";  // the services and the player's own servers, a table each
constexpr std::string_view kWhereKey = "ai.where";     // where models run: the setting, and the cards it shows
constexpr std::string_view kBudgets = "ai.budgets";  // every job's fixed budgets, a table
constexpr std::string_view kContentTopic = "content";  // Content packs, a member per section

// Which of a job's two rows a setting's key is.
enum class Part : std::uint8_t { Model, Provider };
struct JobRow {
  const Job* job = nullptr;
  Part part = Part::Model;
};

JobRow row_of_key(std::string_view key) {
  for (const Job& j : kJobs) {
    if (j.key == key) return {&j, Part::Model};
    if (j.provider_key == key) return {&j, Part::Provider};
  }
  return {};
}

const Job* job_of_slot(std::string_view slot) {
  for (const Job& j : kJobs) {
    if (j.slot == slot) return &j;
  }
  return nullptr;
}

// A provider whose last call was refused for its key, or for want of one: no job's choice until it has a key again.
bool key_refused(const AiProvider& p) noexcept { return p.disabled || p.key == AiKey::Rejected; }

// Why a refused provider is not a job's choice, in the player's words.
std::string refused_words(const AiProvider& p) {
  return p.key_place == AiKeyPlace::None ? p.name + " asks for a key: paste it on its row first."
                                         : p.name + " refused its key: paste it again on its row first.";
}

// A provider as the pages name it, by its id; the id where it is no longer there.
std::string name_of(const AiFacts& ai, std::string_view id) {
  const AiProvider* p = provider_of(ai, id);
  return p != nullptr ? p->name : std::string(id);
}

// Whether a provider is on the side the player runs models on.
bool on_side(const AiFacts& ai, const AiProvider& p) noexcept {
  return ai.where == AiWhere::Both || (ai.where == AiWhere::Cloud) == p.cloud;
}

// Whether characters would answer now: the AI pages then lead with another job's trouble, if there is one.
bool ai_ready(const SpaceFacts& f) {
  const AiFacts& ai = *f.ai;
  if (f.level == Level::Inactive || f.ai_paused || (ai.files == AiFiles::Refused && !ai.kept) || !f.gate_open) return false;
  const auto talk = std::find_if(ai.slots.begin(), ai.slots.end(), [](const AiSlot& s) { return s.slot == proto::kDialogue; });
  if (talk == ai.slots.end() || talk->model.empty() || !talk->healthy) return false;
  const AiProvider* p = provider_of(ai, talk->provider);
  if (p != nullptr && (p->key == AiKey::Missing || p->key == AiKey::Rejected)) return false;
  if (p != nullptr && p->wants_name && talk->titled) return false;
  return f.saved != nullptr || f.level >= Level::SpeakingInPart;
}

// Why a provider cannot answer now, as a sentence of its own, or nothing: its key, then its last model list, then the
// rest it takes after failures.
std::string provider_trouble(const AiProvider& p) {
  if (p.key == AiKey::Missing) return p.name + " waits for its key: paste it on its row.";
  if (key_refused(p)) {
    return p.key_place == AiKeyPlace::None ? p.name + " asks for a key: paste it on its row."
                                           : p.name + " refused its key: paste it again on its row.";
  }
  if (p.asked == AiStep::Failed && p.why == AiFailure::Unreachable) {
    return p.name + (p.cloud ? " cannot be reached: is this PC online?" : " does not answer: is it switched on?");
  }
  if (p.asked == AiStep::Failed && p.why == AiFailure::TimedOut) return p.name + " takes too long to answer.";
  return {};
}

// A server that holds several models, or a service, may insist on a model's name: said with the way to give it one.
std::string wants_name_words(const std::string& who, std::string_view jobs) {
  return who + " wants a model's name: type one for " + std::string(jobs) +
         " on AI › Models and servers, under Advanced.";
}

// What the AI can do now and why, which AI › Models and servers leads with (PAGES §4.4): what stands in the way (L2, no
// healthy model, the gate), else that Dialogue is ready.
std::string ai_cause(const SpaceFacts& f) {
  const AiFacts& ai = *f.ai;
  if (f.level == Level::Inactive) return banner_words(f);  // the greyed page's one form (O95)
  if (f.ai_paused) {  // D15: whatever else holds, nothing is sent until it is off
    return "AI is paused for this session, so EldenNet calls no model. Turn Pause AI off in the quick switches to "
           "call one again.";
  }
  if (ai.files == AiFiles::Refused && !ai.kept) {
    return "Your providers file has a problem, so EldenNet calls no model: System › Status says what.";
  }
  const AiSlot* talk = slot_of(ai, proto::kDialogue);
  const AiProvider* p = talk != nullptr ? provider_of(ai, talk->provider) : nullptr;
  // A player whose jobs still wait on the other side: for a server of their own, or for a service's key.
  const bool moving = p != nullptr && !on_side(ai, *p);
  if (talk == nullptr || talk->model.empty() || moving) {
    const std::string until = moving ? " Until then " + p->name + " answers." : std::string();
    if (f.gate_open && ai.searching) return "Looking for a server on this PC." + until;
    // Of those on the player's side: one that answers, else one that is being asked, else what keeps the first.
    const AiProvider* there = nullptr;
    const auto rank = [](const AiProvider& a) {
      return a.asked == AiStep::Passed && provider_trouble(a).empty() ? 2 : a.asked == AiStep::Running ? 1 : 0;
    };
    for (const AiProvider& a : ai.providers) {
      if (on_side(ai, a) && (there == nullptr || rank(a) > rank(*there))) there = &a;
    }
    if (there != nullptr) {
      if (there->asked == AiStep::Running) return "Asking " + there->name + " for its models." + until;
      if (std::string why = provider_trouble(*there); !why.empty()) return why + until;
      if (there->asked == AiStep::Passed) {
        return there->name + " answers. Choose it for Dialogue under Who does what." + until;
      }
    }
    if (ai.where == AiWhere::Own && !f.gate_open) {
      return "Your servers are asked for their models once EldenNet has confirmed that this session is offline and solo.";
    }
    if (ai.where == AiWhere::Own && there == nullptr) {
      return "No server yet: start one on this PC and it shows here, or add its address below." + until;
    }
    if (ai.providers.empty()) {
      return ai.where == AiWhere::Both ? "Nothing runs the models yet: paste a service's key, or add a server of your own."
                                       : "Nobody can answer you yet: paste the key of a service below.";
    }
    return "Nobody does Dialogue yet: choose its provider under Who does what.";
  }
  if (p != nullptr) {
    if (std::string why = provider_trouble(*p); !why.empty()) return why;
    if (p->wants_name && talk->titled) return wants_name_words(p->name, job_words(talk->slot));
  }
  if (!talk->healthy) {
    return "Nobody answers for Dialogue now: its provider rests after failures, and is tried again within a minute.";
  }
  if (!f.gate_open) {
    if (f.badge || f.gate_why == Unclean::NotSolo || f.gate_why == Unclean::Lobby) {
      return "Model calls wait while you play with others online.";
    }
    if (f.gate_why == Unclean::CoopMod) return "Model calls wait while a co-op mod is loaded.";
    return "Model calls wait until EldenNet has confirmed that this session is offline and solo.";
  }
  // At the title nobody is there to talk to yet, so a model that answers is all that can be ready.
  const bool title = f.where == Where::Title && p != nullptr && p->asked == AiStep::Passed;
  if (f.saved != nullptr || title) return "Dialogue is ready for when you play. Try every job checks every provider now.";
  if (f.level == Level::Starting) return "EldenNet is still starting.";
  if (f.level >= Level::SpeakingInPart) {
    return f.talk_off ? "Dialogue is ready, but conversations are off for this session after an internal error."
                      : "Dialogue is ready: characters answer when you speak to them.";
  }
  return "Characters speak once Dialogue's provider answers. Try every job checks every provider meanwhile.";
}

// "Memory", "Combat and Memory".
std::string listed_jobs(const std::vector<std::string_view>& slots) {
  std::string out;
  for (std::size_t i = 0; i < slots.size(); ++i) {
    if (i != 0) out += i + 1 == slots.size() ? " and " : ", ";
    out += job_words(slots[i]);
  }
  return out;
}

// With Dialogue ready, what else stands in the way: the first server in trouble with the jobs it does, those that
// have no stand-in first, else a job whose models rest.
std::string job_trouble(const AiFacts& ai) {
  for (const AiProvider& p : ai.providers) {
    const std::string why = provider_trouble(p);
    std::vector<std::string_view> waiting, helped;
    if (why.empty()) {
      if (!p.wants_name) continue;
      for (const AiSlot& s : ai.slots) {
        if (s.titled && s.provider == p.id) waiting.push_back(s.slot);
      }
      if (!waiting.empty()) return wants_name_words(p.name, listed_jobs(waiting));
      continue;
    }
    for (const AiSlot& s : ai.slots) {
      if (s.model.empty() || s.provider != p.id) continue;
      (s.fallback.empty() || s.fallback_provider == p.id ? waiting : helped).push_back(s.slot);
    }
    if (!waiting.empty()) return why + " It does " + listed_jobs(waiting) + ".";
    if (!helped.empty()) return why + " A stand-in does " + listed_jobs(helped) + " until then.";
  }
  for (const AiSlot& s : ai.slots) {
    if (s.slot != proto::kDialogue && s.same_as.empty() && !s.model.empty() && !s.healthy) {
      return std::string(job_words(s.slot)) + "'s provider rests after failures, and is tried again within a minute.";
    }
  }
  return {};
}

json ai_status_body(const SpaceFacts& f) {
  if (f.ai == nullptr) return json::object();
  std::string words = ai_ready(f) ? job_trouble(*f.ai) : std::string();
  // With nothing in the way it says that Dialogue is ready: an empty line would read as something missing.
  if (words.empty()) words = ai_cause(f);
  return json{{"sentence", std::move(words)}};
}

// How a provider stands, in words and the lamp's tones: its key first, then its model list, then what its calls came
// to.
struct Standing {
  std::string words;
  const char* tone;
};

Standing standing_of(const AiProvider& p) {
  if (p.key == AiKey::Missing) return {"Waits for its key", "ember"};
  if (p.asked == AiStep::Running) return {"Asking for its models", "glint"};
  if (key_refused(p)) return {p.key_place == AiKeyPlace::None ? "Asks for a key" : "Refused its key", "rot"};
  if (p.wants_name) return {"Wants a model's name", "ember"};
  if (p.cooling_s != 0) return {"Cooling down, " + std::to_string(p.cooling_s) + " s left", "ember"};
  if (p.pairs_cooling != 0) {
    return {p.pairs_cooling == 1 ? "A model of it is resting after failures"
                                 : std::to_string(p.pairs_cooling) + " of its models are resting after failures",
            "ember"};
  }
  if (p.asked == AiStep::Failed) {
    if (p.why == AiFailure::Unreachable) {
      return {p.cloud ? "Cannot be reached: is this PC online?" : "Does not answer: is it switched on?", "rot"};
    }
    return {p.why == AiFailure::None ? "Answered with something EldenNet could not read." : failure_words(p.why), "rot"};
  }
  if (p.asked == AiStep::Passed) {
    // A job needs no name from the list, so a server that lists nothing is as good as any; Ollama alone answers by
    // name only, and one with nothing listed has nothing to answer with.
    if (p.listed == 0 && p.base_url.find(":11434/") != std::string::npos) {
      return {"Answers, but it has no model yet", "ember"};
    }
    if (p.list_ms < 100) return {"Answers at once", "moss"};
    char text[32];
    std::snprintf(text, sizeof text, "Answers in %.1f s", static_cast<double>(p.list_ms) / 1000.0);
    return {text, "moss"};
  }
  return p.answered_ms < 0 ? Standing{"Not asked yet", "glint"} : Standing{"Answers", "moss"};
}

// What a provider's newest list held: "talker-small loaded, 2 more", or "3 models". An id with a path in it is not
// shown (PV5).
std::string models_words(const AiProvider& p) {
  if (p.asked != AiStep::Passed || p.listed <= 0) return {};
  const auto named = std::find_if(p.loaded.begin(), p.loaded.end(), [](const std::string& id) { return pickable(id); });
  if (named != p.loaded.end()) return *named + " loaded" + (p.listed > 1 ? ", " + grouped(p.listed - 1) + " more" : "");
  return p.listed == 1 ? std::string("1 model") : grouped(p.listed) + " models";
}

// AI › Models and servers' two tables, in First light too: the services in the cloud, those EldenNet knows offered with
// their key's field before they are added, and the player's own servers; each row's jobs and the rest in its drawer
// (GraceUI D256).
json providers_body(const SpaceFacts& f) {
  if (f.ai == nullptr) return json::object();
  const AiFacts& ai = *f.ai;
  const auto drawer = [](std::string_view id, std::string_view label) {
    return json{{"id", id}, {"label", label}, {"drawer", true}};
  };
  // The key column is the row's secret (GraceUI D194, D197): its status alone, never the key: "set" (one kept),
  // "refused" (its last call was refused for its key, or for want of one: the field stays for a new one), "none" (no
  // key's place and none asked for, or http:// on another computer: no field) or "" (none kept yet).
  const auto row = [&](const AiProvider& p) {
    const char* key = p.key == AiKey::Set        ? "set"
                      : p.key == AiKey::Rejected ? "refused"
                      : p.key == AiKey::NotNeeded ? "none"
                                                  : "";
    std::string jobs;
    for (const std::string_view s : p.slots) jobs += std::string(jobs.empty() ? "" : ", ") + job_words(s);
    const Standing now = standing_of(p);
    return json{{"id", p.id}, {"name", p.name}, {"key", key}, {"state", now.words}, {"state_tone", now.tone},
                {"models", models_words(p)}, {"address", p.base_url}, {"jobs", jobs.empty() ? std::string("None") : jobs},
                {"answered", p.answered_ms < 0 ? std::string("Not this session")
                                               : clock_of(static_cast<std::uint64_t>(p.answered_ms))}};
  };
  json services = json::array();
  json own = json::array();
  bool own_key = false;  // a server of the player's own that keeps a key, or asks for one: the column is there for it
  for (const AiProvider& p : ai.offered) {
    if (p.cloud) services.push_back(row(p));
  }
  for (const AiProvider& p : ai.providers) {
    (p.cloud ? services : own).push_back(row(p));
    own_key = own_key || (!p.cloud && p.key != AiKey::NotNeeded);
  }
  const json key{{"id", "key"}, {"label", "Key"}};
  const json state{{"id", "state"}, {"label", "How it stands"}, {"tone", "state_tone"}};
  json service_columns = json::array({column("name", "Service"), key, state, column("models", "Models"),
                                      drawer("address", "Address"), drawer("jobs", "Jobs"),
                                      drawer("answered", "Last answered")});
  json own_columns = json::array({column("name", "Server"), column("address", "Address")});
  if (own_key) own_columns.push_back(key);
  own_columns.push_back(state);
  own_columns.push_back(column("models", "Models"));
  own_columns.push_back(drawer("jobs", "Jobs"));
  own_columns.push_back(drawer("answered", "Last answered"));
  return json{{"services", json{{"columns", std::move(service_columns)}, {"rows", std::move(services)}}},
              {"own", json{{"columns", std::move(own_columns)}, {"rows", std::move(own)}}}};
}

// Which cards AI › Models and servers shows for where the player has models run: a truth for each (a section's
// shown_with).
json where_body(const SpaceFacts& f) {
  if (f.ai == nullptr) return json::object();
  return json{{"cloud", f.ai->where != AiWhere::Own}, {"own", f.ai->where != AiWhere::Cloud}};
}

// A time budget in words: "6 s", "1.5 s".
std::string budget_seconds(std::uint32_t ms) {
  char text[32];
  if (ms % 1000 == 0) {
    std::snprintf(text, sizeof text, "%u s", static_cast<unsigned>(ms / 1000));
  } else {
    std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(ms) / 1000.0);
  }
  return text;
}

// AI › Models and servers' Limits: a row per job, its fixed budgets, read-only (ARCH §11.4: the same in every preset).
json budgets_body(const SpaceFacts& f) {
  if (f.ai == nullptr) return json::object();
  json rows = json::array();
  for (const AiBudget& budget : f.ai->budgets) {
    if (job_of_slot(budget.slot) == nullptr) continue;
    char temperature[16];
    std::snprintf(temperature, sizeof temperature, "%g", budget.temperature);
    std::string first = budget_seconds(budget.first_token_ms);
    if (budget.first_token_local_ms != budget.first_token_ms) {
      first += ", " + budget_seconds(budget.first_token_local_ms) + " on a local server";
    }
    rows.push_back(json{{"id", budget.slot}, {"job", job_words(budget.slot)},
                        {"longest", std::to_string(budget.max_tokens) + " tokens"}, {"temperature", temperature},
                        {"first", std::move(first)}, {"whole", budget_seconds(budget.total_ms)},
                        {"retries", budget.retries == 0 ? std::string("None") : std::to_string(budget.retries)}});
  }
  json columns = json::array({json{{"id", "job"}, {"label", "Job"}}, json{{"id", "longest"}, {"label", "Longest answer"}},
                              json{{"id", "temperature"}, {"label", "Temperature"}, {"numeric", true}},
                              json{{"id", "first"}, {"label", "First token within"}},
                              json{{"id", "whole"}, {"label", "Whole answer within"}},
                              json{{"id", "retries"}, {"label", "Retries"}}});
  return json{{"columns", std::move(columns)}, {"rows", std::move(rows)}};
}

// A count with its noun, "1 file" or "3 files".
std::string counted(std::size_t n, std::string_view one, std::string_view many) {
  return std::to_string(n) + " " + std::string(n == 1 ? one : many);
}

// AI › Models and servers' Combat lines (kPoolsTopic): the pools' state in words, then a row per kind of character
// that may speak and per named one met who fights, its moments and lines counted. Never a line, a key or a prompt;
// nothing before the DLL fills the facts.
json pools_body(const SpaceFacts& f) {
  if (f.pools == nullptr) return json::object();  // absence is silent
  const proto::PoolsView& p = *f.pools;
  using S = proto::PoolState;
  std::string s;
  switch (p.state) {
    case S::Closed:
      s = "Combat lines start once EldenNet has found your saves.";
      break;
    case S::Unavailable:
      s = "New combat lines are unavailable this session, and fighters say their written lines instead. System › Logs "
          "says why.";
      break;
    case S::Off:
      s = "No lines are written in quiet moments. Write lines now has some written at once.";
      break;
    case S::Preparing:
      s = p.preparing.empty() ? std::string("Writing lines.") : "Writing lines for " + p.preparing + ".";
      break;
    case S::Paused:
      s = "Paused with the AI: nothing is written until you resume it.";
      break;
    case S::Held:
      s = "Held: no model call may go out now. System › Status says why.";
      break;
    case S::Talk:
      s = "Waiting while you talk: your local model serves the conversation alone.";
      break;
    case S::Fight:
      s = "Paused in a fight: writing resumes after a minute of calm.";
      break;
    case S::Prebake:
      s = "Write lines now is running: each kind of character's lines are written in turn.";
      break;
    case S::Ready:
      s = "Ready: everyone met so far has their lines.";
      break;
    case S::Spent:
      s = "This session's " + counted(p.max_jobs, "batch is", "batches are") +
          " used: the rest wait for the next session, or for Write lines now.";
      break;
    case S::Away:
      s = "Batches start in the world after a minute of calm, or at once with Write lines now.";
      break;
    case S::Calming:
      s = "Waiting for a minute of calm before the next batch.";
      break;
  }
  if (p.prebake && p.state == S::Preparing) {
    s += " Write lines now has started " + counted(p.prebake_jobs, "batch", "batches") + " so far.";
  }
  if (p.state != S::Closed && p.state != S::Unavailable && p.state != S::Off && p.state != S::Spent && p.jobs > 0) {
    s += " " + std::to_string(p.jobs) + " of " + counted(p.max_jobs, "batch", "batches") + " used this session.";
  }
  if (p.failed > 0) {
    s += " " + counted(p.failed, "moment", "moments") + " failed twice and will be tried again in an hour.";
  }
  json rows = json::array();
  for (const proto::PoolCardRow& c : p.cards) {
    rows.push_back(c.met ? json{{"kind", c.label}, {"moments", std::to_string(c.moments)},
                                {"lines", std::to_string(c.lines)}}
                         : json{{"kind", c.label}, {"moments", "Not met this session"}, {"lines", ""}});
  }
  return json{{"sentence", std::move(s)},
              {"columns", json::array({json{{"id", "kind"}, {"label", "Character"}},
                                       json{{"id", "moments"}, {"label", "Moments ready"}, {"numeric", true}},
                                       json{{"id", "lines"}, {"label", "Lines"}, {"numeric", true}}})},
              {"rows", std::move(rows)}};
}

// "0.2 s", "21 s": a try-out's time as its words give it.
std::string spoken_seconds(std::int64_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, ms < 9950 ? "%.1f s" : "%.0f s", static_cast<double>(ms) / 1000.0);
  return text;
}

// One job as the try-out left it: its line on the check list. What counts as quick is what the job is for: a reply's
// first words, a short line's, or, for what is written in the background, only that it comes.
json tried_job(const AiFacts& ai, const AiSelfTest& run, const AiJob& j) {
  const char* label = job_words(j.slot);
  switch (j.state) {
    case AiStep::Waiting: return check(label, "wait", "Waiting for its turn.");
    case AiStep::Running: return check(label, "wait", "Asking " + name_of(ai, j.provider) + ".");
    case AiStep::Skipped: {
      if (j.model.empty()) return check(label, "warn", "Has no provider yet.");
      const auto l = std::find_if(run.lists.begin(), run.lists.end(), [&](const AiList& a) { return a.provider == j.provider; });
      if (l != run.lists.end() && l->why != AiFailure::None) {
        return check(label, "fail", name_of(ai, j.provider) + ": " + failure_words(l->why));
      }
      return check(label, "warn", "Not tried.");
    }
    case AiStep::Failed: {
      const AiSlot* slot = slot_of(ai, j.slot);
      if (j.why == AiFailure::BadRequest && slot != nullptr && slot->titled) {
        return check(label, "fail", wants_name_words(name_of(ai, j.provider), label));
      }
      const std::string who = proto::shown_model(j.model) ? j.model : std::string("Its model");
      return check(label, "fail", j.why == AiFailure::None
                                      ? who + " answered, but not in the form asked for: choose another model for it."
                                      : name_of(ai, j.provider) + ": " + failure_words(j.why));
    }
    case AiStep::Passed: break;
  }
  std::string words;
  bool good = true;
  if (j.slot == proto::kDialogue) {
    words = "First words after " + spoken_seconds(j.first_page_ms);
    good = j.verdict == AiVerdict::Quick;
    words += good                                 ? ": quick enough for a conversation."
             : j.verdict == AiVerdict::Acceptable ? ": a little late for a conversation."
                                                  : ": replies will feel late. A smaller model or a faster server helps.";
  } else if (j.slot == proto::kDecisions) {
    good = j.total_ms <= 1500;
    words = "Answers in " + spoken_seconds(j.total_ms) + (good ? "." : ": people wait that long before anybody answers.");
  } else if (j.slot == proto::kMemory && j.total_ms > 15'000) {
    good = false;
    words = "Works, but slowly: " + spoken_seconds(j.total_ms) + " for a few words. Characters may remember a talk late.";
  } else {
    words = j.slot == proto::kBarkPool ? "Works. These lines are written ahead, so their speed does not matter." : "Works.";
  }
  if (j.stood_in) {
    good = false;
    words = "Its stand-in answered, not its model. " + words;
  }
  return check(label, good ? "pass" : "warn", words);
}

// "Try every job": a line per job, and in one sentence what they come to.
json selftest_body(const SpaceFacts& f) {
  if (f.ai == nullptr || !f.ai->selftest.ran) return json::object();  // absence is silent: nothing before a run
  const AiSelfTest& st = f.ai->selftest;
  json checks = json::array();
  int passed = 0;
  for (const AiJob& j : st.jobs) {
    checks.push_back(tried_job(*f.ai, st, j));
    passed += j.state == AiStep::Passed ? 1 : 0;
  }
  const std::size_t of = st.jobs.size();
  std::string s = st.running ? std::string("Trying every job: it takes about ten seconds.")
                  : static_cast<std::size_t>(passed) == of
                      ? std::string("Every job gets an answer.")
                      : std::to_string(passed) + " of " + std::to_string(of) + " jobs get an answer.";
  return json{{"sentence", std::move(s)}, {"checks", std::move(checks)}};
}

// Every job's provider picker's choices: providers.toml's providers on the side the player runs models on, in its order,
// but one whose last call was refused for its key (a job's pick of it stays shown, unlisted, and its row says why).
json provider_choices_body(const SpaceFacts& f) {
  json choices = json::array();
  if (f.ai != nullptr) {
    for (const AiProvider& p : f.ai->providers) {
      if (!key_refused(p) && on_side(*f.ai, p)) choices.push_back(json{{"value", p.id}, {"label", p.name}});
    }
  }
  const bool cloud = f.ai == nullptr || f.ai->where == AiWhere::Cloud;
  return json{{"choices", std::move(choices)}, {"empty", cloud ? "Paste a service's key first" : "Add a server first"}};
}

// ---- The session's model calls in figures (space.hpp; O239): over AI › Payloads' list, and Home's one line on them.

// A reported cost as the provider gave it, its unit the provider's (D18): six decimals at most, no trailing zeros.
std::string cost_of(double cost) {
  char text[32];
  std::snprintf(text, sizeof text, "%.6f", cost);
  std::string out = text;
  while (out.size() > 1 && out.back() == '0') out.pop_back();
  if (!out.empty() && out.back() == '.') out.pop_back();
  return out;
}

std::string calls_counted(std::uint64_t n, std::string_view what) {
  return (n == 0 ? std::string("no ") + std::string(what) + "s"
          : n == 1 ? std::string("1 ") + std::string(what)
                   : grouped(n) + " " + std::string(what) + "s");
}

// A column whose cell takes the colour its row's member `tone` names (GraceUI D400; call_tones.hpp).
json toned_column(std::string_view id, std::string_view label, std::string_view tone) {
  json c = column(id, label);
  c["tone"] = tone;
  return c;
}

// Home's one line on the model: how many calls, and whether any failed. The calls themselves are on AI › Payloads.
std::string calls_words(const proto::CallUsage& u) {
  if (u.calls == 0) return "No call to a model yet this session.";
  if (u.calls == 1) return u.failures == 0 ? "1 call to a model this session, and it worked."
                                           : "1 call to a model this session, and it failed.";
  return calls_counted(u.calls, "call") + " to a model this session, " +
         (u.failures == 0 ? "none" : u.failures >= u.calls ? "and all" : grouped(u.failures)) + " failed.";
}

// The hour's line: the calls for unasked lines in the last hour, and every request the model client sent in it against
// the bound (budget.requests_per_hour), which counts them all, retries included.
std::string hour_words(const proto::CallUsage& u) {
  std::string words = "In the last hour: " + calls_counted(u.own_initiative_hour, "call") + " for unasked lines, and ";
  if (u.bound == 0) return words + calls_counted(u.requests_hour, "request") + " sent.";
  return words + grouped(u.requests_hour) + " of the " + grouped(u.bound) + " requests EldenNet may send in an hour.";
}

json usage_body(const SpaceFacts& f) {
  if (f.calls == nullptr) return json::object();
  const proto::CallUsage& u = f.calls->usage;
  const auto tile = [](std::string_view label, std::string value) {
    return json{{"label", label}, {"value", std::move(value)}};
  };
  json tiles = json::array({tile("Calls", grouped(u.calls)), tile("Tokens in", grouped(u.tokens_in)),
                            tile("Tokens out", grouped(u.tokens_out)), tile("Failures", grouped(u.failures))});
  if (u.cost_calls != 0) {  // D18: only what a provider's reply reported, whose unit it does not say
    json cost = tile("Cost", cost_of(u.cost));
    cost["unit"] = u.cost_calls == 1 ? std::string("for 1 call") : "for " + grouped(u.cost_calls) + " calls";
    tiles.push_back(std::move(cost));
  }
  // The unit is said below the tiles: a tile's caption and unit keep to a few words, for a phone and the game's menu.
  std::string under = hour_words(u);
  if (u.cost_calls != 0) under += " The cost is in the provider's own unit.";
  return json{{"tiles", std::move(tiles)}, {"sentence", std::move(under)}, {"home", {{"sentence", calls_words(u)}}}};
}

// ---- System › Performance and System › Traces (space.hpp): EldenNet's own figures alone, in our words and numbers.

// A step's time as Performance shows it: "0.05 ms" under 10 ms, "12.3 ms" under a second, else in seconds.
std::string step_of(std::uint64_t us) {
  if (us >= 1'000'000) return seconds_of(static_cast<std::int64_t>(us / 1000));
  char text[32];
  std::snprintf(text, sizeof text, us < 10'000 ? "%.2f ms" : "%.1f ms", static_cast<double>(us) / 1000.0);
  return text;
}

// A file's size as Performance shows it: "184 KB", "3.4 MB".
std::string size_of(std::uint64_t bytes) {
  if (bytes < 1'000'000) return grouped((bytes + 999) / 1000) + " KB";
  char text[32];
  std::snprintf(text, sizeof text, "%.1f MB", static_cast<double>(bytes) / 1'000'000.0);
  return text;
}

json performance_body(const SpaceFacts& f) {
  if (f.perf == nullptr) return json::object();
  const proto::PerfView& p = *f.perf;
  // The tiles: the core's step and the reader's, each once it has run (absence is silent).
  json tiles = json::array();
  if (p.core.steps != 0) tiles.push_back(item("99 in 100 core steps within", step_of(p.core.p99_us)));
  if (p.reader.steps != 0) tiles.push_back(item("99 in 100 game readings within", step_of(p.reader.p99_us)));
  // Budgets: C3's limits for the reader's step and for words in the game's frame, beside their figures; within passes,
  // over warns.
  json checks = json::array();
  const auto limit = [&](std::string_view label, std::uint64_t us, std::uint64_t max) {
    const bool within = us <= max;
    checks.push_back(check(label, within ? "pass" : "warn",
                           step_of(us) + (within ? ", within its " : ", over its ") + step_of(max) + " limit"));
  };
  if (p.reader.steps != 0) {
    limit("Reading the game: the mean step", p.reader.sum_us / p.reader.steps, proto::kReaderMeanUs);
    limit("Reading the game: 99 steps in 100", p.reader.p99_us, proto::kReaderP99Us);
  }
  if (p.frame.steps != 0) limit("Words over heads: 99 frames in 100", p.frame.p99_us, proto::kFrameP99Us);
  // Tasks: a row per kind of step that has run.
  json rows = json::array();
  const auto task = [&](std::string_view name, const proto::StepTimes& t) {
    if (t.steps == 0) return;
    rows.push_back(json{{"task", name},
                        {"steps", grouped(t.steps)},
                        {"mean", step_of(t.sum_us / t.steps)},
                        {"p99", step_of(t.p99_us)},
                        {"longest", step_of(t.max_us)}});
  };
  task("Reading the game: each step", p.reader);
  task("Reading the game: each reading built", p.reading);
  task("The core: each step", p.core);
  task("Words over heads: each frame", p.frame);
  json columns = json::array({column("task", "Task"), column("steps", "Steps", true), column("mean", "Mean", true),
                              column("p99", "99 in 100 within", true), column("longest", "Longest", true)});
  // Storage, in words: the played character's file and its backups, and the conversations' log, once the core's is
  // known.
  json items = json::array();
  if (f.memory != nullptr && f.memory->loaded) {
    std::string kept = "Kept in a file of this character's own";
    if (f.memory->bytes != 0) kept += ", " + size_of(f.memory->bytes);
    items.push_back(item("Memories", std::move(kept)));
    std::string backups = f.memory->backups == 0 ? std::string("None yet") : std::to_string(f.memory->backups);
    if (!f.memory->backup_times.empty()) backups += ", the newest from " + time_words(f.memory->backup_times.front());
    items.push_back(item("Backups", std::move(backups)));
  } else {
    items.push_back(item("Memories", "No file is open: each character's are in a file of its own, opened as you play it"));
  }
  if (p.log_known) {
    std::string held = grouped(p.log_entries) + (p.log_entries == 1 ? " entry" : " entries") +
                       " from this session's conversations, " + grouped(p.log_capacity) + " at most";
    if (p.log_dropped != 0) held += "; the " + grouped(p.log_dropped) + " oldest gave way to newer ones";
    items.push_back(item("Kept in memory", std::move(held)));
  }
  json body = json::object();
  body["tiles"] = std::move(tiles);
  body["budgets"] = json{{"checks", std::move(checks)}};
  body["tasks"] = json{{"columns", std::move(columns)}, {"rows", std::move(rows)}};
  body["storage"] = json{{"items", std::move(items)}};
  return body;
}

// Whether Dialogue's model runs on a local provider (this PC, or one of the home network), for C5's
// targets; a cloud provider's otherwise, or before EldenNet knows (the default presets are cloud ones, O88).
bool local_dialogue(const SpaceFacts& f) {
  if (f.ai == nullptr) return false;
  const AiSlot* s = slot_of(*f.ai, proto::kDialogue);
  const AiProvider* p = s != nullptr ? provider_of(*f.ai, s->provider) : nullptr;
  return p != nullptr && !p->cloud;
}

// A target as the sentence gives it: "1.6 s".
std::string target_of(std::int64_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(ms) / 1000.0);
  return text;
}

// Traces' sentence, one line in game: the session's first pages against C5's targets for where Dialogue's
// model runs; with no line shown yet, the calls for one that ended with nothing on screen (AI › Payloads says why).
std::string traces_words(const proto::TraceSummary& s, bool local) {
  if (s.lines == 0) {
    if (s.unshown == 0) return "No line has reached the screen yet this session.";
    return "No line has reached the screen yet this session: " + calls_counted(s.unshown, "call") +
           (s.unshown == 1 ? " for a line" : " for lines") + " ended with no page shown. AI › Payloads says why.";
  }
  const proto::PageTargets t = local ? proto::kLocalTargets : proto::kCloudTargets;
  const bool half = s.first_page_median_ms <= t.median_ms;
  std::string words = std::string("With a ") + (local ? "local" : "cloud") + " model EldenNet aims to show half the lines within " +
                      target_of(t.median_ms);
  if (s.first_page_p90_ms < 0) return words + (half ? ", and does." : ", and does not yet.");
  const bool most = s.first_page_p90_ms <= t.p90_ms;
  words += ", and 9 in 10 within " + target_of(t.p90_ms) + ". ";
  return words + (half && most ? "It does both."
                  : half       ? "It does the first, not the second."
                  : most       ? "It does the second, not the first."
                               : "It does neither yet.");
}

json traces_body(const SpaceFacts& f) {
  if (f.traces == nullptr) return json::object();
  const proto::TraceSummary& s = f.traces->summary;
  json tiles = json::array();
  if (s.first_page_median_ms >= 0) tiles.push_back(item("Half the lines show within", seconds_of(s.first_page_median_ms)));
  if (s.first_page_p90_ms >= 0) tiles.push_back(item("9 in 10 lines show within", seconds_of(s.first_page_p90_ms)));
  if (s.first_token_median_ms >= 0) {
    tiles.push_back(item("Half the answers start within", seconds_of(s.first_token_median_ms)));
  }
  // The lines shown, of the calls for one when some were not (still waiting, or ended with no page).
  json lines = item("Lines this session", grouped(s.lines));
  if (s.calls > s.lines) lines["unit"] = "of " + grouped(s.calls) + " shown";
  tiles.push_back(std::move(lines));
  // The table: a row per line's call kept, newest first, every time from its send; none of its text, its speaker, its
  // provider or its model.
  json rows = json::array();
  for (const proto::TraceRow& r : f.traces->rows) {
    json row{{"time", clock_of(r.at_ms)}, {"kind", proto::words(r.kind)}};
    if (const char* job = job_words(r.slot); *job != '\0') row["slot"] = job;
    const auto put = [&](const char* id, std::int64_t ms) {
      if (ms >= 0) row[id] = seconds_of(ms);
    };
    put("queue", r.queue_ms);
    put("first_token", r.first_token_ms);
    put("first_page", r.first_page_ms);
    put("total", r.total_ms);
    if (const char* v = proto::words(r.verdict); *v != '\0') row["verdict"] = v;
    tone(row, "verdict_tone", verdict_tone(r.verdict));
    rows.push_back(std::move(row));
  }
  json columns = json::array({column("time", "Time"), column("kind", "Kind"), column("slot", "Job"),
                              column("queue", "Queue", true), column("first_token", "First token", true),
                              column("first_page", "First page shown", true), column("total", "Total", true),
                              toned_column("verdict", "Verdict", "verdict_tone")});
  json body = json::object();
  body["tiles"] = std::move(tiles);
  body["sentence"] = traces_words(s, local_dialogue(f));
  body["columns"] = std::move(columns);
  body["rows"] = std::move(rows);
  return body;
}

// GraceUI's framework topic (D188): the pages greyed, each with its words. At L1 Home and the AI pages (PAGES §4.4;
// System and Settings stay usable), with the banner's own words (O95: one form, en-core's "EldenNet inactive: …"); at
// L2, or with no healthy model, every page stays usable and the AI pages lead with the cause (ai.status). The memory
// pages before a playthrough is loaded (PAGES §4.6.4, §4.6.5): "Load a character to see this."; with features.memory
// off (`remembers`), which loading a character would not mend, the setting that empties them, or why the character's
// file is not open though the character is (`memory_troubles`); and with the setting, in `settings` its
// key, so that GraceUI links to its row (since 0.2.146). Never otherwise: a link to a setting that is on would mislead.
json space_state_body(const SpaceFacts& f, bool remembers) {
  json greyed = json::object();
  json settings = json::object();
  if (f.level == Level::Inactive) {
    const std::string words = banner_words(f);
    for (const char* page : {"home", "ai.models", "ai.payloads"}) {
      greyed[page] = words;
    }
  }
  if (f.memory == nullptr || !f.memory->loaded) {
    const bool closed = f.saved != nullptr;  // the game is: the character is one of the saved ones (saved.hpp)
    const auto off =
        std::find_if(f.memory_troubles.begin(), f.memory_troubles.end(), [](const auto& t) { return t.off; });
    const std::string words = !closed && off != f.memory_troubles.end() ? off->words
                        : closed && f.saved->shown         ? "Opening this character's memories."
                        : closed && f.saved->rows.empty() ? "No saved character yet: EldenNet keeps a character's "
                                                            "memories from the first time you play it."
                        : closed    ? "None of your saved characters opens now. Home › Saved characters says why."
                        : remembers ? "Load a character to see this."
                                    : "They remember you is off, on Behaviour › Awareness. Turn it on, then load your "
                                      "character.";
    for (const char* page : {"history.events", "history.conversations", "history.memories",
                             "history.world", "encyclopedia"}) {
      if (greyed.contains(page)) continue;
      if (closed && std::string_view(page) == "history.world") continue;  // no such page (off_game.toml)
      greyed[page] = words;
      if (!remembers && !closed) settings[page] = "features.memory";
    }
  }
  json body = {{"greyed", std::move(greyed)}};
  if (!settings.empty()) body["settings"] = std::move(settings);
  return body;
}

// ---- Content packs (PAGES §4.6.9): one topic, a member per section (GraceUI D185's props.field), read-only. What
// en-core's projection holds, in our words: counts, the ids disable.toml turned off, paths relative to the overrides
// folder (PV5, checked again here), lines and the content layer's fixed words; never a file's text (SP1). Knowledge and
// event rules are "Included", never counted (SP5), and a list or a count with nothing in it is left out (SP5).

const char* override_words(proto::OverrideState s) noexcept {
  switch (s) {
    case proto::OverrideState::Loaded: return "Loaded";
    case proto::OverrideState::Refused: return "Refused";
    case proto::OverrideState::Waiting: return "Not loaded: another file was refused";
    case proto::OverrideState::LeftOut: return "Not read";
    case proto::OverrideState::Kept: return "Refused: the earlier version stays in use";
  }
  return "";
}

const char* layer_words(proto::ReloadLayer l) noexcept {
  switch (l) {
    case proto::ReloadLayer::All: return "Shipped content and your overrides";
    case proto::ReloadLayer::Overrides: return "Your overrides";
  }
  return "";
}

std::string reload_words(const proto::ContentReload& r) {
  if (r.ok) {
    if (r.warnings == 0) return "Loaded";
    return r.warnings == 1 ? "Loaded, with a warning" : "Loaded, with " + std::to_string(r.warnings) + " warnings";
  }
  const std::string n = r.errors == 1 ? "a problem" : std::to_string(r.errors) + " problems";
  return "Refused for " + n + (r.earlier ? ": the content loaded before stays in use" : ": no content is in use");
}

std::string joined(const std::vector<std::string>& ids) {
  std::string out;
  for (const std::string& id : ids) out += (out.empty() ? "" : ", ") + id;
  return out;
}

// A content problem as a whole sentence: the loader writes what is wrong after the key's name ("voice.cadence: is
// longer than 60 words"), or alone where the whole file is meant, as its log line wants it. A key keeps its name; a
// problem that is said with words of its own after the colon keeps the colon.
std::string problem_sentence(std::string_view words) {
  static constexpr std::array<std::string_view, 14> kSays = {"is ",    "are ",   "has ",   "holds ",   "must ",
                                                             "needs ", "names ", "gives ", "links ",   "stands ",
                                                             "goes ",  "could ", "cannot ", "repeats "};
  const auto says = [](std::string_view s) {
    return std::any_of(kSays.begin(), kSays.end(), [&](std::string_view w) { return s.substr(0, w.size()) == w; });
  };
  static constexpr std::string_view kTop = "(top): ";  // the file itself, where a key has no table over it
  static constexpr std::string_view kFolder = "is a folder ";
  if (words.substr(0, kTop.size()) == kTop) words.remove_prefix(kTop.size());
  std::string out;
  if (words.substr(0, kFolder.size()) == kFolder) {
    out = "This folder is " + std::string(words.substr(kFolder.size()));
  } else if (says(words)) {
    out = "This file " + std::string(words);
  } else {
    out = words;
    const std::size_t colon = words.find(": ");
    if (colon != std::string_view::npos && words.find(' ') > colon && says(words.substr(colon + 2))) out.erase(colon, 1);
  }
  if (!out.empty() && std::string_view(".!?").find(out.back()) == std::string_view::npos) out += '.';
  return out;
}

// The override files as rows, those refused first: with `refused`, them alone; else all the others.
void override_rows(const std::vector<proto::OverrideFile>& files, bool refused, json& rows) {
  for (const proto::OverrideFile& f : files) {
    const bool is = f.state == proto::OverrideState::Refused || f.state == proto::OverrideState::Kept;
    if (is != refused) continue;
    // A path is shown only as en-core keeps it, relative to the folder; anything else goes on the rest's row (PV5).
    const std::string file = !f.path.empty() && proto::shown_path(f.path) ? f.path : std::string("Other files");
    if (f.problems.empty()) {
      rows.push_back(json{{"file", file}, {"state", override_words(f.state)}, {"line", ""}, {"problem", ""}});
    }
    for (const proto::ContentProblem& p : f.problems) {
      rows.push_back(json{{"file", file}, {"state", override_words(f.state)},
                          {"line", p.line == 0 ? std::string() : "Line " + std::to_string(p.line)},
                          {"problem", problem_sentence(p.words)}});
    }
  }
}

json content_body(const SpaceFacts& f) {
  if (f.content == nullptr) return json::object();
  const proto::ContentView& c = *f.content;
  // "EldenNet 0.1.0 brings 124 personas, 186 character profiles, 58 cards, the knowledge and the event rules, …"
  std::vector<std::string> brings;
  if (c.personas != 0) brings.push_back(counted(c.personas, "persona", "personas"));
  if (c.characters != 0) brings.push_back(counted(c.characters, "character profile", "character profiles"));
  if (c.cards != 0) brings.push_back(counted(c.cards, "card", "cards"));
  if (c.knowledge) brings.emplace_back("what characters know");
  if (c.rules) brings.emplace_back("the event rules");
  std::string shipped = "EldenNet " + shown_version(f);
  if (brings.empty()) {
    shipped += " has loaded no content of its own.";
  } else {
    shipped += " brings ";
    for (std::size_t i = 0; i < brings.size(); ++i) {
      shipped += (i == 0 ? "" : i + 1 == brings.size() ? " and " : ", ") + brings[i];
    }
    shipped += ", written for it in its own words.";
  }

  json files = json::array();
  for (const bool refused : {true, false}) {
    override_rows(c.overrides, refused, files);
    override_rows(c.left_out, refused, files);
  }
  json file_columns = json::array({json{{"id", "file"}, {"label", "File"}}, json{{"id", "state"}, {"label", "State"}},
                                   json{{"id", "line"}, {"label", "Where"}},
                                   json{{"id", "problem"}, {"label", "Problem"}}});

  json off = json::array();
  if (!c.off_personas.empty()) off.push_back(item("Personas", joined(c.off_personas)));
  if (!c.off_characters.empty()) off.push_back(item("Character profiles", joined(c.off_characters)));
  if (!c.off_cards.empty()) off.push_back(item("Cards", joined(c.off_cards)));
  if (c.off_knowledge != 0) off.push_back(item("Knowledge entries", std::to_string(c.off_knowledge)));
  if (c.off_triggers != 0) off.push_back(item("Triggers", std::to_string(c.off_triggers)));
  if (c.off_rules != 0) off.push_back(item("Rules", std::to_string(c.off_rules)));

  json reloads = json::array();
  for (const proto::ContentReload& r : c.reloads) {
    reloads.push_back(json{{"time", clock_of(r.at_ms)}, {"layer", layer_words(r.layer)}, {"result", reload_words(r)}});
  }
  json reload_columns = json::array({json{{"id", "time"}, {"label", "Time"}},
                                     json{{"id", "layer"}, {"label", "What it read"}},
                                     json{{"id", "result"}, {"label", "Result"}}});
  return json{{"shipped", json{{"sentence", std::move(shipped)}}},
              {"overrides", json{{"columns", std::move(file_columns)}, {"rows", std::move(files)}}},
              {"off", json{{"items", std::move(off)}}},
              {"reloads", json{{"columns", std::move(reload_columns)}, {"rows", std::move(reloads)}}}};
}

// ---- Docs (PAGES §4.6.9; GraceUI D251): the bundled documents (docs.hpp), as they were converted, About's slots
// filled with what EldenNet knows; a table's row whose slot has no value is left out (absence is silent).

const BundledDoc* doc_of(std::string_view id) noexcept {
  for (const BundledDoc& d : bundled_docs()) {
    if (d.id == id) return &d;
  }
  return nullptr;
}

json docs_list_body() {
  json rows = json::array();
  for (const BundledDoc& d : bundled_docs()) {
    rows.push_back(json{{"id", d.id}, {"title", d.title}, {"about", d.about}, {"headings", d.headings}});
  }
  // The headings are the search's alone: a member of each row that no column names (GraceUI D250).
  return json{{"columns", json::array({json{{"id", "title"}, {"label", "Document"}},
                                       json{{"id", "about"}, {"label", "What it is for"}}})},
              {"rows", std::move(rows)}};
}

json docs_body(std::string_view id, const SpaceFacts& f) {
  const BundledDoc* d = doc_of(id);
  if (d == nullptr) return json::object();
  json body = json::parse(d->body, nullptr, false);
  if (body.is_discarded() || !body.is_object()) return json::object();  // a defect en_overlay_tests catches
  if (id != kDocsAbout) return body;
  const std::pair<std::string_view, std::string> slots[] = {
      {"{eldennet_version}", f.version == std::array<std::uint16_t, 3>{} ? std::string() : shown_version(f)},
      {"{graceui_version}", f.graceui != 0 ? packed_version(f.graceui) : std::string()},
      {"{build}", f.label == shown_version(f) ? std::string() : std::string(f.label)}};  // said once, as the version
  for (json& block : body["blocks"]) {
    if (!block.is_object() || !block.contains("table")) continue;
    json kept = json::array();
    for (json& row : block["table"]["rows"]) {
      bool known = true;
      for (auto& [key, cell] : row.items()) {
        (void)key;
        if (!cell.is_string()) continue;
        std::string text = cell.get<std::string>();
        for (const auto& [slot, value] : slots) {
          const std::size_t at = text.find(slot);
          if (at == std::string::npos) continue;
          if (value.empty()) known = false;
          text.replace(at, slot.size(), value);
        }
        cell = text;
      }
      if (known) kept.push_back(std::move(row));
    }
    block["table"]["rows"] = std::move(kept);
  }
  return body;
}

// ---- Tools › Bug report (PAGES §4.6.8; GraceUI D251; space.hpp): the bundle's parts, in our words and numbers.

constexpr std::string_view kReportBuild = "report.build";  // the form: {what}
constexpr std::string_view kReportPart = "report.part";    // an optional part's switch: {id, on}
constexpr std::array<std::string_view, 3> kReportOptional = {"settings", "content", "log"};

// Characters as code points: UTF-8's bytes that start one.
std::size_t chars_of(std::string_view text) noexcept {
  std::size_t n = 0;
  for (const char c : text) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
  return n;
}

// A word shaped like a path or a local address: one of the marks of a path, or an IPv4 address, a port after it or
// not, with a sentence's mark at its end (PV5).
bool unshowable(std::string_view w) noexcept {
  while (!w.empty() && std::string_view(".,;:!?)\"'").find(w.back()) != std::string_view::npos) w.remove_suffix(1);
  while (!w.empty() && std::string_view("(\"'").find(w.front()) != std::string_view::npos) w.remove_prefix(1);
  if (w.empty()) return false;
  if (w.find('\\') != std::string_view::npos || w.find(":/") != std::string_view::npos || w.front() == '/' ||
      w.front() == '~' || w.find("/Users/") != std::string_view::npos || w.find("/home/") != std::string_view::npos ||
      w.find("AppData") != std::string_view::npos) {
    return true;
  }
  if (w.size() >= 2 && std::isalpha(static_cast<unsigned char>(w[0])) != 0 && w[1] == ':') return true;  // a drive
  int groups = 0;
  std::size_t i = 0;
  while (i < w.size() && groups < 4) {
    std::size_t j = i;
    while (j < w.size() && std::isdigit(static_cast<unsigned char>(w[j])) != 0) ++j;
    if (j == i || j - i > 3) return false;
    ++groups;
    if (groups < 4) {
      if (j >= w.size() || w[j] != '.') return false;
      i = j + 1;
    } else {
      i = j;
    }
  }
  return groups == 4 && (i == w.size() || w[i] == ':');
}

// The report's text, scrubbed again: a SteamID64's shape (`scrubbed`), and each word shaped like a path or a local
// address, the value of a log line's key=value included, "redacted"; spaces and line breaks kept.
std::string report_scrubbed(std::string_view text) {
  const std::string once = scrubbed(text);
  std::string out;
  out.reserve(once.size());
  std::size_t i = 0;
  while (i < once.size()) {
    if (once[i] == ' ' || once[i] == '\n' || once[i] == '\t') {
      out.push_back(once[i++]);
      continue;
    }
    std::size_t j = i;
    while (j < once.size() && once[j] != ' ' && once[j] != '\n' && once[j] != '\t') ++j;
    const std::string_view word = std::string_view(once).substr(i, j - i);
    const std::size_t eq = word.find('=');
    if (eq != std::string_view::npos && unshowable(word.substr(eq + 1))) {
      out.append(word.substr(0, eq + 1)).append("redacted");
    } else if (unshowable(word)) {
      out.append("redacted");
    } else {
      out.append(word);
    }
    i = j;
  }
  return out;
}

// A foreign text on its way into the report: what the DLL knows of masked first (a name in a path, whole), then what is
// told by its shape.
std::string report_masked(std::string_view text, const SpaceFacts& f, bool typed = false) {
  return report_scrubbed(f.report != nullptr ? f.report->masked(text, typed) : std::string(text));
}

// The report as plain text: its title and day, then each part that is in under its label, a field a line, one of
// several lines (the player's words, the settings' values, the log) below its label.
std::string report_text(const json& parts, std::string_view today) {
  std::string out = "EldenNet bug report, " + std::string(today) + "\n";
  for (const json& p : parts) {
    if (p.at("included") != true) continue;
    out += "\n" + p.at("label").get<std::string>() + "\n";
    for (const json& f : p.at("fields")) {
      const std::string& value = f.at("value").get_ref<const std::string&>();
      const bool below = f.contains("code") || value.find('\n') != std::string::npos;
      out += f.at("label").get<std::string>() + (below ? ":\n" : ": ") + value + "\n";
    }
  }
  return out;
}

// Why the report cannot be shared: what a part that is in still holds, and what the player can do about it; empty when
// nothing stands in the way.
std::string report_blocked(const json& parts, const SpaceFacts& f) {
  for (const json& p : parts) {
    if (p.at("included") != true) continue;
    for (const json& field : p.at("fields")) {
      const std::string& value = field.at("value").get_ref<const std::string&>();
      std::string_view what = report_never(value);
      if (what.empty() && f.report != nullptr && f.report->holds_key(value)) what = "key";
      if (what.empty()) continue;
      const std::string label = p.at("label").get<std::string>();
      const std::string one = (what == "address" ? "an " : "a ") + std::string(what);
      if (p.at("id") == "happened") return "Remove the " + std::string(what) + " in " + label + " before sharing.";
      if (p.at("optional") == true) return "Switch off " + label + " before sharing: it holds " + one + ".";
      return "This report cannot be shared: " + label + " holds " + one + ".";
    }
  }
  return {};
}

// A field of a part: our words and numbers (the log's lines and the player's words are masked before they come here).
json report_field(std::string_view label, std::string value, bool code = false) {
  json f{{"label", label}, {"value", std::move(value)}};
  if (code) f["code"] = true;
  return f;
}

json report_part(std::string_view id, std::string_view label, bool optional, bool included, json fields) {
  return json{{"id", id},
              {"label", label},
              {"optional", optional},
              {"included", included},
              {"fields", std::move(fields)}};
}

// Words joined as a list is read: "a", "a and b", "a, b and c".
std::string listed(const std::vector<std::string>& words) {
  std::string out;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (i != 0) out += i + 1 == words.size() ? " and " : ", ";
    out += words[i];
  }
  return out;
}

json report_versions(const SpaceFacts& f) {
  json fields = json::array();
  fields.push_back(report_field("EldenNet", version_of(f.version)));
  if (!f.label.empty()) fields.push_back(report_field("Build", std::string(f.label)));
  if (f.graceui != 0) fields.push_back(report_field("GraceUI", packed_version(f.graceui)));
  if (f.floor != std::array<std::uint16_t, 3>{}) {
    fields.push_back(report_field("GraceUI needed", version_of(f.floor) + " or later"));
  }
  if (f.build_known) fields.push_back(report_field("Game build", build_of(f.build) + build_words(f)));
  if (f.saved != nullptr) {
    if (!f.saved->last.build.empty()) fields.push_back(report_field("Game build, last played", f.saved->last.build));
    return fields;
  }
  fields.push_back(report_field("Started by", f.launcher ? "The EldenNet launcher" : "Another loader"));
  return fields;
}

json report_state(const SpaceFacts& f) {
  const Lamp lamp = lamp_of(f);
  const std::string reason = reason_of(f);
  json fields = json::array();
  fields.push_back(report_field("State", lamp.word != nullptr ? lamp.word : "Starting"));
  const bool closed = f.saved != nullptr;  // the game is: nothing starts, reads or records
  if (!closed) {
    if (!reason.empty() && f.level != Level::Starting) fields.push_back(report_field("Why", reason));  // else the start's
    fields.push_back(report_field("Start", start_words(f.init)));
    if (f.level >= Level::Observing) {
      fields.push_back(report_field("Offline and solo", f.gate_open ? "Confirmed" : dormant_words(f)));
    }
    const bool stopped = f.init == pw::InitState::Banner || f.init == pw::InitState::Inert;
    switch (f.reading) {
      case Reading::None:
        fields.push_back(report_field("Reading the game", stopped ? "Not started" : "Not yet"));
        break;
      case Reading::Registered:
      case Reading::PhaseA: fields.push_back(report_field("Reading the game", "Its first readings")); break;
      case Reading::Running:
        fields.push_back(report_field("Reading the game", std::to_string(f.snapshots) + " readings so far"));
        break;
      case Reading::Inert: fields.push_back(report_field("Reading the game", "Stopped")); break;
    }
  }
  if (f.have_health) {
    std::size_t passed = 0;
    for (const proto::GroupHealth& g : f.health.groups) passed += g.state == proto::GroupState::Ok ? 1 : 0;
    fields.push_back(report_field("What it can read", std::to_string(passed) + " of " +
                                                          std::to_string(proto::kGroupCount) +
                                                          " groups have passed their self-tests"));
  }
  std::vector<std::string> tripped;
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    if ((f.tripped & (1ull << g)) != 0) tripped.emplace_back(group_words(static_cast<proto::Group>(g)));
  }
  if (!tripped.empty()) fields.push_back(report_field("Stopped after faults", listed(tripped)));
  std::vector<std::string> problems;
  // The body is held by name: a range over a member that operator[] returns from a temporary outlives it (C++20's
  // range-for extends only the reference it binds), which the Wine heap check and valgrind caught as a read of freed
  // memory (WHY§1212).
  const json errors = errors_body(f);
  if (const auto checks = errors.find("checks"); checks != errors.end()) {
    for (const json& c : *checks) problems.push_back(c.at("label").get<std::string>());
  }
  if (!problems.empty()) {
    std::string words;
    for (const std::string& p : problems) words += (words.empty() ? "" : "\n") + p;
    fields.push_back(report_field("Problems", words));
  }
  if (f.ai != nullptr) fields.push_back(report_field("AI", ai_cause(f)));
  fields.push_back(report_field("The log", !f.logger ? "Not writing"
                                           : f.log_dropped != 0 ? std::to_string(f.log_dropped) + " lines dropped"
                                                                : "Writing"));
  if (closed) return fields;
  fields.push_back(report_field("Recording", !f.recording_asked ? "Off"
                                             : f.recording       ? "On"
                                                                 : "It could not start"));
  fields.push_back(report_field("This session", duration_of(f.session_ms)));
  return fields;
}

json report_content(const SpaceFacts& f) {
  json fields = json::array();
  if (f.content == nullptr) {
    fields.push_back(report_field("Content", "Not loaded yet"));
    return fields;
  }
  const proto::ContentView& c = *f.content;
  fields.push_back(report_field("Personas", std::to_string(c.personas)));
  if (c.characters != 0) fields.push_back(report_field("Character profiles", std::to_string(c.characters)));
  if (c.cards != 0) fields.push_back(report_field("Cards", std::to_string(c.cards)));
  if (c.knowledge) fields.push_back(report_field("Knowledge", "Included"));
  if (c.rules) fields.push_back(report_field("Event rules", "Included"));
  std::size_t loaded = 0, refused = 0, waiting = 0, unread = 0;
  for (const std::vector<proto::OverrideFile>* files : {&c.overrides, &c.left_out}) {
    for (const proto::OverrideFile& o : *files) {
      loaded += o.state == proto::OverrideState::Loaded ? 1 : 0;
      refused += o.state == proto::OverrideState::Refused || o.state == proto::OverrideState::Kept ? 1 : 0;
      waiting += o.state == proto::OverrideState::Waiting ? 1 : 0;
      unread += o.state == proto::OverrideState::LeftOut ? 1 : 0;
    }
  }
  const std::size_t files = loaded + refused + waiting + unread;
  if (files == 0) {
    fields.push_back(report_field("Your overrides", "None"));
  } else {
    std::vector<std::string> states;
    if (loaded != 0) states.push_back(std::to_string(loaded) + " loaded");
    if (refused != 0) states.push_back(std::to_string(refused) + " refused");
    if (waiting != 0) states.push_back(std::to_string(waiting) + " not loaded");
    if (unread != 0) states.push_back(std::to_string(unread) + " not read");
    fields.push_back(report_field("Your overrides", counted(files, "file", "files") + ": " + listed(states)));
  }
  std::vector<std::string> off;
  if (!c.off_personas.empty()) off.push_back(counted(c.off_personas.size(), "persona", "personas"));
  if (!c.off_characters.empty()) {
    off.push_back(counted(c.off_characters.size(), "character profile", "character profiles"));
  }
  if (!c.off_cards.empty()) off.push_back(counted(c.off_cards.size(), "card", "cards"));
  if (c.off_knowledge != 0) off.push_back(counted(c.off_knowledge, "knowledge entry", "knowledge entries"));
  if (c.off_triggers != 0) off.push_back(counted(c.off_triggers, "trigger", "triggers"));
  if (c.off_rules != 0) off.push_back(counted(c.off_rules, "rule", "rules"));
  if (!off.empty()) fields.push_back(report_field("Turned off", listed(off)));
  if (!c.reloads.empty()) {
    fields.push_back(report_field("Loads this session", std::to_string(c.reloads.size()) + "; the last: " +
                                                            reload_words(c.reloads.front())));
  }
  if (f.characters != nullptr) {
    // The player's own notes, counted: on characters, and on types of fighter (Characters › NPC types).
    const auto count = [&](std::string_view label, const std::vector<ProfileRow>& rows, std::string_view one,
                           std::string_view many) {
      const auto n = static_cast<std::size_t>(
          std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.layer && !r.tarnished; }));
      const auto refused =
          std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.refused && !r.tarnished; });
      if (n == 0 && refused == 0) return;
      std::string words = counted(n, one, many);
      if (refused != 0) words += ", and " + std::to_string(refused) + " refused";
      fields.push_back(report_field(std::string(label), words));
    };
    count("Your notes on characters", f.characters->rows, "character", "characters");
    count("Your notes on types of fighter", f.characters->cards, "type", "types");
    for (const ProfileRow& r : f.characters->rows) {
      if (r.tarnished && (r.layer || r.refused)) {
        fields.push_back(report_field("Your words on yourself", r.layer ? "written" : "refused"));
      }
    }
  }
  return fields;
}

// A setting's value as settings.toml would hold it; one shaped like a path is left out (a local server's model id can
// be its file's path, PV5).
std::string setting_words(const json& v) {
  if (v.is_string()) {
    const std::string& s = v.get_ref<const std::string&>();
    if (!s.empty() && !pickable(s)) return "(left out)";
    return text_of(v);
  }
  return text_of(v);
}

// A watch's note for the DLL's log: a family's member (GraceUI D215, `profiles/persona.kale`) as its family and its
// key, since the log takes words alone (no '/').
SpaceNote note_of(SpaceNote::What what, const std::string& topic) {
  const std::size_t slash = topic.find('/');
  if (slash == std::string::npos) return SpaceNote{what, topic, {}, {}};
  return SpaceNote{what, topic.substr(0, slash), topic.substr(slash + 1), {}};
}

// A pacing preset's values, by their settings' keys.
std::array<std::pair<std::string_view, json>, 5> preset_values(const PacingPreset& p) {
  return {{{"pacing.gap_s", p.gap_s},
           {"pacing.group_gap_s", p.group_gap_s},
           {"pacing.fight_max", p.fight_max},
           {"pacing.idle_max", p.idle_max},
           {"pacing.talk_max", p.talk_max}}};
}

// The rate of each state topic (GraceUI DESIGN §6.5): the least time between two publishes.
std::uint64_t interval_of(std::string_view topic) noexcept {
  if (topic == "status") return 250;
  if (topic == "system.status") return 1000;
  if (topic == "logs") return 1000;
  if (topic == "selftest" || topic == kProviders) return 250;
  if (topic == kReportTopic) return 1000;  // its readings' count and its log's lines change at every wake
  if (topic == kUsageTopic) return 1000;    // GraceUI DESIGN §6.5: at most once a second
  if (topic == kPerformanceTopic) return 1000;  // its steps' counts move at every wake
  if (topic == kTracesTopic) return 500;        // a line's first token, its first page and its end come close together
  if (topic == kPayloadsTopic) return 500;      // likewise: the list's rows follow the record's
  if (topic == kPoolsTopic) return 1000;        // its state and counts, filled each wake: at most once a second
  if (topic == kVoiceTopic) return 250;         // the try's end is waited for
  if (topic == kVoicePeople || topic == kNamesTopic) return 1000;  // they grow while the game's files are read
  if (topic == kVoiceCustom || topic == kVoiceLibrary) return 250;  // a press or a file that came shows at once
  if (topic == kSearchModelTopic) return 500;   // a fetch's megabytes count up
  if (topic == kWorkshopExchange) return 250;   // a reply's pieces stream in
  if (topic == kWorkshopStatus) return 250;     // the header switch's state follows a press at once
  if (topic == kWorkshopWorld || topic == kWorkshopKnown || topic == kWorkshopUnknown || topic == kWorkshopKinds) {
    return 1000;  // built by the DLL at most once a second while watched
  }
  return 0;  // on change
}

constexpr std::array<std::string_view, 44> kStates = {
    "settings",
    "status",
    "errors",
    "system.status",
    "ai.status",
    kProviders,
    kWhereKey,
    kBudgets,
    kPoolsTopic,
    kVoiceTopic,
    kVoicePeople,
    kVoiceCustom,
    kVoiceLibrary,
    kSearchModelTopic,
    kNamesTopic,
    kPacingWords,
    kSetupTopic,
    kBookStateTopic,
    "selftest",
    "space.state",
    kProviderChoices,
    kContentTopic,
    kReportTopic,
    kUsageTopic,
    kPerformanceTopic,
    kTracesTopic,
    kPayloadsTopic,
    kSavedTopic,
    kDevkitTopic,
    kDevkitTexts,
    kDevkitMap,
    kDevkitPictures,
    kDevkitModels};

std::string frame_topic(std::string_view frame) {
  const json f = json::parse(frame, nullptr, false);
  if (f.is_discarded() || !f.is_object() || !f.contains("topic") || !f["topic"].is_string()) return {};
  return f["topic"].get<std::string>();
}

// A log row's `level`, in GraceUI D257's words: what System › Logs' Level filter offers, its rows' own values.
const char* level_word(LogLevel level) noexcept {
  switch (level) {
    case LogLevel::Error:
      return "error";
    case LogLevel::Warning:
      return "warning";
    case LogLevel::Info:
      return "info";
    case LogLevel::Debug:
      return "debug";
    case LogLevel::Trace:
      return "trace";
  }
  return "info";
}

}  // namespace

std::string topic_of(std::string_view frame) {
  const std::string topic = frame_topic(frame);
  return topic.substr(0, topic.find('/'));
}

const char* job_words(std::string_view slot) noexcept {
  if (slot == proto::kDialogue || slot == proto::kBarkLive) return "Dialogue";  // a short live line is Dialogue's too
  if (slot == proto::kBarkPool || slot == proto::kBarkFight) return "Combat";
  if (slot == proto::kMemory) return "Memory";
  if (slot == proto::kActions) return "Actions";
  if (slot == proto::kSelftest) return "Try-out";  // an older record's: the jobs are tried on their own slots now
  if (slot == proto::kDecisions) return "Target selector";
  if (slot == proto::kDraft) return "Profile draft";  // Dialogue's provider writes it
  return "";
}

std::string clock_of(std::uint64_t ms) {
  const std::uint64_t s = ms / 1000;
  char text[32];
  std::snprintf(text, sizeof text, "%llu:%02llu:%02llu", static_cast<unsigned long long>(s / 3600),
                static_cast<unsigned long long>((s / 60) % 60), static_cast<unsigned long long>(s % 60));
  return text;
}

std::string scrubbed(std::string_view line) {
  std::string out;
  out.reserve(line.size());
  std::size_t i = 0;
  while (i < line.size()) {
    if (std::isdigit(static_cast<unsigned char>(line[i])) == 0) {
      out.push_back(line[i++]);
      continue;
    }
    std::size_t j = i;
    while (j < line.size() && std::isdigit(static_cast<unsigned char>(line[j])) != 0) ++j;
    const std::string_view run = line.substr(i, j - i);
    out += run.size() == 17 && run.substr(0, 7) == "7656119" ? std::string_view("redacted") : run;
    i = j;
  }
  return out;
}

std::string words_scrubbed(std::string_view text) { return report_scrubbed(text); }

std::string_view report_never(std::string_view text) {
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  const auto of_word = [&](char c) { return letter(c) || digit(c) || static_cast<unsigned char>(c) >= 0x80; };
  if (scrubbed(text) != text) return "Steam account number";
  if (text.find("://") != std::string_view::npos) return "address";
  for (const std::string_view mark : {"\\\\", "/home/", "/Users/", "\\Users\\"}) {
    if (text.find(mark) != std::string_view::npos) return "path";
  }
  for (std::size_t i = 0; i < text.size(); ++i) {
    const bool starts = i == 0 || !of_word(text[i - 1]);
    // A drive's: a letter of its own, a colon and a stroke.
    if (starts && letter(text[i]) && i + 2 < text.size() && text[i + 1] == ':' &&
        (text[i + 2] == '\\' || text[i + 2] == '/')) {
      return "path";
    }
    // A home network's address, or this PC's: four numbers, the first ones the private ranges'. A game's build has
    // four numbers too.
    if (digit(text[i]) && (i == 0 || (!of_word(text[i - 1]) && text[i - 1] != '.'))) {
      std::array<int, 4> n{};
      std::size_t at = i;
      int groups = 0;
      while (groups < 4) {
        std::size_t end = at;
        int v = 0;
        while (end < text.size() && digit(text[end]) && end - at < 4) v = v * 10 + (text[end++] - '0');
        if (end == at || end - at > 3 || v > 255) break;
        n[static_cast<std::size_t>(groups++)] = v;
        at = end;
        if (groups < 4) {
          if (at >= text.size() || text[at] != '.') break;
          ++at;
        }
      }
      if (groups == 4 && (at >= text.size() || !of_word(text[at])) &&
          (n[0] == 10 || n[0] == 127 || (n[0] == 192 && n[1] == 168) || (n[0] == 172 && n[1] >= 16 && n[1] <= 31) ||
           (n[0] == 169 && n[1] == 254))) {
        return "address";
      }
    }
    if (starts && (text.substr(i, 3) == "sk-" || text.substr(i, 3) == "sk_")) {
      std::size_t end = i + 3;
      while (end < text.size() && (letter(text[end]) || digit(text[end]) || text[end] == '-' || text[end] == '_')) ++end;
      if (end - i >= 16) return "key";
    }
  }
  return {};
}

bool pickable(std::string_view id) noexcept {
  if (id.empty() || id.size() > 200) return false;
  if (std::any_of(id.begin(), id.end(), [](char c) {
        const auto u = static_cast<unsigned char>(c);
        return u < 0x20 || u == 0x7F;
      })) {
    return false;
  }
  // A path's marks: a backslash, a leading '/' or '~', a drive's letter, a home folder.
  if (id.find('\\') != std::string_view::npos || id.front() == '/' || id.front() == '~') return false;
  if (id.size() >= 2 && std::isalpha(static_cast<unsigned char>(id[0])) != 0 && id[1] == ':') return false;
  return id.find("/Users/") == std::string_view::npos && id.find("/home/") == std::string_view::npos;
}

Space::Space(std::string_view description) {
  settings_description_json_ = json::parse(description, nullptr, false);
  if (settings_description_json_.is_discarded() || !settings_description_json_.is_object() ||
      !settings_description_json_.contains("settings") || !settings_description_json_["settings"].is_array()) {
    return;
  }
  for (const json& e : settings_description_json_["settings"]) {
    Setting s;
    s.key = e.value("key", "");
    s.type = e.value("type", "");
    s.fallback = e.contains("default") ? e["default"] : json();
    s.home = e.value("home", "");
    s.locked = e.value("locked", false);
    s.third = e.value("third", "auto");
    if (e.contains("choices") && e["choices"].is_array()) {
      for (const json& c : e["choices"]) s.choices.push_back(c.value("value", ""));
    }
    if (e.contains("min") && e.contains("max")) {
      s.min = e["min"].get<double>();
      s.max = e["max"].get<double>();
      s.bounded = true;
    }
    if (s.key.empty() || s.type.empty() || s.home.empty() || s.fallback.is_null()) return;
    values_[s.key] = s.fallback;
    settings_.push_back(std::move(s));
  }
  valid_ = true;
}

const Space::Setting* Space::find(std::string_view key) const {
  for (const Setting& s : settings_) {
    if (s.key == key) return &s;
  }
  return nullptr;
}

bool Space::has_setting(std::string_view key) const { return find(key) != nullptr; }

void Space::set_value(std::string_view key, const json& value) {
  const Setting* s = find(key);
  if (s == nullptr) return;
  values_[std::string(key)] =
      s->type == "secret" ? json(value.is_string() && !value.get<std::string>().empty() ? "set" : "") : value;
}

bool Space::fits(const Setting& s, const json& value) {
  if (s.type == "bool") return value.is_boolean();
  if (s.type == "choice") {
    return value.is_string() &&
           std::find(s.choices.begin(), s.choices.end(), value.get<std::string>()) != s.choices.end();
  }
  if (s.type == "tri_state") return value.is_string() && (value == "on" || value == "off" || value == s.third);
  if (s.type == "integer" || s.type == "number" || s.type == "duration_s") {
    return value.is_number() && (s.type != "integer" || value.is_number_integer()) &&
           (!s.bounded || (value.get<double>() >= s.min && value.get<double>() <= s.max));
  }
  if (s.type == "text" || s.type == "key_name" || s.type == "secret") {
    return value.is_string() && value.get<std::string>().size() <= 256;
  }
  return false;
}

bool Space::set_by_hand(std::string_view key, const json& value) {
  const Setting* s = find(key);
  if (s == nullptr || s->type == "secret" || !fits(*s, value)) return false;
  json& held = values_[s->key];
  if (held != value) {
    held = value;
    ++settings_rev_;
  }
  return true;
}

void Space::watched(std::string_view sub_frame) {
  const std::string topic = frame_topic(sub_frame);
  if (topic.empty()) return;
  watched_.insert(topic);
  topics_[topic].fresh = true;
  if (topic == "logs") logs_sent_ = 0;  // a new watcher: the stream from its oldest row held (§22 item 3)
  if (topic == kWorkshopEvents) workshop_.restart();  // likewise Workshop's events
  notes_.push_back(note_of(SpaceNote::What::Watched, topic));
}

void Space::unwatched(std::string_view unsub_frame) {
  const std::string topic = frame_topic(unsub_frame);
  if (topic.empty()) return;
  watched_.erase(topic);
  if (topic.rfind(std::string(kPayloadFamily) + "/", 0) == 0) {  // a payload is kept nowhere past its watch (PV4)
    if (const auto t = topics_.find(topic); t != topics_.end()) std::string().swap(t->second.last);  // its rev stays
    payload_revs_.erase(topic);
  }
  notes_.push_back(note_of(SpaceNote::What::Unwatched, topic));
}

std::string Space::answer(const json& id, std::string_view error, std::string_view detail) const {
  json r{{"v", 1}, {"t", "result"}, {"space", kSpaceId}, {"id", id.is_number_unsigned() ? id : json(0)}};
  if (error.empty()) {
    r["ok"] = true;
  } else {
    r["error"] = error_word(error);
    if (!detail.empty()) r["detail"] = detail;  // protocol 1.1's words under the row (§28 item 1)
  }
  return text_of(r);
}

void Space::change(const Setting& s, const json& value) {
  // A secret is write-only (GraceUI's invariant 5, PV2): the space holds and publishes its status alone, "set" or "",
  // and only the change the DLL stores carries the value.
  const json shown = s.type == "secret" ? json(value.is_string() && !value.get<std::string>().empty() ? "set" : "")
                                        : value;
  if (values_[s.key] == shown && s.type != "secret") return;
  values_[s.key] = shown;
  ++settings_rev_;
  changes_.push_back(Change{s.key, value, {}});
}

std::string Space::set(const json& id, const json& args, const SpaceFacts& facts) {
  const std::string key = args.is_object() ? args.value("key", "") : "";
  SpaceNote& note = notes_.back();
  note.key = key;
  const Setting* s = find(key);
  const json value = args.is_object() && args.contains("value") ? args["value"] : json();
  const auto refuse = [&](std::string_view code, std::string_view detail) {
    note.result = code;
    return answer(id, code, detail);
  };
  if (s == nullptr) return refuse("unknown_key", "");
  if (s->locked) return refuse("locked", "");
  // The AI page's settings live in providers.toml, not settings.toml: where models run, and each job's (`slots.*`).
  const bool ai = key == kWhereKey || key.rfind("slots.", 0) == 0;
  if (ai) {
    if (facts.ai == nullptr) return refuse("not_now", "EldenNet's model settings are not ready yet.");
    if (facts.ai->files == AiFiles::Refused) {
      return refuse("not_now", "Your providers file has a problem: correct it first. System › Status says what.");
    }
  } else if (facts.settings_refused) {
    return refuse("not_now", "Your settings file has a problem: correct it first. System › Logs names the setting.");
  }
  if (!fits(*s, value)) return refuse("invalid_value", "");
  if (s->type == "secret") {
    // A key as pasted: spaces and line ends round it are the DLL's to take off; one inside is no key.
    std::string_view v = value.get_ref<const std::string&>();
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t' || v.front() == '\r' || v.front() == '\n')) {
      v.remove_prefix(1);
    }
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r' || v.back() == '\n')) {
      v.remove_suffix(1);
    }
    if (std::any_of(v.begin(), v.end(), [](char c) { return static_cast<unsigned char>(c) <= 0x20 || c == 0x7F; })) {
      return refuse("invalid_value", "A key has no spaces or line breaks in it: paste it again.");
    }
  }
  const JobRow row = row_of_key(key);
  // A picker's Default (GraceUI D199: an empty default, offered first, sent back as ""): the row's reset, the preset's
  // again. A name emptied on a job the player has given a provider takes the name alone away (below).
  if (row.job != nullptr && value == "" && (row.part == Part::Provider || picked_.count(row.job->slot) == 0)) {
    return reset(id, json{{"scope", "key"}, {"target", key}}, facts);
  }
  const auto hold = [&](const json& v) {
    json& held = values_[s->key];
    if (held != v) {
      held = v;
      ++settings_rev_;
    }
  };
  // A job's provider: one of providers.toml's, its key not refused (invariant 3). It is all the job needs, so it is
  // written at once; a name typed for the job goes, since it was the other provider's.
  if (row.job != nullptr && row.part == Part::Provider) {
    const std::string& v = value.get_ref<const std::string&>();
    const AiProvider* p = provider_of(*facts.ai, v);
    if (p == nullptr) return refuse("invalid_value", "That provider is not in your list: add it first.");
    if (key_refused(*p)) return refuse("invalid_value", refused_words(*p));
    const AiSlot* slot = slot_of(*facts.ai, row.job->slot);
    hold(value);
    if (slot == nullptr || slot->provider != v) {
      if (json& name = values_[std::string(row.job->key)]; name != "") {
        name = "";
        ++settings_rev_;
      }
      changes_.push_back(Change{std::string(row.job->key), "", v});
    }
    note.result = "ok";
    return answer(id, "", "");
  }
  // The name a job's requests give their model, as the player types it, on the job's provider: a title, unless that
  // provider asks for a model by name.
  if (row.job != nullptr && row.part == Part::Model) {
    const AiSlot* slot = slot_of(*facts.ai, row.job->slot);
    if (slot == nullptr || slot->provider.empty()) {
      return refuse("not_now", facts.ai->providers.empty() ? std::string("Add a provider first.")
                                                           : "Choose a provider for " +
                                                                 std::string(job_words(row.job->slot)) + " first.");
    }
    const std::string name(value.get_ref<const std::string&>());
    if (!name.empty() && !pickable(name)) {
      return refuse("invalid_value", "A model's name is one line of at most 200 letters, and not a path.");
    }
    hold(name);
    if (slot->titled ? !name.empty() : name != slot->model) changes_.push_back(Change{s->key, name, slot->provider});
    note.result = "ok";
    return answer(id, "", "");
  }
  change(*s, value);
  note.result = "ok";
  return answer(id, "", "");
}

namespace {

// A command's text argument: its string, or nothing when it is absent or not a string.
std::optional<std::string_view> text_arg(const json& args, const char* name) {
  if (!args.is_object()) return std::nullopt;
  const auto it = args.find(name);
  if (it == args.end() || !it->is_string()) return std::nullopt;
  return std::string_view(it->get_ref<const std::string&>());
}

bool same_name(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}

// A text field's value without the spaces round it.
std::string_view trimmed(std::string_view v) noexcept {
  const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!v.empty() && space(v.front())) v.remove_prefix(1);
  while (!v.empty() && space(v.back())) v.remove_suffix(1);
  return v;
}

// Why a base URL is refused, in the player's words (en-proto's check_base_url).
const char* url_words(proto::UrlProblem p) noexcept {
  switch (p) {
    case proto::UrlProblem::None: return "";
    case proto::UrlProblem::Empty: return "Give its address, such as 127.0.0.1:1234 or https://api.example.com/v1.";
    case proto::UrlProblem::TooLong: return "An address is at most 200 characters long.";
    case proto::UrlProblem::Scheme:
      return "An address starts with https://, or http:// for a server on this PC or your home network.";
    case proto::UrlProblem::Credentials:
      return "An address holds no name or password: once it is added, put its key on its row.";
    case proto::UrlProblem::Host: return "EldenNet cannot use that address: check it for a slip.";
    case proto::UrlProblem::Port: return "The number after the colon is not a port: it is 1 to 65535.";
    case proto::UrlProblem::Characters:
      return "That address holds a character no address has: check for spaces, and letters outside A to Z.";
    case proto::UrlProblem::QueryOrFragment: return "An address ends before any ? or #.";
    case proto::UrlProblem::PlainRemote:
      return "http:// goes only to this PC, or to another PC of your home by its numbers (such as those your router "
             "shows), not its name. For a service on the internet, give its https:// address.";
  }
  return "";
}

}  // namespace

std::string Space::ai_command(const json& id, std::string_view name, json& args, const SpaceFacts& facts) {
  SpaceNote& note = notes_.back();
  const auto refuse = [&](std::string_view code, std::string_view detail) {
    note.result = code;
    return answer(id, code, detail);
  };
  const auto take = [&](AiRequest r) {
    requests_.push_back(std::move(r));
    note.result = "ok";
    return answer(id, "", "");
  };
  const AiFacts* ai = facts.ai;
  if (ai == nullptr) return refuse("not_now", "EldenNet is still starting.");  // its files are not read yet
  const bool calls = name == "selftest.run" || name == "models.list";
  // An inactive EldenNet makes no call, and says its reason. What only changes the player's own files (a provider added
  // or removed, its key) is taken all the same: the set-up then stands for the day it runs, and the launcher's
  // dashboard finds it (the owner's first evening, where Add did nothing under the banner's words).
  if (facts.level == Level::Inactive && (calls || name == kPrebakeCommand)) return refuse("not_now", banner_words(facts));
  if (facts.level == Level::Starting && facts.saved == nullptr && (calls || name == kPrebakeCommand)) {
    return refuse("not_now", "EldenNet is still starting.");
  }
  if (ai->files == AiFiles::Refused) {
    return refuse("not_now", "Your providers file has a problem: correct it first. System › Status says what.");
  }
  // A try-out runs on the providers and models as they are: what would change them waits for its few seconds.
  constexpr std::string_view kTrying = "The jobs are being tried: a few seconds more.";
  const std::optional<std::string_view> row = text_arg(args, "id");  // a row's button: its provider
  const AiProvider* p = row ? provider_of(*ai, *row) : nullptr;
  if (calls) {
    // Pause AI (D15): nothing is sent while it is on, in en-proto's words (the DLL refuses them too, and logs it).
    if (facts.ai_paused) {
      return refuse("not_now", name == "selftest.run" ? proto::kAiPausedSelfTest : proto::kAiPausedModelList);
    }
    if (ai->selftest.running) return refuse(name == "selftest.run" ? "busy" : "not_now", name == "selftest.run" ? "" : kTrying);
    if (ai->providers.empty()) {
      return refuse("not_now", ai->where == AiWhere::Own ? "Add a server first." : "Paste a service's key, or add a server, first.");
    }
    if (row && p == nullptr) {  // a service that is only offered yet, or one just removed
      return refuse("not_now", "It can be asked once it has its key.");
    }
    if (p != nullptr && p->key == AiKey::Missing) return refuse("not_now", p->name + " waits for its key: paste it first.");
    // Only while EldenNet's gate allows network (GraceUI DESIGN §6.6; ARCH §5.1's title clause lets it at the title).
    if (!facts.gate_open) {
      return refuse("not_now", "Model calls wait until EldenNet has confirmed that this session is offline and solo.");
    }
    AiRequest r;
    r.kind = name == "selftest.run" ? AiRequest::Kind::SelfTest : AiRequest::Kind::ListModels;
    if (p != nullptr && r.kind == AiRequest::Kind::ListModels) r.id = p->id;
    return take(std::move(r));
  }

  if (name == kPrebakeCommand) {
    // "Write lines now" (PAGES §4.6.2): at the title or at rest only, with the pools open and on; the core starts it
    // at the next step, and `ai.pools` follows.
    using S = proto::PoolState;
    if (facts.ai_paused) return refuse("not_now", "Pause AI is on: resume it to have lines written.");
    if (ai->providers.empty()) {
      return refuse("not_now", "Paste a service's key, or add a server, first: AI › Models and servers.");
    }
    if (!facts.gate_open) {
      return refuse("not_now", "Model calls wait until EldenNet has confirmed that this session is offline and solo.");
    }
    if (facts.pools == nullptr || facts.pools->state == S::Closed) {
      return refuse("not_now", "Combat lines start once EldenNet has found your saves.");
    }
    const proto::PoolsView& p = *facts.pools;
    if (p.state == S::Unavailable) {
      return refuse("not_now", "New combat lines are unavailable this session. System › Logs says why.");
    }
    if (p.prebake) return refuse("busy", "");
    if (p.state == S::Held) return refuse("not_now", "No model call may go out now. System › Status says why.");
    if (p.state == S::Talk) {
      return refuse("not_now", "Not while you talk on a local model: try again when the conversation ends.");
    }
    if (p.state == S::Fight) return refuse("not_now", "Not in a fight: try again at rest, or at the title.");
    AiRequest r;
    r.kind = AiRequest::Kind::Prebake;
    lines_asked_ = true;  // First light's step for it is done (setup.hpp)
    return take(std::move(r));
  }

  if (name == "providers.add") {
    // A service or a server of the player's own: its address as they have it (en-proto's check_base_url makes it one),
    // and a name if they like; both checked here (invariant 3), never logged.
    const std::string_view typed = trimmed(text_arg(args, "name").value_or(std::string_view()));
    if (!typed.empty() && !proto::valid_provider_name(typed)) {
      return refuse("invalid_value", "A name is at most 40 letters long.");
    }
    const proto::BaseUrl url = proto::check_base_url(text_arg(args, "base_url").value_or(std::string_view()));
    if (url.problem != proto::UrlProblem::None) return refuse("invalid_value", url_words(url.problem));
    for (const std::vector<AiProvider>* list : {&ai->providers, &ai->offered}) {
      for (const AiProvider& a : *list) {
        // A server may stand twice under two names, one for each job it does; a service EldenNet knows, once.
        if (a.base_url == url.url && (typed.empty() || a.offered || a.suggests)) {
          return refuse("invalid_value", a.offered ? a.name + " is in the list above: paste its key there."
                                                   : a.name + " is at that address already.");
        }
        if (!typed.empty() && same_name(a.name, typed)) {
          return refuse("invalid_value", "One is already called that: choose another name.");
        }
      }
    }
    if (ai->selftest.running) return refuse("not_now", kTrying);
    AiRequest r;
    r.kind = AiRequest::Kind::AddOwn;
    r.name = std::string(typed);
    r.base_url = url.url;
    r.local = !url.https;  // this PC's, or the home network's by a private address (O98 (a))
    return take(std::move(r));
  }

  if (name == "providers.use") {
    if (p == nullptr) return refuse("not_now", "Paste its key first: its own models then do every job.");
    note.key = p->id;
    if (p->key == AiKey::Missing) return refuse("not_now", p->name + " waits for its key: paste it first.");
    if (key_refused(*p)) return refuse("not_now", refused_words(*p));
    if (ai->selftest.running) return refuse("not_now", kTrying);
    AiRequest r;
    r.kind = AiRequest::Kind::UseForAll;
    r.id = p->id;
    return take(std::move(r));
  }

  if (name == "providers.remove") {
    // Destructive, so only once confirmed (GraceUI D173, D192); a view sends the confirmation after the second press.
    const auto confirm = args.is_object() ? args.find("confirm") : args.end();
    if (!args.is_object() || confirm == args.end() || !confirm->is_boolean() || !confirm->get<bool>()) {
      return refuse("confirm_required", "");
    }
    if (p == nullptr) {
      const bool offered = row && std::any_of(ai->offered.begin(), ai->offered.end(), [&](const auto& a) { return a.id == *row; });
      return refuse("not_now", offered ? "There is nothing to remove: it has no key yet." : "It is not in your list any more.");
    }
    note.key = p->id;
    if (ai->selftest.running) return refuse("not_now", kTrying);
    AiRequest r;
    r.kind = AiRequest::Kind::Remove;
    r.id = p->id;
    return take(std::move(r));
  }

  // providers.key: the row's key (GraceUI D194), the value written to secrets.toml and never sent back: the answer is
  // ok or words that never echo it. The frame's copy of the value is overwritten here.
  const auto wipe = [&] {
    if (args.is_object()) {
      const auto v = args.find("value");
      if (v != args.end() && v->is_string()) {
        std::string& s = v->get_ref<std::string&>();
        std::fill(s.begin(), s.end(), '\0');
      }
    }
  };
  if (p == nullptr && row) {  // a service EldenNet offers: the DLL adds it with its key
    const auto offer = std::find_if(ai->offered.begin(), ai->offered.end(), [&](const auto& a) { return a.id == *row; });
    if (offer != ai->offered.end()) p = &*offer;
  }
  if (p == nullptr) {
    wipe();
    return refuse("invalid_value", "It is not in your list any more.");
  }
  note.key = p->id;
  std::optional<std::string_view> typed = text_arg(args, "value");
  if (!typed) return refuse("invalid_value", "");
  const std::string_view v = trimmed(*typed);
  AiRequest r;
  r.id = p->id;
  if (p->key_place == AiKeyPlace::Env) {
    wipe();
    return refuse("not_now", "This one takes its key from an environment variable, as your providers file says.");
  }
  if (v.empty()) {
    wipe();
    if (p->key_place != AiKeyPlace::Secrets || p->offered) {
      note.result = "ok";
      return answer(id, "", "");  // no key to clear
    }
    r.kind = AiRequest::Kind::ClearKey;
    return take(std::move(r));
  }
  if (p->plain) {
    wipe();
    return refuse("not_now", "A key goes only to an https:// address or to this PC: this server is reached by "
                             "http:// on your home network, so it takes no key.");
  }
  // A row that reads Not needed (GraceUI D197) takes none: no key's place, and no call refused for want of one.
  if (p->key == AiKey::NotNeeded) {
    wipe();
    return refuse("not_now", "This one takes no key. If it asks for one, its row says so after Look again.");
  }
  if (std::any_of(v.begin(), v.end(), [](char c) { return static_cast<unsigned char>(c) <= 0x20 || c == 0x7F; })) {
    wipe();
    return refuse("invalid_value", "A key has no spaces or line breaks in it: paste it again.");
  }
  if (v.size() > 1024) {
    wipe();
    return refuse("invalid_value", "That is longer than any key: paste it again.");
  }
  r.kind = AiRequest::Kind::SetKey;
  r.key = std::string(v);
  wipe();
  return take(std::move(r));
}

std::string Space::reset(const json& id, const json& args, const SpaceFacts& facts) {
  const std::string scope = args.is_object() ? args.value("scope", "") : "";
  const std::string target = args.is_object() ? args.value("target", "") : "";
  const bool confirmed = args.is_object() && args.value("confirm", false);
  SpaceNote& note = notes_.back();
  note.key = target;
  const auto refuse = [&](std::string_view code, std::string_view detail) {
    note.result = code;
    return answer(id, code, detail);
  };
  std::vector<const Setting*> chosen;
  if (scope == "key") {
    const Setting* s = find(target);
    if (s == nullptr) return refuse("unknown_key", "");
    if (s->locked) return refuse("locked", "");
    chosen.push_back(s);
  } else if (scope == "page" || scope == "all") {
    // A page's or every setting goes back to its default only once confirmed (GraceUI DESIGN §6.6; D173).
    if (!confirmed) return refuse("confirm_required", "");
    for (const Setting& s : settings_) {
      if (!s.locked && (scope == "all" || s.home == target)) chosen.push_back(&s);
    }
    if (scope == "page" && chosen.empty()) return refuse("invalid_value", "");
  } else {
    return refuse("invalid_value", "");
  }
  // The AI page's rows are providers.toml's (a job's model back to its preset's, or to the player's own server's), the
  // rest settings.toml's: neither is written while its file is refused. A page's or every setting's reset leaves the
  // AI's rows as they are while their file cannot be written; a row's own reset says why. Where models run is the
  // player's set-up and no taste: only its own row's reset changes it.
  if (scope != "key") {
    chosen.erase(std::remove_if(chosen.begin(), chosen.end(), [](const Setting* s) { return s->key == kWhereKey; }),
                 chosen.end());
  }
  const auto is_ai = [](const Setting* s) { return s->key == kWhereKey || s->key.rfind("slots.", 0) == 0; };
  const bool ai_writable = facts.ai != nullptr && facts.ai->files != AiFiles::Refused;
  if (scope != "key" && !ai_writable) {
    chosen.erase(std::remove_if(chosen.begin(), chosen.end(), is_ai), chosen.end());
    if (chosen.empty()) {
      return refuse("not_now", facts.ai == nullptr ? "EldenNet's model settings are not ready yet."
                                                   : "Your providers file has a problem: correct it first. System › "
                                                     "Status says what.");
    }
  }
  if (facts.settings_refused && std::any_of(chosen.begin(), chosen.end(), [&](const Setting* s) { return !is_ai(s); })) {
    return refuse("not_now", "Your settings file has a problem: correct it first. System › Logs names the setting.");
  }
  if (std::any_of(chosen.begin(), chosen.end(), is_ai)) {
    if (facts.ai == nullptr) return refuse("not_now", "EldenNet's model settings are not ready yet.");
    if (facts.ai->files == AiFiles::Refused) {
      return refuse("not_now", "Your providers file has a problem: correct it first. System › Status says what.");
    }
  }
  // A job's two rows reset as one: its pick removed from providers.toml, its whole [slots.<slot>], so that the preset's
  // choice holds again, or Dialogue's; once, however many of its rows a page's reset names.
  std::set<std::string_view> jobs_reset;
  for (const Setting* s : chosen) {
    const JobRow row = row_of_key(s->key);
    if (row.job == nullptr) {
      change(*s, s->fallback);
      continue;
    }
    if (picked_.count(row.job->slot) == 0 || !jobs_reset.insert(row.job->slot).second) continue;
    for (const std::string_view key : {row.job->key, row.job->provider_key}) {
      if (json& held = values_[std::string(key)]; held != "") {
        held = "";
        ++settings_rev_;
      }
    }
    changes_.push_back(Change{std::string(row.job->key), "", ""});
  }
  note.result = "ok";
  return answer(id, "", "");
}

namespace {
constexpr std::string_view kForgetBusy = "Only in the game, once your journey is loaded.";
constexpr std::string_view kMemoryGone = "They do not remember this any more.";
}

std::string Space::command(std::string_view cmd_frame, const SpaceFacts& facts, std::uint64_t reply,
                           std::vector<std::uint8_t>* file) {
  json f = json::parse(cmd_frame, nullptr, false);
  const json id = !f.is_discarded() && f.is_object() && f.contains("id") ? f["id"] : json(0);
  const auto named = !f.is_discarded() && f.is_object() ? f.find("name") : f.end();
  const std::string name = !f.is_discarded() && f.is_object() && named != f.end() && named->is_string()
                               ? named->get<std::string>()
                               : std::string();
  notes_.push_back(SpaceNote{SpaceNote::What::Command, name.empty() ? "none" : name, {}, {}});
  if (f.is_discarded() || !f.is_object() || name.empty()) {
    notes_.back().result = "bad_message";
    return answer(id, "bad_message", "");
  }
  json none = json::object();
  json& args = f.contains("args") ? f["args"] : none;
  try {
    if (name == "settings.set") return set(id, args, facts);
    if (name == "settings.reset") return reset(id, args, facts);
    if (name == "selftest.run" || name == "models.list" || name == "providers.add" || name == "providers.remove" ||
        name == "providers.key" || name == "providers.use" || name == kPrebakeCommand) {
      return ai_command(id, name, args, facts);
    }
    if (name == kLogsOpen || name == kVoiceFolder) {
      if (opening_) {
        notes_.back().result = "busy";
        return answer(id, "busy", "The folder is still being opened.");
      }
      FolderAsk ask{name == kLogsOpen ? Folder::Logs : Folder::Voices};
      if (const auto as = args.is_object() ? args.find("id") : args.end();
          ask.which == Folder::Voices && args.is_object() && as != args.end()) {
        if (!as->is_string() || as->get_ref<const std::string&>() != kCustomFolder) {
          notes_.back().result = "invalid_value";
          return answer(id, "invalid_value", "");
        }
        ask.custom = true;
      }
      folder_ = opening_which_ = ask;
      opening_.emplace(reply, id.is_number_unsigned() ? id : json(0));
      notes_.back().result = "ok";
      return {};
    }
    if (name == kVoiceTry) {
      // One sentence to the player's own server (O260), under the rules of the AI pages' try-out: no call while the gate
      // is shut or AI is paused.
      const auto refuse = [&](const char* code, std::string words) {
        notes_.back().result = code;
        return answer(id, code, words);
      };
      // With the game closed (`saved`) it is made too, as the AI pages' try-out is.
      if (facts.voice == nullptr || (facts.level == Level::Starting && facts.saved == nullptr)) {
        return refuse("not_now", "EldenNet is still starting.");
      }
      if (facts.level == Level::Inactive) return refuse("not_now", banner_words(facts));
      if (facts.voice->address != VoiceFacts::Address::Good) {
        return refuse("not_now", voice_trouble_words(VoiceTrouble::Address));
      }
      if (facts.voice->tried == VoiceFacts::Try::Running) return refuse("busy", "");
      if (facts.ai_paused) return refuse("not_now", "Pause AI is on: resume it to try your voices.");
      if (!facts.gate_open) {
        return refuse("not_now", "The try waits until EldenNet has confirmed that this session is offline and solo.");
      }
      const auto as = args.is_object() ? args.find("id") : args.end();
      std::string whose;
      if (args.is_object() && as != args.end()) {
        if (!as->is_string() || as->get_ref<const std::string&>().empty()) return refuse("invalid_value", "");
        whose = as->get<std::string>();
        const std::string why = facts.samples == nullptr ? "EldenNet is still starting."
                                                         : sample_try_refusal(*facts.samples, whose);
        if (!why.empty()) return refuse("not_now", why);
      }
      std::string say;  // the player's own words, which nothing of ours keeps or logs
      if (args.is_object() && args.contains("words")) {
        const json& words = args["words"];
        if (!words.is_string() || words.get_ref<const std::string&>().size() > kVoiceTryMax) {
          return refuse("invalid_value", "");
        }
        say = words.get<std::string>();
        if (say.find_first_not_of(" \t\r\n") == std::string::npos) {
          return refuse("invalid_value", "Write what they should say first.");
        }
      }
      voice_try_ = VoiceTry{std::move(whose), std::move(say)};
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kSampleHear || name == kSampleUse || name == kSampleBack || name == kSampleAgain ||
        name == kFileChoose || name == kFileTurn || name == kFileTakeOff || name == kFilePart || name == kFileWords ||
        name == kFileRemove) {
      const auto refuse = [&](const char* code, const std::string& words) {
        notes_.back().result = code;
        return answer(id, code, words);
      };
      if (facts.samples == nullptr) return refuse("not_now", "EldenNet is still starting.");
      const auto text = [&](const char* key) {
        const auto at = args.is_object() ? args.find(key) : args.end();
        return args.is_object() && at != args.end() && at->is_string() ? at->get<std::string>() : std::string();
      };
      SampleRequest r;
      using What = SampleRequest::What;
      if (name == kSampleAgain) {
        r.what = What::Again;
      } else if (name == kSampleBack) {
        r.what = What::Back, r.person = text("back");
      } else if (name == kFileWords) {
        if (!args.is_object() || !args.contains("words") || !args["words"].is_string()) {
          return refuse("invalid_value", "");
        }
        r.what = What::Words, r.person = text("id"), r.text = text("words");
      } else if (name == kFileChoose) {
        const auto voice = read_sample_id(text("value"));
        if (!voice || voice->file == 0 || !voice->person.empty()) return refuse("invalid_value", "");
        r.what = What::Choose, r.person = text("id"), r.file = voice->file;
      } else {
        // A button that would do nothing has no such member in its row, and so isn't there.
        const auto read = read_sample_id(text(name == kSampleUse ? "use" : name == kFilePart ? "part" : "id"));
        if (!read) return refuse("invalid_value", "");
        const bool like = read->what == What::Like, theirs = !read->person.empty();
        r = *read;
        if (name == kSampleHear) {
          if (like) return refuse("invalid_value", "");
        } else if (name == kSampleUse) {
          if (r.file != 0) return refuse("invalid_value", "");
          if (!like) r.what = What::Use;
        } else {
          const bool whose = name == kFileTurn || name == kFileTakeOff;
          if (r.file == 0 || theirs != whose) return refuse("invalid_value", "");
          r.what = name == kFileTurn ? What::Turn : name == kFileTakeOff ? What::TakeOff
                   : name == kFilePart ? What::Part : What::Remove;
          if (name == kFileTurn) {
            if (!args.contains("on") || !args["on"].is_boolean()) return refuse("invalid_value", "");
            r.on = args["on"].get<bool>();
          }
        }
      }
      if (const std::string why = sample_refusal(*facts.samples, r); !why.empty()) return refuse("not_now", why);
      sample_requests_.push_back(std::move(r));
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kFileAdd) {
      const auto refuse = [&](const char* code, const std::string& words) {
        notes_.back().result = code;
        return answer(id, code, words);
      };
      if (facts.samples == nullptr) return refuse("not_now", "EldenNet is still starting.");
      if (file == nullptr || file->empty()) return refuse("invalid_value", "The file is empty.");
      if (adding_) return refuse("busy", "Another file is still being read.");
      if (const std::string why = file_refusal(*facts.samples); !why.empty()) return refuse("not_now", why);
      AddedFile given;
      const auto called = args.is_object() ? args.find("name") : args.end();
      if (args.is_object() && called != args.end() && called->is_string()) given.name = called->get<std::string>();
      if (given.name.size() > kFileNameMax) given.name.clear();
      given.bytes = std::move(*file);
      adding_ = Adding{reply, id.is_number_unsigned() ? id : json(0)};
      voice_file_ = std::move(given);
      notes_.back().result = "ok";
      return {};
    }
    if (name == kSearchFetch || name == kSearchStop || name == kSearchRemove) {
      const SearchAsk what = name == kSearchFetch  ? SearchAsk::Fetch
                             : name == kSearchStop ? SearchAsk::Stop
                                                   : SearchAsk::Remove;
      if (facts.search_model == nullptr || !search_can(*facts.search_model, what)) {
        notes_.back().result = "not_now";
        return answer(id, "not_now", "It has gone on meanwhile. Look at its row again.");
      }
      search_ask_ = what;
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kLogsPack) {
      if (logs_packing_) {
        notes_.back().result = "busy";
        return answer(id, "busy", "The logs are still being packed.");
      }
      const auto view = f.find("view");  // GraceUI's word on where the command came from (D224)
      const bool browser = view != f.end() && view->is_string() && *view == "browser";
      logs_pack_ = browser && facts.files ? LogsTo::Browser : LogsTo::Folder;
      logs_packing_.emplace(reply, id.is_number_unsigned() ? id : json(0));
      notes_.back().result = "ok";
      return {};
    }
    if (name == kReportBuild || name == kReportPart || name == kReportSave) {
      return report_command(id, name, args, facts, reply);
    }
    if (name == kForgetNpc || name == kForgetJourney || name == kEditMemory || name == kDeleteMemory ||
        name == kWeighMemory) {
      // The memory pages' (memory.hpp): the DLL makes them.
      const bool one = name != kForgetNpc && name != kForgetJourney;
      const std::string error = memory_.command(name, args, facts.memory, forget_seq_ + 1);
      if (error.empty()) {  // answered once the store has done it (forgotten)
        forgetting_.emplace(++forget_seq_, Forgetting{reply, id.is_number_unsigned() ? id : json(0), one});
        notes_.back().result = "ok";
        return {};
      }
      notes_.back().result = error;
      if (error == "empty") return answer(id, "invalid_value", "Write something, or use Delete.");
      if (error == "too_long") return answer(id, "invalid_value", "That is too long for this kind of memory.");
      return answer(id, error, error == "busy"               ? kForgetBusy
                               : error == "read_only"        ? "An earlier journey is read only."
                               : error == "not_now"          ? "Load a character first."
                               : error == "confirm_required" ? "Confirm to forget."
                               : error == "not_found" && one ? kMemoryGone
                               : error == "not_found"        ? "They are not on this page any more."
                                                             : std::string_view());
    }
    if (name == kSetupStep) {  // First light's Back, Skip, Next and Done (setup.hpp)
      const auto word = [&](const char* key) {
        const auto at = args.is_object() ? args.find(key) : args.end();
        return args.is_object() && at != args.end() && at->is_string() ? at->get<std::string>() : std::string();
      };
      const Setup::Answer a = setup_.press(word("step"), word("go"), setup_facts(facts));
      if (a.finished && !facts.settings_refused) changes_.push_back(Change{std::string(kSetupDone), json(true), {}});
      notes_.back().key = kSetupSteps.end() != std::find(kSetupSteps.begin(), kSetupSteps.end(), word("step"))
                              ? word("step") : std::string();
      notes_.back().result = a.error.empty() ? "ok" : std::string(a.error);
      return answer(id, a.error, a.words);
    }
    if (name == kSetupAgain) {  // Run setup again: the page opens it once this is answered (its action's `opens`)
      setup_.again();
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kChatReset) {
      if (facts.settings_refused) {
        notes_.back().result = "not_now";
        return answer(id, "not_now",
                      "Your settings file has a problem: correct it first. System › Logs names the setting.");
      }
      for (const std::string_view key : kChatResetKeys) {
        if (const Setting* row = find(key); row != nullptr && !row->locked) change(*row, row->fallback);
      }
      changes_.push_back(Change{std::string(kChatPlace), json("home"), {}});  // its place, the DLL's (§3.9)
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    const auto preset = std::find_if(kPacingPresets.begin(), kPacingPresets.end(),
                                     [&](const PacingPreset& p) { return p.command == name; });
    if (preset != kPacingPresets.end()) {
      if (facts.settings_refused) {
        notes_.back().result = "not_now";
        return answer(id, "not_now",
                      "Your settings file has a problem: correct it first. System › Logs names the setting.");
      }
      for (const auto& [key, value] : preset_values(*preset)) {
        if (const Setting* row = find(key); row != nullptr && !row->locked) change(*row, value);
      }
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kPauseCommand) {
      // Pause AI for this session (D15): {"on": bool}, for the DLL to hand to the core; its state follows on `status`.
      const auto on = args.is_object() ? args.find("on") : args.end();
      if (!args.is_object() || on == args.end() || !on->is_boolean()) {
        notes_.back().result = "invalid_value";
        return answer(id, "invalid_value", "");
      }
      AiRequest r;
      r.kind = AiRequest::Kind::Pause;
      r.on = on->get<bool>();
      notes_.back().key = r.on ? "on" : "off";
      requests_.push_back(std::move(r));
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (name == kBookWhole) {  // the Encyclopedia's whole book: shown at once, and kept in settings.toml
      const auto on = args.is_object() ? args.find("on") : args.end();
      if (!args.is_object() || on == args.end() || !on->is_boolean()) {
        notes_.back().result = "invalid_value";
        return answer(id, "invalid_value", "");
      }
      book_whole_ = on->get<bool>();
      if (!facts.settings_refused) changes_.push_back(Change{std::string(kBookWhole), json(book_whole_), {}});
      notes_.back().key = book_whole_ ? "on" : "off";
      notes_.back().result = "ok";
      return answer(id, "", "");
    }
    if (Workshop::owns_command(name)) return workshop_command(id, args);
    if (name.rfind("devkit.", 0) == 0) return devkit_command(id, name, args, facts);
    if (types_owns_command(name)) {  // Characters › NPC types': answered now, its change the DLL's as a setting's is
      TypesResult made = types_command(name, args, facts.types);
      if (!made.error.empty()) {
        notes_.back().result = made.error;
        return answer(id, made.error, made.detail);
      }
      notes_.back().key = made.slot;
      notes_.back().result = "ok";
      changes_.push_back(Change{"allow." + made.slot, std::move(made.set), {}});
      return answer(id, "", "");
    }
    if (Characters::owns_command(name)) {  // the profile editor's (characters.hpp): answered now, or by the DLL later
      notes_.back().key = args.is_object() && args.contains("target") && args["target"].is_string()
                              ? args["target"].get<std::string>()
                              : std::string();
      return characters_.command(name, id.is_number_unsigned() ? id.get<std::uint64_t>() : 0, args, reply,
                                 facts.characters, notes_.back().result);
    }
  } catch (const json::exception&) {
    // An argument of the wrong type, which `value` throws for: no change was made.
    notes_.back().result = "invalid_value";
    return answer(id, "invalid_value", "");
  }
  notes_.back().result = "unknown_command";
  return answer(id, "unknown_command", "");
}

void Space::sync(const SpaceFacts& facts) {
  if (facts.ai == nullptr) return;
  std::set<std::string, std::less<>> picked;
  for (const AiSlot& s : facts.ai->slots) {
    if (job_of_slot(s.slot) == nullptr) continue;
    if (s.picked) picked.insert(std::string(s.slot));
  }
  if (const json where = facts.ai->where == AiWhere::Cloud ? "cloud" : facts.ai->where == AiWhere::Own ? "own" : "both";
      find(kWhereKey) != nullptr && values_[std::string(kWhereKey)] != where) {
    values_[std::string(kWhereKey)] = where;
    ++settings_rev_;
  }
  if (picked != picked_) {
    picked_ = std::move(picked);
    ++settings_rev_;
  }
  for (const Job& j : kJobs) {
    const AiSlot* s = slot_of(*facts.ai, j.slot);
    // The job's provider now, and its model's name where it has one of its own; GraceUI holds a text to 200 bytes (D193),
    // so a longer one from the player's file shows as none.
    const json name = s != nullptr && !s->titled && s->model.size() <= 200 ? s->model : std::string();
    const json provider = s != nullptr ? s->provider : std::string();
    for (const auto& [key, value] : {std::pair{j.key, name}, std::pair{j.provider_key, provider}}) {
      if (find(key) == nullptr) continue;
      json& held = values_[std::string(key)];
      if (held != value) {
        held = value;
        ++settings_rev_;
      }
    }
  }
}

std::vector<Space::Change> Space::take_changes() {
  std::vector<Change> out;
  out.swap(changes_);
  return out;
}

std::vector<AiRequest> Space::take_requests() {
  std::vector<AiRequest> out;
  out.swap(requests_);
  return out;
}

std::vector<SpaceNote> Space::take_notes() {
  std::vector<SpaceNote> out;
  out.swap(notes_);
  return out;
}

void Space::log_line(std::string_view text, std::uint64_t t_ms, LogLevel level) {
  rows_.push_back(Row{next_seq_++, clock_of(t_ms), scrubbed(text), level});
  while (rows_.size() > 500) rows_.pop_front();  // the topic's ring (pages/space.toml)
}

// What First light's steps look at (setup.hpp): where models run, Dialogue's provider, the newest try-out, and how
// EldenNet stands.
SetupFacts Space::setup_facts(const SpaceFacts& f) const {
  SetupFacts s;
  s.stopped = f.stop != Stop::None || f.level == Level::Inactive;
  s.runs = f.init == pw::InitState::Ready;
  s.closed = f.saved != nullptr;
  s.unkept = f.settings_refused;
  s.paused = f.ai_paused;
  s.stands = reason_of(f);
  s.lines_asked = lines_asked_;
  s.talk_key = f.talk_key;
  s.talk_pad = f.talk_pad;
  if (f.ai == nullptr) return s;
  s.known = true;
  s.cloud = f.ai->where != AiWhere::Own;
  s.own = f.ai->where != AiWhere::Cloud;
  const bool files = f.ai->files == AiFiles::Ready || f.ai->kept;
  const auto usable = [&](const AiProvider& p) {
    return files && on_side(*f.ai, p) && (p.key == AiKey::Set || p.key == AiKey::NotNeeded) && !key_refused(p);
  };
  const AiSlot* talk = slot_of(*f.ai, proto::kDialogue);
  if (const AiProvider* p = talk != nullptr ? provider_of(*f.ai, talk->provider) : nullptr) {
    s.provider = p->name;
    s.ready = usable(*p);
  }
  s.unplaced = !s.ready && std::any_of(f.ai->providers.begin(), f.ai->providers.end(), [&](const AiProvider& p) {
    return usable(p) && p.asked == AiStep::Passed;
  });
  const AiSelfTest& test = f.ai->selftest;
  if (test.running) {
    s.test = SetupFacts::Test::Running;
  } else if (test.ran) {
    s.of = static_cast<int>(test.jobs.size());
    s.passed = static_cast<int>(std::count_if(test.jobs.begin(), test.jobs.end(),
                                              [](const AiJob& j) { return j.state == AiStep::Passed; }));
    // A conversation is what First light is for: the other jobs may be mended later, and its last step says which wait.
    const bool talks = std::any_of(test.jobs.begin(), test.jobs.end(), [](const AiJob& j) {
      return j.slot == proto::kDialogue && j.state == AiStep::Passed;
    });
    s.test = talks ? SetupFacts::Test::Passed : SetupFacts::Test::Failed;
  }
  return s;
}

// A job's two rows are changed when providers.toml holds a pick of its own for it (their values are the job's now, whose
// default stands for the preset's, or Dialogue's); any other row by its value.
bool Space::is_changed(const Setting& s) const {
  const JobRow row = row_of_key(s.key);
  if (row.job == nullptr) return values_.contains(s.key) && values_.at(s.key) != s.fallback;
  return picked_.count(row.job->slot) != 0;
}

json Space::settings_body() const {
  json changed = json::array();
  for (const Setting& s : settings_) {
    if (is_changed(s)) changed.push_back(s.key);
  }
  return json{{"schema", settings_description_json_.value("schema", json::object())},
              {"description", settings_description_json_.value("settings", json::array())},
              {"values", values_},
              {"changed", std::move(changed)}};
}

json Space::log_row(const Row& r) {
  return json{{"seq", r.seq}, {"time", r.time}, {"line", r.line}, {"level", level_word(r.level)}};
}

json Space::log_rows() const {
  json rows = json::array();
  for (const Row& r : rows_) rows.push_back(log_row(r));
  return rows;
}

// The Encyclopedia's list of a journey, or a record's document (encyclopedia.hpp), while its book is made.
json Space::book_body(std::string_view topic, const SpaceFacts& facts) const {
  const std::size_t slash = topic.find('/');
  if (slash == topic.npos || facts.memory == nullptr || !facts.memory->loaded) return json::object();
  const std::string_view member = topic.substr(slash + 1);
  const std::string_view number = member.substr(0, member.find('.'));
  for (const JourneyFacts& j : facts.memory->journeys) {
    if (!j.book || std::to_string(j.journey) != number) continue;
    if (topic.substr(0, slash) == kBookFamily) {
      if (number.size() != member.size()) return json::object();
      return book_list_body(*j.book, j.journey, book_whole_, facts.graceui >= kSearchByWord);
    }
    if (topic.substr(0, slash) != kBookRecordFamily || number.size() == member.size()) break;
    return book_record_body(*j.book, j.journey, member.substr(number.size() + 1), book_whole_, facts.characters);
  }
  return json::object();
}

std::string voice_try_of(const SpaceFacts& facts, std::string_view person);  // below, with the samples

json Space::body(std::string_view topic, const SpaceFacts& facts) const {
  if (topic == "settings") return settings_body();
  if (topic == "status") return status_body(facts);
  if (topic == "errors") return errors_body(facts);
  if (topic == "system.status") return system_status_body(facts);
  if (topic == "ai.status") return ai_status_body(facts);
  if (topic == kProviders) return providers_body(facts);
  if (topic == kWhereKey) return where_body(facts);
  if (topic == kBudgets) return budgets_body(facts);
  if (topic == kPoolsTopic) return pools_body(facts);
  if (topic == kVoiceTopic) {
    if (facts.voice == nullptr) return json::object();
    if (facts.samples == nullptr) return voice_body(*facts.voice);
    const SampleFacts& s = *facts.samples;
    return voice_body(*facts.voice, samples_words(s), s.on && s.reader != SampleFacts::Reader::None);
  }
  if (topic == kVoicePeople) return facts.samples == nullptr ? json::object() : samples_people_body(*facts.samples);
  if (topic == kNamesTopic) return names_body(facts.characters, facts.memory, facts.samples);
  if (topic == kVoiceCustom) return facts.samples == nullptr ? json::object() : voice_custom_body(*facts.samples);
  if (topic == kVoiceLibrary) return facts.samples == nullptr ? json::object() : voice_library_body(*facts.samples);
  if (topic == kSearchModelTopic) {
    return facts.search_model == nullptr ? json::object() : search_model_body(*facts.search_model);
  }
  if (topic.rfind(std::string(kVoicePerson) + "/", 0) == 0) {
    return facts.samples == nullptr ? json::object()
                                    : samples_person_body(*facts.samples, topic.substr(kVoicePerson.size() + 1),
                                                          voice_try_of(facts, topic.substr(kVoicePerson.size() + 1)));
  }
  if (topic == kPacingWords) return pacing_body();
  if (topic == kSetupTopic) {
    json b = setup_.body(setup_facts(facts));
    b["game"] = setup_game_body(facts);
    return b;
  }
  if (topic == kBookStateTopic) {  // no book to show whole before a character is loaded
    return facts.memory != nullptr && facts.memory->loaded ? json{{"whole", book_whole_}} : json::object();
  }
  if (topic == "selftest") return selftest_body(facts);
  if (topic == "space.state") {
    const json& all = values();
    const auto on = all.find("features.memory");
    return space_state_body(facts, on == all.end() || !on->is_boolean() || on->get<bool>());
  }
  if (topic == kContentTopic) return content_body(facts);
  if (topic == kReportTopic) return report_body(facts);
  if (topic == kPayloadsTopic) return payloads_body(facts.payloads, facts.calls);
  if (topic.rfind(std::string(kPayloadFamily) + "/", 0) == 0) {
    return payload_body(facts.payloads, facts.calls, topic.substr(kPayloadFamily.size() + 1));
  }
  if (topic == kUsageTopic) return usage_body(facts);
  if (topic == kPerformanceTopic) return performance_body(facts);
  if (topic == kTracesTopic) return traces_body(facts);
  if (topic == kSavedTopic) return facts.saved != nullptr ? saved_body(*facts.saved) : json::object();
  if (topic == kDevkitTopic) {
    return facts.devkit != nullptr && workshop_on() ? devkit_body(*facts.devkit, devkit_agreed_) : json::object();
  }
  if (topic == kDevkitTexts) {
    return facts.devkit != nullptr && workshop_on() ? devkit_texts_body(*facts.devkit, devkit_agreed_) : json::object();
  }
  if (topic == kDevkitMap) {
    return facts.devkit != nullptr && workshop_on() ? devkit_map_body(*facts.devkit, devkit_agreed_) : json::object();
  }
  if (topic == kDevkitPictures) {
    return facts.devkit != nullptr && workshop_on() ? devkit_pictures_body(*facts.devkit, devkit_agreed_)
                                                    : json::object();
  }
  if (topic == kDevkitModels) {
    return facts.devkit != nullptr && workshop_on()
               ? devkit_models_body(*facts.devkit, devkit_agreed_, facts.characters)
               : json::object();
  }
  if (topic == kDocsList) return docs_list_body();
  if (topic.rfind(std::string(kDocsFamily) + "/", 0) == 0) {
    return docs_body(topic.substr(kDocsFamily.size() + 1), facts);
  }
  if (topic == kProviderChoices) return provider_choices_body(facts);
  if (Workshop::owns_topic(topic)) return Workshop::body(topic, workshop_on() ? facts.workshop : nullptr);
  if (topic == kJourneysTopic && facts.saved != nullptr) return saved_scope(*facts.saved, facts.memory);
  if (topic.rfind(kBookFamily, 0) == 0) return book_body(topic, facts);
  if (MemoryPages::owns(topic)) return MemoryPages::body(topic, facts.memory);
  if (topic == kTypesList) return types_list_body(facts.types);
  if (types_owns_topic(topic)) {
    const std::size_t slash = topic.find('/');
    const std::string_view family = topic.substr(0, slash), key = topic.substr(slash + 1);
    if (family == kNotesFamily) {
      json notes = Characters::notes_body(facts.characters, key);
      return notes.empty() ? types_no_notes_body(facts.types, key) : notes;
    }
    std::vector<std::string> off;
    if (family == kMomentsFamily) {
      for (const auto& [setting, value] : values_.items()) {
        if (setting.rfind("reactions.", 0) == 0 && setting.ends_with(".on") && value == false) {
          off.push_back(setting.substr(10, setting.size() - 13));
        }
      }
    }
    return types_member_body(facts.types, key, family == kMomentsFamily, off);
  }
  if (topic == kNamedList) return Characters::list_body(facts.characters, facts.memory);
  if (topic.rfind(std::string(kNamedJourneyFamily) + "/", 0) == 0) {
    return Characters::journey_body(facts.characters, facts.memory, topic.substr(kNamedJourneyFamily.size() + 1));
  }
  if (topic.rfind(std::string(kMetFamily) + "/", 0) == 0) {
    return Characters::met_body(facts.characters, facts.memory, topic.substr(kMetFamily.size() + 1));
  }
  if (topic.rfind(std::string(kNamedFamily) + "/", 0) == 0) {
    return Characters::general_body(facts.characters, topic.substr(kNamedFamily.size() + 1));
  }
  if (topic.rfind(std::string(kProfilesFamily) + "/", 0) == 0) {
    return Characters::document_body(facts.characters, topic.substr(kProfilesFamily.size() + 1));
  }
  return json::object();
}

// ---- Voice › Voice samples (samples.hpp) ----

// How the try in this person's voice went, if theirs was the last one.
std::string voice_try_of(const SpaceFacts& facts, std::string_view person) {
  return facts.voice == nullptr ? std::string() : voice_tried(*facts.voice, person);
}

bool Space::search_open() const { return watching(kNamesTopic); }

std::string_view Space::sample_person() const {
  const std::string member = std::string(kVoicePerson) + "/";
  for (const std::string& topic : watched_) {
    if (topic.rfind(member, 0) == 0) return std::string_view(topic).substr(member.size());
  }
  return {};
}

// One person's, some hundreds of rows: built when something of the recordings or of their try changed, at most four times a second.
void Space::collect_samples(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames) {
  const std::string member = std::string(kVoicePerson) + "/";
  std::erase_if(samples_sent_, [&](const auto& s) { return watched_.count(s.first) == 0; });
  for (const std::string& topic : watched_) {
    if (topic.rfind(member, 0) != 0 || facts.samples == nullptr) continue;
    Topic& t = topics_[topic];
    const auto sent = samples_sent_.find(topic);
    std::pair<std::uint64_t, std::string> state{facts.samples->change,
                                                voice_try_of(facts, std::string_view(topic).substr(member.size()))};
    const bool same = sent != samples_sent_.end() && sent->second == state;
    if (!t.fresh && (same || now_ms - t.last_ms < 250)) continue;
    json b = body(topic, facts);
    if (b.empty() && t.rev == 0) continue;  // their lines are still being read
    samples_sent_[topic] = std::move(state);
    std::string text = text_of(b);
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) + std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
}

void Space::collect_docs(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames) {
  const std::string member = std::string(kDocsFamily) + "/";
  for (const std::string& topic : watched_) {
    const bool list = topic == kDocsList;
    if (!list && topic.rfind(member, 0) != 0) continue;
    Topic& t = topics_[topic];
    // Bundled, so the same all session but for About's slots: built when watched, and About when its slots change.
    const bool about = !list && std::string_view(topic).substr(member.size()) == kDocsAbout;
    if (!t.fresh && !about) continue;
    if (about) {
      std::string slots = version_of(facts.version) + " " + std::to_string(facts.graceui) + " " +
                          std::string(facts.label);
      if (!t.fresh && slots == about_slots_) continue;
      about_slots_ = std::move(slots);
    }
    json b = body(topic, facts);
    if (!list && b.empty()) continue;  // not a document's id: absence is silent
    std::string text = text_of(b);
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
}

// ---- AI › Payloads (payloads.hpp) ----

void Space::collect_payloads(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames) {
  const std::string member = std::string(kPayloadFamily) + "/";
  for (const std::string& topic : watched_) {
    if (topic.rfind(member, 0) != 0) continue;
    Topic& t = topics_[topic];
    const std::uint64_t row = payload_row(std::string_view(topic).substr(member.size()));
    const proto::PayloadCall* c = facts.payloads != nullptr && row != 0 ? facts.payloads->find(row) : nullptr;
    // What it says is the payload's and the record's row of it: a page shown moves the second alone.
    const std::pair<std::uint64_t, std::uint64_t> revision{c != nullptr ? c->revision : 0,
                                                           facts.calls != nullptr ? facts.calls->revision : 0};
    const auto seen = payload_revs_.find(topic);
    if (!t.fresh && seen != payload_revs_.end() && seen->second == revision) continue;
    if (!t.fresh && t.rev != 0 && now_ms - t.last_ms < 250) continue;  // a reply streams: four times a second
    std::string text = text_of(payload_body(facts.payloads, facts.calls, std::string_view(topic).substr(member.size())));
    payload_revs_[topic] = revision;
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
}

// ---- Tools › Workshop (workshop.hpp) ----

bool Space::workshop_on() const {
  const auto it = values_.find(std::string(kPanelSetting));
  return it != values_.end() && it->is_boolean() && it->get<bool>();
}

void Space::workshop_event(const proto::WorkshopEvent& e) {
  if (workshop_on()) workshop_.push(e);
}

std::vector<RecordingRequest> Space::take_recording_requests() { return std::exchange(recording_requests_, {}); }

// recording.set {"on": bool} (GraceUI D256's header switch, its state workshop.status.recording_on): handed to the DLL,
// which starts a recording now or stops the one being written, in the same wake. Refused while Developer views are off
// (Workshop is absent then), and with no boolean. Sensitive (D221): GraceUI refuses it from a paired device.
std::string Space::workshop_command(const json& id, const json& args) {
  SpaceNote& note = notes_.back();
  const auto on = args.is_object() ? args.find("on") : args.end();
  if (!args.is_object() || on == args.end() || !on->is_boolean()) {
    note.result = "invalid_value";
    return answer(id, "invalid_value", "");
  }
  if (!workshop_on()) {
    note.result = "not_now";
    return answer(id, "not_now", "Turn on Developer views in Settings › Developer first.");
  }
  recording_requests_.push_back(RecordingRequest{on->get<bool>()});
  note.key = on->get<bool>() ? "on" : "off";
  note.result = "ok";
  return answer(id, "", "");
}

// ---- Tools › Game map, Game pictures and Game models, on the map block (devkit.hpp).

std::uint32_t Space::devkit_map_of(const SpaceFacts& facts, std::size_t sheet) const {
  return facts.devkit != nullptr && devkit_allowed() ? devkit_shows(*facts.devkit, static_cast<DevkitSheet>(sheet)) : 0;
}

void Space::collect_devkit_maps(const SpaceFacts& facts, std::vector<std::string>& frames) {
  for (std::size_t i = 0; i < kDevkitSheets.size(); ++i) {
    DevkitRevision& r = devkit_revisions_[i];
    const std::uint32_t of = devkit_map_of(facts, i);
    const bool changed = of != r.of;
    if (changed) {
      r.of = of;
      ++r.rev;
    }
    if (r.rev == 0) continue;  // nothing of the map was ever there
    Topic& t = topics_[std::string(kDevkitSheets[i])];
    const bool due = watching(kDevkitSheets[i]) ? changed || t.fresh : changed && t.rev != 0;
    if (!due) continue;
    t.fresh = false;
    ++t.rev;
    frames.push_back(R"({"v":1,"t":"state","space":"eldennet","topic":")" + std::string(kDevkitSheets[i]) +
                     R"(","rev":)" + std::to_string(t.rev) + R"(,"body":{"rev":)" + std::to_string(r.rev) + "}}");
  }
}

Space::TileGiven Space::tile(std::string_view frame, const SpaceFacts& facts, std::uint64_t reply) {
  const json f = json::parse(frame, nullptr, false);
  const auto tile = devkit_tile(f);
  if (!tile) return TileGiven::None;
  const auto sheet = static_cast<std::size_t>(tile->sheet);
  const DevkitRevision& r = devkit_revisions_[sheet];
  const auto rev = f.find("rev");
  if (rev == f.end() || !rev->is_number_unsigned() || rev->get<std::uint64_t>() != r.rev) return TileGiven::Stale;
  if (r.of == 0) return TileGiven::None;
  if (devkit_map_of(facts, sheet) != r.of) return TileGiven::Stale;  // the next revision is on its way
  devkit_tiles_.push_back({reply, *tile});
  return TileGiven::Later;
}

// Tools › Devkit's and the viewers' (devkit.hpp): the agreement to Safe use, which any page's switch gives and takes back,
// and, refused without it, a check of the game's files and the text, the picture or the model to show. None of them is there
// in the game, nor while Developer views are off. Sensitive (D221): GraceUI refuses them from a paired device. The log has
// the command and how it went, never the table or the number.
std::string Space::devkit_command(const json& id, std::string_view name, const json& args, const SpaceFacts& facts) {
  SpaceNote& note = notes_.back();
  const auto refuse = [&](std::string_view error, std::string_view detail) {
    note.result = error;
    return answer(id, error, detail);
  };
  if (facts.devkit == nullptr) return refuse("not_now", "Close the game first: the devkit works while it is closed.");
  if (!workshop_on()) return refuse("not_now", "Turn on Developer views in Settings › Developer first.");
  if (name == kDevkitAgree) {
    const auto on = args.is_object() ? args.find("on") : args.end();
    if (!args.is_object() || on == args.end() || !on->is_boolean()) return refuse("invalid_value", "");
    devkit_agreed_ = on->get<bool>();
    if (!devkit_agreed_) {
      devkit_check_ = false;
      devkit_ask_.reset();
      devkit_picture_.reset();
      devkit_model_.reset();
    }
    note.key = devkit_agreed_ ? "on" : "off";
  } else if (!devkit_agreed_) {
    return refuse("not_now", "Read Safe use on this page first, and agree to it at the top.");
  } else if (name == kDevkitCheck) {
    devkit_check_ = true;
  } else if (name == kDevkitText || name == kDevkitBefore || name == kDevkitAfter) {
    const DevkitAsked asked = devkit_ask(name, args, facts.devkit->texts);
    if (!asked.ask) return refuse(asked.error, asked.words);
    devkit_ask_ = asked.ask;
  } else if (name == kDevkitPicture || name == kDevkitPictureBefore || name == kDevkitPictureAfter) {
    const DevkitPictureAsked asked = devkit_picture_ask(name, args, facts.devkit->pictures);
    if (!asked.ask) return refuse(asked.error, asked.words);
    devkit_picture_ = asked.ask;
  } else if (name == kDevkitModel || name == kDevkitModelBefore || name == kDevkitModelAfter) {
    const DevkitModelAsked asked = devkit_model_ask(name, args, facts.devkit->models, devkit_model_);
    if (!asked.ask) return refuse(asked.error, asked.words);
    devkit_model_ = asked.ask;
  } else {
    return refuse("unknown_command", "");
  }
  note.result = "ok";
  return answer(id, "", "");
}

// Workshop's frames: while Developer views are on, each watched state topic's body from the facts at its rate, and the
// events stream's new rows; the moment they go off, `{}` once on each watched state topic and the stream cleared by an
// empty batch past a gap, since GraceUI's server holds a watched topic's newest body and a stream's rows for later
// watchers; then nothing until they come on again.
void Space::collect_workshop(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames) {
  const bool on = workshop_on();
  const bool going_off = workshop_was_on_ && !on;
  workshop_was_on_ = on;
  for (const std::string& topic : watched_) {
    if (!Workshop::owns_topic(topic) || topic == kWorkshopEvents) continue;
    Topic& t = topics_[topic];
    json b;
    if (going_off) {
      b = json::object();
    } else {
      if (!on || facts.workshop == nullptr) continue;
      if (!t.fresh && t.rev != 0 && now_ms - t.last_ms < interval_of(topic)) continue;
      b = Workshop::body(topic, facts.workshop);
    }
    std::string text = text_of(b);
    if (!t.fresh && !going_off && text == t.last) continue;
    if (going_off && t.rev == 0) continue;  // never published: nothing to clear
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
  if (going_off) {
    std::string cleared = workshop_.clear_events();
    if (watching(kWorkshopEvents)) frames.push_back(std::move(cleared));
    return;
  }
  if (on && watching(kWorkshopEvents)) workshop_.collect_events(frames);
}

std::vector<std::pair<std::uint64_t, std::string>> Space::take_answers() {
  std::vector<std::pair<std::uint64_t, std::string>> out = characters_.take_answers();
  out.insert(out.end(), std::make_move_iterator(answers_.begin()), std::make_move_iterator(answers_.end()));
  answers_.clear();
  return out;
}

void Space::forgotten(std::uint64_t ask, Forgot end) {
  const auto it = forgetting_.find(ask);
  if (it == forgetting_.end()) return;
  const auto result = [&] {
    switch (end) {
      case Forgot::Done: return answer(it->second.id, "", "");
      case Forgot::Refused: return answer(it->second.id, "busy", kForgetBusy);
      case Forgot::Gone: return answer(it->second.id, "not_found", kMemoryGone);
      case Forgot::Failed: break;
    }
    return answer(it->second.id, "internal",
                  std::string(it->second.one ? "Nothing was changed" : "Nothing was forgotten") +
                      ": EldenNet could not write to its folder. Check that the drive has room, then try again.");
  }();
  answers_.emplace_back(it->second.reply, result);
  forgetting_.erase(it);
}

void Space::folder_opened(bool ok) {
  if (!opening_) return;
  const bool logs = opening_which_.which == Folder::Logs;
  json r{{"v", 1}, {"t", "result"}, {"space", kSpaceId}, {"id", opening_->second}};
  if (ok) {
    r["ok"] = true;
    r["detail"] = logs ? "Opened on this PC. Send eldennet.log and launcher.log."
                  : opening_which_.custom
                      ? "Opened on this PC. A WAV, MP3, OGG, XWM or FUZ file put there is taken while this page is "
                        "open."
                      : "Opened on this PC. A recording put there is heard from the next answer on.";
  } else {
    r["error"] = "internal";
    r["detail"] = "The folder didn't open. It is " + std::string(logs ? kLogsFolder : kVoicesFolder) +
                  (opening_which_.custom ? "\\custom" : "") + ".";
  }
  answers_.emplace_back(opening_->first, text_of(r));
  opening_.reset();
}

void Space::voice_file_ended(const FileEnded& how) {
  if (!adding_) return;
  json r{{"v", 1}, {"t", "result"}, {"space", kSpaceId}, {"id", adding_->id}};
  if (how.end == FileEnd::Kept || how.end == FileEnd::NotKept) {
    r["ok"] = true;
  } else {
    const bool ours = how.end == FileEnd::NoReader || how.end == FileEnd::Stopped;
    r["error"] = ours ? "internal" : how.end == FileEnd::Full ? "not_now" : "invalid_value";
  }
  r["detail"] = file_end_words(how);
  answers_.emplace_back(adding_->reply, text_of(r));
  adding_.reset();
}

void Space::logs_packed(std::string_view file, std::size_t files, std::uint64_t bytes,
                        std::vector<std::uint8_t> data, std::size_t pictures, std::size_t left) {
  if (!logs_packing_) return;
  json r{{"v", 1}, {"t", "result"}, {"space", kSpaceId}, {"id", logs_packing_->second}};
  json failed = r;
  failed["error"] = "internal";
  failed["detail"] = "The logs could not be packed. They are in " + std::string(kLogsFolder) + ".";
  if (!file.empty()) {
    const std::uint64_t tenths = bytes * 10 / (1u << 20);
    std::string size = std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
    if (tenths == 0) size = std::to_string(std::max<std::uint64_t>(bytes / 1024, 1)) + " KB";
    r["ok"] = true;
    std::string test;  // what of a test's went with them
    if (pictures != 0) {
      test = std::to_string(pictures) + (pictures == 1 ? " of them a picture" : " of them pictures") + " from your test, ";
    }
    r["detail"] = std::string(file) + " holds " + std::to_string(files) + (files == 1 ? " file" : " files") + ", " + test +
                  size +
                  (data.empty() ? " packed. It is in the logs folder, which opened on this PC."
                                : " packed. Your browser saves it with its downloads.") +
                  (left == 0 ? std::string()
                             : " " + std::to_string(left) + (left == 1 ? " older picture" : " older pictures") +
                                   " had no room, and " + (left == 1 ? "is" : "are") +
                                   " in the steps folder, beside the logs folder.");
    if (!data.empty()) {
      file_answer_ = FileAnswer{logs_packing_->first, text_of(r), text_of(failed), std::string(file), std::move(data)};
      logs_packing_.reset();
      return;
    }
  }
  answers_.emplace_back(logs_packing_->first, text_of(file.empty() ? failed : r));
  logs_packing_.reset();
}

void Space::report_saved(std::string_view file) {
  if (!report_saving_) return;
  json r{{"v", 1}, {"t", "result"}, {"space", kSpaceId}, {"id", report_saving_->second}};
  if (file.empty()) {
    r["error"] = "internal";
    r["detail"] = "It could not be saved: EldenNet cannot write to its folder. Copy the report instead.";
  } else {
    r["ok"] = true;
    r["detail"] = "Saved as " + std::string(file) + " in " + std::string(kReportFolder) + ".";
  }
  answers_.emplace_back(report_saving_->first, text_of(r));
  report_saving_.reset();
}

// Tools › Bug report's commands (space.hpp): the player's words, kept in memory for the report alone, an optional
// part's switch, and Save in game, which goes to the DLL. No answer echoes the words, and the command's note names the
// command alone (or the part).
std::string Space::report_command(const json& id, std::string_view name, json& args, const SpaceFacts& facts,
                                  std::uint64_t reply) {
  SpaceNote& note = notes_.back();
  const auto refuse = [&](std::string_view detail) {
    note.result = "invalid_value";
    return answer(id, "invalid_value", detail);
  };
  if (!args.is_object()) return refuse("");
  if (name == kReportSave) {
    const auto wait = [&](std::string_view error, std::string_view detail) {
      note.result = error;
      return answer(id, error, detail);
    };
    if (report_saving_) return wait("busy", "The last one is still being saved.");
    const json body = report_body(facts);
    const auto share = body.find("share");
    if (share == body.end()) return wait("not_now", "There is no report to save yet.");
    if (const auto b = share->find("blocked"); b != share->end()) return wait("not_now", b->get<std::string>());
    report_save_ = ReportSave{share->at("file").get<std::string>(), share->at("text").get<std::string>()};
    report_saving_.emplace(reply, id.is_number_unsigned() ? id : json(0));
    note.result = "ok";
    return {};
  }
  topics_[std::string(kReportTopic)].fresh = true;  // the preview at once, not at its rate
  if (name == kReportBuild) {
    const auto w = args.find("what");
    if (w == args.end() || !w->is_string()) return refuse("");
    // The frame's copy of the words is overwritten here, and so is every copy of them but the preview's.
    std::string& typed = w->get_ref<std::string&>();
    std::string text;
    text.reserve(typed.size());
    for (std::size_t i = 0; i < typed.size(); ++i) {
      if (typed[i] != '\r') {
        text.push_back(typed[i]);
      } else if (i + 1 == typed.size() || typed[i + 1] != '\n') {
        text.push_back('\n');
      }
    }
    std::fill(typed.begin(), typed.end(), '\0');
    const auto wipe = [](std::string& s) { std::fill(s.begin(), s.end(), '\0'); };
    const std::size_t first = text.find_first_not_of(" \t\n");
    const std::size_t last = text.find_last_not_of(" \t\n");
    std::string kept = first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
    wipe(text);
    if (std::any_of(kept.begin(), kept.end(), [](char c) {
          const auto u = static_cast<unsigned char>(c);
          return (u < 0x20 && c != '\n' && c != '\t') || u == 0x7F;
        })) {
      wipe(kept);
      return refuse("Only words, numbers and line breaks: type it again.");
    }
    if (chars_of(kept) > kReportWhatMax) {
      wipe(kept);
      return refuse("That is over 2000 characters: shorten it.");
    }
    std::string shown = report_masked(kept, facts, true);
    wipe(kept);
    wipe(report_what_);
    report_what_ = std::move(shown);
    note.result = "ok";
    return answer(id, "", "");
  }
  const auto part = args.find("id");
  const auto on = args.find("on");
  if (part == args.end() || !part->is_string() || on == args.end() || !on->is_boolean()) return refuse("");
  const std::string which = part->get<std::string>();
  if (std::find(kReportOptional.begin(), kReportOptional.end(), which) == kReportOptional.end()) {
    return refuse("That part is always in the report.");
  }
  note.key = which;
  if (on->get<bool>()) {
    report_off_.erase(which);
  } else {
    report_off_.insert(which);
  }
  note.result = "ok";
  return answer(id, "", "");
}

// Behaviour › Pacing's first line, from the values alone: the preset they are, or are nearest to with the player's own
// changes counted; with every one of them the player's, no preset's name.
json Space::pacing_body() const {
  const PacingPreset* nearest = nullptr;
  std::size_t fewest = 0, all = 0;
  // Default before the others where two are as near.
  for (const std::size_t i : {std::size_t{1}, std::size_t{0}, std::size_t{2}}) {
    const auto held = preset_values(kPacingPresets[i]);
    const auto own = static_cast<std::size_t>(std::count_if(held.begin(), held.end(), [&](const auto& kv) {
      const auto v = values_.find(kv.first);
      return v != values_.end() && *v != kv.second;
    }));
    if (nearest == nullptr || own < fewest) {
      nearest = &kPacingPresets[i];
      fewest = own;
    }
    all = held.size();
  }
  constexpr std::array<std::string_view, 5> kChanges = {", unchanged.", ", with one change of yours.",
                                                        ", with two changes of yours.", ", with three changes of yours.",
                                                        ", with four changes of yours."};
  if (fewest >= all) return json{{"sentence", "All your own: no preset's value is left."}};
  return json{{"sentence", std::string(nearest->name) + std::string(kChanges[fewest])}};
}

json Space::report_body(const SpaceFacts& f) const {
  const auto included = [&](std::string_view part) { return report_off_.count(part) == 0; };
  json parts = json::array();
  if (!report_what_.empty()) {
    parts.push_back(report_part("happened", "What happened", false, true,
                                json::array({report_field("In your words", report_masked(report_what_, f))})));
  }
  parts.push_back(report_part("versions", "Versions", false, true, report_versions(f)));
  parts.push_back(report_part("state", "State", false, true, report_state(f)));
  // The settings the player changed, each on a line; the others are as this version ships them, and are counted.
  std::string values;
  std::size_t shipped = 0;
  for (const Setting& s : settings_) {
    if (s.type == "secret") continue;  // never a secret, nor its status (PV2)
    const auto v = values_.find(s.key);
    const json& value = v != values_.end() ? *v : s.fallback;
    if (!is_changed(s)) {
      ++shipped;
      continue;
    }
    // A text value shaped like an address is left out too, as the log's are (PV5); setting_words leaves out paths. What
    // is left of a text is masked as every foreign one is.
    const std::string* text = value.is_string() ? &value.get_ref<const std::string&>() : nullptr;
    const bool out = text != nullptr && (unshowable(*text) || (!text->empty() && !pickable(*text)));
    values += (values.empty() ? "" : "\n") + s.key + " = " +
              (out               ? std::string("(left out)")
               : text != nullptr ? setting_words(report_masked(*text, f))
                                 : setting_words(value));
  }
  json settings = json::array();
  settings.push_back(
      report_field("Settings file", !f.settings_refused ? "Read"
                                    : f.settings_kept   ? "Refused: EldenNet keeps the settings it had"
                                                        : "Refused: EldenNet uses its defaults"));
  if (!values.empty()) settings.push_back(report_field("Changed by you", values, true));
  settings.push_back(report_field(values.empty() ? "All " + std::to_string(shipped) : "The other " + std::to_string(shipped),
                                  "As shipped"));
  parts.push_back(report_part("settings", "Settings", true, included("settings"), std::move(settings)));
  parts.push_back(report_part("content", "Content", true, included("content"), report_content(f)));
  if (f.saved != nullptr && !f.saved->last.lines.empty()) {  // the last game's: what a report is about
    std::string lines;
    for (const auto& [t, line] : f.saved->last.lines) {
      lines += (lines.empty() ? "" : "\n") + clock_of(t) + "  " + report_masked(line, f);
    }
    parts.push_back(report_part("log", "The last game's log", true, included("log"),
                                json::array({report_field("Newest lines", lines, true)})));
  } else if (!rows_.empty()) {
    const std::size_t from = rows_.size() > kReportLogLines ? rows_.size() - kReportLogLines : 0;
    std::string lines;
    for (std::size_t i = from; i < rows_.size(); ++i) {
      lines += (i == from ? "" : "\n") + rows_[i].time + "  " + report_masked(rows_[i].line, f);
    }
    parts.push_back(report_part("log", "Recent log", true, included("log"),
                                json::array({report_field("Newest lines", lines, true)})));
  }
  json body{{"parts", std::move(parts)}};
  if (f.today.empty()) return body;
  std::string blocked = report_what_.empty()
                            ? std::string("Say what happened first: write it above, then press Add to the report.")
                            : report_blocked(body["parts"], f);
  if (blocked.empty()) {
    body["share"] = json{{"text", report_text(body["parts"], f.today)},
                         {"file", "eldennet-report-" + std::string(f.today) + ".txt"}};
  } else {
    body["share"] = json{{"blocked", std::move(blocked)}};
  }
  return body;
}

void Space::collect(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames) {
  if (facts.ai != nullptr && (!synced_once_ || facts.ai->revision != synced_)) {
    sync(facts);
    synced_once_ = true;
    synced_ = facts.ai->revision;
  }
  if (setup_.judge(setup_facts(facts))) setup_invite_ = true;
  if (facts.saved != nullptr) {  // a member of another character's watched: the player chose them in a page's header
    for (const std::string& topic : watched_) {
      if (const auto row = saved_pick(*facts.saved, topic)) pick_ = row;
    }
  }
  for (const std::string_view topic : kStates) {
    if (!watching(topic)) continue;
    if (topic == kWhereKey && facts.ai == nullptr) continue;  // the cards it shows: none before EldenNet knows it
    Topic& t = topics_[std::string(topic)];
    if (!t.fresh && t.rev != 0 && now_ms - t.last_ms < interval_of(topic)) continue;
    std::string text = text_of(body(topic, facts));
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
  // The Characters pages' topics (characters.hpp): the lists and each family member watched, on change. A kind whose
  // row is gone has no body and is not published (absence is silent). On Named NPCs a tab is there while its body holds
  // something (GraceUI's D432), so a member with nothing in it is said to have nothing: its tab goes at once, not after
  // a wait for a body that never comes; and what was said of how somebody is on a journey is taken back, since the row
  // stays when another save is loaded and GraceUI's server holds a topic's newest body (SP5). It tells nothing: a
  // person not met, a journey that is not there and a name nobody has are answered alike.
  for (const std::string& topic : watched_) {
    if (!Characters::owns_topic(topic) && !types_owns_topic(topic)) continue;
    json b = body(topic, facts);
    const bool named = Characters::owns_topic(topic) && facts.characters != nullptr;
    if (b.empty() && !named && topic != kNamedList && topic != kTypesList) continue;
    Topic& t = topics_[topic];
    std::string text = text_of(b);
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
  // The memory pages' topics (memory.hpp): each watched, on change, at most every 500 ms (Nearby's twice a second); a
  // family member with no body is not published (absence is silent). A watched transcript the facts lack is asked for.
  memory_.want(watched_, facts.memory);
  for (const std::string& topic : watched_) {
    if (!MemoryPages::owns(topic)) continue;
    if (const auto it = topics_.find(topic);  // the rate first: the journey graph's body is large to build
        it != topics_.end() && !it->second.fresh && it->second.rev != 0 && now_ms - it->second.last_ms < 500) {
      continue;
    }
    json b = body(topic, facts);
    // GraceUI's server holds a topic's newest body, so once published, a topic is emptied, not left: a conversation or
    // a journal that was forgotten (MEM §9.5), a record the Encyclopedia's switch holds back, and what was another
    // save's.
    const auto sent = topics_.find(topic);
    const bool emptied = sent != topics_.end() && sent->second.rev != 0;
    if (b.empty() && !emptied) continue;
    Topic& t = topics_[topic];
    std::string text = text_of(b);
    if (!t.fresh && text == t.last) continue;
    t.fresh = false;
    t.last = std::move(text);
    t.last_ms = now_ms;
    ++t.rev;
    frames.push_back(state_head(topic) +
                     std::to_string(t.rev) + R"(,"body":)" + t.last + "}");
  }
  collect_devkit_maps(facts, frames);
  collect_samples(facts, now_ms, frames);
  collect_docs(facts, now_ms, frames);
  collect_workshop(facts, now_ms, frames);
  collect_payloads(facts, now_ms, frames);
  if (watching("logs") && !rows_.empty()) {
    Topic& t = topics_["logs"];
    const bool due = t.fresh || now_ms - t.last_ms >= interval_of("logs");
    if (due && rows_.back().seq > logs_sent_) {
      // From the oldest held for a new watcher, else from the first row not sent; batches of at most 100 rows.
      std::size_t at = 0;
      while (at < rows_.size() && rows_[at].seq <= logs_sent_) ++at;
      const std::uint64_t expected = logs_sent_ + 1;
      bool first = true;
      while (at < rows_.size()) {
        json rows = json::array();
        const std::uint64_t from = rows_[at].seq;
        for (std::size_t n = 0; n < 100 && at < rows_.size(); ++n, ++at) {
          rows.push_back(log_row(rows_[at]));
        }
        const std::uint64_t dropped = first && from > expected ? from - expected : 0;
        first = false;
        frames.push_back(text_of(json{{"v", 1}, {"t", "rows"}, {"space", kSpaceId}, {"topic", "logs"},
                                      {"from_seq", from}, {"rows", std::move(rows)}, {"dropped", dropped}}));
        logs_sent_ = rows_[at - 1].seq;
      }
      t.fresh = false;
      t.last_ms = now_ms;
    }
  }
}

}  // namespace en::overlay
