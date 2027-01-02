#pragma once
// The GraceUI release EldenNet is built against (part 12; GraceUI D74, D83, D88): the ABI major it speaks and the
// oldest GraceUI it works with, which eldennet.dll names in `connect` and the launcher checks before it starts the game
// (ARCH §4.3). graceui-sys's headers are vendored from GraceUI (third_party/graceui-sys) at the same commit, or at the
// one before where it changed them only for what EldenNet does not take (0.2.141's, ABI 1.20, the same at the pin;
// graceui_test.h, the fake game's alone, unchanged since 0.2.139).
#include <array>
#include <cstdint>
#include <string_view>

namespace en::proto::graceui_pin {

inline constexpr std::uint32_t kAbiMajor = 1;  // graceui.h's GRACEUI_ABI_MAJOR, which `connect` asks
// GraceUI 0.2.201 (D543, protocol 1.45), for a small picture of the size beside the two sliders that set one
// (`preview`; the owner, 2027-01-01). register_pages refuses page data of a newer minor (EldenNet's is its floor's,
// 45). It holds what the floor held before: 0.2.190's window that a row's text is changed in (`words` on a table's
// action; D511, protocol 1.44), for a character's memories one by one (O282); 0.2.188's own things in the search at the
// top (`finds`, D508, protocol 1.43), the people; 0.2.185's window to choose a custom voice from with a character's id
// (`choices_from`, `chosen` and `key` on an action; O277), and the file's own name with each file of a drop zone
// (`file_name`; D501 to D504, protocol 1.41); 0.2.184's chosen character's id with a form, several files one after
// another (`several`), and a file command that may be slow (D499, D500, protocol 1.40); 0.2.171's command answered with
// a file, which the browser saves
// (`download_commands`, D464, protocol 1.39), for System › Logs' Pack all logs; 0.2.166's `example` of a text setting,
// faint while its field is empty, for AI › Models and servers' five model names (D448, protocol 1.38); 0.2.165's
// section there only while a topic has something for it (`shown_with`), a picker on another's row (`with`) and an
// example in a form's empty field, for the same page and First light (D443 to D445, protocol 1.37); 0.2.159's page of a
// journey and of a person at once (D429 to D432, protocol 1.36), Named NPCs': a family's `of`, a list while no journey
// is in view (`master.unscoped`) and a tab there only for whom it has something; 0.2.158's wait drawn in its reaction's
// row (`with`), two columns (`column`) and conversation drawn as one (`transcript`; D425 to D427, protocol 1.35);
// 0.2.154's settings file that two programs share (D413), since the program that shows the pages with the game closed
// (O232) runs beside the game for a moment, and an older GraceUI there could write its own hotkeys over a key changed
// in the game; 0.2.153's list under headings and switch that asks first (D409, D410, protocol 1.34), the
// Encyclopedia's; 0.2.149's rows that open a call (D400, protocol 1.33), with AI › Payloads as a list; 0.2.141's 128
// topics a space (D379, protocol 1.32), with History › Events (S13.3.a); 0.2.137's pictures (D370, protocol 1.31), a
// graph's node naming its picture's key as its `image` (S14.3.e); 0.2.135's chains (D368, protocol 1.30), a graph's
// chains and their rows and the steps' details in a private detail family; 0.2.133's journey graph (D361 to D365,
// protocol 1.29), its parts, its icons and a family topic drawn on a scoped page; 0.2.70's rail icons (D277,
// protocol 1.22; the owner's O149), which an older registration refuses; 0.2.67's memory pages (D274, protocol 1.21):
// History › Memories' Forget, whose second press counts only after 1 s (`confirm_after_ms`, PAGES §4.6.5), and the
// conversations' and journals' topics marked private, which an older registration refuses; 0.2.57's Tools › Workshop on
// this PC alone, its page and its topics marked pc_only (D264, protocol 1.20; the owner's O132), which an older GraceUI
// does not read, so a paired device would see the page and watch its topics; 0.2.56's Copy on the unknown characters'
// TOML (D263, protocol 1.19), which an older registration refuses; 0.2.55's Logs' Level filter with its own choices, in
// the owner's words (O133, D262, protocol 1.18), which an older registration refuses on a bar it filters itself;
// 0.2.51's Tools › Workshop, in the browser alone, shown with Developer views, gated and with its ribbon (D258,
// protocol 1.17), whose four fields an older decoder drops without a word, so that the page would be drawn in game,
// ungated (an older registration compares no page data's minor); 0.2.50's filter bar on Logs' log tail (D257,
// protocol 1.16), which an older registration refuses; 0.2.49's header switch (D256, protocol 1.15: Home's Pause AI,
// which an older decoder would read as a plain button); Docs' document block and Bug report's prose field and preview
// (0.2.44, D251); the profile editor's (S7.2.b) topic families and master-detail (0.2.19, D215), slow commands (0.2.20,
// D216), the editor block (0.2.21, D217) and a save's chosen row (0.2.22, D218), on 0.2.17's wait handle (ABI 1.5,
// D212), which the chat box's opening within 50 ms needs (NPC §5.1); Docs' search, the filter bar (0.2.43, D250), and
// the rail's foot (0.2.42, D248); and 0.2.45's quick switches and live pages (D252, protocol 1.13). The headers were
// GraceUI 0.2.82's until 0.2.126 (ABI 1.11, protocol 1.23; EldenNet uses neither 1.6's uploads, D226, nor 1.8's
// on_present, D259, until Floating Text (O257), nor 1.10's pad_keyboard, D276, until S15.1.a, nor 1.23's flows, D278,
// until First light; 1.11's set_hotkey_enabled, D280, since WHY 1816), pinned at 0.2.62 for 1.9's Plain text (D268),
// read behind its has_cap, and for the tests' space check (D265, D269) and page presence (D269), at 0.2.68 for the
// menu's fades (D271, D272) and Steam's keyboard (D275), which need nothing of EldenNet's, at 0.2.70 for the pad's
// keyboard (D276) and the rail's icons (D277), and at 0.2.75 for the space check's own increment and icons (D265
// amended), the controls notice's key (D281) and GraceUI's log file (D282), which need nothing of EldenNet's either,
// and at 0.2.80 for the space check's accessibility audit (D287), with publish's not-yet before a space (D286; EldenNet
// registers first), the menu's larger targets (D288), a Deck's first Menu size (D289) and compact table rows (D290),
// which need nothing of EldenNet's, and at 0.2.82 for the browser view's third review (D291: a topic drawn on pc_only
// pages alone kept to this PC, where every workshop.* topic is marked already, and a gated page asking for nothing
// before its gate) and the rail collapsed where the menu is narrow (D294), which need nothing of EldenNet's either, and
// at 0.2.83 for a map's tiles (D295 to D300, protocol 1.24, ABI 1.12), which EldenNet takes when it declares a map
// (S17.1.d): until then the headers stay 0.2.82's, so it connects at ABI 1.11, and its space, with no `maps`, registers
// as before, and at 0.2.87 for the in-game map and its 3D view (D301 to D305), the faster wrap (0.2.86, the same
// breaks) and page keys (D306, ABI 1.13), which EldenNet takes when it registers its map key, and at 0.2.93 for a map's
// layers (D307 to D312, protocol 1.25), its marks in the atlas (D313), its glow's level (D314, protocol 1.26), long
// trails in game (D316) and areas tessellated once (D317), which EldenNet takes with its map, and the test build's
// sized structs (D315), which an older graceui_test.h reads too, and at 0.2.111 for every area outlined in game (D318),
// long lines in the browser (D319) and the map route's review (D320), which EldenNet takes with its map too, the menu
// and panels in HDR (D321, D322, D324), a mod's lines in GraceUI's log (D323, ABI 1.14), which EldenNet does not write
// yet, the fades and a live feed's tint (D325), a slider's value typed from a pad (D326), a narrow table's drawers
// (D327), GraceUI › Log (D328), the ABI's review (D329: a mod's notices at most 4 of the mods' 16, and disconnect
// waiting for a mod's calls, which EldenNet never makes: its overlay lives for the process, R14), the page lint's
// minors (D331) and code wrapped to its block (D332): none of it needs anything of EldenNet's yet; and at 0.2.126 (main
// 31c74ab) for the structure goldens and their check over a space folder (D333, D334, D336), GraceUI's folder checked
// in the process (D335), the spike's report and runs (D337 to D340, D342, D346), the browser view's own faces (D341),
// the cursor read at the grant (D343), the idle server's sleep (D345), the browser view's fourth security review
// (D348), the release tool's list (D349) and a panel moved or resized in place (D350, ABI 1.15): the headers are
// 0.2.126's from here, so EldenNet connects at ABI 1.15, and calls set_panel_bounds behind has_cap("panel-bounds"),
// keeping its earlier path (a new set of panels for a new display) with a GraceUI before 0.2.126, so the floor does not
// move for it; the rest needs nothing of EldenNet's; and at 0.2.132 (main 861679a) for a table column's tag (D360,
// protocol 1.27), the roster's Boss chip after the name, which an older GraceUI leaves out without a word, so the
// floor does not move for it, and the journey graph in both views (D361, D362, protocol 1.28), which EldenNet takes
// at 0.2.133 (main dfda08d), with its parts, its icons and a family topic on a scoped page (D363 to D365, protocol
// 1.29), for Characters › Journey (S14.3.b), the floor moving to it; at 0.2.134 (main 6516e16) for a long journey's
// parts reaching a tab without a burst past its send queue, the game's graph drawn to its end within its share of
// vertices, links faint at rest and the focus kept by a node's id (D366, D367, no protocol change), which needs nothing
// of EldenNet's, so the floor does not move for it; at 0.2.135 (main 3627b83) for a graph's chains, their rows and a
// private detail family (D368, protocol 1.30), the Journey as one chain a person met and one of the foes felled, each
// step opening its details in the private step family (S14.3.c, WHY§1126), which an older GraceUI refuses as page
// data of a newer minor (D264), the floor moving to it; and at 0.2.136 (main 1d1c1be) for the pictures' capture (ABI
// 1.17): the headers are 0.2.136's from here, so EldenNet connects at ABI 1.17 and asks a capture behind
// has_cap("pictures"), taking no pictures from an older GraceUI, so the floor does not move for it; and at 0.2.137
// (main 36d9117) for a step's picture in the graph (D370, D371, protocol 1.31), the floor moving to it, its quotation
// block (D372) not taken; and at 0.2.139 (main 6f77718) for 1.18's capture bytes (D373) and 1.19's pointer (D374: a
// holder's pointer start, set_input_wants and set_pointer_shape, cap "pointer"), which the chat box takes when it is
// built (S13.2.h), behind their has_cap, so the floor does not move for them and EldenNet connects at ABI 1.19 (no
// protocol change); and at 0.2.140 (main a74e672) for 1.20's open_page (D375, cap "open-page"), with which the chat
// box's sheet opens Settings › Interface, its holder ending on GRACEUI_CLOSED_OPEN_PAGE; behind its has_cap, the line
// plain words before it, so the floor does not move and EldenNet connects at ABI 1.20 (no protocol change); and at
// 0.2.141 (main 3d474fb) for 128 topics a space (D379, protocol 1.32), the floor moving to it, with input, a page and a
// window answered not now while the game's window is not in front (D376 to D378), which the chat box takes as any not
// now: one ask an opening, a notice, the talk ended; and at 0.2.142 (main edaf53d) for the menu's words shown whole
// (D380) and a page that starts with a graph or a map opening on it (D381), at 0.2.143 (main 438be15) for long lists
// and tables (D382 to D384), at 0.2.144 (main f57f8b7) for an editor with no fields, its word and its line alone
// (D385), and at 0.2.145 (main 02222be) for one rail row where a category has one page of its name (D387) and pages in
// the menu's search (D388): neither the ABI nor the protocol changed in any of them, so the floor and the headers stay;
// and at 0.2.147 (main 5bf2f87; never 0.2.146, whose browser page could freeze as its window narrowed, D395) for 1.21's
// {menu_key} in a notice (D393, cap "notice-keys"), which the setup's invitation names the menu's key by, behind its
// has_cap, so the floor stays; and at 0.2.148 (main 9b0a605) for the browser's pages on a phone and a tablet (D396 to
// D398), with nothing else changed; and at 0.2.149 (main f7db9bd) for protocol 1.33's row that opens a document, its
// cells' tones and a document in two columns (D400), AI › Payloads as a list: the floor moves with the page data's
// minor, and the ABI and the headers stay; and at 0.2.152 (main 3e6fe0f) for ABI 1.22's browser view with no game
// (D408, cap "browser-view"), which the dashboard's program and eldennet.dll need with the game closed (O76, O232) and
// which the launcher reads the open tabs by. It is asked behind its has_cap, and the program says that GraceUI is too
// old where the export is missing, so the floor stays; with it 0.2.150's held port and 0.2.151's open row and pad's
// rail (D402 to D407); and at 0.2.153 (main e63d945) for protocol 1.34's list under headings, its filters over lists of
// words, a document's link to a row of another page and a switch that asks before it is turned on (D409, D410), the
// Encyclopedia's page: the floor moves with the page data's minor, and the ABI and the headers stay; and at 0.2.154
// (main db0459f) for the settings file that the game and the dashboard's program take turns at (D413) and the wrapper's
// poll where there are pages and no hotkeys (D411): the floor moves, the protocol and the ABI stay; and at 0.2.158
// (main 842c4b2) for protocol 1.35's setting beside its switch, sections in two columns and transcript (D425 to D427),
// on 0.2.157's lower pages (D419 to D424): the floor moves with the page data's minor, and the ABI and the headers
// stay; and at 0.2.159 (main 6b20a33) for protocol 1.36's families of a row and a scope (D429 to D432): the floor moves
// with the page data's minor again, and the ABI and the headers stay; and at 0.2.160 (main e555af2) for the tiles on a
// phone (D433's note), styles alone: the floor, the protocol, the ABI and the headers stay; and at 0.2.161 (main
// 041773e) for a list's row with nothing under its name, one line high in the game (D435), and for ABI 1.23's kept
// picture in a mod's own panel (D434, cap "panel-picture"), the portrait beside the chat box (O243), behind its
// has_cap: the headers move, the floor and the protocol stay; and at 0.2.162 (main 2087add) for an editor whose
// document says that no file of the player's is there ("saved": false: no Restore, and no Reset before something is
// typed, D436), a page's own form and refusal (D438) and an opening without a flicker (D437): the floor, the protocol,
// the ABI and the headers stay; and at 0.2.163 (main 083afa8) for a change that stays as the player chose it, in game
// too, until EldenNet has answered (D440): all of these stay; and at 0.2.164 (main cb112a4) for the menu that stays on
// the screen while another program is in front (G49, D441) and the game's own cursor that goes while the menu has the
// mouse (D442), the player's first two points on the first package: of the headers only the test build's moves; and at
// 0.2.165 (main 42719ae) for protocol 1.37's three parts of the provider pages (D443 to D445): the floor moves with the
// page data's minor, and the ABI and the headers stay; and at 0.2.166 (main f8baf6f) for protocol 1.38's example in a
// text setting's empty field (D448), with the table's first column that gives way on a narrow screen (D446), an empty
// picker's word in its box (D447) and a Change button for a key that is there (D449): the same again; and at 0.2.168
// (main 72c5e70) for a start beside an upscaler, or any mod that stands in the making of the game's device (G50, D457),
// where 0.2.165 could end the game: the floor, the protocol and the ABI stay, and of the headers only the test build's
// moves; and at 0.2.170 (main 8e16410) for drawing beside an upscaler that makes frames of its own (D459, D460) and for
// the game's own word on its picture, SDR or HDR (G51, D463), where 0.2.168 drew faded in SDR on an HDR display: the
// floor and every header stay; and at 0.2.171 (main 9c852fb) for a file given to the browser with a command's answer
// (D464, protocol 1.39, ABI 1.24) and for that word on the picture heard from the first however fast the game starts
// (G52, D468): the floor moves with the page data's minor, the headers with the ABI; and at 0.2.172 (main 4fafbf7) for
// a game that ends as it should, where 0.2.171 could end it as a crash while a file of its own was just being opened
// (D470): the floor stays, and of the headers only the test build's moves; and at 0.2.173 (main 80e8f39) for the right
// colours beside an upscaler too, whose picture was still taken for SDR at a first start (D471): the floor and every
// header stay; and at 0.2.176 (main 74f6d3f) for switches that say On or Off and are grey while off, long words that
// take the room there is and a click after typing that is not lost (D479 to D481): the floor stays, and of the headers
// a comment moves (D475: a file's answer that one browser view could not take) and the test build's; and at 0.2.177
// (main 0860cd1) for one look, the browser view drawn as the menu in game is (G53, D482, D483), and at 0.2.178 (main
// 9912474) for a folder without its fonts, which says so instead of a menu that never opens (D484), and at 0.2.179
// (main c51ac52) for the frames' cost in its log, a line a minute (D487), and at 0.2.180 (main 979a8be) for a click
// that ends typing, which reaches what was clicked (D490), and at 0.2.181 (main 521d6fa) for the soft edges of Floating
// Text's faces (D491, ABI 1.25, behind their cap) and the menu's own button to the browser (D492), and at 0.2.183 (main
// 3123d9a) for letters that don't run into each other (D493, ABI 1.26, behind its cap), scroll bars to drag (D495), the
// mouse where another window lies over the game's (D496) and a graceui.dll that says what it is (D498): the floor
// stays; and at 0.2.184 for protocol 1.40's chosen row in a form and in a drop zone and its several files (D499, D500),
// the player's own voice files (O277): the floor moves with the page data's minor, and the ABI and the headers stay;
// and at 0.2.190 for protocol 1.43 and 1.44, whom the search at the top finds (D508) and a memory's words changed in a
// window (D511, O282), with the graphs and maps that the mouse's wheel moves while it is held (D509); and at 0.2.192
// (main 52fe6e3) for the first letter typed after the chat's own key, which no longer goes missing (D513, D515), and a
// refused space that says why in the log (D512): the floor stays; and at 0.2.193 (main b9e4f56) for a memory too long
// for its line, which wraps now in the browser's view instead of running past its card (D518): the floor stays; and at
// 0.2.195 (main f00f85c) for a panel that stands in the world beside somebody and glides with the picture, its list,
// and a key that tells when it is let go (D519 to D523, ABI 1.27, behind their caps), and for that list as a grid of
// pictures (D524, D525, ABI 1.28, behind its cap), a person's own menu and goods (O285): the floor stays; and at
// 0.2.196 (main 397455f) for that panel's glide at any beat of its places, and a refusal told in the window that asked:
// the floor stays; and at 0.2.197 (main e5950e2) for a list that is only to look at, whose foot offers no key that
// would choose (D529): the floor stays; and at 0.2.198 (main bd9f596) for ABI 1.29's taps for the game's own list
// (D530, cap "list-taps"; O286), by a mod the player allows it, behind its has_cap: the headers move, the floor and the
// protocol stay; and at 0.2.199 (main 45cc43f) for what two reviews of it mended (D531 to D538): a tap asked for at
// once after the player is held back, and a browser's window that waits for the answer: the floor stays; and at 0.2.201
// (main 0332fd5) for the owner's words on prealpha.23 (ABI 1.30, protocol 1.45, D539 to D543): a screen
// beside somebody that is as large as they are from afar too, the camera turned with the right button held, a list's
// button, the tap that begins the game's own talk, each behind its cap, and a size's picture beside its slider, with
// which the floor moves; and at 0.2.202 (ce48a2c) for what a reading of it mended (D546), the screen beside somebody
// under a steep camera first of all: the headers and the floor stay; and at 0.2.203 (3a9b9b6, its branch's head, before
// it is on main) for ABI 1.31's faces baked smaller too (D548, cap "face-sizes"), for the chat box's small words, a
// line between sorts of goods (D547), not taken yet, and the mouse on the screen beside somebody, with the chat box
// open and without it (D549, D550, cap "pointer-list"): the headers move, the floor stays; and at 0.2.204 (f197b43) for
// ABI 1.32's rods before a screen in the world (D551, cap "world-front"), the Tarnished's outline, which the screen
// beside somebody is left free of: the headers move, the floor stays; and at 0.2.205 (a336459) for goods that stay where
// they are as the keys go to the chat box, and a light that stays under a still hand (D553, D554): likewise; GraceUI's
// desktop of windows
// (0.2.129, G46, ABI 1.16), declared in those headers, EldenNet does not take. What came after 0.2.22 but the pages is
// used only behind its has_cap, or, for 0.2.36's EB Garamond Italic (D241), where GraceUI's folder holds the file:
// without it the Tarnished's lines are drawn upright.
inline constexpr std::array<std::uint16_t, 3> kFloor = {0, 2, 201};
inline constexpr std::string_view kCommit = "a336459";  // GraceUI's main (D169 to D554), GraceUI 0.2.205

// Whether a GraceUI version (major, minor, patch) is at least the floor.
[[nodiscard]] constexpr bool at_least_floor(const std::array<std::uint16_t, 3>& v) noexcept {
  for (std::size_t i = 0; i < 3; ++i) {
    if (v[i] != kFloor[i]) return v[i] > kFloor[i];
  }
  return true;
}

}  // namespace en::proto::graceui_pin
