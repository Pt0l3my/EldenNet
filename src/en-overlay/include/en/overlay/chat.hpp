#pragma once
// The conversation's surfaces through GraceUI (WHY§364, part C), in the Windows builds: the panels, the box's input
// and its own Dear ImGui, the talk and skip hotkeys, the toasts as notices, all on T6 (GraceUI's G15: T6 alone calls
// GraceUI). surfaces.hpp lays them out; this calls GraceUI. Overlay (overlay.hpp) owns one and hands it its events.
//
// - At connect, on T1 (EldenNet's registration window): a small white texture of its own, for the solid shapes; its
//   faces, GraceUI's own files from its folder as GRACEUI_FACE_SCALED faces, before warm-up (GraceUI
//   eldennet-changes §33, §69, §94): EB Garamond and Noto Sans, and EB Garamond Italic where GraceUI's folder has it
//   (0.2.36's D241), or, with GraceUI's Plain text on at connect (O134; ABI 1.9's plain_text, D268), Noto Sans
//   Regular and SemiBold (surfaces.hpp's faces_of); the hotkeys talk (B, O153, with the pad chord D-pad Up then View
//   behind has_cap("pad-chords"), §47) and skip (Tab), by their stable action ids and players' names (§48, §49).
// - On T6, each event poll gives it: the talk hotkey opens (OpenChat, by the key or the pad chord as GraceUI's
//   hotkey_by says, D243), Tab skips the page up; while the box holds input, GraceUI's holder events (D176): keys,
//   characters and the pad to the box's own Dear ImGui context, Enter sends, Esc and the pad's B close, the pointer's
//   clicks when the box took the mouse (proposal 0012 §3.7, §3.8; D374), and the holder's end closes with its reason;
//   the display's event (D180), whose Plain text is noted and changes no face until the next launch (D268); a hotkey
//   changed (D210), whose words the hint takes from describe_hotkey.
// - On T6, after the core's step (`show`): the newest model drawn, each panel submitted at most every 100 ms; the box's
//   input asked for when the model opens it (request_input with the holder's events, the box's own panel shown first),
//   refused and not now answered as Close; the box closed by the model answered as Close{Shut} with its draft; the
//   caret set for the IME while the box holds input; and PageShown on a Speech page's first submitted frame.
// - On T6, in the same show, the own-initiative lines (barks.hpp; v0.4): the feed and the labels on a panel of their
//   own (the whole display, the hud layer, made at the first line and again for a new display), laid out from the
//   model's barks and the newest render feed, submitted at most every 100 ms like the others; BarkShown on a line's
//   first submitted frame and BarkDropped for a line it never drew.
// - Panels: one set for the session where GraceUI moves a panel in place (has_cap("panel-bounds"), ABI 1.15, D350):
//   at each display or Menu size, each panel is given its new bounds with set_panel_bounds, keeping its id, its holder
//   and its last list, and drawn again at once. A GraceUI before 0.2.126 cannot move a panel: a new set is made for the
//   new display, while the mod's 16 panels last, the box's waiting until it gives input back (as before D350).
// - The holders, the box's and the choice's: GraceUI gives each granted holder's events and then its end, one holder
//   after another (holder mail, D176), so an event belongs to the oldest grant whose end has not come, whatever is
//   held now; one for a holder EldenNet has already let go is passed over. If GraceUI goes away or inactive while a
//   holder of EldenNet's holds, no end can be polled: `lost` tells the core that the box or the choice closed.
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/barks.hpp"
#include "en/overlay/beside.hpp"
#include "en/overlay/floating.hpp"
#include "en/overlay/steps.hpp"
#include "en/overlay/surfaces.hpp"
#include "en/proto/ui.hpp"
#include "graceui_sys.hpp"

struct ImGuiContext;

namespace en::overlay {

inline constexpr std::uint32_t kKeyTalk = 0x42;   // VK 'B': the talk key's default (O153, for O152's V; NPC §5.1)
inline constexpr std::uint32_t kKeySkip = 0x09;   // VK_TAB: the page's skip (NPC §8.6)
inline constexpr std::string_view kActionTalk = "talk";
inline constexpr std::string_view kActionSkip = "skip-page";
inline constexpr std::string_view kNameTalk = "Talk";
inline constexpr std::string_view kNameSkip = "Skip the page";
// Held, it shows what somebody near can be asked, on the screen beside them (beside.hpp).
inline constexpr std::uint32_t kKeyMenu = 0x4E;  // VK 'N', beside the talk key
inline constexpr std::string_view kActionMenu = "their-menu";
inline constexpr std::string_view kNameMenu = "Show or hide the menu beside them";
// The chat box's pad chord (NPC §5.6, O11; GraceUI D204): D-pad Up, the anchor, then View (XInput's BACK).
inline constexpr std::uint32_t kTalkChord = GRACEUI_PAD_CHORD(0x0001u, 0x0020u);

// The box's input line, on its own headless Dear ImGui context (GraceUI §31 item 3): fed one holder event at a time,
// each followed by a frame, so that every key and character is taken in order. Never drawn: the box draws the line from
// GraceUI's glyphs (surfaces.hpp); this keeps the text, the caret and the selection.
class Editor {
 public:
  Editor();
  ~Editor();
  Editor(const Editor&) = delete;
  Editor& operator=(const Editor&) = delete;

  // The box opens (or its conversation changes): the line holds `text`, the caret at its end, its limits NPC §8.5's.
  void set(std::string_view text, std::size_t max_chars, std::size_t max_bytes);
  void feed(const GraceUiEvent& e, std::uint64_t now);
  void clear() { set({}, max_chars_, max_bytes_); }
  // The caret at byte `at` (a character's start, past the end taken as the end), no selection: a click in the input
  // (proposal 0012 §3.8).
  void place(std::size_t at);
  [[nodiscard]] std::string text() const;
  [[nodiscard]] surfaces::EditView view() const noexcept;
  [[nodiscard]] std::uint32_t edits() const noexcept { return edits_; }  // rises with each change of text or caret

 private:
  void frame(std::uint64_t now);
  ImGuiContext* ctx_ = nullptr;
  std::array<char, proto::kLineMaxBytes + 1> buf_{};
  std::size_t max_chars_ = proto::kLineMaxChars;
  std::size_t max_bytes_ = proto::kLineMaxBytes;
  unsigned id_ = 0;
  bool focus_ = false;
  bool to_end_ = false;
  std::uint64_t last_ = 0;
  std::uint32_t edits_ = 0;
  int cursor_ = 0;
  int select_start_ = 0;
  int select_end_ = 0;
};

// What the surfaces registered at connect, for the log.
struct SurfacesReport {
  const char* state = "off";  // "ready", "no_caps", "texture", "hotkey"
  std::uint32_t faces = 0;    // EldenNet's faces registered (0 to 5)
  std::uint32_t edges = 0;    // those of them asked for with a soft edge (GraceUI 0.2.181 on)
  std::uint32_t sizes = 0;    // and in smaller sizes too (GraceUI 0.2.203 on)
  bool italic = false;        // the italic among them (GraceUI's folder has it from 0.2.36)
  GraceUiStatus face_status = GRACEUI_NOT_YET;  // the last register_face's answer (too_late after GraceUI's warm-up)
  std::uint32_t files = 0;    // font files read, of those the type names (one file serves two roles in Plain text)
  bool plain_cap = false;     // GraceUI says Plain text (has_cap("plain-text"), 0.2.61)
  surfaces::Type type = surfaces::Type::Serif;  // the faces' type for the session (O134)
  // The face each role draws with, by its file's name (surfaces.hpp's face_name), "graceui" for GraceUI's notices'
  // face where none of EldenNet's is registered; the name line and the Tarnished's lines fall back to the text's.
  std::string_view text = "graceui";
  std::string_view ui = "graceui";
  std::string_view name = "graceui";
  std::string_view tarnished = "graceui";
  const char* talk = "off";   // "bound", "unbound"
  const char* chord = "off";  // "asked" (with the key), "no_cap", "refused"
  bool wake = false;          // GraceUI's wait handle (ABI 1.5)
};

class Surfaces {
 public:
  // GraceUI's own font files, read by the DLL from GraceUI's folder: a file's bytes by its name there ("fonts\\..."),
  // empty where the folder has none. Asked only for the files of the type chosen at connect (faces_of).
  using Fonts = std::function<std::string(std::string_view file)>;
  // On T1 at connect, before any submit: null when the caps it needs are missing or a step fails (`report` says why).
  [[nodiscard]] static std::unique_ptr<Surfaces> make(const graceui::Api& api, GraceUiConsumer me, const Fonts& fonts,
                                                      const GraceUiConnectAnswer& answer, SurfacesReport& report);
  // The same for a read round's connection (Options::steps_only): what the list of steps is drawn with, and no hotkey,
  // no chord, no input and no panel but the list's own, which show_steps makes.
  [[nodiscard]] static std::unique_ptr<Surfaces> make_steps(const graceui::Api& api, GraceUiConsumer me,
                                                            const Fonts& fonts, const GraceUiConnectAnswer& answer,
                                                            SurfacesReport& report);
  ~Surfaces();
  Surfaces(const Surfaces&) = delete;
  Surfaces& operator=(const Surfaces&) = delete;

  // ---- T6 from here on.
  // One event of poll's: true when it is the surfaces' (their hotkeys, a holder's events, the display, a hotkey
  // changed), with what the player did appended to `out`.
  bool take(const GraceUiEvent& e, std::uint64_t now, std::vector<proto::UiEvent>& out);
  // The newest model drawn (above), with the newest render feed for the labels; answers the events it raised.
  [[nodiscard]] std::vector<proto::UiEvent> show(const proto::UiModel& model, std::uint64_t now,
                                                 const barks::Camera& camera = {});
  // A fault in the overlay's own code (ffi_guard tripped): input given back at once; the next show reports it.
  void fault() noexcept;
  // GraceUI went away or inactive (poll answered not connected or inactive): a box or choice holding input is closed
  // for the core with InputLost, its draft kept, since GraceUI's end can no longer be polled. Once; nothing after.
  void lost(std::vector<proto::UiEvent>& out);

  [[nodiscard]] void* wake() const noexcept { return wake_; }  // GraceUI's wait handle, or null
  // The faces' type chosen at connect, and GraceUI's Plain text as its display events have said it since, with how
  // many times it changed: a change is noted, and the faces stay as they are until the next launch (D268, O134).
  [[nodiscard]] surfaces::Type type() const noexcept { return type_; }
  [[nodiscard]] bool plain_text_now() const noexcept { return plain_now_; }
  [[nodiscard]] std::uint32_t plain_text_changes() const noexcept { return plain_changes_; }
  [[nodiscard]] bool holding() const noexcept { return holding_; }
  // The box is open and shown, and the game behind another window: input comes back with the game.
  [[nodiscard]] bool away() const noexcept { return away_; }
  // The display as GraceUI last gave it (the back buffer's size), for the pictures' crop; not known until it has.
  [[nodiscard]] const surfaces::Display& display() const noexcept { return display_; }
  // The rollback choice's panel (MEM §9.1, O144): whether it holds input now, and the focused answer.
  [[nodiscard]] bool choice_holding() const noexcept { return choice_holding_; }
  [[nodiscard]] std::size_t choice_focus() const noexcept { return choice_focus_; }
  [[nodiscard]] std::uint32_t talk_hotkey() const noexcept { return talk_; }
  [[nodiscard]] std::uint32_t skip_hotkey() const noexcept { return skip_; }
  // The talk and skip hotkeys paused (false) or live again (keys_live, world.hpp): paused, they neither fire nor keep
  // their keys or the chord from the game, and the player's bindings stay. Paused from `make` on. True when that changed.
  bool keys(bool live) noexcept;
  [[nodiscard]] const std::string& key_words() const noexcept { return key_words_; }
  [[nodiscard]] const std::string& pad_words() const noexcept { return pad_words_; }
  // The last open: when its talk key was polled, and when the box's first frame was submitted (T6's mono ms).
  struct Opened {
    std::uint64_t pressed = 0;
    std::uint64_t submitted = 0;
  };
  [[nodiscard]] std::optional<Opened> take_opened() noexcept;
  // Counters for the log and the tests.
  struct Counts {
    std::uint64_t submits = 0;
    std::uint64_t refused = 0;  // submits or panel calls GraceUI refused
    std::uint64_t shown = 0;    // PageShown raised
    std::uint64_t toasts = 0;   // notices posted
    std::uint64_t swallowed = 0;
    std::uint64_t looks = 0;  // times the player turned the camera while the box or the goods were open (D540)
  };
  [[nodiscard]] const Counts& counts() const noexcept { return counts_; }
  // The box's history as the player scrolled it (proposal 0012 §3.4), for the tests.
  [[nodiscard]] const surfaces::HistoryView& history() const noexcept { return history_; }
  // Proposal 0012 §3.5, for the tests: the `@` list as it would be drawn now (its names and the chosen one), and the
  // note in the hints row.
  [[nodiscard]] surfaces::Addressing addressing() const;
  // Proposal 0012 §3.7, §3.8, for the tests: whether the box's holder takes the mouse now (opened by the talk key,
  // with GraceUI's pointer; not while Ctrl is held), and what its pointer can click, as the box was last drawn.
  [[nodiscard]] bool mouse() const noexcept { return holding_ && mouse_; }
  // The box has the mouse and lent it to the game, for the camera (Ctrl, or the right button held): now, or for a while
  // that began and ended since the step before: the light of the game's list goes with the mouse (en/shell/line_taps.hpp).
  [[nodiscard]] bool turns() const noexcept { return holding_ && ((mouse_asked_ && !mouse_) || looking_ || turned_); }
  // Before a step's events are taken.
  void begin_events() noexcept { turned_ = false; }
  // The screen of a merchant's goods holds the keyboard, the pad and the mouse.
  // What the screen beside somebody holds of the input (GRACEUI_WANT_*): all of it for goods, and the mouse alone for
  // what they can be asked, so that the Tarnished goes on walking by the keys. 0: nothing.
  [[nodiscard]] std::uint32_t beside_holds() const noexcept { return beside_wants_; }
  [[nodiscard]] const surfaces::HitMap& hits() const noexcept { return hits_; }
  [[nodiscard]] const surfaces::BoxHover& hover() const noexcept { return hover_; }  // what the pointer is over (§3.3)
  // §3.6's sheet, for the tests: whether it is open, its focused row, its panel (0 before its first opening), and what
  // its pointer can click as last drawn.
  [[nodiscard]] bool sheet_open() const noexcept { return sheet_open_; }
  [[nodiscard]] std::size_t sheet_focus() const noexcept { return sheet_focus_; }
  [[nodiscard]] std::uint64_t sheet_panel() const noexcept { return sheet_.id; }
  [[nodiscard]] const surfaces::HitMap& sheet_hits() const noexcept { return sheet_hits_; }
  // §3.9: the box's panel on the screen as GraceUI was last told, and the sheet's (what a hit in either panel's pixels
  // is on the screen: the tests' probe build writes them for the fake game's pointer).
  [[nodiscard]] surfaces::BoxRect box_on_screen() const noexcept;
  [[nodiscard]] surfaces::BoxRect sheet_on_screen() const noexcept;
  // The picture beside the box while the one it talks with has no body near (O243): GraceUI's texture of it, or 0 for
  // none. It stands there from their first words in this opening until the box closes, and moves with the box; no
  // portrait before ABI 1.15, whose panels cannot move. The panel's id for the tests (0 before its first showing).
  void portrait(std::uint64_t texture) noexcept { portrait_texture_ = texture; }
  [[nodiscard]] std::uint64_t portrait_panel() const noexcept { return portrait_.id; }
  // The side, in the display's pixels, of the picture as the box stood at the last `show`, for the texture's size: the
  // panel's less its ground's edge, 16 to 512; kept while the player drags or resizes the box; 0 where no portrait has
  // a place (no box, a call-out's, no room beside it).
  [[nodiscard]] std::uint32_t portrait_px() const noexcept { return portrait_px_; }
  // The box's settings (proposal 0012 §3.6), taken within their bounds: a change moves and redraws the box at the next
  // show, while it is open too (set_panel_bounds, ABI 1.15); before 1.15, at the next display.
  // While the player drags the box, or before the DLL took where they left it, its place and size stay the box's own
  // (§3.9); the other settings are taken at once.
  void style(const surfaces::BoxStyle& s) noexcept;
  // Proposal 0012 §3.9: the place and size the player left the box at (a drag let go, or Reset), once, for the DLL to
  // keep in settings.toml and give back through style().
  [[nodiscard]] std::optional<surfaces::BoxStyle> take_placed() noexcept;
  // §3.6: the sheet's link asked GraceUI to open the box's settings' page (open_page, ABI 1.20, D375): its status and
  // answer, once, for the DLL's log.
  struct OpenedPage {
    GraceUiStatus status = GRACEUI_OK;
    GraceUiInputAnswer answer{};
  };
  [[nodiscard]] std::optional<OpenedPage> take_opened_page() noexcept;
  // NPC §5.6: Steam's floating keyboard asked of GraceUI for the box's line (pad_keyboard, ABI 1.10, D276): its answer,
  // once, for the DLL's log.
  [[nodiscard]] std::optional<GraceUiStatus> take_keyboard() noexcept;
  [[nodiscard]] const surfaces::BoxHands& hands() const noexcept { return hands_; }
  [[nodiscard]] const surfaces::BoxStyle& style() const noexcept { return style_; }
  // The own-initiative lines' counts, and what each line came to at its first frame since the last take (no text).
  [[nodiscard]] const barks::Stage::Counts& bark_counts() const noexcept { return stage_.counts(); }
  [[nodiscard]] std::vector<barks::ShownNote> take_bark_notes();
  // Floating Text (O257; floating.hpp): the player's settings, taken at the next show; the heads for GraceUI's present
  // thread, that thread's alone to read (the game thread writes them), set before the first show; and whether text is
  // put over heads in every frame now ("off": GraceUI has no on-present or no panel-bounds; "stopped": its frames
  // stopped coming, and pages are at the foot of the screen until they do again; "on").
  void floating(const floating::Style& s) noexcept;
  void heads(proto::Latest<proto::RenderFeed>* feed) noexcept { heads_ = feed; }
  // How tall those near are, where the game's table says so: words stand over the head of a giant too.
  void tall(std::vector<floating::Tall> tall) noexcept;
  [[nodiscard]] const char* floating_state() const noexcept;
  // What the present thread drew while something stood over a head, once it all has gone; none between.
  [[nodiscard]] std::optional<floating::Drawn> take_floating_run() noexcept;
  [[nodiscard]] bool page_over_head() const noexcept { return place_.over(); }  // the page up, or its last place
  // How far over its speaker's place the page up stands when it is over their head, in metres; 0 with none up.
  [[nodiscard]] float page_lift() const noexcept {
    return said_ ? floating::lift(floating_, floating::tall_of(tall_, said_->body)) : 0.0f;
  }
  [[nodiscard]] std::uint64_t floating_panel() const noexcept { return over_.id; }  // for the tests: 0 before its first
  [[nodiscard]] const floating::Follower* follower() const noexcept { return follower_.get(); }  // ... and its blocks
  // The screen beside the one at hand (beside.hpp): when the player wants it, taken at the next show; and what gives
  // GraceUI its place with each feed of the reader's, set before the first show and living longer than the surfaces.
  // "off" where GraceUI can't stand a panel in the world.
  void beside(beside::When when, std::uint32_t size_pct = 100, bool faces_me = false) noexcept {
    beside_when_ = when;
    beside_scale_ = static_cast<float>(size_pct) / 100.0f;
    beside_faces_ = faces_me;
  }
  void stand(beside::Stand* s) noexcept;
  [[nodiscard]] bool beside_works() const noexcept { return stand_ != nullptr; }
  [[nodiscard]] bool beside_shown() const noexcept { return beside_.shown; }
  [[nodiscard]] std::uint64_t beside_panel() const noexcept { return beside_.id; }  // for the tests: 0 before its first
  // The goods of the one it stands beside, on the same screen while the player looks at them (PersonMenu::open;
  // proposal 0024 §6): their pictures first, one sheet that GraceUI copies here, null to take it away, and false when it
  // wouldn't have it; then the list whole, in the grid's form, "" with none. While they show, the screen has the
  // keyboard, the pad and the mouse; `tab` hears each tab the player turns to, and PutAway says that they are done.
  [[nodiscard]] bool goods_work() const noexcept { return goods_work_; }
  bool goods_pictures(const GraceUiPictureSheet* sheet);
  void goods(std::string list) { goods_list_ = std::move(list); }
  void on_goods_tab(std::function<void(std::string_view)> tab) { goods_tab_ = std::move(tab); }
  [[nodiscard]] bool goods_shown() const noexcept { return beside_.shown && goods_up_; }
  // A package's test steps in the picture (steps.hpp), after each show: read from the launcher's section, drawn when
  // they, the menu or the display changed, and gone when the list is, or the launcher. `mono`: the section's clock.
  void show_steps(proto::steps::Share& share, std::uint64_t now, std::uint64_t mono);
  [[nodiscard]] bool steps_shown() const noexcept { return steps_.shown; }
  [[nodiscard]] std::uint64_t steps_panel() const noexcept { return steps_.id; }  // for the tests: 0 before its first

 private:
  Surfaces(const graceui::Api& api, GraceUiConsumer me);
  struct Panel {
    std::uint64_t id = 0;
    GraceUiPanelDesc desc{};
    bool shown = false;
    std::uint64_t last_submit = 0;
    bool submitted = false;
    bool resized = false;  // moved in place (D350) since its last list: drawn again at once
    surfaces::Painter painter;
  };
  bool panels(std::uint64_t now);
  bool resize(Panel& p, const GraceUiPanelDesc& desc);
  std::uint32_t granted();  // a holder of EldenNet's granted: its serial, at the back of grants_
  bool bark_panel();
  void show_barks(const proto::UiModel& model, const barks::Camera& camera, std::uint64_t now,
                  std::vector<proto::UiEvent>& out);
  // Floating Text: its panel with GraceUI's callback, made at its first use; whether frames are drawn through it; and
  // the sheet of what stands over heads now.
  bool over_panel();
  bool over_works(std::uint64_t now);
  void show_over(std::uint64_t now);
  // The screen beside the one at hand: made at its first use, given its list as that changes, and hidden with them.
  void show_beside(const proto::UiModel& model, const barks::Camera& camera, std::uint64_t now);
  void hold_beside(std::uint32_t wants, std::uint64_t now);  // the input for it, asked for until it has it
  void release_beside();
  [[nodiscard]] bool hand_to_beside();
  void press_entry(std::string_view row, std::vector<proto::UiEvent>& out);
  bool faces();
  bool submit(Panel& p, std::uint64_t now, bool force);
  void hide(Panel& p);
  [[nodiscard]] bool make_look(const Fonts& fonts, const GraceUiConnectAnswer& answer, SurfacesReport& report);
  void take_wake(SurfacesReport& report);
  void take_display(const GraceUiConnectAnswer& answer) noexcept;
  void describe_talk();
  void describe_menu();
  void release(std::vector<proto::UiEvent>* out, std::optional<proto::CloseReason> reason);
  GraceUiStatus take_input(bool mouse, GraceUiInputAnswer& a);
  // The rollback choice's panel: made at its first use (so that a session without a choice makes no panel for it),
  // shown, given input as GRACEUI_HOLDER_MODAL with the holder's events, and its answer or its close sent back.
  void show_choice(const proto::UiModel& model, std::uint64_t now, std::vector<proto::UiEvent>& out);
  void take_choice(const GraceUiEvent& e, std::vector<proto::UiEvent>& out);
  void release_choice();
  void caret(const surfaces::Caret& c);
  // Proposal 0012 §3.5: the `@` list's names for the line as it stands (none while dismissed), and its keys: true when
  // the list took the event.
  [[nodiscard]] std::vector<std::size_t> offers() const;
  bool take_offers(const GraceUiEvent& e);
  void complete(const std::vector<std::size_t>& offers);
  // Proposal 0012 §3.7, §3.8: the holder's pointer events (its shape, the wheel, the thumb's drag, a click: a left
  // press and its release on the same thing), Ctrl's keys (the mouse to the game while held), a click's deed, a
  // name in hearing put at the line's start, and the pointer's state forgotten when the holder ends.
  void take_pointer(const GraceUiEvent& e, std::vector<proto::UiEvent>& out, std::uint64_t now);
  void take_ctrl(const GraceUiEvent& e);
  void click(const surfaces::Hit& h, std::vector<proto::UiEvent>& out);
  void address(std::size_t who);
  void shape(std::uint32_t s);
  void forget_pointer() noexcept;
  void rest_pointer() noexcept;
  // §3.9: the drag let go (where it is kept); a corner under (x, y) in the panel's pixels (bit 1 the right, bit 2 the
  // bottom), or none.
  void let_go() noexcept;
  [[nodiscard]] std::optional<std::uint8_t> corner_at(float x, float y) const noexcept;
  // §3.6's sheet: opened by the gear or the pad's Y, closed by Esc, B, Y, the gear again, a press outside it, the
  // holder's end or the box's closing; its keys and pad while open (true when it took the event); the pointer on it, on
  // the screen; a step or a button's deed; and its panel drawn, shown and kept beside the box at each show.
  void open_sheet(bool by_keys);
  void close_sheet() noexcept;
  bool take_sheet(const GraceUiEvent& e);
  // NPC §5.6: whose buttons the box names after this event, the pad's or the keyboard's; and Steam's floating keyboard
  // asked for beside the line, for the box that holds input.
  void take_hands(const GraceUiEvent& e);
  void ask_keyboard();
  void sheet_pointer(const GraceUiEvent& e, float sx, float sy);
  void sheet_do(surfaces::HitKind kind, std::size_t row);
  void open_settings_page();
  void show_sheet(std::uint64_t now);
  void show_portrait(const proto::UiModel& model, std::uint64_t now);
  void submit_line(std::vector<proto::UiEvent>& out);
  [[nodiscard]] bool due(const Panel& p, std::uint64_t now) const noexcept;

  graceui::Api api_;
  GraceUiConsumer me_ = 0;
  std::uint64_t white_ = 0;
  std::uint32_t text_face_ = 0;
  std::uint32_t ui_face_ = 0;
  std::uint32_t italic_face_ = 0;  // 0: none, and the Tarnished's lines are drawn upright in the text's face
  std::uint32_t name_face_ = 0;    // 0: none (the serif's type), and the name line is the text's
  std::uint32_t label_face_ = 0;   // the box's names (proposal 0012 §3.2); 0: the ui's
  std::uint32_t large_face_ = 0;   // Floating Text's larger sizes (O257); 0: the text's, drawn larger
  std::uint32_t bold_face_ = 0;    // Floating Text in bold; 0: the text's
  std::uint32_t bold_large_face_ = 0;
  surfaces::Faces faces_;
  surfaces::Type type_ = surfaces::Type::Serif;
  bool plain_cap_ = false;
  bool edges_ = false;  // GraceUI bakes soft edges (its cap "face-edges")
  bool sizes_ = false;  // and a face in smaller sizes too (its cap "face-sizes")
  bool plain_now_ = false;
  std::uint32_t plain_changes_ = 0;
  std::uint32_t talk_ = 0;
  std::uint32_t skip_ = 0;
  bool keys_live_ = true;  // as GraceUI has the two hotkeys: live when registered
  std::uint32_t talk_vk_ = kKeyTalk;
  std::string key_words_ = "B";
  std::string pad_words_;  // the pad's chord; empty: none, or GraceUI does not say
  void* wake_ = nullptr;
  surfaces::Display display_;
  surfaces::Display made_for_;
  surfaces::BoxStyle style_;       // the box's settings now
  surfaces::BoxStyle made_style_;  // ... and those its panels were last laid out for
  bool bounds_cap_ = false;  // GraceUI moves a panel in place (has_cap("panel-bounds"), ABI 1.15, D350)
  // Floating Text (floating.hpp). The follower lives as long as GraceUI may call it: until disconnect has returned, or
  // for good.
  bool on_present_cap_ = false;
  proto::Latest<proto::RenderFeed>* heads_ = nullptr;
  std::unique_ptr<floating::Follower> follower_;
  floating::Writer writer_;
  floating::Style floating_;
  std::vector<floating::Tall> tall_;  // T6's
  floating::PagePlace place_;
  bool over_ran_ = false;  // take_floating_run's: something stood there, and has gone
  std::optional<proto::PageView> said_;  // the page up, or the last one while it fades
  Panel over_;                             // the whole display, drawn by the callback alone
  bool over_stopped_ = false;              // no frame came for the sheet waited on
  std::uint64_t over_seq_ = 0;             // the last sheet given
  std::uint64_t over_wait_ = 0;            // the first sheet not yet drawn, and when it was given
  std::uint64_t over_since_ = 0;
  std::uint64_t page_seq_ = 0;  // the first sheet with the page up, until a frame has shown it
  // The test steps: GraceUI may call the teller for as long as it may the follower.
  Panel steps_;
  std::unique_ptr<steps::Teller> teller_;
  bool steps_refused_ = false;  // GraceUI took no panel or no callback for them: the launcher's window stays
  std::uint32_t steps_turn_ = 0;
  proto::steps::View steps_view_;
  bool steps_due_ = false;
  bool steps_menu_ = false;
  steps::MenuLook steps_look_;
  std::uint32_t steps_glyphs_ = 0;  // the faces' generation its last list was laid out with
  std::optional<proto::PageId> page_seen_;
  proto::PageKind page_seen_kind_ = proto::PageKind::Speech;
  Panel page_;
  Panel box_;
  Panel hint_;
  surfaces::LowerThird lower_;
  surfaces::LowerThird strip_;
  surfaces::ToastBook toasts_;
  surfaces::InputMap input_;
  Editor editor_;
  // The box.
  bool holding_ = false;
  std::uint32_t box_grant_ = 0;  // the box's grant (granted()'s serial) while it holds
  // The holders GraceUI granted EldenNet whose end has not been polled, oldest first, by serial: the first is the one
  // a holder's event is for (D176). At most one holds at a time, so a few at most wait for their ends.
  std::array<std::uint32_t, 8> grants_{};
  std::size_t grants_first_ = 0;
  std::size_t grants_count_ = 0;
  std::uint32_t next_grant_ = 0;
  bool asked_ = false;          // input asked for since the model last opened the box
  // The game went behind another window with the box open (GraceUI's G49): the box stays on the screen with its words and
  // holds nothing, and asks for input again until the game is in front.
  bool away_ = false;
  bool away_mouse_ = false;     // it had the mouse
  std::uint64_t away_ask_ = 0;  // when it asks next
  static constexpr std::uint64_t kAwayAskMs = 250;
  bool faulted_ = false;
  proto::ConvId box_conv_ = 0;  // the conversation whose draft the editor took
  std::optional<proto::ChatBox> last_box_;
  std::uint32_t box_edits_ = 0;
  std::uint32_t typed_edits_ = 0;  // the line's edits as the core was last told of them, or as the box took input
  std::uint64_t typed_at_ = 0;     // when
  static constexpr std::uint64_t kTypedMs = 10000;
  float scroll_ = 0;
  float page_asked_y_ = -1.0f;  // the lower third's place last asked of GraceUI (proposal 0012 §3.1)
  surfaces::HistoryView history_;  // the box's history as the player scrolled it (proposal 0012 §3.4)
  std::uint64_t history_moves_ = 0;  // each scroll: the box is drawn again
  std::uint64_t picking_since_ = std::numeric_limits<std::uint64_t>::max() / 2;  // a picking line first shown (O218 (g))
  // The pick's fade (O218 (g)): the picking line's text and how many lines with those words the box held before it,
  // until when its line may come back with its listener, and when that listener's fade began.
  static constexpr std::uint64_t kPickedWaitMs = 10000;
  std::string picked_text_;
  std::size_t picked_before_ = 0;
  std::uint64_t picked_wait_ = std::numeric_limits<std::uint64_t>::max() / 2;
  std::uint64_t picked_at_ = std::numeric_limits<std::uint64_t>::max() / 2;
  std::uint64_t history_drawn_ = 0;
  // Proposal 0012 §3.5: the names in hearing as the model last gave them, with their personas' ids, and every name the
  // box has shown (for "… cannot hear you now."); the input's limits; the `@` list's chosen row, the edit it was
  // chosen at and the one it was dismissed at; the note and the edit it was given at; the last line the core gave back.
  std::vector<std::string> heard_names_;
  std::vector<std::string> heard_keys_;
  std::vector<std::string> known_names_;
  std::size_t max_chars_ = proto::kLineMaxChars;
  std::size_t max_bytes_ = proto::kLineMaxBytes;
  std::size_t chosen_ = 0;
  std::uint32_t chosen_at_ = 0;
  std::optional<std::uint32_t> dismissed_at_;
  std::string note_;
  std::uint32_t note_at_ = 0;
  std::uint32_t returned_ = 0;
  std::uint64_t address_moves_ = 0;  // each move of the list's choice, or a note: the box is drawn again
  std::uint64_t address_drawn_ = 0;
  // Proposal 0012 §3.7, §3.8: GraceUI's pointer (has_cap("pointer"), ABI 1.19, D374); the box's holder took the mouse
  // at its opening, and has it now (Ctrl held gives it to the game); Ctrl's keys held, as a mask (VK_CONTROL,
  // VK_LCONTROL, VK_RCONTROL); what the pointer can click as the box was last submitted (painted_ until then); the
  // pointer's shape; the press waiting for its release; the thumb's drag (where it started and the view then); the
  // wheel's part of a row; and the edit at which "+N more" opened the `@` list with every name in hearing.
  bool pointer_cap_ = false;
  // §3.6: GraceUI opens a page of EldenNet's in its menu (has_cap("open-page"), ABI 1.20, D375): the sheet's last line
  // is a link, a stop of the keys' and the pad's after its rows; the last such call's answer, for the DLL's log.
  bool open_page_cap_ = false;
  std::optional<OpenedPage> opened_page_;
  // NPC §5.6: GraceUI can ask Steam for its floating keyboard (has_cap("pad-keyboard"), ABI 1.10, D276); what the
  // player's hands are on in this box; and the last such call's answer, for the DLL's log.
  bool keyboard_cap_ = false;
  surfaces::BoxHands hands_;
  std::optional<GraceUiStatus> keyboard_;
  bool mouse_asked_ = false;
  bool for_unseen_ = false;    // the box that holds the keys shows nothing (ChatBox::unseen)
  bool on_line_ = false;       // the box opened by itself: its pointer starts on the input row, not on the gear
  bool for_question_ = false;  // it opened as a question's (ChatBox::question)
  bool mouse_ = false;
  std::uint32_t ctrl_held_ = 0;
  surfaces::HitMap hits_;
  surfaces::HitMap painted_;
  std::uint32_t shape_ = GRACEUI_POINTER_ARROW;
  std::optional<surfaces::Hit> press_;
  std::optional<float> drag_y_;
  std::size_t drag_back_ = 0;
  float wheel_rows_ = 0;
  std::optional<std::uint32_t> everyone_at_;
  // §3.9: the box moved or resized by the pointer: which, from which corner, the press on the screen and the box then;
  // and where it was left, for take_placed.
  enum class Drag : std::uint8_t { None, Move, Resize };
  Drag drag_ = Drag::None;
  std::uint8_t corner_ = 0;
  float from_x_ = 0;
  float from_y_ = 0;
  surfaces::BoxRect from_rect_{};
  std::optional<surfaces::BoxStyle> placed_;
  // §3.9's corner marks: whether the pointer is over the box and which corner; each change draws the box again.
  surfaces::BoxHover hover_;
  std::uint64_t hover_moves_ = 0;
  std::uint64_t hover_drawn_ = 0;
  std::uint64_t hover_since_ = 0;  // when the pointer came onto what it is over (§3.3's tooltip, after kTipMs)
  float pointer_x_ = 0, pointer_y_ = 0;  // where it last was, in the box panel's pixels
  // §3.6's sheet: its panel (made at its first opening), whether it is open, the row the keys and the pad move and
  // whether they have (its ring), what the pointer is over on it and its press, what it can click as last submitted
  // (sheet_painted_ until then), and its moves since it was last drawn; the style it was last laid out for.
  Panel sheet_;
  bool sheet_open_ = false;
  std::size_t sheet_focus_ = 0;
  bool sheet_keys_ = false;
  surfaces::HitKind sheet_over_ = surfaces::HitKind::None;
  std::size_t sheet_over_index_ = 0;
  std::optional<surfaces::Hit> sheet_press_;
  surfaces::HitMap sheet_hits_;
  surfaces::HitMap sheet_painted_;
  std::uint64_t sheet_moves_ = 0;
  std::uint64_t sheet_drawn_ = 0;
  std::optional<surfaces::BoxStyle> sheet_style_;
  // The portrait (O243): its panel (made at its first showing), the texture asked for and the one last drawn with its
  // strength then, and the side it keeps while the player drags the box.
  Panel portrait_;
  std::uint64_t portrait_texture_ = 0;
  std::uint64_t portrait_drawn_ = 0;
  float portrait_alpha_ = 0.0f;
  std::uint32_t portrait_px_ = 0;
  surfaces::PortraitFade portrait_fade_;
  std::optional<surfaces::PortraitSide> portrait_side_;
  bool portrait_by_words_ = false;                    // it stands beside the subtitles, no box being up
  std::optional<proto::ConvId> portrait_spoke_;       // the talk its character has spoken in: the box has it from then on
  // The screen beside the one at hand: its panel, whose list GraceUI draws; the key that shows it, held or not; and the
  // list and the place's words as last given.
  Panel beside_;
  beside::When beside_when_ = beside::When::Key;
  bool beside_faces_ = false;  // it turns to the Tarnished wherever they stand (offers.faces_me)
  float beside_scale_ = 1.0f;
  beside::Stand* stand_ = nullptr;
  std::uint32_t menu_ = 0;
  beside::Asked menu_asked_;  // what its key said last
  bool menu_up_ = false;      // the screen is wanted by the last model: it shows, or does with its first place
  std::string menu_words_;    // the key as the player bound it, for the hint; none: unbound, or no screen
  std::string beside_list_;
  beside::Who beside_who_;
  // The goods there: whether GraceUI has pictures for a list, the list as last given to us, whether it is what the screen
  // shows; and the screen's hold of the input, when it was last asked for, and its grant.
  bool goods_work_ = false, goods_up_ = false;
  std::uint32_t beside_wants_ = 0;           // GRACEUI_WANT_*, while it holds them
  std::vector<std::string> beside_entries_;  // the words of the entries on it, by their rows; none while goods are
  bool press_cap_ = false;  // a list can have a button (ABI 1.30, D541)
  bool look_cap_ = false;   // the camera turns while the right button is held, over the box and the goods (D540)
  // ABI 1.31 (D549, D550): the mouse reaches the screen beside somebody while the box holds the input, a holder with
  // the mouse alone leaves the keys and the hotkeys to the game, and one holder goes from panel to panel.
  bool pointer_list_cap_ = false;
  bool pointer_listed_ = false;  // the screen was named to GraceUI for it
  bool looking_ = false;    // and does so now, as GraceUI said
  bool turned_ = false;     // or did, by this or by Ctrl, among the events of this step
  [[nodiscard]] std::uint32_t look_flag() const noexcept { return look_cap_ ? GRACEUI_INPUT_LOOK : 0u; }
  std::string goods_list_;
  std::function<void(std::string_view)> goods_tab_;
  std::optional<std::uint64_t> beside_asked_;
  std::uint32_t beside_grant_ = 0;
  surfaces::Caret caret_{};
  std::optional<surfaces::HintLine> last_hint_;
  std::uint64_t pressed_ = 0;   // the last talk key's poll
  bool pressed_by_key_ = true;  // ... and whether its key pressed it (not the pad chord alone), as far as GraceUI says
  bool hotkey_by_ = false;      // GraceUI says what pressed a hotkey (has_cap("hotkey-by"), ABI 1.7, D243)
  std::optional<Opened> opened_;
  Counts counts_;
  // The own-initiative lines: their panel, the display it was made for, the stage and its notes.
  Panel barks_;
  surfaces::Display barks_for_;
  barks::Stage stage_;
  std::vector<barks::ShownNote> bark_notes_;
  // The rollback choice.
  Panel choice_;
  surfaces::Display choice_for_;    // the display its panel was made for
  bool choice_holding_ = false;
  std::uint32_t choice_grant_ = 0;  // its grant while it holds
  std::uint32_t choice_asked_ = 0;  // the panel id input was last asked for
  std::size_t choice_focus_ = 0;
  bool choice_dirty_ = false;       // the focus moved: drawn again
  std::optional<proto::ChoicePanel> last_choice_;
};

}  // namespace en::overlay
