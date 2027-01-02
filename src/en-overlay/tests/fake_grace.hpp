#pragma once
// A fake GraceUI of our own for en-overlay's tests (the Windows builds): ABI 1.23's table, as graceui.h declares it at
// GraceUI f197b43 (0.2.204's 1.32, what stands before a screen, D551; 0.2.203's 1.31, a face in smaller sizes too, D548, behind its cap "face-sizes"; 0.2.182's 1.26, a
// face's pairs that would run into each other, D493, behind its cap "glyph-pairs"; 0.2.181's 1.25, a face's soft edges,
// D491, behind its cap "face-edges"; 0.2.161's 1.23, a kept picture in a panel, D434, behind its cap "panel-picture";
// 0.2.152's 1.22, the browser view's state and its end, D408, behind its cap "browser-view"; 0.2.129's 1.16, a
// desktop's windows, G46, left empty: EldenNet makes none; 0.2.138's 1.18, a capture's bytes, D373, left empty:
// EldenNet calls none yet; 0.2.139's 1.19, a holder's pointer, D374, behind its cap "pointer"; 0.2.140's 1.20,
// open_page, D375, behind its cap "open-page"), with the calls en-overlay makes answered as GraceUI 0.2.126 answers
// them (eldennet-changes §14 to §50, §94; §108's publish before register_pages, GRACEUI_NOT_YET; not 1.6's uploaded
// files, D226, since EldenNet's space has no file command, 1.8's on_present, D259, is answered behind its cap
// "on-present", and frame() then draws a frame of the game; 0.2.69's 1.10, pad_keyboard, D276, is answered behind its
// cap "pad-keyboard"; 1.11's set_hotkey_enabled, D280, is answered behind its cap "hotkey-pause"; left empty:
// 0.2.87's 1.13, page keys, D306, since EldenNet registers no map key; 0.2.83's 1.12, a map's tiles, D298, is answered
// behind its cap "tiles"; 0.2.100's 1.14, a mod's lines in GraceUI's log, D323, is answered behind its cap "log", every
// line kept, as GraceUI's mock keeps them; 0.2.126's 1.15, set_panel_bounds, D350, behind its cap "panel-bounds") and
// checked as GraceUI checks them: connect's answers, notices under keys (replaced in place, withdrawn by an empty text,
// at most four, a duration running on the fake's clock, UTF-8 text of 1 to 512 bytes; GraceUI 0.2.126's session.cpp and
// notices.cpp), textures in the registration window, faces before warm-up and the glyph tables after it, panels hidden
// until shown and moved in place with their layer and flags (D350), hotkeys (a default another mod took registers
// unbound, GRACEUI_UNBOUND with its id, D164; a pad chord, D204; describe_hotkey and a change, D210; a key the player
// kept, bound over the default, D208), input with a holder's events as grace-host's request_input and grace-input's
// Capture answer it (one holder; a panel of the mod's that takes input, on the modal layer for a modal holder and on
// another for a panel's; a hidden one not now; the same kind granted again to its holder and any other refused, naming
// it; D77), and as its holder mail gives them (D176: a holder's events only while it holds, what the mod has not taken
// when it ends discarded and its end given last, before the next holder's; hotkeys silent while it holds; the caret
// only while it holds), the wait handle (D212), set by any event kept for the mod, a space's among them, Plain text at
// connect and in the display's event with its cap (D268), poll's events in GraceUI's order (a holder's, then the
// display's newest, once a change, D180, then hotkeys, then a hotkey changed, then the space's) and by the event's size
// (as abi_table.cpp's first sizes: the space's from 0.2's 48 bytes, a holder's from ABI 1.1's 104, the display's
// from 1.2's 136), each struct read and written as far as its size from its first size as abi_table.cpp's read_in and
// write_out do, answers within their deadline from the command's poll (GRACEUI_ANSWER_DEADLINE_MS, or the slow deadline
// for the page data's slow_commands), every slot inactive once the overlay is off mid-session (go_inactive; notices
// too, which only the notice-only mode keeps), and submit's draw-list checks (counts, the bounds, every command's
// ranges and indices, clip rectangles inside the panel, known texture ids, the atlas's generation, the command stride).
// graceui-sys has no C mock; this is what stands in for one. One fake at a time (the table's functions are plain C
// pointers).
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "graceui.h"

namespace fake {

struct Panel {
  GraceUiPanelDesc desc{};
  bool shown = false;
  std::uint64_t lists = 0;          // lists that passed the checks
  std::uint32_t last_vertices = 0;  // the last one's
  std::uint32_t last_commands = 0;
  float last_u = 0;           // the furthest place in the letters' atlas its glyphs were taken from
  GraceUiPresentHook hook{};  // set_on_present's (ABI 1.8, D259): `callback` null for none
  std::vector<GraceUiDrawVert> drawn;  // what its callback drew in the last frame; empty where it kept its own list
  std::string list;                    // set_panel_list's (ABI 1.27, D520, behind "list-panels"), as it was given
  std::optional<GraceUiPlace> place;   // set_panel_place's last (ABI 1.27, D519, behind "world-panels")
  std::uint32_t lists_given = 0;
};

struct Hotkey {
  std::string action;
  std::string name;
  std::uint32_t key = 0;
  std::uint32_t chord = 0;
  bool bound = true;
  bool enabled = true;  // false while its mod has it paused (ABI 1.11, D280): it fires nothing
};

struct Face {
  std::uint32_t pixel_height = 0;
  std::uint32_t flags = 0;
  std::uint64_t bytes = 0;
};

struct Grace {
  // How it answers.
  GraceUiStatus connect_status = GRACEUI_OK;
  std::uint32_t connect_reason = 0;
  std::uint32_t version = GRACEUI_VERSION_PACK(0, 2, 126);
  std::vector<std::string> caps = {"notices", "panels",        "textures", "faces",      "input",           "world-state",
                                   "hotkeys", "pages",         "holder-events", "display", "pad-chords",
                                   "hotkey-bindings", "wake", "hotkey-by", "on-present", "plain-text", "log",
                                   "panel-bounds"};
  bool edges_fit = true;  // ABI 1.25 (D491; with the "face-edges" cap, not granted by default): the atlas has room
  bool sizes_fit = true;  // ABI 1.31 (D548; with the "face-sizes" cap, not granted by default): and for smaller sizes
  // ABI 1.22 (D408; with the "browser-view" cap, which it does not grant by default). `serve_only`: as after
  // GraceUI_ServeOnly, only what is served is named by has_cap, and a slot of any other cap answers inactive.
  bool serve_only = false;
  std::uint32_t port = 0;  // where the browser view is served, and this PC's tabs on it
  std::uint32_t tabs = 0;
  GraceUiStatus stop_answer = GRACEUI_OK;
  std::uint32_t table_size = sizeof(GraceUiApi1);  // a shorter table: an older GraceUI (D74)
  bool refuse_textures = false;
  bool log_full = false;  // log answers full: past the mod's budget of lines (D323)
  GraceUiStatus poll_status = GRACEUI_OK;  // GRACEUI_NOT_CONNECTED: the mod was disconnected
  std::vector<std::uint32_t> taken_keys;   // virtual keys another mod's hotkey holds: these register unbound
  // The player's keys kept from an earlier session, by action (GraceUI's kept bindings, G37, D208): register_hotkey
  // binds the kept key over the mod's default, as GraceUI does.
  std::map<std::string, std::uint32_t> kept_keys;
  // request_input's answer: GRACEUI_INPUT_GRANTED, _REFUSED (by `holder_name`'s holder) or _NOT_NOW (`not_now_why`).
  std::uint32_t input_answer = GRACEUI_INPUT_GRANTED;
  std::string holder_name = "graceui";
  std::uint32_t not_now_why = GRACEUI_NOT_NOW_DANGER;
  std::uint32_t display_width = 0;  // connect's answer (ABI 1.2): 0 until the swap chain is bound
  std::uint32_t display_height = 0;
  // GraceUI's Plain text (ui.menu.plain_text; ABI 1.9, D268), the player's kept setting: in connect's answer and in
  // each display event, written only with the "plain-text" cap (an older GraceUI leaves the mod's bytes as they were).
  std::uint32_t plain_text = 0;
  std::uint64_t now_ms = 0;  // the fake's clock: a notice's duration and an answer's deadline run on it (advance)

  // What it saw.
  std::string id, name, mod_caps;
  std::uint32_t floor = 0;
  std::uint32_t mod_version = 0;
  std::uint32_t connects = 0;
  std::map<std::uint32_t, std::string> notices;  // showing, by key
  std::map<std::uint32_t, std::uint64_t> notice_expires;  // by key, a notice with a duration: when it goes
  std::vector<std::pair<std::uint32_t, std::string>> notice_calls;
  std::vector<std::pair<std::uint32_t, std::string>> log_lines;  // the mod's lines in GraceUI's log: level, text
  std::vector<std::uint64_t> textures;
  // A picture GraceUI gives the mod to draw after warm-up, without a registration of the mod's: its texture id.
  std::uint64_t picture() {
    textures.push_back(0x7F00 + textures.size());
    return textures.back();
  }
  bool window_closed = false;  // the first submit closed the registration window
  std::uint32_t texture_too_late = 0;
  std::map<std::uint64_t, Panel> panels;
  std::uint32_t bounds_calls = 0;  // set_panel_bounds (ABI 1.15, D350)
  std::uint32_t bounds_refused = 0;
  std::vector<Hotkey> hotkeys;
  std::uint32_t pauses_asked = 0;  // set_hotkey_enabled's calls taken
  std::vector<Face> faces;
  std::uint32_t faces_too_late = 0;
  bool warmed = false;              // the atlas baked: faces too late, glyph tables ready
  std::uint32_t glyph_tables = 0;   // glyph_table calls answered ok
  std::map<std::uint32_t, std::uint32_t> glyph_tables_of;  // the same, by face id
  // Input (D77, D176).
  std::uint32_t requests = 0;
  GraceUiInputRequest last_request{};
  bool holding = false;
  std::uint64_t holder_panel = 0;
  std::uint32_t holder_kind = 0;     // GRACEUI_HOLDER_PANEL or _MODAL, while holding
  // ABI 1.19 (D374): what the holder takes now (request_input's wants, then set_input_wants'), where its pointer
  // started (GRACEUI_INPUT_POINTER_AT), how often its wants changed, and the pointer's shape (each holder starts with
  // the arrow).
  std::uint32_t holder_wants = 0;
  std::optional<std::pair<float, float>> pointer_at;
  std::uint32_t wants_changes = 0;
  std::uint32_t pointer_shape = GRACEUI_POINTER_ARROW;
  // ABI 1.20 (D375): open_page's calls, the pages it opened GraceUI's menu on, the pages of the mod's it knows in game
  // (any other refused), and its answer: granted (the menu open on the page, a holder of the mod's ended with
  // GRACEUI_CLOSED_OPEN_PAGE), or refused naming `holder_name`, or not now for `not_now_why`, as `open_page_answer`.
  std::uint32_t open_page_calls = 0;
  std::vector<std::string> menu_pages;
  std::vector<std::string> game_pages = {"settings.interface", "settings.developer"};
  std::uint32_t open_page_answer = GRACEUI_INPUT_GRANTED;
  // ABI 1.10 (D276; with the "pad-keyboard" cap, which it does not grant by default): each keyboard shown, whether one
  // is up now (it goes with the mod's holder), and whether Steam has one to show here.
  std::vector<GraceUiPadKeyboard> keyboards;
  std::uint32_t keyboard_calls = 0;
  bool keyboard_up = false;
  bool steam_keyboard = true;
  std::uint32_t generation = 0;      // holders granted so far: the holder's, while it holds
  bool holder_events = false;        // it asked for its events (GRACEUI_INPUT_EVENTS)
  std::uint32_t grants = 0;          // requests granted (the same holder granted again counted again)
  std::uint32_t releases = 0;
  struct Mail {
    GraceUiEvent event{};
    std::uint32_t generation = 0;
    std::string words{};  // what goes into the mod's frame with it: a list's id
  };
  std::deque<Mail> mail;             // a holder's events and ends, as GraceUI's holder mail keeps them (D176)
  std::uint32_t mail_discarded = 0;  // a holder's events not taken before it ended
  std::vector<GraceUiCaret> carets;  // set while holding
  std::uint32_t carets_ignored = 0;
  void* wake = nullptr;              // the wait handle's event, once asked for
  std::uint32_t wakes_asked = 0;
  std::uint32_t present_sets = 0;    // set_on_present calls (ABI 1.8, D259)
  std::uint64_t present_frames = 0;  // frame()'s, those with a shown panel
  std::deque<GraceUiEvent> events;
  std::uint64_t submits = 0;
  std::uint64_t refused_lists = 0;
  std::string last_refusal;
  std::vector<std::uint32_t> world_calls;
  std::uint32_t polls = 0;
  std::uint32_t stops = 0;       // stop_serving's calls
  bool stopped = false;          // and that it ended: every slot answers inactive from then on
  std::uint32_t off_calls = 0;   // with `serve_only`, slots called of what is not there
  std::map<std::uint32_t, std::uint32_t> poll_sizes;  // polls by the event's size
  // The space (D169): what register_pages was handed, and every frame published and answered, checked as GraceUI 0.2
  // checks them (a state or rows frame of the mod's own space and a topic it declares; a result for a reply that is
  // pending, once).
  std::uint32_t register_calls = 0;
  std::uint32_t space_views = 0;
  std::uint32_t space_version = 0;
  std::string space_pages, space_settings, space_increment;
  std::vector<std::string> published;
  std::uint32_t publish_refused = 0;
  std::map<std::uint64_t, std::string> answers;  // by reply handle
  struct File {
    std::string name;
    std::string bytes;
  };
  std::map<std::uint64_t, std::vector<std::uint8_t>> uploads;  // files waiting with their commands (ABI 1.6, D228)
  std::map<std::uint64_t, File> files;  // answer_file's (ABI 1.24, D464), with the answer beside it
  bool file_refused = false;            // answer_file refuses, as for a name it does not take
  std::uint32_t answer_refused = 0;
  std::uint32_t answers_late = 0;                    // refused for a reply past its deadline
  std::map<std::uint64_t, std::uint64_t> deadlines;  // by reply: a command polled and not answered yet, until when
  std::vector<std::string> slow_commands;            // the page data's (protocol 1.6, D216)
  // The views' requests for a map's tiles (ABI 1.12, D298): those not answered yet and until when, and the answers.
  struct Tile {
    std::uint32_t status = 0;  // GRACEUI_TILE_*
    std::string bytes;
  };
  std::map<std::uint64_t, std::uint64_t> tiles_waiting;
  std::map<std::uint64_t, Tile> tiles;
  std::uint32_t tiles_refused = 0, tiles_late = 0;
  bool render_dead = false;                          // the overlay turned itself off mid-session (go_inactive)
  std::deque<std::string> frames;  // the protocol events' frames, in the order of their events
  std::uint64_t next_reply = 100;
  // The pictures (ABI 1.17, D369; with the "pictures" cap, which it does not grant by default): each capture taken
  // (its key and ticket, and its crop: x, y, w, h, or none for the whole frame; a crop outside GraceUI's rule refused),
  // each forget's prefix, and capture's answer when not ok. Three of the mod's captures wait at most, until their end
  // is polled: busy past them.
  std::vector<std::pair<std::string, std::uint64_t>> captures;
  std::vector<std::optional<std::array<float, 4>>> crops;
  std::vector<std::string> forgotten;
  GraceUiStatus capture_answer = GRACEUI_OK;
  std::uint32_t captures_waiting = 0;
  std::uint64_t next_ticket = 1;
  // The taps in the game's own list (ABI 1.29, D530; with the "list-taps" cap, not granted by default): each that was
  // asked for, its action and its key, and what it is answered (GRACEUI_TAP_*), a taken one with the next ticket.
  std::vector<std::pair<std::uint32_t, std::uint32_t>> taps;
  std::uint32_t goods_taps = 0;  // how many of them were for a page of goods (ABI 1.33, D556)
  std::uint32_t tap_answer = GRACEUI_TAP_TAKEN;
  std::uint32_t held_back = 0;  // the asks to hold the player back, answered likewise
  // The keys captured for the mod's panels too, and each picture asked for them (ABI 1.23, D434; with the cap
  // "panel-picture", not granted by default): its key, none for one let go, and its longest side; the texture's id.
  std::vector<std::string> for_panels;
  std::vector<std::pair<std::string, std::uint32_t>> shown;
  std::uint64_t picture_texture = 0;

  GraceUiApi1 table{};

  Grace();
  ~Grace();
  Grace(const Grace&) = delete;
  Grace& operator=(const Grace&) = delete;

  const GraceUiApi1* api();  // the table, its size as `table_size` says
  void advance(std::uint64_t ms) { now_ms += ms; }
  // A press of a hotkey (by its action), as poll gives it: bound or not, as if the player had bound it since. Silent
  // while a holder has input, as GraceUI's are (D77), and while it is paused (D280). `by`: what pressed it (GRACEUI_HOTKEY_BY_*, D243), written only
  // with the "hotkey-by" cap, as GraceUI 0.2.38 writes it (an older one leaves 0).
  void let_go(const std::string& action);  // a hotkey's end (ABI 1.27, D521), told with the "hotkey-release" cap
  void press(const std::string& action, std::uint32_t count = 1, std::uint32_t by = GRACEUI_HOTKEY_BY_KEY);
  // The overlay's warm-up: the atlas baked (faces too late after it, glyph tables ready), then the display's event.
  void warm_up();
  // A frame of the game at `time_us` (GraceUI's present thread): each shown panel's callback is asked for its list,
  // which is checked as submit's is (a refusal counted in refused_lists).
  void frame(std::uint64_t time_us);
  // A holder's events, while it holds (D176): a key, the characters of `utf8`, a pad button, and its end.
  void key(std::uint32_t vk, bool down, bool repeat = false);
  void type(const std::string& utf8);
  void pad(std::uint32_t button, bool down);
  // The holder's pointer (ABI 1.19), only while it takes the mouse: a move to (x, y) in its panel's pixels, the left
  // button pressed or released there, the wheel's notches away from the player.
  void pointer(float x, float y);
  void button(float x, float y, bool down, std::uint32_t which = GRACEUI_BUTTON_LEFT);
  void click(float x, float y) { button(x, y, true); button(x, y, false); }
  void wheel(float x, float y, float notches);
  void end_input(std::uint32_t why);
  // Something chosen on the holder's list (ABI 1.27, D520): GRACEUI_LIST_*, and the id of what it was.
  void choose(std::uint32_t what, const std::string& id);
  // A row clicked on the list named by set_pointer_list (ABI 1.31, D549) while another panel holds input.
  void click_beside(const std::string& id);
  std::uint64_t pointer_list = 0;
  void look(bool begun);        // the camera turned with the right button held, for a holder that asked for it (D540)
  std::uint32_t sheets = 0;     // set_list_pictures' (ABI 1.28, D524, behind "list-pictures"): how often one was given
  bool sheet_there = false;     // ... and whether one is there now
  // The player rebinds a hotkey on GraceUI's Hotkeys page (D210): its key, and the change's event.
  void rebind(const std::string& action, std::uint32_t key);
  // Whether the wait handle is set now (it is auto-reset: looking takes it).
  bool woken();
  const Panel* holder() const;
  // The display's event, as GraceUI 0.2.2 gives it after warm-up and after each change of its size or the Menu's scale
  // (D180), once for the newest of the changes before a poll, with Plain text as it is now (0.2.61, D268).
  void display(std::uint32_t width = 1920, std::uint32_t height = 1080, float content_scale = 1.0f);
  // The overlay turns itself off mid-session (GRACEUI_INACTIVE_RENDER_DEAD): every slot answers inactive from now,
  // notices too, and a holder is ended, its end never polled.
  void go_inactive();
  // The player turns Plain text on or off in the session (GraceUI › Menu): the display's event follows (D268).
  void set_plain_text(bool on);
  // A capture's end, as poll gives it (GRACEUI_EVENT_CAPTURED): its ticket, how it went and, taken, its size.
  void tapped(std::uint64_t ticket, std::uint32_t end);  // a tap's end, as poll gives it (GRACEUI_EVENT_TAP)
  void captured(std::uint64_t ticket, std::uint32_t status, std::uint32_t width = 512, std::uint32_t height = 288);
  // How the newest show_picture went (GRACEUI_PICTURE_*), for the next poll; ready with its side.
  void picture_told(std::uint32_t status, std::uint32_t side = 0);
  // A view's sub, unsub and cmd, as poll gives them to the space; command answers the reply handle it gave.
  void watch(const std::string& topic);
  void unwatch(const std::string& topic);
  std::uint64_t command(const std::string& name, const std::string& args_json, const std::string& view = {});
  // A file from a page in the browser of this PC, with its command (D226).
  std::uint64_t upload(const std::string& name, const std::string& args_json, std::vector<std::uint8_t> bytes);
  // A view's request for a tile of the space's map `map` at its revision `rev`; its reply handle.
  std::uint64_t tile(const std::string& map, std::uint64_t rev, std::uint32_t level, std::uint32_t x, std::uint32_t y,
                     const std::string& kind = "image");
  // The published frames of `topic`, parsed, oldest first.
  std::vector<std::string> published_of(const std::string& topic) const;
  std::uint64_t panel_of(const std::string& owner_hint = {}) const;  // the only panel made, or 0
};

}  // namespace fake
