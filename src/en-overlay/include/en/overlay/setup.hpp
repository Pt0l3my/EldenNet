#pragma once
// First light, the first-run setup (PAGES §4.6.10; DESIGN §11.5; GraceUI D278's flow, protocol 1.23; S15.1.a): where
// the player is among its steps, in plain data and without the game. GraceUI draws the flow (the page `setup`, its tabs
// these steps) and sends each press as `wizard.step` {step, go}; the space answers it, and publishes `wizard`: {step,
// done, blocked, start} for the flow, and {sentence, checks} for its last step.
//
// - **It asks to be shown once**: on a first run (setup.done not in settings.toml, and no provider ready to answer),
//   judged once a session, when the providers' file has been read; never on the banner path, nor while settings.toml is
//   refused, since Done could not be kept. GraceUI lands the menu's next opening on it, once a session; a notice of
//   EldenNet's invites the player to open the menu (setup_invite), since GraceUI opens nothing by itself.
// - **A step that waits says for what** (`blocked`): Where models run for a service or a server that may answer, Who does
//   what for a try-out in which Conversation answered, Prepared lines for "Prepare lines now". Each may be skipped, and a
//   skipped step is not checked. The steps before and after them ask for nothing.
// - **It homes nothing**: each step shows what the pages show, by their own topics and commands, and the settings as
//   shortcuts; so nothing chosen here is anywhere but on its own page (GraceUI invariant 12).
// - **Done** is kept as `setup.done = true` in settings.toml, a mark and no setting. "Run setup again" (`wizard.restart`)
//   goes back to the first step and clears no choice.
#include <array>
#include <cstddef>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace en::overlay {

inline constexpr std::string_view kSetupTopic = "wizard";
inline constexpr std::string_view kSetupStep = "wizard.step";
inline constexpr std::string_view kSetupAgain = "wizard.restart";
inline constexpr std::string_view kSetupDone = "setup.done";  // the change for the DLL to keep: true
// The invitation, posted once by the DLL when the setup first asks to be shown (draft words, for the owner).
// GraceUI writes the menu's key for {menu_key}, whichever the player chose (D393); one that does not (Overlay's
// names_menu_key) would show the braces, so it is told the key's default in words.
inline constexpr std::string_view kSetupInvite =
    "EldenNet is ready to be set up. Press {menu_key}: it takes a few minutes.";
inline constexpr std::string_view kSetupInviteF5 =
    "EldenNet is ready to be set up. Press F5: it takes a few minutes.";
[[nodiscard]] constexpr std::string_view setup_invite(bool names_menu_key) noexcept {
  return names_menu_key ? kSetupInvite : kSetupInviteF5;
}

// The flow's steps, in order: the ids of the page's tabs (`provider` is Where models run, `selftest` Who does what).
inline constexpr std::array<std::string_view, 6> kSetupSteps = {"notices",  "status", "provider",
                                                                "selftest", "lines",  "ready"};

// What the steps look at, from the space's facts.
struct SetupFacts {
  enum class Test : std::uint8_t { None, Running, Passed, Failed };
  bool known = false;       // the providers' file was read, or found missing
  bool stopped = false;     // the banner is up: EldenNet does nothing this session
  bool runs = false;        // the start is done and nothing stopped it
  bool closed = false;      // the game is closed (O76): no step about this game, none for its lines (off_game.toml)
  bool unkept = false;      // settings.toml is refused: Done could not be written
  bool cloud = true;        // the player has services in the cloud run models, servers of their own, or both
  bool own = false;
  bool ready = false;       // Conversation's provider may answer: its key is kept, or it needs none
  bool paused = false;      // Pause AI
  std::string stands;       // how EldenNet stands and why, in the status card's words
  std::string provider;     // Conversation's provider, as the pages call it; empty: none
  bool unplaced = false;    // one answers, and Conversation has no model on it: the player's to choose, a step on
  Test test = Test::None;   // this session's newest try-out: Passed when Conversation answered
  int passed = 0;           // of its jobs, those a model answered
  int of = 0;
  bool lines_asked = false;  // "Prepare lines now" was pressed this session
  std::string talk_key;      // the talk key's words as GraceUI binds it; empty: it has none
  std::string talk_pad;      // the pad's way to talk, likewise
};

class Setup {
 public:
  // Whether settings.toml says that the setup was done, read at the start.
  void set_kept(bool done) noexcept { kept_ = done; }
  // Judges the first run, once, when the facts are first known; true the one time it asks to be shown (the invitation).
  bool judge(const SetupFacts& f) noexcept;
  [[nodiscard]] bool start() const noexcept { return start_; }

  struct Answer {
    std::string_view error;  // empty: ok; "conflict", "invalid_value", "not_now"
    std::string_view words;  // with "not_now": what Next waits for
    bool finished = false;   // Done was pressed: keep it
  };
  // A press in the flow: `step` is the step the view showed.
  Answer press(std::string_view step, std::string_view go, const SetupFacts& f) noexcept;
  // "Run setup again": the first step, nothing checked.
  void again() noexcept;

  [[nodiscard]] nlohmann::json body(const SetupFacts& f) const;

 private:
  std::size_t at_ = 0;
  std::array<bool, kSetupSteps.size()> done_{};
  bool kept_ = false;
  bool judged_ = false;
  bool start_ = false;
};

// What Next waits for on a step, or empty.
[[nodiscard]] std::string_view setup_blocked(std::string_view step, const SetupFacts& f) noexcept;

}  // namespace en::overlay
