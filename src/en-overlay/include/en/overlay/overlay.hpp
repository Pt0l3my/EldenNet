#pragma once
// en-overlay's connection to GraceUI (part 12; ARCH §1.4, §2.2, §3.2's Connect and ConnectB; GraceUI eldennet-changes
// §14 to §18, D131 to D156), in the Windows builds. Through graceui-sys alone: its look for GraceUI and
// GraceUI_RequestApi(1) (graceui_sys.h), ABI 1's calls behind `has_cap` and the table's size (graceui_sys.hpp), and its
// headless Dear ImGui helper for the F11 view (graceui_imgui.hpp). It links no hook library and no Dear ImGui backend,
// hooks nothing (R12; GraceUI's invariant 16), and nothing in it waits but `find`, on T1 (R6).
//
// The threads: T1 finds GraceUI and connects (`find`, `Overlay::connect`), before anything is submitted, so the view's
// atlas is registered in EldenNet's registration window, and registers EldenNet's space (its pages, space.hpp; D169);
// from then on one thread alone, EldenNet's core thread (T6), calls the rest: the banner and the pause badge as
// notices, the world-state claims, the Mark's hotkey, and `step`, which polls GraceUI's events (F11 and the Mark, and
// the space's: a topic watched or no longer, a view's command), answers each command at once through the space's one
// command path, publishes what the space has for its watched topics, opens and closes the view and, while it is open,
// builds a frame on Dear ImGui's core and submits it. The F11 view takes no input (D142): it shows, and F11 hides it.
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/chat.hpp"
#include "en/overlay/pictures.hpp"
#include "en/overlay/space.hpp"
#include "en/overlay/view.hpp"
#include "en/proto/ui.hpp"
#include "graceui_imgui.hpp"
#include "graceui_sys.hpp"

struct ImGuiContext;

namespace en::overlay {

inline constexpr std::string_view kId = "eldennet";  // EldenNet's id with GraceUI, and its space's (D136)
inline constexpr std::string_view kName = "EldenNet";
inline constexpr std::uint32_t kBannerKey = 1;    // the banner's notice (D134)
inline constexpr std::uint32_t kBadgeKey = 2;     // the pause badge's
inline constexpr std::uint32_t kContentKey = 5;   // the content's problems (3 and 4 are the toasts', surfaces.hpp)
inline constexpr std::uint32_t kSetupKey = 6;     // First light's invitation, once on a first run (setup.hpp)
inline constexpr std::uint32_t kKeyF11 = 0x7A;    // VK_F11: the debug view's default (D155)
inline constexpr std::uint32_t kKeyPause = 0x13;  // VK_PAUSE: the Mark's, the launcher's own key (O90)
inline constexpr std::string_view kActionView = "debug-view";
inline constexpr std::string_view kActionMark = "mark";
inline constexpr std::uint32_t kFindTimeoutMs = 30000;  // graceui-sys's bound on the look (EST)

// How the look for GraceUI went, for the log.
struct Found {
  graceui::Api api;            // null: no GraceUI that serves ABI 1
  std::uint32_t how = 0;       // GRACEUI_SYS_BY_NAME, _BY_SCAN or _BY_PATH; 0 for none
  std::uint32_t attempts = 0;  // looks made
  std::uint32_t version = 0;   // the GraceUI found: GraceUI_Version(), or 0
  bool installed = false;      // at the last look, a module named graceui.dll was loaded or GraceUI\graceui.dll lay
                               // in the game's folder (graceui-sys's own word, GraceUI D51, D164, D170)
  std::uint64_t ms = 0;        // how long the look took
};

// On T1, never in DllMain: graceui-sys's look (`graceui_sys_find`: by module name, an export scan, then
// GraceUI\graceui.dll in the game's folder, which it loads), again every 250 ms for at most `timeout_ms`, with
// GRACEUI_SYS_STOP_IF_ABSENT (GraceUI D164): when nothing answers, no copy is installed in the game's folder and no
// module is named graceui.dll, nothing can answer later, and the look ends at once, so a start without GraceUI is not
// held up 30 s (GraceUI comes only from that folder, D51, D83; a copy loaded later from elsewhere under another name is
// not waited for).
[[nodiscard]] Found find(std::uint32_t timeout_ms = kFindTimeoutMs) noexcept;

// What `connect` came to (GraceUI eldennet-changes §14 item 1).
enum class Outcome : std::uint8_t {
  Connected,    // ok: everything EldenNet asked for that has_cap names
  NoticesOnly,  // inactive (anti-cheat), with a handle: notices alone (D88)
  Absent,       // no GraceUI found
  TooOld,       // GraceUI is older than EldenNet's floor (GraceUI has shown its own notice)
  DuplicateId,  // another mod took the id "eldennet"
  Inactive,     // inactive for another reason: the overlay could not start, or turned itself off
  Refused,      // an argument failed its check (a defect of ours)
  NotYet,       // the table has no connect slot
};
[[nodiscard]] const char* to_string(Outcome o) noexcept;  // "connected", "notices_only", "absent", ...
[[nodiscard]] constexpr bool usable(Outcome o) noexcept {
  return o == Outcome::Connected || o == Outcome::NoticesOnly;
}

struct Options {
  std::array<std::uint16_t, 3> version{};  // EldenNet's own
  std::string_view label;                  // the same in full, a test build's number with it, for GraceUI's log (O263)
  bool view = false;                       // debug.panel: the F11 view, its panel, atlas and hotkey (PAGES SP8)
  bool mark = false;                       // the Mark's hotkey at once (else `register_mark` later)
  // EldenNet's space (D169): the views to register it for (GRACEUI_VIEW_GAME, GRACEUI_VIEW_BROWSER), or 0 for none. The
  // banner path registers it for the game's view alone: the browser never gets it when the gate or the safety step
  // fails (PAGES §4.4, GraceUI §7.2 item 1).
  std::uint32_t space_views = 0;
  bool closed = false;  // the game is closed (O76): the space's pages are off_game_pages()
  Does does;  // what of the parts that not every build has this one does (space.hpp's described())
  // The conversation's surfaces (chat.hpp; WHY§364, part C): the talk and skip hotkeys, the lower third, the chat box,
  // the hint and the toasts. `fonts` reads GraceUI's own font files from GraceUI's folder, those of the type connect
  // chooses (chat.hpp); empty, the surfaces draw GraceUI's notices' face.
  bool surfaces = false;
  Surfaces::Fonts fonts;
  // A read round's connection (the owner's wish of 2026-12-27): a package's list of steps in the game's picture, with
  // `fonts`, and nothing beside it. No hotkey, no chord, no page, no view, no Mark, no notice and no claim, whatever the
  // other options ask for: EldenNet sleeps in a read round, and a key of its own would open a box that nobody answers.
  bool steps_only = false;
};

struct Report {
  Outcome outcome = Outcome::Absent;
  GraceUiStatus status = GRACEUI_NOT_YET;  // what connect answered
  std::uint32_t reason = 0;                // with inactive or refused: GRACEUI_INACTIVE_* or GRACEUI_REFUSED_*
  std::uint32_t graceui_version = 0;
  std::uint32_t floor = 0;                 // with too_old: the version EldenNet needs
  bool world = false;                      // has_cap names world-state
  bool hotkeys = false;                    // has_cap names hotkeys
  const char* view = "off";                // the F11 view: "off", "ready", "unbound" (made, its hotkey registered but
                                           // unbound: F11 was taken first, D164), or why not: "no_caps", "atlas",
                                           // "panel", "hotkey"
  bool mark = false;                       // the Mark's hotkey is registered, bound or not
  bool mark_bound = false;                 // and bound: only then does EldenNet ask the launcher for Pause
  GraceUiStatus pages = GRACEUI_NOT_YET;   // register_pages's answer; not_yet when not asked, or without the cap
  SurfacesReport surfaces;                 // the conversation's surfaces, when asked for
};

class Overlay {
 public:
  // On T1: connects through `api` as "eldennet", with EldenNet's floor and the caps it uses, and, connected, makes the
  // view if asked for (its own Dear ImGui context, its atlas registered as a texture before any submit, a hidden panel,
  // F11) and the Mark's hotkey if asked for. Null when nothing can be shown (`report` says why); the DLL keeps what it
  // answers for the process.
  [[nodiscard]] static Overlay* connect(const graceui::Api& api, const Options& options, Report& report);
  ~Overlay();  // the tests' own: the DLL never destroys it (R14)
  Overlay(const Overlay&) = delete;
  Overlay& operator=(const Overlay&) = delete;

  // ---- On T6 from here on.
  [[nodiscard]] bool notices_only() const noexcept { return notices_only_; }
  [[nodiscard]] bool view_ready() const noexcept { return panel_ != 0 && view_hotkey_ != 0; }  // bound or not
  [[nodiscard]] bool view_bound() const noexcept { return view_ready() && view_bound_; }
  [[nodiscard]] bool view_open() const noexcept { return open_; }
  [[nodiscard]] bool mark_registered() const noexcept { return mark_hotkey_ != 0; }  // bound or not
  [[nodiscard]] bool mark_bound() const noexcept { return mark_hotkey_ != 0 && mark_bound_; }
  [[nodiscard]] bool pages() const noexcept { return pages_; }  // EldenNet's space is registered
  [[nodiscard]] std::uint32_t graceui_version() const noexcept { return graceui_version_; }
  // The conversation's surfaces, or null (not asked for, or a cap missing).
  [[nodiscard]] Surfaces* surfaces() noexcept { return surfaces_.get(); }
  // GraceUI's wait handle for EldenNet's events (a Win32 HANDLE, ABI 1.5's wake_event, D212), or null: T6 waits on it.
  // The surfaces', and with the game closed, where there are none, the connection's own.
  [[nodiscard]] void* wake() const noexcept { return surfaces_ ? surfaces_->wake() : wake_; }
  // The browser view as GraceUI serves it (D408, ABI 1.22; cap "browser-view"): the port, 0 while it is not served, and
  // this PC's browser tabs on it, at most a second old. Zeros from a GraceUI without it, and once GraceUI has gone.
  struct Served {
    std::uint32_t port = 0;
    std::uint32_t tabs = 0;
  };
  [[nodiscard]] Served served() noexcept;
  // The end with the game closed (D408): GraceUI's settings written, its server closed and the port free as it answers
  // GRACEUI_OK; nothing of this connection works after it. In the game GraceUI refuses. T6 alone calls it.
  GraceUiStatus stop_serving() noexcept;

  // The banner: one notice under EldenNet's key, shown until replaced (duration 0); a new text replaces it in place and
  // an empty one withdraws it. The same text again calls nothing. Works in the notice-only mode too.
  GraceUiStatus banner(std::string_view text, std::uint32_t tone = GRACEUI_TONE_WARNING) noexcept;
  // The pause badge, likewise under its own key.
  GraceUiStatus badge(std::string_view text) noexcept;
  // EldenNet's claims as a world-state provider (world.hpp), sent when they change.
  GraceUiStatus world(std::uint32_t flags) noexcept;
  // One line of EldenNet's in GraceUI's log, beside GraceUI's own (D323; ABI 1.14, cap "log"): GraceUI writes it as
  // `eldennet <level>: <text>`, cut to one 160-byte line, scrubbed as its own lines are, on its Log page (D328). Fixed
  // words and numbers only: never a path, a name, a key or model text (PV3). GRACEUI_NOT_YET from a GraceUI without
  // the cap, and in the notice-only mode, where GraceUI answers inactive (D88); GRACEUI_FULL past GraceUI's budget, 32
  // lines at once and 8 a second, the line dropped. On T1 or T6, never from a present callback.
  GraceUiStatus grace_log(std::uint32_t level, std::string_view text) noexcept;
  [[nodiscard]] bool grace_logs() const noexcept { return caps_log_; }
  // A notice of its own under `key` (not the banner's, the badge's or the toasts'), shown for `duration_ms`: the
  // content's problems (NPC §4.7). Works in the notice-only mode too.
  GraceUiStatus note(std::uint32_t key, std::string_view text, std::uint32_t duration_ms) noexcept;
  // GraceUI writes the menu's own key for {menu_key} in a notice (D393; ABI 1.21, cap "notice-keys").
  [[nodiscard]] bool names_menu_key() const noexcept { return caps_menu_key_; }
  // The Mark's hotkey, Pause, registered now (connected, with the hotkeys cap): GRACEUI_OK once registered and bound;
  // GRACEUI_UNBOUND once registered but unbound (D164: another mod's hotkey took Pause first), a success that carries
  // its id: the launcher's Pause then stays the Mark, and only a bound Mark asks for it. Asked again, it answers the
  // same without calling GraceUI.
  GraceUiStatus register_mark() noexcept;

  struct Step {
    std::uint32_t marks = 0;          // Mark presses taken from poll
    std::uint32_t view_presses = 0;   // F11 presses taken
    bool lost = false;                // GraceUI answered not connected or inactive: nothing more is shown (a box or
                                      // choice that held input closed in `ui`, with InputLost)
    GraceUiStatus refused = GRACEUI_OK;  // a submit's or a panel call's answer other than ok, if any
    // The space's (D169).
    std::uint32_t commands = 0;              // taken, each answered once: at once, or later (answer_later)
    std::uint32_t published = 0;             // frames GraceUI took
    GraceUiStatus page_refused = GRACEUI_OK;  // a publish's or an answer's answer other than ok, if any
    std::string refused_topic;                // of a publish refused: the topic, a family's without its member
    std::size_t refused_bytes = 0;            // and the frame's length, since a view takes 256 KB and no more
    // The surfaces': what the player did (the talk key, Tab, the box's events), for the core, in order.
    std::vector<proto::UiEvent> ui;
    // The journey's pictures (S14.3.e; GraceUI D369): the captures that ended (GRACEUI_EVENT_CAPTURED), in order.
    struct Captured {
      std::uint64_t ticket = 0;
      std::uint32_t status = 0;  // GRACEUI_CAPTURE_*
      std::uint32_t width = 0;   // with GRACEUI_CAPTURE_OK
      std::uint32_t height = 0;
    };
    std::vector<Captured> captured;
    // The taps in the game's own list that are over (O286; GRACEUI_EVENT_TAP), in order.
    struct Tapped {
      std::uint64_t ticket = 0;
      std::uint32_t end = 0;  // GRACEUI_TAP_END_*
    };
    std::vector<Tapped> tapped;
    // How the portrait asked for beside the box went (GRACEUI_PICTURE_*, D434), the newest, where one was told.
    std::optional<std::uint32_t> portrait;
  };
  // Polls every event waiting, passing over any kind it does not use: hotkeys (an odd count of F11 presses toggles the
  // view; the Mark's are counted; a change of either on GraceUI's Hotkeys page, D210, read again, bound or not) and,
  // with the space registered, its events, each handed to `space` (a command is
  // answered at once with what the space's one command path answers, given `facts`); then publishes the frames the
  // space has for its watched topics at `now_ms`, and, while the view is open, builds a frame of `status` and submits
  // it. A frame past ABI 1's bounds is not submitted: the view keeps its last list.
  Step step(const ViewStatus& status, Space* space = nullptr, const SpaceFacts* facts = nullptr,
            std::uint64_t now_ms = 0);
  // After the core took the step's events: the newest model drawn by the surfaces (chat.hpp), with the newest render
  // feed for the labels, and the events that raised (PageShown, Close, BarkShown, BarkDropped). Nothing without the
  // surfaces, or once GraceUI has gone.
  [[nodiscard]] std::vector<proto::UiEvent> show(const proto::UiModel& model, std::uint64_t now_ms,
                                                 const barks::Camera& camera = {});
  // The answers the space has for commands it answers later (the profile editor's, characters.hpp), each handed to
  // GraceUI with its reply handle, once: step does it every wake, and the DLL once it has made a request, so that an
  // answer is not held until the next wake. Its count; nothing once GraceUI has gone.
  std::uint32_t answer_later(Space& space);
  // The answer to a map's tile the space put off (Space::tile), once: its pixels as GraceUI takes them (D297, an image
  // tile's), or none. Whether GraceUI took it: past its ten seconds it does not, and the view asks again.
  bool answer_tile(std::uint64_t reply, std::span<const std::uint8_t> pixels) noexcept;
  // The overlay's own code faulted (ffi_guard tripped): the box's input given back at once.
  void fault() noexcept;
  // The journey's pictures (S14.3.e; WHY§1129; GraceUI D369, ABI 1.17): whether GraceUI offers them (its "pictures"
  // cap and the table's two slots), while it is here.
  [[nodiscard]] bool pictures() const noexcept;
  // A capture of the game's frame under `key` (pictures.hpp's), the whole frame or `crop` of it (pictures.hpp's
  // crop_of), taken at a later frame: GRACEUI_OK with `ticket`, whose end a later step gives in Step::captured;
  // GRACEUI_BUSY (three wait: this moment's picture is dropped, never asked again, GR31a), _REFUSED, _INACTIVE;
  // GRACEUI_NOT_YET where GraceUI offers no pictures. Never from a present callback (T6 alone calls it).
  // With `panel` (where portraits()), it is kept so that it can be drawn beside the box too (GRACEUI_CAPTURE_PANEL).
  GraceUiStatus capture(std::string_view key, const std::optional<Crop>& crop, std::uint64_t& ticket,
                        bool panel = false) noexcept;
  // Whether GraceUI hands a page in the browser a file with a command's answer (D464, ABI 1.24, its cap "files").
  [[nodiscard]] bool files() const noexcept { return caps_files_; }
  // Whether GraceUI can draw a kept picture in EldenNet's own panels (D434, ABI 1.23, its cap "panel-picture"): the
  // portrait beside the box (O243). `show` asks for the one the model names, at the size the box gives it, once each
  // time either changes, and lets it go with the box; a step takes how it went.
  [[nodiscard]] bool portraits() const noexcept { return caps_portraits_ && pictures(); }
  // One tap of one key for the game's own list or question (O286; D530, ABI 1.29, its cap "list-taps", which EldenNet
  // names only where Options::does has `answers`): `action` is GRACEUI_TAP_UP, _DOWN or _CHOOSE, or the one that opens
  // the game's own talk (its cap "tap-talk", named likewise; a GraceUI that has none refuses it), `key` the Windows
  // virtual key that the game has for it. GRACEUI_OK with GraceUI's `answer`, its tap's end in a later Step::tapped;
  // GRACEUI_NOT_YET where GraceUI takes none. T6 alone calls it. Which line is lit, and in what, is the caller's to know.
  // `on_goods`: on the game's page of goods, a shop's or the player's own (D556, ABI 1.33, its cap "tap-goods", named
  // where Options::does has `buys`): by the player's own press of our list's button alone, as GraceUI saw it.
  GraceUiStatus tap_list(std::uint32_t action, std::uint32_t key, GraceUiTapAnswer& answer,
                         bool on_goods = false) noexcept;
  // The player's keyboard, mouse and pad held back from the game for 150 ms, and to the end of the key asked for within
  // them: for a choice or the talk key while our own holder leaves the mouse to the game.
  GraceUiStatus hold_back_player(GraceUiTapAnswer& answer) noexcept;
  // The mod's pictures whose keys start with `prefix` (a journey's, `j<journey>.`) deleted at once, its captures
  // waiting under it ended `failed`; GRACEUI_NOT_YET where GraceUI offers no pictures.
  GraceUiStatus forget_pictures(std::string_view prefix) noexcept;

 private:
  Overlay(const graceui::Api& api, GraceUiConsumer me, bool notices_only, std::uint32_t version);
  bool make_view(const char*& why);
  void rebound(std::uint32_t hotkey) noexcept;  // the view's or the Mark's hotkey changed: bound or not, as GraceUI says
  bool build(const ViewStatus& status);
  GraceUiStatus notice(std::uint32_t key, std::string_view text, std::uint32_t tone,
                       std::array<char, GRACEUI_NOTICE_TEXT_MAX>& shown, std::uint32_t& shown_length) noexcept;
  // GraceUI's log at connect: the outcome, a hotkey left unbound, the faces' state (S13.2.l).
  void log_connect(const Options& options, const Report& report);
  // On T6, at the start of each step: GraceUI's refusals of the view's and the surfaces' submits and panel calls since
  // the last line, one line at the first and at most one a minute after it.
  void log_refused(std::uint64_t now_ms);
  void refused(Step& out, GraceUiStatus status) noexcept {
    out.refused = status;
    ++view_refused_;
  }

  graceui::Api api_;
  GraceUiConsumer me_ = 0;
  bool notices_only_ = false;
  bool steps_only_ = false;  // a read round's connection: the list of steps, and nothing beside it
  std::uint32_t graceui_version_ = 0;
  bool caps_world_ = false;
  bool caps_hotkeys_ = false;
  GraceUiStatus answer_file(const FileAnswer& a) noexcept;
  bool taps_ = false;        // named the cap "list-taps", so the player finds the mod on the page that allows it
  bool caps_files_ = false;  // has_cap("files") and the table covers answer_file (D464)
  bool caps_log_ = false;  // has_cap("log") and the table covers it (D323)
  bool caps_menu_key_ = false;  // has_cap("notice-keys") (D393)
  bool caps_served_ = false;  // has_cap("browser-view") and the table covers browser_view and stop_serving (D408)
  void* wake_ = nullptr;      // GraceUI's wait handle without the surfaces (the game closed)
  void follow_portrait(const proto::ChatBox& box);
  std::string portrait_key_;         // the portrait asked for, none when empty, at this side in pixels
  std::uint32_t portrait_side_ = 0;
  std::uint64_t portrait_id_ = 0;    // GraceUI's texture for it, the same at every ask
  bool caps_portraits_ = false;      // has_cap("panel-picture") and the table covers show_picture (D434)
  bool caps_pictures_ = false;  // has_cap("pictures") and the table covers capture and forget_pictures (D369)
  bool lost_ = false;
  // GraceUI's refusals, as last written to its log.
  std::uint64_t view_refused_ = 0;
  std::uint64_t refused_logged_ = 0;
  std::uint64_t refused_logged_at_ = 0;
  bool refused_logged_once_ = false;
  // The notices as shown (key 1 the banner, key 2 the badge), to call nothing when the text is the same.
  std::array<char, GRACEUI_NOTICE_TEXT_MAX> banner_{};
  std::uint32_t banner_length_ = 0;
  std::array<char, GRACEUI_NOTICE_TEXT_MAX> badge_{};
  std::uint32_t badge_length_ = 0;
  std::uint32_t world_ = 0;
  bool world_sent_ = false;
  // The view.
  ImGuiContext* imgui_ = nullptr;
  std::uint64_t panel_ = 0;
  std::uint32_t view_hotkey_ = 0;
  bool view_bound_ = false;
  std::uint32_t mark_hotkey_ = 0;
  bool mark_bound_ = false;
  bool open_ = false;
  ViewLines lines_;
  graceui::imgui::DrawList list_;
  // The space.
  bool pages_ = false;
  std::array<char, GRACEUI_FRAME_FROM_PAGE_MAX> frame_{};  // poll writes a space's event's frame here
  // The next event with `file` for one that comes with a file (D228). Only a command that has one needs it: the first
  // poll says how large it is, and it is taken by the next at once.
  [[nodiscard]] GraceUiStatus poll_file(GraceUiEvent& event, std::vector<std::uint8_t>& file) noexcept;
  std::vector<std::string> frames_;                         // what the space has to publish, each step
  // The conversation's surfaces.
  std::unique_ptr<Surfaces> surfaces_;
};

}  // namespace en::overlay
