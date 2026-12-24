// First light (setup.hpp). Every word is a draft for the owner's review.
#include "en/overlay/setup.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace en::overlay {
namespace {

using nlohmann::json;
using Test = SetupFacts::Test;

json row(std::string_view label, bool good, std::string detail) {
  json r{{"label", label}, {"state", good ? "pass" : "warn"}};
  if (!detail.empty()) r["detail"] = std::move(detail);
  return r;
}

// The steps the pages leave out with the game closed (off_game.toml's [leave] tabs).
bool passed_over(std::size_t at, const SetupFacts& f) noexcept {
  return f.closed && (kSetupSteps[at] == "status" || kSetupSteps[at] == "lines");
}

}  // namespace

bool Setup::judge(const SetupFacts& f) noexcept {
  if (judged_ || !f.known) return false;
  judged_ = true;
  start_ = !kept_ && !f.ready && !f.stopped && !f.unkept;
  return start_;
}

std::string_view setup_blocked(std::string_view step, const SetupFacts& f) noexcept {
  if (step == "provider" && !f.ready && !f.unplaced) {
    return f.cloud && f.own ? "Paste a key, or add a server that answers, first; or skip this step."
           : f.own          ? "Add a server that answers first, or skip this step."
                            : "Paste your key first, or skip this step.";
  }
  if (step == "selftest") {
    if (f.unplaced) return "Choose Conversation's server and its model first, or skip this step.";
    switch (f.test) {
      case Test::None: return "Press Try every job first, or skip this step.";
      case Test::Running: return "The jobs are being tried: it takes about ten seconds.";
      case Test::Failed: return "Conversation got no answer: see its line, then try again or skip this step.";
      case Test::Passed: break;
    }
  }
  if (step == "lines" && !f.lines_asked) return "Press Prepare lines now first, or skip this step.";
  return {};
}

Setup::Answer Setup::press(std::string_view step, std::string_view go, const SetupFacts& f) noexcept {
  if (step != kSetupSteps[at_]) return {"conflict", {}, false};
  const bool last = at_ + 1 == kSetupSteps.size();
  const auto on = [&] {  // the first step and the last are never passed over
    do { ++at_; } while (passed_over(at_, f));
  };
  if (go == "back") {
    if (at_ == 0) return {"invalid_value", {}, false};
    do { --at_; } while (passed_over(at_, f));
    return {};
  }
  if (go == "skip") {
    if (last || (step != "provider" && step != "selftest" && step != "lines")) return {"invalid_value", {}, false};
    done_[at_] = false;
    on();
    return {};
  }
  if (go == "next" && !last) {
    if (const std::string_view waits = setup_blocked(step, f); !waits.empty()) return {"not_now", waits, false};
    done_[at_] = true;
    on();
    return {};
  }
  if (go == "done" && last) {
    done_[at_] = true;
    start_ = false;
    kept_ = true;
    return {{}, {}, true};
  }
  return {"invalid_value", {}, false};
}

void Setup::again() noexcept {
  at_ = 0;
  done_.fill(false);
}

json Setup::body(const SetupFacts& f) const {
  json done = json::array();
  for (std::size_t i = 0; i < kSetupSteps.size(); ++i) {
    if (done_[i]) done.push_back(kSetupSteps[i]);
  }
  json b{{"step", kSetupSteps[at_]}, {"done", std::move(done)}, {"start", start_}};
  if (const std::string_view waits = setup_blocked(kSetupSteps[at_], f); !waits.empty()) b["blocked"] = waits;

  // The last step's check list: what is ready, and where each of the rest is done.
  json checks = json::array();
  if (!f.closed) checks.push_back(row("EldenNet on this game", f.runs && !f.stopped, f.stands));
  checks.push_back(f.ready ? row("Where models run", true, f.provider)
                           : row("Where models run", false,
                                 f.unplaced ? "Conversation has no model yet: AI › Models and servers."
                                 : !f.cloud ? "No server answers yet: AI › Models and servers."
                                            : "No service has its key yet: AI › Models and servers."));
  const std::string count = std::to_string(f.passed) + " of " + std::to_string(f.of) + " jobs have a model that answers.";
  switch (f.test) {
    case Test::Passed:
      checks.push_back(f.passed == f.of ? row("Who does what", true, "Every job has a model that answers.")
                                        : row("Who does what", false, count));
      break;
    case Test::Running: checks.push_back(row("Who does what", false, "The jobs are being tried.")); break;
    case Test::Failed: checks.push_back(row("Who does what", false, count)); break;
    case Test::None:
      checks.push_back(row("Who does what", false, "Not tried this session: AI › Models and servers, Try every job."));
      break;
  }
  checks.push_back(row("Prepared lines", true,
                       f.lines_asked ? "Being prepared: AI › Models and servers counts them." : "They are prepared as you play."));
  b["checks"] = std::move(checks);
  if (!f.ready) {
    b["sentence"] = "Without a model that answers, nobody can hold a conversation yet. Soldiers and passers-by still say the short "
                    "lines EldenNet ships with.";
  } else if (f.closed) {  // the talk key is GraceUI's to name, in the game
    b["sentence"] = "Start the game and walk up to somebody listed on Characters › Named NPCs. When the hint names them, "
                    "press the key it shows, type a line and press Enter.";
  } else if (f.talk_key.empty()) {
    b["sentence"] = "The talk key has no key yet: give it one on GraceUI's Hotkeys page. Then walk up to somebody listed "
                    "on Characters › Named NPCs, press it, type a line and press Enter.";
  } else {
    // Where only the pad has a way to it, the key's words are already the pad's.
    const std::string pad = f.talk_pad.empty() || f.talk_pad == f.talk_key ? "" : " (on a pad: " + f.talk_pad + ")";
    b["sentence"] = "Walk up to somebody listed on Characters › Named NPCs. When the hint names them, press " +
                    f.talk_key + pad + ", type a line and press Enter.";
  }
  return b;
}

}  // namespace en::overlay
