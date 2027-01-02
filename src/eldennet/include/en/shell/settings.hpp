#pragma once
// The settings EldenNet's first in-game build reads (ARCH §11.5, as far as v0.1 goes): settings.toml in
// %APPDATA%\EldenNet\config, read once on T1 in the Settings state (ARCH §3.2). Strict: a key no schema defines, a value
// of the wrong type or out of its range refuses the whole file, and the defaults are used, with the problems for the log
// (never a value of the file). `features` and `range` (ARCH §11.5's keys and bounds, en-core's behaviour.hpp) are read since the
// first conversation's polish and handed to the core (WHY§476), and since v0.4 `pacing`, `reactions`, `autonomy`,
// `pools`, `knowledge`, `memory`, `safety` and `allow."<kind|type|slot>"` too, each within the core's bounds; the tables ARCH
// §11.5 defines for later increments (ui, budget, hotkeys, augur) are accepted as tables and not read yet. Two tables
// are this build's own: `gal` (the copy primitive, S0-D) and, in a probe build only (EN_PROBE), `probe` (the read-only
// round and S0-D's fault injection).
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/proto/snapshot.hpp"
#include "en/shell/logline.hpp"

namespace en::shell {

enum class CopyMode : std::uint8_t { Seh, Rpm };
// Which round a probe build runs. None: the normal start, with the probe's fault injection if asked. Read (Lodestar's
// step L5; proposal 0005 §6.2): the read-only round, which names the managers by their instances, tries the reader on
// them and calls nothing. (R1, the round with one call into the game, was retired 2026-11-22, O106: its word and its
// keys are refused like any unknown one.)
enum class ProbeRound : std::uint8_t { None, Read };
// Where the probe's internal errors come up: a part of the core (en-core's Part, in its order), or the core whole.
enum class ProbeThrow : std::uint8_t { None, Conversation, Remarks, Memories, Lines, Core };

[[nodiscard]] const char* to_string(LogLevel l) noexcept;
[[nodiscard]] const char* to_string(CopyMode c) noexcept;
[[nodiscard]] const char* to_string(ProbeRound r) noexcept;

struct ProbeSettings {
  ProbeRound round = ProbeRound::None;
  std::uint32_t settle_s = 10;  // the read-only round: after the window, before its first reading
  // S0-D's fault injection (part 4's probe option): every `fault_every`-th read of `fault_group`, from
  // `fault_after_s` seconds after the first world snapshot. 0: off.
  proto::Group fault_group = proto::Group::Camera;
  std::uint32_t fault_every = 0;
  std::uint32_t fault_after_s = 2;
  // A reader that stops, for the gate and the pages: from `quiet_from_s` seconds after the first world snapshot, no
  // snapshot is built for `quiet_s` seconds. 0: off.
  std::uint32_t quiet_from_s = 0;
  std::uint32_t quiet_s = 0;
  // Internal errors, for what contains them (ARCH R8): `throw_times` of them in `throw_in`, a second apart, from
  // `throw_after_s` seconds after the first conversation opened.
  ProbeThrow throw_in = ProbeThrow::None;
  std::uint32_t throw_after_s = 0;
  std::uint32_t throw_times = 1;
};

// The chat box's settings (proposal 0012 §3.6; PAGES §4.5's chat.*), settings.toml's `[chat]`, as en-overlay's
// BoxStyle takes them; their bounds are BoxStyle's (the DLL checks that they agree).
struct ChatBoxSettings {
  std::uint32_t size = 100;    // chat.size: per cent, the whole box
  std::uint32_t width = 35;    // chat.width: per cent of the screen's width, at that size
  std::uint32_t rows = 6;      // chat.rows: the history's rows
  std::uint32_t text_size = 10;  // chat.text_size: the words'
  std::uint32_t opacity = 80;  // chat.opacity: per cent, the ground's
  bool times = true;           // chat.times: each line's time
  bool stay = false;           // chat.stay: open after a line is sent
  // Where the player left the box (proposal 0012 §3.9): its centre's fractions of the screen, used on a free axis, and
  // the edge or centre line it is attached to on each axis (kChatAttachX's and kChatAttachY's indices, BoxStyle's
  // AttachX and AttachY). Kept, not shown on the page; Reset place and size puts them back.
  float x = 0.5f;               // chat.x
  float y = 0.5f;               // chat.y
  std::uint8_t attach_x = 2;    // chat.attach_x: centre
  std::uint8_t attach_y = 2;    // chat.attach_y: bottom

  friend bool operator==(const ChatBoxSettings&, const ChatBoxSettings&) = default;
};
inline constexpr core::WholeBounds kChatSize{50, 200};
inline constexpr core::WholeBounds kChatWidth{20, 70};
inline constexpr core::WholeBounds kChatRows{2, 16};
inline constexpr core::WholeBounds kChatOpacity{60, 95};
inline constexpr core::WholeBounds kChatTextSize{5, 20};
// Its words in files of before the numbers (the owner, 2027-01-01), still read: each with its number.
inline constexpr std::array<std::string_view, 3> kChatTextWords = {"small", "medium", "large"};
inline constexpr std::array<std::uint32_t, 3> kChatTextOfWord = {9, 10, 12};
inline constexpr std::array<std::string_view, 4> kChatAttachX = {"free", "left", "centre", "right"};
inline constexpr std::array<std::string_view, 3> kChatAttachY = {"free", "top", "bottom"};
inline constexpr core::Bounds kChatFraction{0.0f, 1.0f};

// Floating Text's settings (O257; Settings › Interface), settings.toml's `[floating]`, as en-overlay's floating::Style
// takes them; whether it is on is `features.labels`, the core's (it tells the surfaces whose head a page is for). Their
// bounds are en-overlay's (the DLL checks that they agree).
struct FloatingSettings {
  std::uint32_t size = 100;  // floating.size: per cent
  float height = 0.0f;       // floating.height: metres above or below the usual place
  bool name = false;         // floating.name: the speaker's name over what they say
  bool bold = false;         // floating.bold: in bold

  friend bool operator==(const FloatingSettings&, const FloatingSettings&) = default;
};
inline constexpr core::WholeBounds kFloatingSize{75, 200};
inline constexpr core::Bounds kFloatingHeight{-1.0f, 2.0f};

// offers.screen's words: when the screen with what somebody can be asked stands beside them (proposal 0024 §4), in the
// order of en-overlay's beside::When (the DLL checks that they agree). "talk", a file's until 2027-01-02, is "key": the
// screen and the chat box open and close each by itself (the owner).
inline constexpr std::array<std::string_view, 3> kOffersScreen = {"near", "key", "never"};
inline constexpr std::string_view kOffersKey = "offers.screen";
inline constexpr std::string_view kOffersSizeKey = "offers.size";
inline constexpr core::WholeBounds kOffersSize{50, 200};
inline constexpr std::string_view kOffersFacesKey = "offers.faces_me";

// memory.search_model's words (O284).
inline constexpr std::array<std::string_view, 2> kSearchModels = {"small", "bigger"};

// The spoken voices (O260; Voice › Text-to-speech), settings.toml's `[voice]`: the player's own speech server. Its address
// is theirs, for no log. The address is what turns voices on: without one nothing is sent and nothing sounds, and whoever
// gives one wants to hear them (the owner's test of prealpha.11: address, recording and try right, the switch overlooked).
struct VoiceSettings {
  bool on = true;             // voice.on
  std::string server;         // voice.server: as typed; en-voice's check_server says whether it can be used
  std::uint32_t volume = 80;  // voice.volume: per cent
  std::string everyone;       // voice.everyone: the server's voice, by its name, for those without a recording
  std::string model;          // voice.model: the server's model, "" for the first it names
  bool own = true;            // voice.own: each character's from the player's own game (O270)

  friend bool operator==(const VoiceSettings&, const VoiceSettings&) = default;
};
inline constexpr core::WholeBounds kVoiceVolume{0, 100};
inline constexpr std::size_t kVoiceTextMax = 200;  // bytes, as a page's typed value

struct Settings {
  bool enabled = true;            // false: Off (T1 exits at once)
  bool record_sessions = false;   // debug.record_sessions: the recorder (ARCH §7.5)
  LogLevel log_level = LogLevel::Info;
  bool overlay_connect = true;    // overlay.connect: GraceUI's connect (part 12); false: headless, Connect skipped
  bool debug_panel = false;       // debug.panel: the F11 debug view (PAGES SP8: a developer view, off by default)
  CopyMode copy = CopyMode::Seh;  // gal.copy
  std::uint32_t journey_pictures = 300;  // journey.pictures: kept per journey (en-overlay's pictures.hpp, WHY§1129)
  bool bigger_search = false;     // memory.search_model: the bigger one is picked (search_model.hpp)
  ChatBoxSettings chat;           // chat.*: the chat box's width, rows, text size, ground and times
  FloatingSettings floating;      // floating.*: Floating Text's size, height and names
  std::uint8_t offers_screen = 1;   // offers.screen, by kOffersScreen's index: with its key alone
  std::uint32_t offers_size = 100;  // offers.size: per cent of the screen's own size in the world
  bool offers_faces_me = true;      // offers.faces_me: it turns to the Tarnished wherever they stand
  VoiceSettings voice;            // voice.*: the spoken voices' switch, server, volume and fallbacks
  bool book_whole = false;        // encyclopedia.whole: the whole book shows (encyclopedia.hpp), by its page's switch
  bool setup_done = false;        // setup.done: First light was finished (setup.hpp); a mark, on no page
  core::Behaviour behaviour;      // features, range, pacing, reactions, autonomy, pools and allow, for set_behaviour
  ProbeSettings probe;
};

// journey.pictures' bounds, en-overlay's Pictures::kMinLimit and kMaxLimit (the DLL checks that they agree).
inline constexpr core::WholeBounds kJourneyPictures{10, 2000};

struct SettingsProblem {
  std::string where;    // "debug.log_level"
  std::string problem;  // "must be one of error, warn, info, debug"
};

struct LoadedSettings {
  Settings settings;
  std::vector<SettingsProblem> problems;  // why the file was refused (the defaults are then used)
  std::vector<std::string> notes;         // what was accepted but not taken (none in this build)
  bool refused = false;
};

inline constexpr std::size_t kMaxSettingsBytes = 64u << 10;

// The file's text; `probe_build` says whether the `probe` table is allowed (EN_PROBE), and `game_talk` what stands for
// debug.game_talk where the file doesn't say, or is refused: a test build's own (EN_GAME_TALK), and Off in a release.
[[nodiscard]] LoadedSettings parse_settings(std::string_view text, bool probe_build,
                                            core::TakenWay game_talk = core::TakenWay::Off);
// EN_GAME_TALK's word; Off for any other.
[[nodiscard]] core::TakenWay game_talk_of(std::string_view word) noexcept;
[[nodiscard]] std::string_view word_of(core::TakenWay way) noexcept;

// One setting changed from EldenNet's pages (its space's one command path, en-overlay's space.hpp), to be written to
// settings.toml: a key of a table, `debug.log_level`, and its new value, a boolean, a word or a number.
struct SettingsEdit {
  std::string key;
  bool is_text = false;
  bool flag = false;
  std::string text;
  bool is_number = false;  // `number` is the value (range.talk_m)
  double number = 0;
  std::optional<core::AllowSet> allow = std::nullopt;  // `allow.<slot>`: its whole set, in place of the file's; empty: none

  friend bool operator==(const SettingsEdit&, const SettingsEdit&) = default;
};

// One of the voices' settings changed: `v` with it applied, or false for a key or a value outside its bounds.
[[nodiscard]] bool voice_edit(VoiceSettings& v, const SettingsEdit& e);

// The Combat lines card's setting (PAGES §4.5, §4.6.2): the bark pools' batches per session, a behaviour key.
inline constexpr std::string_view kPoolJobsKey = "pools.max_jobs_per_session";

// Whether `key` is one of the behaviour keys the core takes (ARCH §11.5's `features.*`, `range.*`, `pacing.*`,
// `autonomy.*` and `reactions.<id>.*`, `knowledge.lines`, `memory.lines`, `replies.words_max`, `safety.level` and
// kPoolJobsKey).
[[nodiscard]] bool is_behaviour_key(std::string_view key) noexcept;
// The behaviour as the pages show it: each of those keys with its value, as the change that gives it.
[[nodiscard]] std::vector<SettingsEdit> behaviour_values(const core::Behaviour& b);
// `b` with one behaviour key changed, or false (and `b` as it was) for a key that is none of them or a value of the
// wrong type: a switch takes a boolean, a range or a gap a number, a count a whole number. Bounds are the core's
// (core::check_behaviour), not checked here.
[[nodiscard]] bool edit_behaviour(core::Behaviour& b, const SettingsEdit& e);

// Every setting that can change while the game runs or waits for its next start, with its value, as the change that gives
// it: behaviour_values, enabled, debug.panel, debug.record_sessions, debug.log_level, journey.pictures, memory.search_model, the
// chat box's five and each `allow.<slot>` the file has.
[[nodiscard]] std::vector<SettingsEdit> page_values(const Settings& s);
// What the player changed in settings.toml by hand between two readings of it (ARCH §11.6): page_values' keys whose
// value differs, one no longer there with its default, and an `allow.<slot>` no longer there with an empty set.
[[nodiscard]] std::vector<SettingsEdit> changed_by_hand(const Settings& before, const Settings& now);

// settings.toml's text with `edits` made (D14: the pages' changes, written after 300 ms of quiet), or why not, worded
// without a value: an empty text makes a file of its own (`schema = 2` and the edits); a text the parse refuses is
// never written over (the player's file stays as they wrote it); every other key and table, the later increments'
// among them, is kept with its value, and the result must be one parse_settings accepts. The player's comments and the
// file's layout are kept too, but where a change has no place in it (en-proto's toml_keep.hpp).
struct EditedSettings {
  bool ok = false;
  std::string text;
  std::string why;  // when not ok: "refused", "not_a_table", "unknown_key", "result_refused"
};
[[nodiscard]] EditedSettings edit_settings(std::string_view text, const std::vector<SettingsEdit>& edits,
                                           bool probe_build);

}  // namespace en::shell
