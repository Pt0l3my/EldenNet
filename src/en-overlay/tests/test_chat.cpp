// The conversation's surfaces against the fake GraceUI (chat.hpp; fake_grace.hpp; the Windows builds, under Wine):
// what is registered at connect (the white texture in the registration window, the faces before warm-up, the hotkeys
// with their players' names and the chord, the wait handle), the box opened by the model with its input asked for,
// typed in through the holder's events (the swallowed character, the caret, Enter, Esc), each way it closes (danger
// keeping the draft, the model's Shut, refused and not now), pages and their PageShown, Tab, the toasts, the hint's key
// words and their change, a fault, the wait handle's wake, and no input left with the box once it has closed; and
// Grace's ABI review of 0.2.126: one set of panels moved in place at each display (ABI 1.15, D350) and a new set per
// display without it, the rollback choice granted and answered, each holder's events routed by the grant they belong
// to, the holders' close when GraceUI goes inactive, and a holder's unread events discarded at its end (D176).
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <windows.h>

#include "en/overlay/overlay.hpp"
#include "en/overlay/surfaces.hpp"
#include "en/proto/steps_view.hpp"
#include "fake_grace.hpp"

using namespace en::overlay;
namespace proto = en::proto;

namespace {

// Invented bytes for GraceUI's font files (the fake reads no font), each of its own length, so that a face registered
// names its file by its size.
const std::string kSerif(64, 'Z');
const std::string kSans(48, '[');
const std::string kItalic(56, '\\');
const std::string kSansBold(40, ']');
const std::string kSerifBold(72, '[');

// GraceUI's fonts as the DLL reads them from its folder, by name: from 0.2.36 it holds EB Garamond Italic too (D241).
// `asked` records each file asked for, in order.
Options options(bool fonts = true, bool italic = true, std::vector<std::string>* asked = nullptr) {
  Options o;
  o.version = {0, 2, 0};
  o.surfaces = true;
  if (fonts) {
    o.fonts = [italic, asked](std::string_view file) {
      if (asked != nullptr) asked->emplace_back(file);
      if (file == "fonts\\EBGaramond-Regular.ttf") return kSerif;
      if (file == "fonts\\NotoSans-Regular.ttf") return kSans;
      if (file == "fonts\\EBGaramond-Italic.ttf" && italic) return kItalic;
      if (file == "fonts\\NotoSans-SemiBold.ttf") return kSansBold;
      if (file == "fonts\\EBGaramond-SemiBold.ttf") return kSerifBold;
      return std::string();
    };
  }
  return o;
}

std::unique_ptr<Overlay> connect(fake::Grace& g, const Options& o, Report& r) {
  return std::unique_ptr<Overlay>(Overlay::connect(graceui::Api(g.api()), o, r));
}

ViewStatus status() { return ViewStatus{}; }

proto::UiModel open_box(proto::ConvId conv = 1, std::string draft = {}) {
  proto::UiModel m;
  m.chat.view = proto::BoxView::Open;
  m.chat.conv = conv;
  m.chat.state = proto::ConvState::Open;
  m.chat.partner = "Lantern-Keeper";  // invented
  m.chat.heard_by = {"Lantern-Keeper"};
  m.chat.draft = std::move(draft);
  return m;
}

proto::PageView speech(std::uint8_t index) {
  proto::PageView p;
  p.id = proto::PageId{1, 1, index};
  p.speaker = "Lantern-Keeper";
  p.text = "Hm. The road runs on past the lamp.";
  p.hold_ms = 3000;
  return p;
}

// The first event of its kind, by value (the events are often a temporary's).
template <class T>
std::optional<T> find(const std::vector<proto::UiEvent>& events) {
  for (const proto::UiEvent& e : events) {
    if (const auto* x = std::get_if<T>(&e.event)) return *x;
  }
  return std::nullopt;
}

// The rollback choice (MEM §9.1), in invented words.
proto::ChoicePanel choice(std::uint32_t id) {
  proto::ChoicePanel c;
  c.id = id;
  c.title = "Go back?";
  c.lead = "What came after the lamp went out.";
  c.answers = {"Forget it", "Keep it", "Start anew"};
  return c;
}

// The display as the surfaces read it from GraceUI's event (the fake's faces baked at 1).
surfaces::Display display_of(float width, float height, float content_scale) {
  surfaces::Display d;
  d.width = width;
  d.height = height;
  d.content_scale = content_scale;
  d.faces_scale = 1.0f;
  return d;
}

// Where the box stands on it: drawn at the size that its settings say, of which 100 is three quarters (kBoxAtFirst).
GraceUiPanelDesc box_on(const surfaces::Display& d, const surfaces::BoxStyle& style = {}) {
  return surfaces::box_panel(surfaces::at_size(d, style), style);
}
constexpr int kBoxGap = 6;  // 8 px at that size: between the box and the portrait, and around the portrait in its place

constexpr std::uint32_t kKeysMousePad = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_MOUSE | GRACEUI_WANT_PAD;

// A connected overlay with its surfaces, warmed up, its display known, the box opened by the talk key.
struct Session {
  fake::Grace g;
  Report r;
  std::unique_ptr<Overlay> o;
  std::uint64_t now = 10'000;
  // `kept_talk`: a talk key the player chose in an earlier session, which GraceUI keeps (0: none, the default).
  // `bounds`: GraceUI moves a panel in place (0.2.126's "panel-bounds", D350); false, a GraceUI before it.
  // `pointer`: GraceUI 0.2.139's pointer (D374: the holder's pointer start, set_input_wants and set_pointer_shape).
  // `open_page`: GraceUI 0.2.140's open_page (D375: a page of EldenNet's opened in GraceUI's menu), with the pointer.
  explicit Session(std::uint32_t kept_talk = 0, bool bounds = true, bool pointer = false, bool open_page = false)
      : Session(Extra{}, kept_talk, bounds, pointer, open_page) {}
  // `caps`: more of GraceUI's, as a later one has them; `steam_keyboard`: whether Steam has a keyboard to show (D276);
  // `without`: a cap an older one has not.
  struct Extra {
    std::vector<std::string> caps;
    bool steam_keyboard = true;
    std::string without = {};
  };
  explicit Session(const Extra& extra, std::uint32_t kept_talk = 0, bool bounds = true, bool pointer = false,
                   bool open_page = false) {
    g.caps.insert(g.caps.end(), extra.caps.begin(), extra.caps.end());
    g.steam_keyboard = extra.steam_keyboard;
    if (!extra.without.empty()) std::erase(g.caps, extra.without);
    if (kept_talk != 0) g.kept_keys["talk"] = kept_talk;
    if (!bounds) g.caps.erase(std::remove(g.caps.begin(), g.caps.end(), std::string("panel-bounds")), g.caps.end());
    if (pointer || open_page) {
      g.caps.emplace_back("pointer");
      g.version = GRACEUI_VERSION_PACK(0, 2, 139);
    }
    if (open_page) {
      g.caps.emplace_back("open-page");
      g.version = GRACEUI_VERSION_PACK(0, 2, 140);
    }
    o = connect(g, options(), r);
    g.warm_up();
    (void)o->step(status(), nullptr, nullptr, now);
  }
  std::vector<proto::UiEvent> poll() { return o->step(status(), nullptr, nullptr, now).ui; }
  std::vector<proto::UiEvent> show(const proto::UiModel& m) { return o->show(m, now); }
  void open() {
    g.press("talk");
    const auto ev = poll();
    REQUIRE(find<proto::UiEvent::OpenChat>(ev).has_value());
    REQUIRE(show(open_box()).empty());
    REQUIRE(g.holding);
  }
};

}  // namespace

TEST_CASE("chat: with everything on in the game, what EldenNet says it uses still fits GraceUI's own bound") {
  fake::Grace g;  // refuses a longer list, and a name that stands in it twice, as GraceUI does the first
  Report r;
  Options o = options();
  o.view = true;
  o.space_views = GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER;
  o.does.answers = true;
  auto all = connect(g, o, r);
  REQUIRE(all != nullptr);
  CHECK(g.mod_caps.size() <= GRACEUI_CAPS_MAX);
  CHECK(g.mod_caps.size() + 20 <= GRACEUI_CAPS_MAX);  // and the next one will too
  for (const char* cap : {"pages", "browser-view", "wake", "world-panels", "list-panels", "list-taps", "tap-talk"}) {
    CAPTURE(std::string(cap));
    CHECK(g.mod_caps.find(cap) != std::string::npos);
  }
}

TEST_CASE("chat: connect registers the surfaces' texture, faces, hotkeys and wait handle") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(), r);
  REQUIRE(o != nullptr);
  REQUIRE(o->surfaces() != nullptr);
  CHECK(g.mod_caps == "notices world-state hotkeys hotkey-bindings log panels textures wake faces input holder-events "
                      "display pad-chords hotkey-by plain-text pointer open-page on-present world-panels list-panels");
  CHECK(std::string(r.surfaces.state) == "ready");
  CHECK(g.textures.size() == 1);  // the white texture, in the registration window
  CHECK_FALSE(g.window_closed);
  // The seven faces, GraceUI's own files as the DLL read them, scaled, before warm-up (eldennet-changes §33, §69): the
  // serif, the sans and the serif's italic, at the serif's size (the Tarnished's lines scale down from it), and the
  // box's names in Noto Sans SemiBold at 17 (proposal 0012 §3.2). Plain text is off (the fake's default): the serif's
  // type; the text again at 52 px for Floating Text at its larger sizes (O257), and its SemiBold at both.
  REQUIRE(g.faces.size() == 7);
  CHECK(r.surfaces.faces == 7);
  CHECK(r.surfaces.italic);
  CHECK(r.surfaces.type == surfaces::Type::Serif);
  CHECK(r.surfaces.plain_cap);
  CHECK(r.surfaces.files == 5);
  // GraceUI's log (S13.2.l): the connect's outcome and the faces, in fixed words.
  REQUIRE(g.log_lines.size() == 2);
  CHECK(g.log_lines[0].first == GRACEUI_LOG_INFO);
  CHECK(g.log_lines[0].second == "connected: conversation ready");
  CHECK(g.log_lines[1].first == GRACEUI_LOG_INFO);
  CHECK(g.log_lines[1].second == "faces: 7 of EldenNet's registered (serif, with the italic)");
  CHECK(r.surfaces.text == "EBGaramond-Regular");
  CHECK(r.surfaces.name == "EBGaramond-Regular");
  CHECK(r.surfaces.tarnished == "EBGaramond-Italic");
  CHECK(r.surfaces.ui == "NotoSans-Regular");
  CHECK(g.faces[0].pixel_height == 30);
  CHECK(g.faces[0].flags == GRACEUI_FACE_SCALED);
  CHECK(g.faces[0].bytes == kSerif.size());
  CHECK(g.faces[1].pixel_height == 52);
  CHECK(g.faces[1].bytes == kSerif.size());
  CHECK(g.faces[2].pixel_height == 18);
  CHECK(g.faces[3].pixel_height == 30);
  CHECK(g.faces[3].bytes == kItalic.size());
  CHECK(g.faces[4].pixel_height == 17);
  CHECK(g.faces[4].bytes == kSansBold.size());
  CHECK(g.faces[5].pixel_height == 30);
  CHECK(g.faces[5].bytes == kSerifBold.size());
  CHECK(g.faces[6].pixel_height == 52);
  CHECK(g.faces[6].bytes == kSerifBold.size());
  for (const fake::Face& f : g.faces) CHECK(f.flags == GRACEUI_FACE_SCALED);
  // The hotkeys by their stable ids and players' names (§48): talk on B (O153) with the pad chord, D-pad Up then View
  // (§47), and skip on Tab.
  REQUIRE(g.hotkeys.size() == 2);
  CHECK(g.hotkeys[0].action == "talk");
  CHECK(g.hotkeys[0].name == "Talk");
  CHECK(g.hotkeys[0].key == 0x42);  // B (O153)
  CHECK(g.hotkeys[0].chord == GRACEUI_PAD_CHORD(0x0001, 0x0020));
  CHECK(g.hotkeys[1].action == "skip-page");
  CHECK(g.hotkeys[1].key == 0x09);
  CHECK(std::string(r.surfaces.talk) == "bound");
  CHECK(std::string(r.surfaces.chord) == "asked");
  // The wait handle (ABI 1.5), set once when asked for.
  CHECK(r.surfaces.wake);
  REQUIRE(o->wake() != nullptr);
  CHECK(WaitForSingleObject(static_cast<HANDLE>(o->wake()), 0) == WAIT_OBJECT_0);
  CHECK(o->surfaces()->key_words() == "B");  // describe_hotkey's words
  CHECK(g.panels.empty());  // no panel until the display is known
}

TEST_CASE("chat: faces after warm-up are too late, and the surfaces draw GraceUI's notices' face") {
  fake::Grace g;
  g.warmed = true;
  Report r;
  auto o = connect(g, options(), r);
  REQUIRE(o != nullptr);
  CHECK(r.surfaces.faces == 0);
  CHECK_FALSE(r.surfaces.italic);
  CHECK(r.surfaces.face_status == GRACEUI_TOO_LATE);
  CHECK(g.faces_too_late == 7);
  g.display();
  (void)o->step(status(), nullptr, nullptr, 1000);
  proto::UiModel m;
  m.hint = proto::TalkHint{proto::HintVerb::Speak, "Lantern-Keeper", proto::ChrHandle{0x500}};
  CHECK(o->show(m, 1000).empty());
  CHECK(g.refused_lists == 0);
  CHECK(g.panels.size() == 3);
  bool shown = false;
  for (const auto& [id, p] : g.panels) shown = shown || (p.shown && p.lists == 1);
  CHECK(shown);  // the hint, drawn from face 1's glyphs
}

TEST_CASE("chat: the italic face read for each show where GraceUI's folder has it; none registered below 0.2.36") {
  // With it (GraceUI 0.2.36, D241): its glyph table read with the serif's for each show that draws, so that the box
  // draws the Tarnished's lines with it (surfaces.hpp's Faces::tarnished; test_surfaces.cpp checks the quads).
  constexpr std::uint32_t kItalicFace = 19;  // the fake's ids: the mod's faces from 16, in registration order
  {
    Session s;
    s.open();
    CHECK(s.g.glyph_tables_of[kItalicFace] >= 1);
    CHECK(s.g.refused_lists == 0);
  }
  // Without the file (an older GraceUI): no italic registered, the names' SemiBold taking the next id, and the box
  // drawn all the same.
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true, false), r);
  REQUIRE(o != nullptr);
  CHECK(std::string(r.surfaces.state) == "ready");
  REQUIRE(g.faces.size() == 6);
  CHECK(r.surfaces.faces == 6);
  CHECK(g.faces[3].bytes == kSansBold.size());  // id 19 is the names' face here
  CHECK_FALSE(r.surfaces.italic);
  g.warm_up();
  (void)o->step(status(), nullptr, nullptr, 10'000);
  proto::UiModel m = open_box();
  m.chat.history = {{proto::HistoryLine::Who::Tarnished, "", "Good evening.", false}};
  CHECK(o->show(m, 10'000).empty());
  CHECK(g.holding);
  CHECK(g.refused_lists == 0);
  for (const fake::Face& f : g.faces) CHECK(f.bytes != kItalic.size());
}

TEST_CASE("chat: Plain text on at connect (O134): Noto Sans Regular and SemiBold, the serif files neither read nor "
          "registered") {
  fake::Grace g;
  g.plain_text = 1;  // the player's kept setting (D268)
  Report r;
  std::vector<std::string> asked;
  auto o = connect(g, options(true, true, &asked), r);
  REQUIRE(o != nullptr);
  REQUIRE(o->surfaces() != nullptr);
  CHECK(std::string(r.surfaces.state) == "ready");
  CHECK(r.surfaces.type == surfaces::Type::Plain);
  CHECK(o->surfaces()->type() == surfaces::Type::Plain);
  CHECK(o->surfaces()->plain_text_now());
  // Each file once, Noto Sans Regular serving the text and the ui; neither EB Garamond asked for.
  CHECK(asked == std::vector<std::string>{"fonts\\NotoSans-Regular.ttf", "fonts\\NotoSans-SemiBold.ttf"});
  CHECK(r.surfaces.files == 2);
  // Seven faces, as many as the serif's: the text at the page's 30 px and at 52, the ui at 18, the name line at its 20,
  // the box's names at 17 (proposal 0012 §3.2), and Floating Text in bold at 30 and 52, each file read once.
  REQUIRE(g.faces.size() == 7);
  CHECK(r.surfaces.faces == 7);
  CHECK(g.faces[0].pixel_height == 30);
  CHECK(g.faces[0].bytes == kSans.size());
  CHECK(g.faces[1].pixel_height == 52);
  CHECK(g.faces[1].bytes == kSans.size());
  CHECK(g.faces[2].pixel_height == 18);
  CHECK(g.faces[2].bytes == kSans.size());
  CHECK(g.faces[3].pixel_height == 20);
  CHECK(g.faces[3].bytes == kSansBold.size());
  CHECK(g.faces[4].pixel_height == 17);
  CHECK(g.faces[4].bytes == kSansBold.size());
  CHECK(g.faces[5].pixel_height == 30);
  CHECK(g.faces[5].bytes == kSansBold.size());
  CHECK(g.faces[6].pixel_height == 52);
  CHECK(g.faces[6].bytes == kSansBold.size());
  for (const fake::Face& f : g.faces) CHECK(f.flags == GRACEUI_FACE_SCALED);
  CHECK_FALSE(r.surfaces.italic);  // no sans italic: the Tarnished's lines are the text's, told by their colour
  CHECK(r.surfaces.text == "NotoSans-Regular");
  CHECK(r.surfaces.name == "NotoSans-SemiBold");
  CHECK(r.surfaces.tarnished == "NotoSans-Regular");
  CHECK(r.surfaces.ui == "NotoSans-Regular");
  // A page drawn: the name line's own table read with the text's (the fake's ids: the mod's faces from 16).
  g.warm_up();
  (void)o->step(status(), nullptr, nullptr, 10'000);
  proto::UiModel m;
  m.page = speech(0);
  CHECK(find<proto::UiEvent::PageShown>(o->show(m, 10'000)).has_value());
  CHECK(g.refused_lists == 0);
  CHECK(g.glyph_tables_of[16] >= 1);
  CHECK(g.glyph_tables_of[19] >= 1);
}

TEST_CASE("chat: the serif without the cap or with Plain text off, whatever else the answer holds") {
  SUBCASE("an older GraceUI (no plain-text cap): its answer's plain_text as graceui-sys zeroed it") {
    fake::Grace g;
    g.caps.erase(std::find(g.caps.begin(), g.caps.end(), "plain-text"));  // 0.2.61's
    REQUIRE(std::find(g.caps.begin(), g.caps.end(), "plain-text") == g.caps.end());
    g.plain_text = 1;  // the fake writes it only with the cap, as GraceUI does
    Report r;
    std::vector<std::string> asked;
    auto o = connect(g, options(true, true, &asked), r);
    REQUIRE(o != nullptr);
    CHECK_FALSE(r.surfaces.plain_cap);
    CHECK(r.surfaces.type == surfaces::Type::Serif);
    CHECK(asked == std::vector<std::string>{"fonts\\EBGaramond-Regular.ttf", "fonts\\NotoSans-Regular.ttf",
                                            "fonts\\EBGaramond-Italic.ttf", "fonts\\NotoSans-SemiBold.ttf",
                                            "fonts\\EBGaramond-SemiBold.ttf"});
    CHECK(g.faces.size() == 7);
    // Its display events say nothing of Plain text either: nothing is noted.
    g.warm_up();
    g.set_plain_text(false);
    g.set_plain_text(true);
    (void)o->step(status(), nullptr, nullptr, 10'000);
    CHECK(o->surfaces()->plain_text_changes() == 0);
  }
  SUBCASE("with the cap, Plain text off") {
    fake::Grace g;
    Report r;
    std::vector<std::string> asked;
    auto o = connect(g, options(true, true, &asked), r);
    REQUIRE(o != nullptr);
    CHECK(r.surfaces.plain_cap);
    CHECK(r.surfaces.type == surfaces::Type::Serif);
    // Noto Sans SemiBold for the box's names alone (proposal 0012 §3.2): no name line at its 20 px.
    CHECK(std::count(asked.begin(), asked.end(), "fonts\\NotoSans-SemiBold.ttf") == 1);
    CHECK(g.faces.size() == 7);
    for (const fake::Face& f : g.faces) CHECK(f.pixel_height != 20);
  }
}

TEST_CASE("chat: Plain text changed in the session: noted, and no face registered or read until the next launch") {
  for (const bool at_launch : {false, true}) {
    CAPTURE(at_launch);
    fake::Grace g;
    g.plain_text = at_launch ? 1 : 0;
    Report r;
    std::vector<std::string> asked;
    auto o = connect(g, options(true, true, &asked), r);
    REQUIRE(o != nullptr);
    const surfaces::Type type = at_launch ? surfaces::Type::Plain : surfaces::Type::Serif;
    REQUIRE(r.surfaces.type == type);
    const std::size_t files = asked.size();
    g.warm_up();  // its display event holds the same Plain text: no change
    (void)o->step(status(), nullptr, nullptr, 10'000);
    const Surfaces& sf = *o->surfaces();
    CHECK(sf.plain_text_changes() == 0);
    g.set_plain_text(!at_launch);  // the player turns it over in GraceUI › Menu
    (void)o->step(status(), nullptr, nullptr, 10'100);
    CHECK(sf.plain_text_changes() == 1);
    CHECK(sf.plain_text_now() == !at_launch);
    CHECK(sf.type() == type);  // the faces chosen at connect stay
    CHECK(g.faces.size() == 7);
    CHECK(g.faces_too_late == 0);  // nothing even asked for after warm-up (invariant 11)
    CHECK(g.textures.size() == 1);
    CHECK(asked.size() == files);
    // Drawn as before, from the same faces.
    proto::UiModel m;
    m.page = speech(0);
    CHECK(find<proto::UiEvent::PageShown>(o->show(m, 10'200)).has_value());
    CHECK(g.refused_lists == 0);
    CHECK(g.submits >= 1);
    g.set_plain_text(at_launch);  // and back: one more change, the faces as they were
    (void)o->step(status(), nullptr, nullptr, 10'300);
    CHECK(sf.plain_text_changes() == 2);
    CHECK(sf.plain_text_now() == at_launch);
    CHECK(g.faces.size() == 7);
  }
}

TEST_CASE("chat: older GraceUIs: no chord without the cap, and no surfaces without the holder's events") {
  fake::Grace g;
  g.caps = {"notices", "panels", "textures", "faces", "input", "world-state", "hotkeys", "holder-events", "display"};
  Report r;
  auto o = connect(g, options(), r);
  REQUIRE(o->surfaces() != nullptr);
  CHECK(std::string(r.surfaces.chord) == "no_cap");
  CHECK(g.hotkeys[0].chord == 0);
  CHECK_FALSE(r.surfaces.wake);
  CHECK(o->wake() == nullptr);
  CHECK(o->surfaces()->key_words() == "B");  // no describe_hotkey: the default (O153)
  fake::Grace h;
  h.caps = {"notices", "panels", "textures", "faces", "input", "world-state", "hotkeys", "display"};
  auto p = connect(h, options(), r);
  CHECK(p->surfaces() == nullptr);
  CHECK(std::string(r.surfaces.state) == "no_caps");
}

TEST_CASE("chat: the talk key opens the box: its panel shown, then input asked for with the holder's events") {
  Session s;
  s.g.press("talk");
  const auto ev = s.poll();
  REQUIRE(ev.size() == 1);
  CHECK(std::get<proto::UiEvent::OpenChat>(ev[0].event).via == proto::OpenVia::TalkKey);
  CHECK(s.show(open_box()).empty());
  REQUIRE(s.g.holding);
  const fake::Panel* box = s.g.holder();
  REQUIRE(box != nullptr);
  CHECK(box->shown);
  CHECK(box->lists == 1);  // its list before it showed
  CHECK((box->desc.flags & GRACEUI_PANEL_TAKES_INPUT) != 0);
  CHECK(s.g.last_request.kind == GRACEUI_HOLDER_PANEL);
  CHECK(s.g.last_request.flags == GRACEUI_INPUT_EVENTS);
  CHECK(s.g.last_request.wants == (GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD));  // not the mouse (O113)
  CHECK(s.g.refused_lists == 0);
  // The open's times, for the latency the log reports.
  const auto opened = s.o->surfaces()->take_opened();
  REQUIRE(opened);
  CHECK(opened->pressed == s.now);
  CHECK(opened->submitted == s.now);
  // The caret set on the box's panel for the IME.
  REQUIRE_FALSE(s.g.carets.empty());
  CHECK(s.g.carets.back().panel == s.g.holder_panel);
  CHECK(s.g.carets.back().height > 0);
  // Hotkeys are silent while the box holds input: B types.
  s.g.press("talk");
  CHECK(s.poll().empty());
}

TEST_CASE("chat: typing: the talk key's character swallowed, the caret moves, Enter sends and empties the line") {
  Session s;
  s.open();
  const std::size_t carets = s.g.carets.size();
  s.g.type("b");  // the B that opened the box, as its WM_CHAR follows
  s.now += 20;
  CHECK(s.poll().empty());
  CHECK(s.o->surfaces()->counts().swallowed == 1);
  s.g.type("Hello there");
  s.now += 30;
  CHECK(s.poll().empty());
  s.now += 100;
  CHECK(s.show(open_box()).empty());
  CHECK(s.g.carets.size() > carets);  // the caret moved with the text
  CHECK(s.g.carets.back().x > s.g.carets[carets - 1].x);
  // Backspace twice, by key, through the box's own Dear ImGui.
  s.g.key(0x08, true);
  s.g.key(0x08, false);
  s.g.key(0x08, true);
  s.g.key(0x08, false);
  s.g.key(0x0D, true);
  s.now += 40;
  const auto ev = s.poll();
  auto sent = find<proto::UiEvent::Submit>(ev);
  REQUIRE(sent);
  CHECK(sent->text == "Hello the");
  CHECK(sent->leaves);  // the box goes with it (chat.stay off): the core's word, which the model brings
  // The line emptied: Enter again sends nothing.
  s.g.key(0x0D, false);
  s.g.key(0x0D, true);
  CHECK(!find<proto::UiEvent::Submit>(s.poll()).has_value());
  // The pad's A sends too.
  s.g.type("Yes");
  s.g.pad(0x1000, true);
  auto pad = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(pad);
  CHECK(pad->text == "Yes");
  CHECK(pad->leaves);
  // chat.stay on: the box stays.
  surfaces::BoxStyle stays;
  stays.stay = true;
  s.o->surfaces()->style(stays);
  s.g.type("More");
  s.g.pad(0x1000, false);
  s.g.pad(0x1000, true);
  pad = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(pad);
  CHECK_FALSE(pad->leaves);
  // Shut by the model: the input goes back to the game at once, with nothing in the line.
  proto::UiModel gone = open_box();
  gone.chat.view = proto::BoxView::Closed;
  s.now += 40;
  const auto shut = find<proto::UiEvent::Close>(s.show(gone));
  REQUIRE(shut);
  CHECK(shut->reason == proto::CloseReason::Shut);
  CHECK(shut->draft.empty());
}

TEST_CASE("chat: a line being written is told at most every ten seconds, the last change with it (NPC §5.7)") {
  Session s;
  s.open();
  const auto told = [&](std::uint64_t wait) {
    s.now += wait;
    auto ev = s.poll();
    for (auto& e : s.show(open_box())) ev.push_back(std::move(e));
    return find<proto::UiEvent::Typing>(ev).has_value();
  };
  CHECK_FALSE(told(20000));  // open, and nothing written
  s.g.type("Is ");
  CHECK(told(30));
  s.g.type("it ");
  CHECK_FALSE(told(30));
  CHECK_FALSE(told(5000));
  CHECK(told(5000));  // the last change is told too, though nothing came after it
  CHECK_FALSE(told(60000));
  s.g.type("far?");
  CHECK(told(30));
}

TEST_CASE("chat: the history scrolled by PgUp, PgDn, End and the pad, drawn again each time; sending returns to the "
          "latest") {
  // Proposal 0012 §3.4: twenty one-row lines in six rows.
  Session s;
  s.g.press("talk");
  (void)s.poll();
  proto::UiModel m = open_box();
  for (int i = 0; i < 20; ++i) m.chat.history.push_back({proto::HistoryLine::Who::Npc, "Lantern-Keeper", "Hm.", false});
  REQUIRE(s.show(m).empty());
  REQUIRE(s.g.holding);
  const Surfaces& sf = *s.o->surfaces();
  CHECK(sf.history().total == 20);
  CHECK(sf.history().shown == 6);
  CHECK(sf.history().back == 0);
  const fake::Panel* box = s.g.holder();
  REQUIRE(box != nullptr);
  // Each move, then a show some frames later: drawn again.
  const auto moved = [&](const auto& press, std::size_t back) {
    const std::uint64_t lists = box->lists;
    press();
    s.now += 100;
    CHECK(s.poll().empty());
    CHECK(sf.history().back == back);
    CHECK(s.show(m).empty());
    CHECK(box->lists == lists + 1);
  };
  moved([&] { s.g.key(0x21, true); }, 5);                     // PgUp: a page, the rows less one
  moved([&] { s.g.key(0x21, true, true); }, 10);              // held, it repeats
  moved([&] { s.g.key(0x21, true, true); }, 14);              // as far as it goes
  s.g.key(0x21, false);
  moved([&] { s.g.pad(0x0002, true); s.g.pad(0x0002, false); }, 13);  // the D-pad's down: a row
  moved([&] { s.g.pad(0x0200, true); s.g.pad(0x0200, false); }, 8);   // RB: a page later
  moved([&] { s.g.pad(0x0100, true); s.g.pad(0x0100, false); }, 13);  // LB: a page earlier
  moved([&] { s.g.key(0x22, true); s.g.key(0x22, false); }, 8);       // PgDn
  moved([&] { s.g.key(0x23, true); s.g.key(0x23, false); }, 0);       // End: the latest
  // At the latest a move that changes nothing draws nothing.
  const std::uint64_t lists = box->lists;
  s.g.key(0x22, true);
  s.g.key(0x22, false);
  s.now += 100;
  CHECK(s.poll().empty());
  CHECK(s.show(m).empty());
  CHECK(box->lists == lists);
  // A line that comes while scrolled back leaves the view where it is; sending returns to the latest.
  moved([&] { s.g.key(0x21, true); s.g.key(0x21, false); }, 5);
  m.chat.history.push_back({proto::HistoryLine::Who::Npc, "Lantern-Keeper", "More.", false});
  s.now += 100;
  CHECK(s.show(m).empty());
  CHECK(sf.history().back == 6);
  s.g.type("Yes");
  s.g.key(0x0D, true);
  s.now += 40;
  CHECK(find<proto::UiEvent::Submit>(s.poll()).has_value());
  CHECK(sf.history().back == 0);
  // Opened again: at the latest.
  moved([&] { s.g.key(0x21, true); s.g.key(0x21, false); }, 5);
  s.g.key(0x1B, true);
  s.now += 40;
  (void)s.poll();
  proto::UiModel closed;
  CHECK(s.show(closed).empty());
  s.now += 2000;
  s.g.press("talk");
  (void)s.poll();
  CHECK(s.show(m).empty());
  CHECK(sf.history().back == 0);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: the lower third moved 16 px above the box while the box is up, and back when it closes") {
  // Proposal 0012 §3.1, moved in place (D350).
  Session s;
  const auto page = [&]() -> const fake::Panel* {
    for (const auto& [id, p] : s.g.panels) {
      if (p.desc.layer == GRACEUI_LAYER_HUD && p.desc.anchor == GRACEUI_ANCHOR_BOTTOM) return &p;
    }
    return nullptr;
  };
  proto::UiModel m;
  m.page = speech(0);
  CHECK(find<proto::UiEvent::PageShown>(s.show(m)).has_value());
  REQUIRE(page() != nullptr);
  const float base = page()->desc.y;
  CHECK(base == doctest::Approx(216));
  s.g.press("talk");
  (void)s.poll();
  s.now += 100;
  proto::UiModel open = open_box();
  open.page = speech(0);
  CHECK(s.show(open).empty());
  REQUIRE(s.g.holder() != nullptr);
  const GraceUiPanelDesc box = s.g.holder()->desc;
  REQUIRE(page() != nullptr);
  CHECK(page()->desc.y == doctest::Approx(box.y + box.height + 16));
  const std::uint64_t calls = s.g.bounds_calls;
  s.now += 100;
  CHECK(s.show(open).empty());
  CHECK(s.g.bounds_calls == calls);  // asked once for its place
  // Closed: back where it was.
  s.g.key(0x1B, true);
  s.now += 40;
  (void)s.poll();
  s.now += 100;
  (void)s.show(m);
  CHECK(page()->desc.y == doctest::Approx(base));
  CHECK(s.g.bounds_refused == 0);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: the portrait beside the box comes with the first words, moves with it and goes with it (O243)") {
  Session s;
  const auto picture = [&]() -> const fake::Panel* {
    const auto it = s.g.panels.find(s.o->surfaces()->portrait_panel());
    return it == s.g.panels.end() ? nullptr : &it->second;
  };
  const auto left_of = [&](const GraceUiPanelDesc& p) { return std::floor((1920 - p.width) * 0.5f) + p.x; };
  s.g.press("talk");
  (void)s.poll();
  s.now += 100;
  proto::UiModel m = open_box();
  (void)s.show(m);
  REQUIRE(s.g.holder() != nullptr);
  // A picture ready, and no word yet: none beside the box. Another's words bring none either.
  s.o->surfaces()->portrait(s.g.picture());
  s.now += 100;
  (void)s.show(m);
  CHECK(s.o->surfaces()->portrait_panel() == 0);
  m.page = speech(0);
  m.page->speaker = "Another";
  s.now += 100;
  (void)s.show(m);
  CHECK(s.o->surfaces()->portrait_panel() == 0);
  // Their first words: beside the box on its right, as high as it is, taking no input.
  m.page->speaker = m.chat.partner;
  s.now += 100;
  (void)s.show(m);
  REQUIRE(picture() != nullptr);
  CHECK(picture()->shown);
  const GraceUiPanelDesc box = s.g.holder()->desc;
  CHECK(picture()->desc.height == box.height);
  CHECK(left_of(picture()->desc) == doctest::Approx(left_of(box) + box.width + kBoxGap));
  CHECK((picture()->desc.flags & GRACEUI_PANEL_TAKES_INPUT) == 0);
  // Its strength rises over 240 ms, then no list more is sent while nothing changes.
  for (int i = 0; i < 4; ++i) {
    s.now += 100;
    (void)s.show(m);
  }
  const std::uint64_t whole = picture()->lists;
  s.now += 100;
  (void)s.show(m);
  CHECK(picture()->lists == whole);
  // Their words gone: still there, weaker.
  m.page.reset();
  for (int i = 0; i < 4; ++i) {
    s.now += 100;
    (void)s.show(m);
  }
  CHECK(picture()->shown);
  CHECK(picture()->lists > whole);
  // The box moved to the screen's right edge: the portrait on its left, by its bounds.
  surfaces::BoxStyle right;
  right.attach_x = surfaces::AttachX::Right;
  s.o->surfaces()->style(right);
  s.now += 100;
  (void)s.show(m);
  CHECK(left_of(picture()->desc) + picture()->desc.width ==
        doctest::Approx(1920 - s.g.holder()->desc.width - kBoxGap));
  // Closed by the game's danger: gone with the box in the same show, and not back before new words.
  s.now += 100;
  (void)s.show(proto::UiModel{});
  CHECK_FALSE(picture()->shown);
  CHECK(s.g.refused_lists == 0);
  CHECK(s.g.bounds_refused == 0);
  // No picture: the talk has none.
  Session n;
  n.open();
  proto::UiModel w = open_box();
  w.page = speech(0);
  w.page->speaker = w.chat.partner;
  n.now += 100;
  (void)n.show(w);
  CHECK(n.o->surfaces()->portrait_panel() == 0);
}

// The screen beside somebody (proposal 0024 §4), with a GraceUI that can stand one in the world.
TEST_CASE("chat: what somebody can be asked stands beside them when the player wants it, and only with a place") {
  using beside::When;
  Session s(Session::Extra{{"world-panels", "list-panels", "hotkey-release", "hotkey-pause"}});
  REQUIRE(s.g.hotkeys.size() == 3);
  CHECK(s.g.hotkeys[2].action == "their-menu");
  CHECK(s.g.hotkeys[2].key == 0x4E);  // N
  beside::Stand stand;
  s.o->surfaces()->stand(&stand);
  REQUIRE(s.o->surfaces()->beside_works());
  s.o->surfaces()->keys(true);
  const auto screen = [&]() -> const fake::Panel* {
    const auto it = s.g.panels.find(s.o->surfaces()->beside_panel());
    return it == s.g.panels.end() ? nullptr : &it->second;
  };
  const auto up = [&] { return screen() != nullptr && screen()->shown; };

  proto::RenderFeed feed;
  feed.seq = 1;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1.5f, -4, 1};
  feed.fov_rad = 0.8f;
  feed.camera_ok = true;
  feed.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{0x500};
  h.present = true;
  h.pos = {0.5f, 0, 2};
  REQUIRE(feed.heads.try_push_back(h));
  const auto show = [&](const proto::UiModel& m) {
    s.now += 100;
    (void)s.o->surfaces()->show(m, s.now, barks::Camera{&feed, s.now, true});
  };

  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps", "Ask after the ford"}};
  show(m);
  CHECK(screen() == nullptr);  // near them, and no key: nothing, and no panel made for it
  // Its key: the list, a place, and then the screen, which never lay on the display. Letting go of it changes nothing.
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  s.g.let_go("their-menu");
  (void)s.poll();
  show(m);
  REQUIRE(up());
  REQUIRE(screen()->place);
  CHECK(screen()->place->beside[2] == 2.0f);
  CHECK(screen()->list.find("Ask after the ford") != std::string::npos);
  CHECK(screen()->lists_given == 1);
  show(m);
  CHECK(screen()->lists_given == 1);  // the same words are given once
  // From then on the reader's thread moves it, with each feed.
  feed.seq = 2;
  feed.heads[0].pos[2] = 2.5f;
  stand.frame(feed);
  CHECK(screen()->place->beside[2] == 2.5f);
  // The game's own menu over it: gone for as long, and there again after it.
  m.person->covered = true;
  show(m);
  CHECK_FALSE(up());
  m.person->covered = false;
  show(m);
  CHECK(up());
  // The key again: gone, and no place given any more.
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  CHECK_FALSE(up());
  feed.seq = 3;
  feed.heads[0].pos[2] = 3.0f;
  stand.frame(feed);
  CHECK(screen()->place->beside[2] == 2.5f);

  // A talk with them brings it no more than it takes it away: the chat box is another thing (the owner, 2027-01-02).
  m.person->talking = true;
  show(m);
  CHECK_FALSE(up());
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  CHECK(up());
  m.person->talking = false;
  m.person->entries.pop_back();
  show(m);
  CHECK(up());  // and what has changed on the list is given
  CHECK(screen()->list.find("Ask after the ford") == std::string::npos);
  s.o->surfaces()->beside(When::Never);
  show(m);
  CHECK_FALSE(up());
  // Whenever the game offers a talk with them. But put away is put away, until they were gone for a while.
  s.o->surfaces()->beside(When::Near);
  s.g.press("their-menu");  // as it stood, by the key: shown, and put away
  (void)s.poll();
  show(m);
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  CHECK_FALSE(up());
  m.person->at_hand = true;
  show(m);
  CHECK_FALSE(up());
  const proto::UiModel there = std::exchange(m, {});
  for (int i = 0; i < 31; ++i) show(m);
  m = there;
  show(m);
  CHECK(up());
  m.person.reset();  // walked away
  show(m);
  CHECK_FALSE(up());

  // Nobody to stand beside in the feed: no screen, until there is.
  m.person = proto::PersonMenu{proto::ChrHandle{0x501}, "Ferry guard", {"Pay the toll"}, true};
  show(m);
  CHECK_FALSE(up());
  feed.heads[0].handle = proto::ChrHandle{0x501};
  feed.seq = 4;
  show(m);
  CHECK(up());
  CHECK(s.g.refused_lists == 0);
}

// The goods on the same screen (proposal 0024 §6): their list in the entries' place, and the input while they show.
TEST_CASE("chat: the goods stand where the entries stood, with the input, until they are put away") {
  Session s(Session::Extra{{"world-panels", "list-panels", "list-pictures", "hotkey-release", "hotkey-pause"}});
  beside::Stand stand;
  auto& sf = *s.o->surfaces();
  sf.stand(&stand);
  sf.beside(beside::When::Near);
  REQUIRE(sf.goods_work());
  sf.keys(true);
  std::vector<std::string> tabs;
  sf.on_goods_tab([&](std::string_view id) { tabs.emplace_back(id); });
  proto::RenderFeed feed;
  feed.seq = 1;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1.5f, -4, 1};
  feed.fov_rad = 0.8f;
  feed.camera_ok = feed.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{0x500};
  h.present = true;
  h.pos = {0.5f, 0, 2};
  REQUIRE(feed.heads.try_push_back(h));
  const auto show = [&](const proto::UiModel& m) {
    s.now += 300;
    return sf.show(m, s.now, barks::Camera{&feed, s.now, true});
  };
  const auto list = [&]() -> std::string {
    const auto it = s.g.panels.find(sf.beside_panel());
    return it == s.g.panels.end() || !it->second.shown ? std::string("none") : it->second.list;
  };
  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps"}, true, true};
  (void)show(m);
  CHECK(list().find("See the lamps") != std::string::npos);
  CHECK_FALSE(s.g.holding);  // it is only looked at

  // Asked for, and not read yet: the entries stay. Then the pictures, the goods, and the input for them.
  m.person->open = 1;
  (void)show(m);
  CHECK(list().find("See the lamps") != std::string::npos);
  std::vector<unsigned char> pixels(32 * 16 * 4);
  GraceUiPictureSheet sheet{};
  sheet.size = sizeof sheet;
  sheet.width = 32;
  sheet.height = 16;
  sheet.row_bytes = 32 * 4;
  sheet.cell_width = sheet.cell_height = 16;
  sheet.pixels = pixels.data();
  CHECK(sf.goods_pictures(&sheet));
  sf.goods(R"({"title":"Lantern-Keeper","layout":"grid","rows":[{"id":"g1","label":"Brass lamp","picture":1}]})");
  (void)show(m);
  (void)show(m);
  CHECK(list().find("Brass lamp") != std::string::npos);
  CHECK(sf.goods_shown());
  CHECK(s.g.holding);
  CHECK(s.g.holder_panel == sf.beside_panel());
  s.g.choose(GRACEUI_LIST_TAB, "tools");
  s.g.choose(GRACEUI_LIST_ROW, "g1");  // looked at only: nothing is bought here
  CHECK_FALSE(find<proto::UiEvent::PutAway>(s.poll()));
  CHECK(tabs == std::vector<std::string>{"tools"});
  // Escape: told once, and the input is the game's again at once.
  s.g.choose(GRACEUI_LIST_BACK, "");
  CHECK(find<proto::UiEvent::PutAway>(s.poll()));
  CHECK_FALSE(s.g.holding);
  CHECK_FALSE(find<proto::UiEvent::PutAway>(s.poll()));  // the end of a hold that was given back is no second word
  m.person->open.reset();
  (void)show(m);
  CHECK(list().find("See the lamps") != std::string::npos);
  CHECK(sf.goods_pictures(nullptr));
  CHECK_FALSE(s.g.sheet_there);

  // Danger takes the input from them: they are put away as well.
  m.person->open = 1;
  (void)show(m);
  (void)show(m);
  REQUIRE(s.g.holding);
  s.g.end_input(GRACEUI_CLOSED_DANGER);
  CHECK(find<proto::UiEvent::PutAway>(s.poll()));

  // Its own key puts the goods away with the screen, and shows the entries the next time.
  (void)show(m);
  (void)show(m);
  REQUIRE(sf.goods_shown());
  s.g.press("their-menu");
  CHECK(find<proto::UiEvent::PutAway>(s.poll()));
  m.person->open.reset();
  (void)show(m);
  CHECK(list() == "none");
  CHECK_FALSE(s.g.holding);
  s.g.press("their-menu");
  CHECK_FALSE(find<proto::UiEvent::PutAway>(s.poll()));
  (void)show(m);
  CHECK(list().find("See the lamps") != std::string::npos);
  m.person->open = 1;

  // Somebody else has the input: they show, and ask again until it is theirs.
  s.g.input_answer = GRACEUI_INPUT_REFUSED;
  (void)show(m);
  CHECK(sf.goods_shown());
  CHECK_FALSE(s.g.holding);
  s.g.input_answer = GRACEUI_INPUT_GRANTED;
  (void)show(m);
  CHECK(s.g.holding);
  // Walked away from: gone, and the input with them.
  m.person.reset();
  (void)show(m);
  CHECK(list() == "none");
  CHECK_FALSE(s.g.holding);
}

// With GraceUI 0.2.201 (the owner, 2027-01-01): a button that leads to the game's own page of the goods where EldenNet
// may open it, and the camera while the right mouse button is held.
TEST_CASE("chat: the goods have a button where the game's page may be opened, and the camera turns meanwhile") {
  Session s(Session::Extra{
      {"world-panels", "list-panels", "list-pictures", "hotkey-release", "hotkey-pause", "list-press", "input-look"}});
  beside::Stand stand;
  auto& sf = *s.o->surfaces();
  sf.stand(&stand);
  sf.beside(beside::When::Near);
  sf.keys(true);
  proto::RenderFeed feed;
  feed.seq = 1;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1.5f, -4, 1};
  feed.fov_rad = 0.8f;
  feed.camera_ok = feed.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{0x500};
  h.present = true;
  h.pos = {0.5f, 0, 2};
  REQUIRE(feed.heads.try_push_back(h));
  const auto show = [&](const proto::UiModel& m) {
    for (int i = 0; i < 2; ++i) {
      s.now += 300;
      (void)sf.show(m, s.now, barks::Camera{&feed, s.now, true});
    }
  };
  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps"}, true, true};
  m.person->open = 1;
  sf.goods(R"({"choose":false,"layout":"grid","rows":[{"id":"g7","label":"Brass lamp"}],"title":"Lantern-Keeper"})");
  show(m);
  const auto list = [&] { return nlohmann::json::parse(s.g.panels.at(sf.beside_panel()).list); };
  CHECK(list()["choose"] == false);  // the game's page is not EldenNet's to open: to look at alone
  CHECK_FALSE(list().contains("press"));
  m.person->way_in = true;
  show(m);
  CHECK(list()["press"] == "Buy in the shop");
  REQUIRE(s.g.holding);
  CHECK((s.g.last_request.flags & GRACEUI_INPUT_LOOK) != 0);
  s.g.choose(GRACEUI_LIST_ROW, "g7");
  const auto buy = find<proto::UiEvent::Buy>(s.poll());
  REQUIRE(buy);
  CHECK(buy->ware == 7);
  CHECK(sf.beside_holds() == kKeysMousePad);  // the goods stay until the page has opened
  // The camera: told by GraceUI, and nothing of it is a press.
  CHECK(sf.counts().looks == 0);
  s.g.look(true);
  s.g.look(false);
  CHECK(s.poll().empty());
  CHECK(sf.counts().looks == 1);
  CHECK(sf.beside_holds() == kKeysMousePad);
}

// The owner: "when the floating NPC menu is up, mouse cursor is also on screen and can click on the choice."
TEST_CASE("chat: the mouse chooses on the screen beside somebody, and the keys stay the game's") {
  Session s(Session::Extra{{"world-panels", "list-panels", "list-pictures", "hotkey-release", "hotkey-pause",
                            "list-press", "input-look", "pointer-list"}},
            0, true, true);
  beside::Stand stand;
  auto& sf = *s.o->surfaces();
  sf.stand(&stand);
  sf.beside(beside::When::Near);
  sf.keys(true);
  proto::RenderFeed feed;
  feed.seq = 1;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1.5f, -4, 1};
  feed.fov_rad = 0.8f;
  feed.camera_ok = feed.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{0x500};
  h.present = true;
  h.pos = {0.5f, 0, 2};
  REQUIRE(feed.heads.try_push_back(h));
  const auto show = [&](const proto::UiModel& m) {
    for (int i = 0; i < 2; ++i) {
      s.now += 300;
      (void)sf.show(m, s.now, barks::Camera{&feed, s.now, true});
    }
  };
  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps", "Sell"}, true, true};
  show(m);
  REQUIRE(s.g.holding);
  CHECK(s.g.holder_panel == sf.beside_panel());
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);
  CHECK((s.g.last_request.flags & GRACEUI_INPUT_LOOK) != 0);  // the right button turns the camera all the while
  CHECK(sf.beside_holds() == GRACEUI_WANT_MOUSE);

  s.g.choose(GRACEUI_LIST_ROW, "e1");
  const auto ask = find<proto::UiEvent::Ask>(s.poll());
  REQUIRE(ask);
  CHECK(ask->body == proto::ChrHandle{0x500});
  CHECK(ask->words == "Sell");
  for (const char* no : {"e2", "e", "g1"}) {
    CAPTURE(std::string(no));
    s.g.choose(GRACEUI_LIST_ROW, no);
    CHECK_FALSE(find<proto::UiEvent::Ask>(s.poll()));
  }

  // While the game's own page is opened for it, and while goods are on it, the keys as well; then the mouse again. The
  // hold is one and the same.
  const std::uint32_t changes = s.g.wants_changes;
  m.person->leads = true;
  show(m);
  CHECK(s.g.holder_wants == kKeysMousePad);
  m.person->leads = false;
  show(m);
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);
  m.person->open = 1;
  sf.goods(R"({"layout":"grid","rows":[{"id":"g7","label":"Brass lamp"}],"title":"Lantern-Keeper"})");
  show(m);
  CHECK(s.g.holder_wants == kKeysMousePad);
  CHECK(s.g.wants_changes == changes + 3);
  CHECK(s.g.holding);

  // Behind another window the goods stay, and have the input again; danger puts them away.
  s.g.end_input(GRACEUI_CLOSED_FOCUS_LOST);
  CHECK_FALSE(find<proto::UiEvent::PutAway>(s.poll()));
  CHECK(sf.beside_holds() == 0);
  show(m);
  CHECK(sf.goods_shown());
  CHECK(s.g.holder_wants == kKeysMousePad);
  // So they do where the camera has looked elsewhere for as long as GraceUI lets a hold stand unseen.
  s.g.end_input(GRACEUI_CLOSED_NO_RENDER);
  CHECK_FALSE(find<proto::UiEvent::PutAway>(s.poll()));
  show(m);
  CHECK(sf.goods_shown());
  CHECK(s.g.holder_wants == kKeysMousePad);
  s.g.end_input(GRACEUI_CLOSED_DANGER);
  CHECK(find<proto::UiEvent::PutAway>(s.poll()));
  m.person->open.reset();
  show(m);
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);

  // A fight puts the screen away, and what was asked for with it: where it stands by its key alone, it takes nothing
  // once the fight is over, until the key is pressed again.
  sf.beside(beside::When::Key);
  show(m);
  CHECK_FALSE(s.g.holding);
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  REQUIRE(s.g.holding);
  m.person->fight = true;
  show(m);
  CHECK_FALSE(s.g.holding);
  m.person->fight = false;
  (void)s.poll();
  show(m);
  CHECK_FALSE(s.g.holding);
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  CHECK(s.g.holding);
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);
  sf.beside(beside::When::Near);
  show(m);

  // The player's own way out of any hold: the screen goes, or the mouse would be taken again at once.
  s.g.end_input(GRACEUI_CLOSED_PLAYER);
  CHECK(s.poll().empty());
  show(m);
  CHECK_FALSE(s.g.panels.at(sf.beside_panel()).shown);
  CHECK_FALSE(s.g.holding);
  s.g.press("their-menu");
  (void)s.poll();
  show(m);
  CHECK(s.g.panels.at(sf.beside_panel()).shown);
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);

  // Gone with the person, and the mouse with it.
  m.person.reset();
  show(m);
  CHECK_FALSE(s.g.holding);
}

// "if the chatbox is also open, still allow mouse cursor to click on floating NPC menu."
TEST_CASE(
    "chat: the mouse chooses beside somebody while the chat box is open, and one hold goes from one to the other") {
  Session s(Session::Extra{{"world-panels", "list-panels", "list-pictures", "hotkey-release", "hotkey-pause",
                            "list-press", "input-look", "pointer-list"}},
            0, true, true);
  beside::Stand stand;
  auto& sf = *s.o->surfaces();
  sf.stand(&stand);
  sf.beside(beside::When::Near);
  sf.keys(true);
  proto::RenderFeed feed;
  feed.seq = 1;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1.5f, -4, 1};
  feed.fov_rad = 0.8f;
  feed.camera_ok = feed.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{0x500};
  h.present = true;
  h.pos = {0.5f, 0, 2};
  REQUIRE(feed.heads.try_push_back(h));
  const auto show = [&](const proto::UiModel& m) {
    std::vector<proto::UiEvent> out;
    for (int i = 0; i < 2; ++i) {
      s.now += 300;
      for (auto& e : sf.show(m, s.now, barks::Camera{&feed, s.now, true})) out.push_back(std::move(e));
    }
    return out;
  };
  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps", "Sell"}, true, true};
  (void)show(m);
  REQUIRE(s.g.holding);
  CHECK(s.g.pointer_list == sf.beside_panel());
  const std::uint32_t hold = s.g.generation;
  s.g.press("talk");
  REQUIRE(find<proto::UiEvent::OpenChat>(s.poll()));
  proto::UiModel both = open_box();
  both.person = m.person;
  CHECK(show(both).empty());
  REQUIRE(s.g.holder() != nullptr);
  CHECK(s.g.holder_panel != sf.beside_panel());
  CHECK(s.g.holder_wants == kKeysMousePad);
  CHECK(s.g.generation == hold);  // one and the same: the mouse was never the game's in between
  CHECK(sf.beside_holds() == 0);
  // A press is the screen's own affair: the box stays as it is, with what is typed in it.
  s.g.type("And the");
  s.g.click_beside("e0");
  const std::vector<proto::UiEvent> got = s.poll();
  CHECK_FALSE(find<proto::UiEvent::Submit>(got));
  const auto ask = find<proto::UiEvent::Ask>(got);
  REQUIRE(ask);
  CHECK(ask->words == "See the lamps");

  // Written and left with Escape: back to the screen, with the mouse alone.
  s.g.type(" ferry");
  s.g.key(VK_ESCAPE, true);
  const auto shut = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(shut);
  CHECK(shut->draft == "And the ferry");
  CHECK(s.g.holder_panel == sf.beside_panel());
  CHECK(s.g.holder_wants == GRACEUI_WANT_MOUSE);
  (void)show(m);
  CHECK(s.g.generation == hold);
  CHECK(sf.beside_holds() == GRACEUI_WANT_MOUSE);
  // The end of that hold is the screen's, once.
  s.g.end_input(GRACEUI_CLOSED_MENU_KEY);
  CHECK(s.poll().empty());
  CHECK(sf.beside_holds() == 0);

  // The box opened again and its talk over with the person gone: nothing is held on to.
  (void)show(m);
  s.g.press("talk");
  (void)s.poll();
  (void)show(both);
  REQUIRE(s.g.holder_wants == kKeysMousePad);
  both.chat.view = proto::BoxView::Closed;
  both.person.reset();
  (void)show(both);
  CHECK_FALSE(s.g.holding);
}

TEST_CASE("chat: a GraceUI that can't stand a panel in the world is asked for none, and has no key for it") {
  Session s;
  CHECK(s.g.hotkeys.size() == 2);
  beside::Stand stand;
  s.o->surfaces()->stand(&stand);
  CHECK_FALSE(s.o->surfaces()->beside_works());
  s.o->surfaces()->beside(beside::When::Near);
  proto::UiModel m;
  m.person = proto::PersonMenu{proto::ChrHandle{0x500}, "Lantern-Keeper", {"See the lamps"}, true, true};
  s.now += 100;
  (void)s.show(m);
  CHECK(s.o->surfaces()->beside_panel() == 0);
}

TEST_CASE("chat: with the box gone as the line is sent, the portrait stands beside the words and goes with them (O243, O253)") {
  Session s;
  const auto picture = [&]() -> const fake::Panel* {
    const auto it = s.g.panels.find(s.o->surfaces()->portrait_panel());
    return it == s.g.panels.end() ? nullptr : &it->second;
  };
  const auto up = [&] { return picture() != nullptr && picture()->shown; };
  const auto left_of = [&](const GraceUiPanelDesc& p) { return std::floor((1920 - p.width) * 0.5f) + p.x; };
  const auto show = [&](const proto::UiModel& m, int n = 1) {
    for (int i = 0; i < n; ++i) {
      s.now += 100;
      (void)s.show(m);
    }
  };
  s.g.press("talk");
  (void)s.poll();
  proto::UiModel m = open_box();
  m.chat.portrait = "lantern_keeper";
  s.o->surfaces()->portrait(s.g.picture());
  show(m);
  REQUIRE(s.g.holder() != nullptr);
  const std::uint32_t asked = s.o->surfaces()->portrait_px();
  CHECK(asked > 0);
  // The line sent: the box leaves, and while the answer is on its way there is no picture. Its size stays asked for.
  m.chat.view = proto::BoxView::Closed;
  show(m, 2);
  CHECK_FALSE(up());
  CHECK(s.o->surfaces()->portrait_px() == asked);
  // Another's words bring none. Their own: right of the subtitles' block, 240 px high, its foot level with theirs.
  m.page = speech(0);
  m.page->speaker = "Another";
  show(m);
  CHECK_FALSE(up());
  m.page->speaker = m.chat.partner;
  show(m, 4);
  REQUIRE(up());
  const surfaces::Display hd{1920, 1080, 1.0f, 1.0f};
  const GraceUiPanelDesc block = surfaces::page_block(hd);
  CHECK(picture()->desc.height == 240.0f);
  CHECK(picture()->desc.y == block.y);
  CHECK(left_of(picture()->desc) == doctest::Approx(left_of(block) + block.width + 8));
  CHECK((picture()->desc.flags & GRACEUI_PANEL_TAKES_INPUT) == 0);
  // The words gone: it fades with them, and is gone after 240 ms.
  m.page.reset();
  show(m);
  CHECK(up());
  show(m, 3);
  CHECK_FALSE(up());
  // The box again in the same talk: they have spoken in it, so the picture is beside it, quiet, without new words.
  s.g.press("talk");
  (void)s.poll();
  m.chat.view = proto::BoxView::Open;
  show(m, 4);
  REQUIRE(up());
  CHECK(picture()->desc.y == s.g.holder()->desc.y);
  CHECK(left_of(picture()->desc) ==
        doctest::Approx(left_of(s.g.holder()->desc) + s.g.holder()->desc.width + kBoxGap));
  // Closed with no words up: at once.
  m.chat.view = proto::BoxView::Closed;
  show(m);
  CHECK_FALSE(up());
  // Words up, and danger ends it all: the model names nobody, and it is gone in the same show.
  m.page = speech(1);
  m.page->speaker = m.chat.partner;
  show(m, 3);
  REQUIRE(up());
  show(proto::UiModel{});
  CHECK_FALSE(up());
  // The words of one with no portrait: none.
  m.chat.portrait.clear();
  show(m, 3);
  CHECK_FALSE(up());
  CHECK(s.g.refused_lists == 0);
  CHECK(s.g.bounds_refused == 0);
}

TEST_CASE("chat: the portrait the model names is asked of GraceUI once for each box, at the box's size (O243; D434)") {
  Session s(0, true, true);  // the pointer, for the drag
  REQUIRE_FALSE(s.o->portraits());  // connected without the caps: as the case above, and nothing asked
  proto::UiModel m = open_box();
  m.chat.portrait = "lantern_keeper";
  m.chat.portrait_journey = 2;
  s.g.press("talk");
  (void)s.poll();
  s.now += 100;
  (void)s.show(m);
  CHECK(s.g.shown.empty());

  fake::Grace g;
  g.caps.emplace_back("pictures");
  g.caps.emplace_back("panel-picture");
  Report r;
  auto o = connect(g, options(), r);
  g.warm_up();
  std::uint64_t now = 10'000;
  const auto show = [&](const proto::UiModel& model) {
    now += 100;
    (void)o->step(status(), nullptr, nullptr, now);
    (void)o->show(model, now);
  };
  const auto drawn = [&] {
    const auto it = g.panels.find(o->surfaces()->portrait_panel());
    return it != g.panels.end() && it->second.shown;
  };
  REQUIRE(o->portraits());
  g.press("talk");
  show(m);
  REQUIRE(g.holder() != nullptr);
  // Asked once with the box, at the side the box gives it, and never each frame.
  REQUIRE(g.shown.size() == 1);
  CHECK(g.shown[0].first == "j2.p.lantern_keeper");
  CHECK(g.shown[0].second == static_cast<std::uint32_t>(g.holder()->desc.height) - kBoxGap);
  show(m);
  show(m);
  CHECK(g.shown.size() == 1);
  // Not ready yet: their words bring no empty frame. Ready: there with the next show, and the step says so.
  m.page = speech(0);
  show(m);
  CHECK_FALSE(drawn());
  g.picture_told(GRACEUI_PICTURE_READY, g.shown[0].second);
  now += 100;
  CHECK(o->step(status(), nullptr, nullptr, now).portrait == GRACEUI_PICTURE_READY);
  show(m);
  CHECK(drawn());
  CHECK(g.shown.size() == 1);
  // The player switched pictures off: gone at once, and not asked again while this box stands.
  g.picture_told(GRACEUI_PICTURE_GONE);
  show(m);
  CHECK_FALSE(drawn());
  CHECK(g.shown.size() == 1);
  // The box closed: let go. The next box asks again.
  show(proto::UiModel{});
  REQUIRE(g.shown.size() == 2);
  CHECK(g.shown[1].first.empty());
  show(m);
  REQUIRE(g.shown.size() == 3);
  CHECK(g.shown[2].first == "j2.p.lantern_keeper");
  // No picture of that key: the talk goes on without one.
  g.picture_told(GRACEUI_PICTURE_NOT_THERE);
  show(m);
  CHECK_FALSE(drawn());
  CHECK(g.shown.size() == 3);
  CHECK(g.refused_lists == 0);
}

TEST_CASE("chat: the line keeps NPC §8.5's limit, and the kept draft is typed on, never replaced") {
  Session s;
  s.g.press("talk");
  (void)s.poll();
  CHECK(s.show(open_box(1, "Where does")).empty());
  s.g.type(" it go");
  s.g.key(0x0D, true);
  s.now += 40;
  auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "Where does it go");
  proto::UiModel m = open_box();
  m.chat.max_chars = 5;
  m.chat.conv = 2;  // another conversation in the same box takes its draft
  m.chat.draft = "abc";
  CHECK(s.show(m).empty());
  s.g.type("defgh");
  s.g.key(0x0D, true);
  s.now += 40;
  sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "abcde");
}

TEST_CASE("chat: the box moves to another who hears, and the words being typed stay in it") {
  Session s;
  s.open();
  s.g.type("Is the ford safe?");
  s.g.key(0x0D, true);
  s.now += 40;
  REQUIRE(find<proto::UiEvent::Submit>(s.poll()));
  s.g.type("And the");  // typed on while the listener is picked and the page up plays out
  s.now += 40;
  (void)s.poll();
  std::string waited;
  SUBCASE("alone") {}
  SUBCASE("after a line that waited, which comes back in the box") { waited = "Will you mend my net?"; }
  CHECK(s.show(open_box(2, waited)).empty());
  s.g.type(" bridge?");
  s.g.key(0x0D, true);
  s.now += 40;
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == (waited.empty() ? "" : waited + " ") + "And the bridge?");
}

TEST_CASE("chat: Esc closes with its draft and gives input back; nothing of the box's input outlives it") {
  Session s;
  s.open();
  s.g.type("Half a line");
  s.g.key(0x1B, true);
  s.now += 30;
  const auto ev = s.poll();
  auto closed = find<proto::UiEvent::Close>(ev);
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Escape);
  CHECK(closed->draft == "Half a line");
  CHECK_FALSE(s.g.holding);
  CHECK(s.g.releases == 1);
  // The core closes the box: it hides, and no Shut follows (it was the player's Esc).
  proto::UiModel m = open_box();
  m.chat.view = proto::BoxView::Closed;
  CHECK(s.show(m).empty());
  for (const auto& [id, p] : s.g.panels) CHECK_FALSE(p.shown);
  // GraceUI's `released` end, and anything late, are passed over; the talk key opens it again.
  CHECK(s.poll().empty());
  s.g.press("talk");
  CHECK(find<proto::UiEvent::OpenChat>(s.poll()).has_value());
  CHECK(s.show(open_box(1, "Half a line")).empty());
  CHECK(s.g.holding);
}

TEST_CASE("chat: danger ends the holder and keeps the draft; the model's Shut keeps it too") {
  Session s;
  s.open();
  s.g.type("Wait for me");
  (void)s.poll();  // typed and taken: what a holder has not taken when it ends is discarded (D176)
  s.g.end_input(GRACEUI_CLOSED_DANGER);
  s.now += 30;
  auto ev = s.poll();
  auto closed = find<proto::UiEvent::Close>(ev);
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::InputLost);
  CHECK(closed->draft == "Wait for me");
  // The model still says Open until the core steps: the box asks for nothing again until it reopens.
  const std::uint32_t requests = s.g.requests;
  CHECK(s.show(open_box()).empty());
  CHECK(s.g.requests == requests);
  proto::UiModel closed_model;
  // The model closes the box while it holds input (danger, an ending): Shut, with the draft, and input given back.
  CHECK(s.show(closed_model).empty());
  s.g.press("talk");
  (void)s.poll();
  CHECK(s.show(open_box(1, "Wait")).empty());
  s.g.type(" here");
  (void)s.poll();
  ev = s.show(closed_model);
  closed = find<proto::UiEvent::Close>(ev);
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Shut);
  CHECK(closed->draft == "Wait here");
  CHECK_FALSE(s.g.holding);
}

TEST_CASE("chat: behind another window the box stays with its words, and has input again with the game (GraceUI's G49)") {
  Session s;
  s.open();
  s.g.type("Wait for me");
  (void)s.poll();
  const auto shown = [&] {
    return std::any_of(s.g.panels.begin(), s.g.panels.end(), [](const auto& p) { return p.second.shown; });
  };
  s.g.end_input(GRACEUI_CLOSED_FOCUS_LOST);
  s.g.input_answer = GRACEUI_INPUT_NOT_NOW;
  s.g.not_now_why = GRACEUI_NOT_NOW_NOT_READY;
  CHECK(s.poll().empty());
  CHECK(s.o->surfaces()->away());
  const std::uint32_t requests = s.g.requests;
  for (int i = 0; i < 100; ++i) {  // ten seconds behind it, at ten frames a second
    s.now += 100;
    CHECK(s.show(open_box()).empty());
    CHECK(shown());
  }
  CHECK(s.g.requests >= requests + 30);  // four times a second at most, never each frame
  CHECK(s.g.requests <= requests + 40);
  CHECK_FALSE(s.o->surfaces()->holding());
  SUBCASE("in front again: the same words, typed on") {
    s.g.input_answer = GRACEUI_INPUT_GRANTED;
    s.now += 300;
    const auto back = s.show(open_box());
    CHECK(back.size() == 1);
    CHECK(find<proto::UiEvent::Typing>(back));  // what was typed before is told with the input back
    CHECK(s.g.holding);
    CHECK_FALSE(s.o->surfaces()->away());
    s.g.type(", then");
    (void)s.poll();
    s.g.key(0x0D, true);
    const auto sent = find<proto::UiEvent::Submit>(s.poll());
    REQUIRE(sent);
    CHECK(sent->text == "Wait for me, then");
  }
  SUBCASE("someone else has the input on the way back: closed, as a lost focus closed it before") {
    s.g.input_answer = GRACEUI_INPUT_REFUSED;
    s.now += 300;
    const auto closed = find<proto::UiEvent::Close>(s.show(open_box()));
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::FocusLost);
    CHECK(closed->draft == "Wait for me");
    CHECK(s.show(open_box()).empty());  // said once
  }
  SUBCASE("danger while the game is behind: closed too") {
    s.g.not_now_why = GRACEUI_NOT_NOW_DANGER;
    s.now += 300;
    const auto closed = find<proto::UiEvent::Close>(s.show(open_box()));
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::FocusLost);
  }
  SUBCASE("the core closes the box meanwhile: the draft goes with it, and nothing is released twice") {
    const std::uint32_t releases = s.g.releases;
    const auto closed = find<proto::UiEvent::Close>(s.show(proto::UiModel{}));
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::Shut);
    CHECK(closed->draft == "Wait for me");
    CHECK(s.g.releases == releases);
    CHECK_FALSE(shown());
    CHECK_FALSE(s.o->surfaces()->away());
  }
}

TEST_CASE("chat: refused and not now answered as Close, the holder named; the box never shows") {
  Session s;
  s.g.input_answer = GRACEUI_INPUT_REFUSED;
  s.g.holder_name = "another-mod";
  auto ev = s.show(open_box());
  auto closed = find<proto::UiEvent::Close>(ev);
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Refused);
  CHECK(closed->detail == "another-mod");
  CHECK(closed->draft.empty());
  for (const auto& [id, p] : s.g.panels) CHECK_FALSE(p.shown);
  CHECK(s.show(open_box()).empty());  // asked once per open
  CHECK(s.show(proto::UiModel{}).empty());
  s.g.input_answer = GRACEUI_INPUT_NOT_NOW;
  s.g.not_now_why = GRACEUI_NOT_NOW_GAME_MENU;
  closed = find<proto::UiEvent::Close>(s.show(open_box()));
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::NotNow);
  CHECK(closed->detail == "game_menu");
  // Before warm-up nothing can be drawn: not now, not ready.
  fake::Grace g;
  Report r;
  auto o = connect(g, options(), r);
  closed = find<proto::UiEvent::Close>(o->show(open_box(), 1));
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::NotNow);
  CHECK(closed->detail == "not_ready");
  CHECK(g.requests == 0);
}

TEST_CASE("chat: a page's PageShown on its first submitted frame; Tab skips it; the fades at ten frames a second") {
  Session s;
  proto::UiModel m;
  m.page = speech(0);
  auto ev = s.show(m);
  auto shown = find<proto::UiEvent::PageShown>(ev);
  REQUIRE(shown);
  CHECK(shown->page == proto::PageId{1, 1, 0});
  CHECK(shown->t_ms == s.now);
  CHECK(s.g.refused_lists == 0);
  const std::uint64_t submits = s.g.submits;
  s.now += 40;
  CHECK(s.show(m).empty());
  CHECK(s.g.submits == submits);  // not again within 100 ms
  s.now += 70;
  CHECK(s.show(m).empty());  // once more for the fade-in, never a second PageShown
  CHECK(s.g.submits == submits + 1);
  s.now += 500;
  CHECK(s.show(m).empty());
  CHECK(s.g.submits == submits + 1);  // still: nothing to change
  // Tab, with no holder: Skip names the page up.
  s.g.press("skip-page");
  ev = s.poll();
  auto skip = find<proto::UiEvent::Skip>(ev);
  REQUIRE(skip);
  CHECK(skip->page == proto::PageId{1, 1, 0});
  // In the box, Tab is a key of the holder's: the same.
  s.g.press("talk");
  (void)s.poll();
  proto::UiModel both = open_box();
  both.page = speech(0);
  CHECK(s.show(both).empty());
  REQUIRE(s.g.holding);
  s.g.key(0x09, true);
  skip = find<proto::UiEvent::Skip>(s.poll());
  REQUIRE(skip);
  // A card is never acknowledged.
  proto::UiModel c;
  c.page = speech(0);
  c.page->id = proto::PageId{2, 1, 0};
  c.page->kind = proto::PageKind::Card;
  s.now += 1000;
  CHECK(!find<proto::UiEvent::PageShown>(s.show(c)).has_value());
}

// Floating Text (O257): the speaker of a page at (x, 0, z), 2 m under the camera's height, so that the words stand at
// the middle of the screen straight ahead of a camera at the origin that looks along +z.
proto::RenderFeed sees(proto::ChrHandle who, float x, float z, std::uint64_t now) {
  proto::RenderFeed feed;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  feed.fov_rad = 0.9f;
  feed.aspect = 16.0f / 9.0f;
  feed.camera_ok = true;
  feed.qpc_us = now * 1000;
  (void)feed.heads.try_push_back(proto::Head{who, {x, -2, z}, true});
  return feed;
}

// The panel with a callback, and the middle of what it drew in the last frame, across the screen.
const fake::Panel* over_heads(const fake::Grace& g) {
  for (const auto& [id, p] : g.panels) {
    if (p.hook.callback != nullptr) return &p;
  }
  return nullptr;
}
float middle_x(const fake::Panel& p) {
  float lo = 1e9f, hi = -1e9f;
  for (const GraceUiDrawVert& v : p.drawn) {
    lo = std::min(lo, v.x);
    hi = std::max(hi, v.x);
  }
  return (lo + hi) / 2.0f;
}

TEST_CASE("chat: what stands over people's heads is baked with soft edges where GraceUI has them, and read with them") {
  for (const bool room : {true, false}) {
    CAPTURE(room);
    Session s(Session::Extra{{GRACEUI_CAP_FACE_EDGES}});
    s.g.edges_fit = room;
    REQUIRE(s.g.faces.size() == 7);
    CHECK(s.r.surfaces.edges == 4);
    for (std::size_t i = 0; i < 7; ++i) {
      CAPTURE(i);
      const bool over = i == 0 || i == 1 || i == 5 || i == 6;  // the text's and its SemiBold, at both sizes
      CHECK(s.g.faces[i].flags == (over ? GRACEUI_FACE_SCALED | GRACEUI_FACE_EDGE : GRACEUI_FACE_SCALED));
    }
    // A page over its speaker's head: two quads a glyph with the edges, and without room for them the three as before.
    proto::Latest<proto::RenderFeed> heads;
    s.o->surfaces()->heads(&heads);
    constexpr proto::ChrHandle kWho{0xC1};
    proto::UiModel m;
    m.page = speech(0);
    m.page->body = kWho;
    proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
    heads.publish(feed);
    (void)s.o->show(m, s.now, barks::Camera{&feed, s.now});
    const fake::Panel* over = over_heads(s.g);
    REQUIRE(over != nullptr);
    s.now += 100;
    feed.qpc_us = s.now * 1000;
    heads.publish(feed);
    s.g.frame(s.now * 1000);
    std::size_t black = 0;
    for (const GraceUiDrawVert& v : over->drawn) black += (v.colour & 0xFFFFFFu) == 0 ? 1u : 0u;
    REQUIRE(!over->drawn.empty());
    CHECK(black * (room ? 2u : 3u) == over->drawn.size() * (room ? 1u : 2u));
  }
}

TEST_CASE("chat: Floating Text: a page over its speaker's head, drawn in every frame, and at the foot out of sight") {
  Session s;
  proto::Latest<proto::RenderFeed> heads;
  s.o->surfaces()->heads(&heads);
  constexpr proto::ChrHandle kWho{0xC1};
  proto::UiModel m;
  m.page = speech(0);
  m.page->body = kWho;
  proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
  heads.publish(feed);
  const auto show = [&] { return s.o->show(m, s.now, barks::Camera{&feed, s.now}); };
  // Laid out, and not acknowledged before a frame of the game has shown it.
  CHECK(!find<proto::UiEvent::PageShown>(show()).has_value());
  REQUIRE(s.g.present_sets == 1);
  const fake::Panel* over = over_heads(s.g);
  REQUIRE(over != nullptr);
  CHECK(over->shown);
  CHECK(over->desc.width == 1920.0f);
  CHECK(over->desc.layer == GRACEUI_LAYER_HUD);
  CHECK(std::string(s.o->surfaces()->floating_state()) == "on");
  CHECK(s.o->surfaces()->page_over_head());
  s.now += 100;
  feed.qpc_us = s.now * 1000;
  heads.publish(feed);
  s.g.frame(s.now * 1000);
  REQUIRE_FALSE(over->drawn.empty());
  CHECK(middle_x(*over) == doctest::Approx(960.0f).epsilon(0.01));
  const auto shown = find<proto::UiEvent::PageShown>(show());
  REQUIRE(shown);
  CHECK(shown->page == m.page->id);
  // The camera moves between two of T6's turns: the words go with the head, a reading behind, with no turn of T6's.
  feed.view[12] = 1.0f;
  for (int i = 0; i < 8; ++i) {
    feed.qpc_us += 16'000;
    heads.publish(feed);
    s.g.frame(feed.qpc_us);
  }
  CHECK(middle_x(*over) < 960.0f - 100.0f);
  // Behind the camera: at the foot of the screen after 150 ms, and nothing over a head once the two have cross-faded.
  feed.view = {-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1};
  for (int i = 0; i < 8; ++i) {
    s.now += 100;
    feed.qpc_us = s.now * 1000;
    heads.publish(feed);
    s.g.frame(s.now * 1000);
    CHECK(!find<proto::UiEvent::PageShown>(show()).has_value());  // one page, acknowledged once
  }
  CHECK_FALSE(s.o->surfaces()->page_over_head());
  CHECK_FALSE(over->shown);
  bool foot = false;
  for (const auto& [id, p] : s.g.panels) foot = foot || (p.shown && p.hook.callback == nullptr);
  CHECK(foot);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: a package's test steps in the picture: over the menu too, out of a picture taken, gone with the launcher") {
  namespace st = proto::steps;
  Session s;
  st::Share share;
  st::prepare(share, 77);
  st::View v;
  v.heading = "EldenNet: step 1 of 2";
  v.rows = {{"Open the menu", "0:10", st::Sign::Now}, {"Close it", "", st::Sign::Later}};
  v.words = {"Press F5."};
  v.brief = "Press F5.";
  v.keys = {"As expected: Pause"};
  std::uint64_t mono = 50'000;
  const auto turn = [&] {
    s.now += 100;
    mono += 100;
    share.beat_ms.store(mono);
    s.o->surfaces()->show_steps(share, s.now, mono);
    s.g.frame(mono * 1000);
  };
  // No list: no panel is made for one.
  turn();
  CHECK(s.o->surfaces()->steps_panel() == 0);
  st::put(share, st::to_text(v));
  turn();
  const std::uint64_t id = s.o->surfaces()->steps_panel();
  REQUIRE(id != 0);
  CHECK(s.o->surfaces()->steps_shown());
  const fake::Panel& p = s.g.panels.at(id);
  CHECK(p.desc.layer == GRACEUI_LAYER_MODAL);  // over the menu
  CHECK(p.shown);
  CHECK(st::in_picture(share, mono));  // the frame said so, and the launcher's window may rest
  // The same words cost nothing more; other words are drawn once.
  const std::uint64_t lists = p.lists;
  turn();
  turn();
  CHECK(p.lists == lists);
  v.rows[0].timer = "0:11";
  st::put(share, st::to_text(v));
  turn();
  CHECK(p.lists == lists + 1);
  // A note: the section says that the list has its box, and each letter is drawn with the frame after it.
  CHECK(share.box.load() == 0);
  v.typing = st::Typing{"A note.", {"o"}, {0, 1}, {0, 1}, true};
  st::put(share, st::to_text(v));
  turn();
  CHECK(share.box.load() == 1);
  const std::uint64_t typed = p.lists;
  for (const char* const words : {"on", "one"}) {
    v.typing->lines = {words};
    st::put(share, st::to_text(v));
    s.now += 40;
    mono += 40;
    share.beat_ms.store(mono);
    s.o->surfaces()->show_steps(share, s.now, mono);
    s.g.frame(mono * 1000);
  }
  CHECK(p.lists == typed + 2);
  v.typing.reset();
  st::put(share, st::to_text(v));
  turn();
  CHECK(share.box.load() == 0);
  // A picture of the game is taken: every frame is drawn without the list, and counted.
  const std::uint32_t gone = share.gone.load();
  share.away.store(1);
  turn();
  turn();
  CHECK(share.gone.load() == gone + 2);
  share.away.store(0);
  turn();
  CHECK(share.gone.load() == gone + 2);
  // The launcher is gone: its last beat grows old, and the list goes with it; a new word brings it back.
  s.now += 6000;
  mono += 6000;
  s.o->surfaces()->show_steps(share, s.now, mono);
  CHECK_FALSE(s.o->surfaces()->steps_shown());
  CHECK_FALSE(p.shown);
  turn();
  CHECK(s.o->surfaces()->steps_shown());
  // The list is over.
  st::put(share, "");
  turn();
  CHECK_FALSE(p.shown);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: a read round connects with its list of steps alone, whatever else is asked for") {
  namespace st = proto::steps;
  fake::Grace g;
  Report r;
  Options want = options();
  want.view = true;
  want.mark = true;
  want.space_views = GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER;
  want.label = "0.1.0-lodestar.70";
  want.steps_only = true;
  const std::unique_ptr<Overlay> o = connect(g, want, r);
  REQUIRE(o != nullptr);
  CHECK(r.outcome == Outcome::Connected);
  REQUIRE(o->surfaces() != nullptr);
  CHECK(std::string_view(r.surfaces.state) == "ready");
  const auto nothing_else = [&] {
    CHECK(g.hotkeys.empty());  // none of the box's, none of the view's, no Mark, no chord
    CHECK(g.space_pages.empty());
    CHECK(g.notices.empty());
    CHECK(g.requests == 0);  // the keyboard stays the game's and the note box's
  };
  nothing_else();
  CHECK(g.panels.empty());
  CHECK_FALSE(o->pages());
  CHECK_FALSE(o->view_ready());
  CHECK_FALSE(o->mark_registered());
  CHECK_FALSE(o->pictures());
  // It asks GraceUI for no more than it uses.
  const std::string asked = " " + g.mod_caps + " ";
  for (const char* cap : {" notices ", " world-state ", " hotkeys ", " pages ", " browser-view ", " input ", " pad-chords "}) {
    CHECK(asked.find(cap) == std::string::npos);
  }
  g.warm_up();
  g.display();
  std::uint64_t now = 10'000;
  std::uint64_t mono = 50'000;
  st::Share share;
  st::prepare(share, 77);
  st::View v;
  v.heading = "EldenNet: step 1 of 1";
  v.rows = {{"Talk to the lantern keeper", "", st::Sign::Now}};
  st::put(share, st::to_text(v));
  const auto turn = [&] {
    now += 100;
    mono += 100;
    share.beat_ms.store(mono);
    const Overlay::Step step = o->step(status(), nullptr, nullptr, now);
    CHECK_FALSE(step.lost);
    CHECK(step.ui.empty());
    o->surfaces()->show_steps(share, now, mono);
    g.frame(mono * 1000);
  };
  turn();
  REQUIRE(o->surfaces()->steps_panel() != 0);
  CHECK(o->surfaces()->steps_shown());
  CHECK(st::in_picture(share, mono));
  CHECK(g.panels.size() == 1);
  // The game's window takes another size: the display's event reaches it, and the list is laid out for that.
  const float before = g.panels.begin()->second.desc.height;
  g.display(1280, 720, 1.0f);
  turn();
  CHECK(g.panels.begin()->second.desc.height != before);
  CHECK(o->surfaces()->steps_shown());
  CHECK(g.panels.size() == 1);
  nothing_else();
  // GraceUI goes away: told once, and nothing of it is called again.
  g.poll_status = GRACEUI_NOT_CONNECTED;
  CHECK(o->step(status(), nullptr, nullptr, now).lost);
}

TEST_CASE("chat: a read round's list needs GraceUI's frame callback, else nothing is drawn at all") {
  fake::Grace g;
  std::erase(g.caps, "on-present");
  Report r;
  Options want = options();
  want.steps_only = true;
  const std::unique_ptr<Overlay> o = connect(g, want, r);
  REQUIRE(o != nullptr);
  CHECK(o->surfaces() == nullptr);
  CHECK(std::string_view(r.surfaces.state) == "no_caps");
  CHECK(g.textures.empty());
  CHECK(g.faces.empty());
  CHECK(g.hotkeys.empty());
  const Overlay::Step step = o->step(status(), nullptr, nullptr, 10'000);
  CHECK_FALSE(step.lost);
}

TEST_CASE("chat: without GraceUI's frame callback the test steps stay in the launcher's window") {
  namespace st = proto::steps;
  Session s(Session::Extra{{}, true, "on-present"});
  st::Share share;
  st::prepare(share, 77);
  st::View v;
  v.heading = "EldenNet: step 1 of 1";
  v.rows = {{"Open the menu", "", st::Sign::Now}};
  st::put(share, st::to_text(v));
  share.beat_ms.store(1000);
  s.now += 100;
  s.o->surfaces()->show_steps(share, s.now, 1000);
  CHECK(s.o->surfaces()->steps_panel() == 0);
  CHECK_FALSE(st::in_picture(share, 1000));
}

TEST_CASE("chat: Floating Text: while somebody's goods are up, their words are at the foot, and over the head after") {
  constexpr proto::ChrHandle kWho{0x500};
  Session s(Session::Extra{{"world-panels", "list-panels", "list-pictures", "hotkey-release", "hotkey-pause"}});
  auto& sf = *s.o->surfaces();
  proto::Latest<proto::RenderFeed> heads;
  sf.heads(&heads);
  beside::Stand stand;
  sf.stand(&stand);
  proto::UiModel m;
  m.person = proto::PersonMenu{kWho, "Lantern-Keeper", {"See the lamps"}, true, true};
  m.page = speech(0);
  m.page->body = kWho;
  const auto turns = [&](int n) {
    for (int i = 0; i < n; ++i) {
      proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
      feed.seq = s.now;
      feed.self_ok = true;
      heads.publish(feed);
      s.g.frame(s.now * 1000);
      (void)sf.show(m, s.now, barks::Camera{&feed, s.now, true});
      s.now += 100;
    }
  };
  turns(8);
  CHECK(sf.page_over_head());  // beside the list the words are where they always are
  m.person->open = 1;
  sf.goods(R"({"title":"Lantern-Keeper","layout":"grid","rows":[{"id":"g1","label":"Brass lamp"}]})");
  turns(8);
  REQUIRE(sf.goods_shown());
  CHECK_FALSE(sf.page_over_head());
  m.person->open.reset();
  turns(12);
  CHECK(sf.page_over_head());
}

TEST_CASE("chat: Floating Text: a page stays at the foot without a body, a callback or frames, and is acknowledged") {
  constexpr proto::ChrHandle kWho{0xC1};
  SUBCASE("a page with no body (Floating Text off, or nobody there)") {
    Session s;
    proto::Latest<proto::RenderFeed> heads;
    s.o->surfaces()->heads(&heads);
    proto::UiModel m;
    m.page = speech(0);
    CHECK(find<proto::UiEvent::PageShown>(s.show(m)).has_value());
    CHECK(over_heads(s.g) == nullptr);
    CHECK_FALSE(s.o->surfaces()->page_over_head());
  }
  SUBCASE("a GraceUI without the callback") {
    Session s(Session::Extra{{}, true, "on-present"});
    proto::Latest<proto::RenderFeed> heads;
    s.o->surfaces()->heads(&heads);
    proto::UiModel m;
    m.page = speech(0);
    m.page->body = kWho;
    const proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
    CHECK(find<proto::UiEvent::PageShown>(s.o->show(m, s.now, barks::Camera{&feed, s.now})).has_value());
    CHECK(s.g.present_sets == 0);
    CHECK(std::string(s.o->surfaces()->floating_state()) == "off");
  }
  SUBCASE("no frames come (the game behind another window)") {
    Session s;
    proto::Latest<proto::RenderFeed> heads;
    s.o->surfaces()->heads(&heads);
    proto::UiModel m;
    m.page = speech(0);
    m.page->body = kWho;
    bool acknowledged = false;
    std::uint64_t at = 0;
    for (int i = 0; i < 8 && !acknowledged; ++i) {
      const proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
      heads.publish(feed);
      acknowledged = find<proto::UiEvent::PageShown>(s.o->show(m, s.now, barks::Camera{&feed, s.now})).has_value();
      at = s.now;
      s.now += 100;
    }
    CHECK(acknowledged);  // at the foot, once three tenths of a second brought no frame
    CHECK(at >= 10'300);
    CHECK(std::string(s.o->surfaces()->floating_state()) == "stopped");
    // The frames come back: the next page is over the head again.
    m.page = speech(1);
    m.page->body = kWho;
    for (int i = 0; i < 6; ++i) {
      const proto::RenderFeed feed = sees(kWho, 0, 6, s.now);
      heads.publish(feed);
      s.g.frame(s.now * 1000);
      (void)s.o->show(m, s.now, barks::Camera{&feed, s.now});
      s.now += 100;
    }
    CHECK(s.o->surfaces()->page_over_head());
    CHECK(std::string(s.o->surfaces()->floating_state()) == "on");
  }
}

TEST_CASE("chat: own-initiative lines on a panel of their own: BarkShown on the first frame, BarkDropped unshown") {
  Session s;
  (void)s.show(proto::UiModel{});  // the conversation's panels made
  const std::size_t before = s.g.panels.size();
  proto::UiModel m;
  proto::BarkView v;
  v.id = 7;
  v.speaker = proto::ChrHandle{0xA1};
  v.name = "Castle soldier";  // a card's label_fallback, our own words
  v.text = "Over there!";
  v.deadline_ms = s.now + 2500;
  v.hold_ms = 1800;
  m.barks.push_back(v);
  // No render feed: the feed's line alone, on a new panel the size of the display, on the hud layer.
  auto ev = s.show(m);
  auto shown = find<proto::UiEvent::BarkShown>(ev);
  REQUIRE(shown);
  CHECK(shown->id == 7);
  CHECK(shown->t_ms == s.now);
  REQUIRE(s.g.panels.size() == before + 1);
  const fake::Panel& panel = std::prev(s.g.panels.end())->second;
  CHECK(panel.shown);
  CHECK(panel.desc.layer == GRACEUI_LAYER_HUD);
  CHECK(panel.desc.width == 1920.0f);
  CHECK(panel.desc.height == 1080.0f);
  CHECK(s.g.refused_lists == 0);
  auto notes = s.o->surfaces()->take_bark_notes();
  REQUIRE(notes.size() == 1);
  CHECK_FALSE(notes[0].label);
  CHECK(s.o->surfaces()->take_bark_notes().empty());
  // Shown once; the feed's line holds without a submit until its fade.
  s.now += 200;
  CHECK(!find<proto::UiEvent::BarkShown>(s.show(m)).has_value());
  const std::uint64_t submits = s.g.submits;
  s.now += 1000;
  CHECK(s.show(m).empty());
  CHECK(s.g.submits == submits);
  // With a render feed holding the speaker's head in sight: a label too, on the same panel.
  proto::RenderFeed feed;
  feed.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  feed.fov_rad = 0.9f;
  feed.aspect = 16.0f / 9.0f;
  feed.camera_ok = true;
  (void)feed.heads.try_push_back(proto::Head{proto::ChrHandle{0xB2}, {0, -2, 5}, true});
  proto::BarkView w = v;
  w.id = 8;
  w.speaker = proto::ChrHandle{0xB2};
  w.deadline_ms = s.now + 2500;
  m.barks.push_back(w);
  ev = s.o->show(m, s.now, barks::Camera{&feed, s.now});
  shown = find<proto::UiEvent::BarkShown>(ev);
  REQUIRE(shown);
  CHECK(shown->id == 8);
  notes = s.o->surfaces()->take_bark_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].label);
  CHECK(s.g.panels.size() == before + 1);
  CHECK(s.o->surfaces()->bark_counts().labelled == 1);
  // A line whose first frame would be late: dropped, never drawn.
  proto::BarkView late = v;
  late.id = 9;
  late.deadline_ms = s.now - 1;
  m.barks.push_back(late);
  s.now += 100;
  ev = s.show(m);
  const auto dropped = find<proto::UiEvent::BarkDropped>(ev);
  REQUIRE(dropped);
  CHECK(dropped->id == 9);
  CHECK(dropped->reason == proto::BarkDrop::Late);
  // Every line let go of and faded: the panel hidden.
  m.barks.clear();
  s.now += 5000;
  (void)s.show(m);
  CHECK_FALSE(std::prev(s.g.panels.end())->second.shown);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: toasts as notices under EldenNet's keys, withdrawn when no longer listed") {
  Session s;
  proto::UiModel m;
  m.toasts = {{4, proto::ToastLevel::Info, "They have nothing to say to you."}};
  (void)s.show(m);
  REQUIRE(s.g.notices.count(3) == 1);
  CHECK(s.g.notices[3] == "They have nothing to say to you.");
  (void)s.show(m);
  CHECK(s.g.notice_calls.size() == 1);
  m.toasts.clear();
  (void)s.show(m);
  CHECK(s.g.notices.empty());
}

TEST_CASE("chat: a toast GraceUI answers full is posted again on the next show, once it is taken (WHY§900)") {
  Session s;
  // The banner, the badge and the content's notice showing: the first toast takes the mod's fourth notice (D329).
  s.g.notices[1] = "the banner";
  s.g.notices[2] = "the badge";
  s.g.notices[5] = "the content's problem";
  proto::UiModel m;
  m.toasts = {{4, proto::ToastLevel::Info, "They have nothing to say to you."},
              {5, proto::ToastLevel::Error, "No answer: the provider failed"}};
  (void)s.show(m);
  CHECK(s.g.notices.at(3) == "They have nothing to say to you.");
  CHECK(s.g.notices.count(4) == 0);  // answered full
  CHECK(s.g.notice_calls.size() == 2);
  (void)s.show(m);
  CHECK(s.g.notice_calls.size() == 3);  // posted again, full again
  s.g.notices.erase(5);                 // the content's notice ran out
  (void)s.show(m);
  CHECK(s.g.notices.at(4) == "No answer: the provider failed");
  (void)s.show(m);
  CHECK(s.g.notice_calls.size() == 4);  // shown now: never posted again
  m.toasts.clear();
  (void)s.show(m);
  CHECK(s.g.notices.count(3) == 0);
  CHECK(s.g.notices.count(4) == 0);
}

TEST_CASE("chat: what pressed the talk hotkey (ABI 1.7): the chord alone opens by the chord, with no swallow") {
  // GraceUI 0.2.38's hotkey_by (D243). The chord: OpenChat by the pad chord, and a B typed at once is the player's.
  const auto typed_after = [](fake::Grace& g, std::unique_ptr<Overlay>& o, std::uint64_t& now, std::uint32_t by,
                              proto::OpenVia& via) {
    g.press("talk", 1, by);
    const auto ev = o->step(status(), nullptr, nullptr, now).ui;
    const auto open = find<proto::UiEvent::OpenChat>(ev);
    REQUIRE(open.has_value());
    via = open->via;
    REQUIRE(o->show(open_box(), now).empty());
    REQUIRE(g.holding);
    g.type("b");  // within 100 ms of the open, as the key's own WM_CHAR would come
    g.key(0x0D, true);
    now += 20;
    const auto sent = find<proto::UiEvent::Submit>(o->step(status(), nullptr, nullptr, now).ui);
    return sent ? sent->text : std::string();
  };
  {
    Session s;
    proto::OpenVia via{};
    CHECK(typed_after(s.g, s.o, s.now, GRACEUI_HOTKEY_BY_CHORD, via) == "b");
    CHECK(via == proto::OpenVia::PadChord);
    CHECK(s.o->surfaces()->counts().swallowed == 0);
  }
  // The key, and the key and the chord both before one poll: by the key, its character swallowed.
  for (const std::uint32_t by : {GRACEUI_HOTKEY_BY_KEY, GRACEUI_HOTKEY_BY_KEY | GRACEUI_HOTKEY_BY_CHORD}) {
    CAPTURE(by);
    Session s;
    proto::OpenVia via{};
    CHECK(typed_after(s.g, s.o, s.now, by, via).empty());
    CHECK(via == proto::OpenVia::TalkKey);
    CHECK(s.o->surfaces()->counts().swallowed == 1);
  }
  // An older GraceUI (no "hotkey-by", nor 0.2.52's "on-present"): 0 whatever pressed it, taken as the key, as before
  // 0.2.38.
  fake::Grace g;
  for (const char* later : {"hotkey-by", "on-present"}) {
    g.caps.erase(std::remove(g.caps.begin(), g.caps.end(), std::string(later)), g.caps.end());
  }
  REQUIRE(std::find(g.caps.begin(), g.caps.end(), "hotkey-by") == g.caps.end());
  Report r;
  auto o = connect(g, options(), r);
  REQUIRE(o != nullptr);
  g.warm_up();
  std::uint64_t now = 10'000;
  (void)o->step(status(), nullptr, nullptr, now);
  proto::OpenVia via{};
  CHECK(typed_after(g, o, now, GRACEUI_HOTKEY_BY_CHORD, via).empty());
  CHECK(via == proto::OpenVia::TalkKey);
  CHECK(o->surfaces()->counts().swallowed == 1);
}

TEST_CASE("chat: the talk and skip keys are paused from connect on, live in a world and the game's again after (D280)") {
  const auto opened = [](fake::Grace& g, std::unique_ptr<Overlay>& o, std::uint64_t now) {
    g.press("talk");
    return find<proto::UiEvent::OpenChat>(o->step(status(), nullptr, nullptr, now).ui).has_value();
  };
  fake::Grace g;
  g.caps.push_back("hotkey-pause");
  Report r;
  auto o = connect(g, options(), r);
  REQUIRE(o != nullptr);
  REQUIRE(o->surfaces() != nullptr);
  REQUIRE(g.hotkeys.size() == 2);
  // Paused before the first step: a name typed at the title gets its B. The bindings stay, and the words of the hint.
  CHECK_FALSE(g.hotkeys[0].enabled);
  CHECK_FALSE(g.hotkeys[1].enabled);
  CHECK(g.hotkeys[0].bound);
  CHECK(o->surfaces()->key_words() == "B");
  CHECK(g.pauses_asked == 2);
  g.warm_up();
  CHECK_FALSE(opened(g, o, 10'000));
  // Live once, however often it is said.
  CHECK(o->surfaces()->keys(true));
  CHECK_FALSE(o->surfaces()->keys(true));
  CHECK(g.pauses_asked == 4);
  CHECK(g.hotkeys[0].enabled);
  CHECK(g.hotkeys[1].enabled);
  CHECK(opened(g, o, 10'100));
  CHECK(o->surfaces()->keys(false));
  CHECK_FALSE(opened(g, o, 10'200));
  // A GraceUI without the call: the keys stay EldenNet's throughout, as before.
  fake::Grace old;
  auto p = connect(old, options(), r);
  REQUIRE(p != nullptr);
  CHECK(old.hotkeys[0].enabled);
  CHECK_FALSE(p->surfaces()->keys(false));
  CHECK(old.pauses_asked == 0);
  old.warm_up();
  CHECK(opened(old, p, 10'000));
}

TEST_CASE("chat: the hint's key words from describe_hotkey, again on a change; the swallow follows the new key") {
  Session s;
  proto::UiModel m;
  m.hint = proto::TalkHint{proto::HintVerb::Speak, "Lantern-Keeper", proto::ChrHandle{0x500}};
  (void)s.show(m);
  CHECK(s.o->surfaces()->key_words() == "B");
  s.g.rebind("talk", 0x4B);  // K
  (void)s.poll();
  CHECK(s.o->surfaces()->key_words() == "K");
  const std::uint64_t submits = s.g.submits;
  s.now += 200;
  (void)s.show(m);
  CHECK(s.g.submits == submits + 1);  // the hint drawn again with its new key
  s.open();
  s.g.type("kt");
  s.g.key(0x0D, true);
  auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "t");  // K's own character swallowed, T's typed
}

TEST_CASE("chat: a talk key the player chose stays theirs when the default moves (O153): a kept V is still V") {
  // GraceUI keeps the player's binding by action and binds it over the mod's default at registration (G37, D208), so a
  // player who chose V keeps V; the hint and the swallow take it from describe_hotkey at connect.
  Session s(0x56);
  REQUIRE(s.g.hotkeys.size() == 2);
  CHECK(s.g.hotkeys[0].key == 0x56);
  CHECK(s.o->surfaces()->key_words() == "V");
  s.open();
  s.g.type("vb");
  s.g.key(0x0D, true);
  auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "b");  // V's own character swallowed, B's typed
}

TEST_CASE("chat: a fault gives input back at once, and the next show reports it") {
  Session s;
  s.open();
  s.g.type("Lost");
  (void)s.poll();
  s.o->fault();
  CHECK_FALSE(s.g.holding);
  auto closed = find<proto::UiEvent::Close>(s.show(open_box()));
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Fault);
  CHECK(closed->draft == "Lost");
}

TEST_CASE("chat: the wait handle is set when something waits for the poll, and not otherwise") {
  Session s;
  HANDLE wake = static_cast<HANDLE>(s.o->wake());
  REQUIRE(wake != nullptr);
  (void)WaitForSingleObject(wake, 0);  // take the set it was given with
  CHECK(WaitForSingleObject(wake, 0) == WAIT_TIMEOUT);
  s.g.press("talk");
  CHECK(WaitForSingleObject(wake, 0) == WAIT_OBJECT_0);
  (void)s.poll();
  CHECK(WaitForSingleObject(wake, 0) == WAIT_TIMEOUT);
  // A view's events for the space wake it too (the registry's, D212).
  s.g.watch("status");
  CHECK(WaitForSingleObject(wake, 0) == WAIT_OBJECT_0);
  (void)s.g.command("settings.set", "{}");
  CHECK(WaitForSingleObject(wake, 0) == WAIT_OBJECT_0);
  s.g.display(2560, 1440, 1.333f);
  CHECK(WaitForSingleObject(wake, 0) == WAIT_OBJECT_0);
}

// ---- Grace's ABI review of 0.2.126 (eldennet-changes §154).

namespace {

struct Size {
  std::uint32_t width;
  std::uint32_t height;
  float content_scale;
};
constexpr Size kSizes[] = {{2560, 1440, 1.333f}, {1280, 800, 0.741f}, {3840, 2160, 2.0f}, {1920, 1080, 1.0f}};

bool same_bounds(const GraceUiPanelDesc& a, const GraceUiPanelDesc& b) {
  return a.anchor == b.anchor && a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height &&
         a.layer == b.layer && a.flags == b.flags;
}

}  // namespace

TEST_CASE("chat: one set of panels for the session, moved in place at each display, the box while it holds (D350)") {
  // Point 1: forty changes of the display or the Menu's size, each read and drawn, take no panel; the box keeps its
  // holder and its draft, and every list fits its panel's new bounds.
  Session s;
  s.open();
  s.g.type("Half");
  (void)s.poll();
  const std::size_t made = s.g.panels.size();
  const std::uint64_t box = s.g.holder_panel;
  REQUIRE(made == 3);
  std::uint32_t changes = 0;
  for (int round = 0; round < 10; ++round) {
    for (const Size& d : kSizes) {
      s.g.display(d.width, d.height, d.content_scale);
      ++changes;
      s.now += 50;
      CHECK(s.poll().empty());
      CHECK(s.show(open_box()).empty());
      CHECK(s.g.panels.size() == made);
      CHECK(s.g.holding);
      CHECK(s.g.holder_panel == box);
      const surfaces::Display at =
          display_of(static_cast<float>(d.width), static_cast<float>(d.height), d.content_scale);
      CHECK(same_bounds(s.g.panels.at(box).desc, box_on(at)));
      for (const auto& [id, p] : s.g.panels) {  // the lower third above the box (proposal 0012 §3.1)
        if (p.desc.layer == GRACEUI_LAYER_HUD && p.desc.anchor == GRACEUI_ANCHOR_BOTTOM) {
          CHECK(same_bounds(p.desc, surfaces::page_clear_of(at, surfaces::page_panel(at), box_on(at))));
        }
      }
    }
  }
  // The lower third lifted above the box at the open; then the page's, the box's and the hint's at each change, the
  // page's straight to its place above the box.
  CHECK(s.g.bounds_calls == 1 + 3 * changes);
  CHECK(s.g.bounds_refused == 0);
  CHECK(s.g.refused_lists == 0);
  CHECK(s.o->surfaces()->counts().refused == 0);
  CHECK(s.g.panels.at(box).lists > changes);  // drawn again at each, for its new bounds
  // A page shows on the same set.
  proto::UiModel m = open_box();
  m.page = speech(0);
  CHECK(find<proto::UiEvent::PageShown>(s.show(m)).has_value());
  CHECK(s.g.panels.size() == made);
  // Still typed on, and the line sent whole.
  s.g.type("way");
  s.g.key(0x0D, true);
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "Halfway");
}

TEST_CASE("chat: without panel-bounds, a new set per display as before 0.2.126, and none while the box holds") {
  Session s(0, false);
  proto::UiModel m;
  m.page = speech(0);
  CHECK(find<proto::UiEvent::PageShown>(s.show(m)).has_value());
  REQUIRE(s.g.panels.size() == 3);
  // While the box holds input a new display waits: no new set, the holder kept.
  s.open();
  const std::uint64_t box = s.g.holder_panel;
  s.g.display(2560, 1440, 1.333f);
  s.now += 50;
  (void)s.poll();
  CHECK(s.show(open_box()).empty());
  CHECK(s.g.panels.size() == 3);
  CHECK(s.g.holder_panel == box);
  // Given back, the next show makes the new display's set.
  s.g.key(0x1B, true);
  CHECK(find<proto::UiEvent::Close>(s.poll()).has_value());
  (void)s.show(m);
  CHECK(s.g.panels.size() == 6);
  // Then a set per display, until the sixteenth panel: the old set kept, the refusal counted.
  for (int round = 0; round < 3; ++round) {
    for (const Size& d : kSizes) {
      s.g.display(d.width, d.height, d.content_scale);
      s.now += 50;
      (void)s.poll();
      m.page = speech(static_cast<std::uint8_t>(round * 4 + 1));
      (void)s.show(m);
    }
  }
  CHECK(s.g.bounds_calls == 0);
  CHECK(s.g.panels.size() == GRACEUI_PANELS_PER_MOD);
  CHECK(s.o->surfaces()->counts().refused >= 1);
  CHECK(s.g.refused_lists == 0);
}

TEST_CASE("chat: the box's settings changed while it holds: moved in place, drawn again, the draft kept (§3.6)") {
  Session s;
  s.open();
  s.g.type("Half");
  (void)s.poll();
  const std::size_t made = s.g.panels.size();
  const std::uint64_t box = s.g.holder_panel;
  const std::uint32_t calls = s.g.bounds_calls;
  const std::uint32_t lists = s.g.panels.at(box).lists;
  const surfaces::Display at = display_of(1920, 1080, 1.0f);
  REQUIRE(same_bounds(s.g.panels.at(box).desc, box_on(at)));
  // The same settings again move nothing.
  s.o->surfaces()->style(surfaces::BoxStyle{});
  s.now += 50;
  (void)s.poll();
  CHECK(s.show(open_box()).empty());
  CHECK(s.g.bounds_calls == calls);
  // Wider, taller, larger text and fainter, the times off: the three panels moved once, the lower third above the
  // box's new top; out of bounds, clamped.
  surfaces::BoxStyle st;
  st.width_pct = 99;
  st.rows = 12;
  st.text = 12;
  st.opacity_pct = 60;
  st.times = false;
  s.o->surfaces()->style(st);
  CHECK(s.o->surfaces()->style().width_pct == 70);
  s.now += 50;
  (void)s.poll();
  CHECK(s.show(open_box()).empty());
  CHECK(s.g.bounds_calls == calls + 3);
  CHECK(s.g.bounds_refused == 0);
  CHECK(s.g.panels.size() == made);
  CHECK(s.g.holding);
  CHECK(s.g.holder_panel == box);
  CHECK(same_bounds(s.g.panels.at(box).desc, box_on(at, st)));
  CHECK(s.g.panels.at(box).desc.width == doctest::Approx(1344));
  for (const auto& [id, p] : s.g.panels) {
    if (p.desc.layer == GRACEUI_LAYER_HUD && p.desc.anchor == GRACEUI_ANCHOR_BOTTOM) {
      CHECK(same_bounds(p.desc, surfaces::page_clear_of(at, surfaces::page_panel(at), box_on(at, st))));
    }
  }
  CHECK(s.g.panels.at(box).lists > lists);  // drawn again for its new size
  CHECK(s.g.refused_lists == 0);
  // Set once, it holds: the next shows move nothing.
  s.now += 50;
  (void)s.poll();
  (void)s.show(open_box());
  CHECK(s.g.bounds_calls == calls + 3);
  // Still typed on, and the line sent whole.
  s.g.type("way");
  s.g.key(0x0D, true);
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "Halfway");
}

TEST_CASE("chat: without panel-bounds, the box's settings wait for the next display's new set") {
  Session s(0, false);
  proto::UiModel m;
  m.page = speech(0);
  (void)s.show(m);
  REQUIRE(s.g.panels.size() == 3);
  surfaces::BoxStyle st;
  st.rows = 12;
  s.o->surfaces()->style(st);
  s.now += 50;
  (void)s.poll();
  (void)s.show(m);
  CHECK(s.g.panels.size() == 3);  // no new set for a setting alone
  s.g.display(2560, 1440, 1.333f);
  s.now += 50;
  (void)s.poll();
  (void)s.show(m);
  REQUIRE(s.g.panels.size() == 6);
  const surfaces::Display at = display_of(2560, 1440, 1.333f);
  bool found = false;
  for (const auto& [id, p] : s.g.panels) found = found || same_bounds(p.desc, box_on(at, st));
  CHECK(found);
  CHECK(s.g.bounds_calls == 0);
}

TEST_CASE("chat: the rollback choice granted on the modal layer, answered, and closed by danger (point 2)") {
  Session s;
  proto::UiModel m;
  m.choice = choice(7);
  CHECK(s.show(m).empty());
  REQUIRE(s.g.holding);
  CHECK(s.g.holder_kind == GRACEUI_HOLDER_MODAL);
  CHECK(s.g.last_request.kind == GRACEUI_HOLDER_MODAL);
  CHECK(s.g.last_request.flags == GRACEUI_INPUT_EVENTS);
  const std::uint64_t modal = s.g.holder_panel;
  const fake::Panel* panel = s.g.holder();
  REQUIRE(panel != nullptr);
  CHECK(panel->shown);
  CHECK(panel->desc.layer == GRACEUI_LAYER_MODAL);
  // One holder: the box's request while the choice holds is refused, naming EldenNet's own holder.
  m.chat = open_box().chat;
  auto closed = find<proto::UiEvent::Close>(s.show(m));
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Refused);
  CHECK(closed->detail == "eldennet");
  CHECK(s.g.holder_kind == GRACEUI_HOLDER_MODAL);
  m.chat = proto::ChatBox{};
  // Right moves the focus to "Keep it"; Enter answers it.
  s.g.key(0x27, true);
  s.g.key(0x27, false);
  CHECK(s.poll().empty());
  s.now += 100;
  CHECK(s.show(m).empty());
  s.g.key(0x0D, true);
  auto chose = find<proto::UiEvent::Choose>(s.poll());
  REQUIRE(chose);
  CHECK(chose->panel == 7);
  CHECK(chose->answer == proto::ChoiceAnswer::Keep);
  // The core drops the choice: input given back, the panel hidden.
  CHECK(s.show(proto::UiModel{}).empty());
  CHECK_FALSE(s.g.holding);
  CHECK_FALSE(s.g.panels.at(modal).shown);
  CHECK(s.poll().empty());  // its `released` end, passed over
  // Asked again, then danger: closed with no answer, for the core to ask at the next safe moment.
  m.choice = choice(8);
  CHECK(s.show(m).empty());
  REQUIRE(s.g.holding);
  s.g.end_input(GRACEUI_CLOSED_DANGER);
  const auto ev = s.poll();
  const auto lost = find<proto::UiEvent::ChoiceClosed>(ev);
  REQUIRE(lost);
  CHECK(lost->panel == 8);
  CHECK(lost->reason == proto::CloseReason::InputLost);
  CHECK_FALSE(find<proto::UiEvent::Close>(ev).has_value());
}

TEST_CASE("chat: each holder's events go to the grant they belong to, in the window before a poll (point 6)") {
  SUBCASE("the box given back, the choice granted: the box's end does not close the choice") {
    Session s;
    s.open();
    s.g.type("Not now");
    (void)s.poll();
    proto::UiModel m;  // the box closed by the model, then the choice, with no poll between
    const auto shut = find<proto::UiEvent::Close>(s.show(m));
    REQUIRE(shut);
    CHECK(shut->reason == proto::CloseReason::Shut);
    m.choice = choice(9);
    CHECK(s.show(m).empty());
    REQUIRE(s.g.holder_kind == GRACEUI_HOLDER_MODAL);
    s.g.key(0x28, true);  // Down: "Keep it"
    s.g.key(0x0D, true);
    const auto ev = s.poll();
    CHECK_FALSE(find<proto::UiEvent::ChoiceClosed>(ev).has_value());
    CHECK_FALSE(find<proto::UiEvent::Close>(ev).has_value());
    const auto chose = find<proto::UiEvent::Choose>(ev);
    REQUIRE(chose);
    CHECK(chose->panel == 9);
    CHECK(chose->answer == proto::ChoiceAnswer::Keep);
  }
  SUBCASE("the choice given back and the box granted in the same show: the choice's end does not close the box") {
    Session s;
    proto::UiModel m;
    m.choice = choice(10);
    CHECK(s.show(m).empty());
    REQUIRE(s.g.holder_kind == GRACEUI_HOLDER_MODAL);
    s.g.press("talk");  // silent while the choice holds
    CHECK(s.poll().empty());
    CHECK(s.show(open_box()).empty());  // the choice dropped and the box opened by the core, in one show
    REQUIRE(s.g.holding);
    CHECK(s.g.holder_kind == GRACEUI_HOLDER_PANEL);
    s.g.type("Still here");
    s.g.key(0x0D, true);
    const auto ev = s.poll();
    CHECK_FALSE(find<proto::UiEvent::Close>(ev).has_value());
    CHECK_FALSE(find<proto::UiEvent::ChoiceClosed>(ev).has_value());
    const auto sent = find<proto::UiEvent::Submit>(ev);
    REQUIRE(sent);
    CHECK(sent->text == "Still here");
    CHECK(s.g.holding);
  }
}

TEST_CASE("chat: GraceUI inactive while a holder holds: the core told the box or the choice closed, once (point 5)") {
  SUBCASE("the box") {
    Session s;
    s.open();
    s.g.type("Mid-sentence");
    (void)s.poll();
    s.g.go_inactive();
    CHECK(s.o->banner("EldenNet inactive") == GRACEUI_INACTIVE);  // notices too, outside the notice-only mode
    Overlay::Step step = s.o->step(status(), nullptr, nullptr, s.now);
    CHECK(step.lost);
    const auto closed = find<proto::UiEvent::Close>(step.ui);
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::InputLost);
    CHECK(closed->draft == "Mid-sentence");
    step = s.o->step(status(), nullptr, nullptr, s.now);
    CHECK(step.lost);
    CHECK(step.ui.empty());  // once
    CHECK(s.show(open_box()).empty());
    CHECK(s.g.notices.empty());
  }
  SUBCASE("the choice") {
    Session s;
    proto::UiModel m;
    m.choice = choice(11);
    CHECK(s.show(m).empty());
    REQUIRE(s.g.holding);
    s.g.go_inactive();
    CHECK(s.o->world(GRACEUI_WORLD_DANGER) == GRACEUI_INACTIVE);  // found first by the world state's claim
    const Overlay::Step step = s.o->step(status(), nullptr, nullptr, s.now);
    CHECK(step.lost);
    const auto closed = find<proto::UiEvent::ChoiceClosed>(step.ui);
    REQUIRE(closed);
    CHECK(closed->panel == 11);
    CHECK(closed->reason == proto::CloseReason::InputLost);
  }
}

TEST_CASE("chat: what the box has not taken when its holder ends is discarded, and its end comes (D176)") {
  Session s;
  s.open();
  s.g.type("abc");  // never polled
  s.g.end_input(GRACEUI_CLOSED_DANGER);
  const auto closed = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::InputLost);
  CHECK(closed->draft.empty());
  CHECK(s.g.mail_discarded == 3);
}

namespace {

proto::UiModel heard_box() {
  proto::UiModel m = open_box();
  m.chat.heard_by = {"Lantern-Keeper", "Wren", "Weylin"};  // invented
  m.chat.heard_keys = {"lantern_keeper", "wren", "weylin"};
  return m;
}

void tap(fake::Grace& g, std::uint32_t vk) {
  g.key(vk, true);
  g.key(vk, false);
}

}  // namespace

TEST_CASE("chat: `@` lists who hears; Down and Tab complete a name, and the line goes to them without it (§3.5)") {
  Session s;
  s.open();
  CHECK(s.show(heard_box()).empty());
  s.g.type("@w");
  (void)s.poll();
  REQUIRE(s.show(heard_box()).empty());
  surfaces::Addressing a = s.o->surfaces()->addressing();
  REQUIRE(a.offers.size() == 2);
  CHECK(a.offers[0] == "Wren");
  CHECK(a.offers[1] == "Weylin");
  CHECK(a.chosen == 0);
  tap(s.g, 0x28);  // Down
  (void)s.poll();
  CHECK(s.o->surfaces()->addressing().chosen == 1);
  tap(s.g, 0x28);  // round to the first
  tap(s.g, 0x26);  // and Up back to the second
  (void)s.poll();
  CHECK(s.o->surfaces()->addressing().chosen == 1);
  tap(s.g, 0x09);  // Tab completes "@Weylin "
  CHECK(find<proto::UiEvent::Skip>(s.poll()) == std::nullopt);
  CHECK(s.o->surfaces()->addressing().offers.empty());
  s.g.type("a word");
  s.g.key(0x0D, true);
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "a word");
  CHECK(sent->to == "weylin");
  // Enter completes too, and a name alone sends nothing.
  s.g.type("@wr");
  (void)s.poll();
  tap(s.g, 0x0D);
  CHECK(find<proto::UiEvent::Submit>(s.poll()) == std::nullopt);
  tap(s.g, 0x0D);
  CHECK(find<proto::UiEvent::Submit>(s.poll()) == std::nullopt);
  // The completed name waits in the input.
  s.g.key(0x1B, true);
  const auto closed = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(closed);
  CHECK(closed->draft == "@Wren ");
}

TEST_CASE("chat: Esc puts the `@` list away first; a name that no longer hears keeps the line, with its note") {
  Session s;
  s.open();
  proto::UiModel m = heard_box();
  m.chat.history.push_back(proto::HistoryLine{proto::HistoryLine::Who::Npc, "Old Tam", "Ho."});  // invented
  CHECK(s.show(m).empty());
  s.g.type("@w");
  (void)s.poll();
  REQUIRE_FALSE(s.o->surfaces()->addressing().offers.empty());
  tap(s.g, 0x1B);
  CHECK(find<proto::UiEvent::Close>(s.poll()) == std::nullopt);
  CHECK(s.g.holding);
  CHECK(s.o->surfaces()->addressing().offers.empty());
  s.g.type("e");  // the line changed: the list again, "@we" now Weylin's alone
  (void)s.poll();
  REQUIRE(s.o->surfaces()->addressing().offers.size() == 1);
  CHECK(s.o->surfaces()->addressing().offers[0] == "Weylin");
  // Old Tam spoke earlier but no longer hears: the line stays, with the note, until it changes.
  for (int i = 0; i < 3; ++i) tap(s.g, 0x08);  // Backspace
  s.g.type("@Old Tam are you there?");
  (void)s.poll();
  s.g.key(0x0D, true);
  CHECK(find<proto::UiEvent::Submit>(s.poll()) == std::nullopt);
  CHECK(s.o->surfaces()->addressing().note == "Old Tam cannot hear you now.");
  CHECK(s.g.holding);
  CHECK(s.show(m).empty());
  s.g.type("!");
  (void)s.poll();
  CHECK(s.o->surfaces()->addressing().note.empty());
  // A plain line: as typed, to the rules' pick.
  for (int i = 0; i < 24; ++i) tap(s.g, 0x08);
  s.g.type("Who goes there?");
  s.g.key(0x0D, true);
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "Who goes there?");
  CHECK(sent->to.empty());
}

TEST_CASE("chat: a line the core gives back is put in the input with its note; one given back before the open is not") {
  Session s;
  proto::UiModel m = heard_box();
  m.chat.returned = 4;  // given back in an earlier opening
  m.chat.returned_text = "@Wren an old line";
  m.chat.returned_note = "Wren cannot hear you now.";
  s.g.press("talk");
  REQUIRE(find<proto::UiEvent::OpenChat>(s.poll()).has_value());
  REQUIRE(s.show(m).empty());
  CHECK(s.o->surfaces()->addressing().note.empty());
  m.chat.returned = 5;
  m.chat.returned_text = "@Wren mend it?";
  CHECK(s.show(m).empty());
  CHECK(s.o->surfaces()->addressing().note == "Wren cannot hear you now.");
  CHECK(s.show(m).empty());  // the same serial again: taken once
  s.g.key(0x1B, true);
  const auto closed = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(closed);
  CHECK(closed->draft == "@Wren mend it?");
}

// ---- Proposal 0012 §3.7, §3.8 (part 3a): the pointer and its clicks ----

namespace {

constexpr std::uint32_t kKeysPad = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD;

// The box drawn again: a panel is submitted at most every 100 ms, and what the pointer can click is what was submitted.
std::vector<proto::UiEvent> redraw(Session& s, const proto::UiModel& m) {
  s.now += 120;
  return s.show(m);
}

std::pair<float, float> middle(const surfaces::Hit& h) { return {(h.x0 + h.x1) * 0.5f, (h.y0 + h.y1) * 0.5f}; }

surfaces::Hit hit(Session& s, surfaces::HitKind kind, std::optional<std::size_t> index = std::nullopt) {
  const std::optional<surfaces::Hit> h = s.o->surfaces()->hits().find(kind, index);
  REQUIRE(h.has_value());
  return *h;
}

void click(Session& s, const surfaces::Hit& h) {
  const auto [x, y] = middle(h);
  s.g.pointer(x, y);
  s.g.click(x, y);
}

proto::UiModel long_box(int lines = 20) {
  proto::UiModel m = open_box();
  for (int i = 0; i < lines; ++i) {
    m.chat.history.push_back(proto::HistoryLine{proto::HistoryLine::Who::Npc, "Lantern-Keeper", "Hm."});
  }
  return m;
}

std::string draft_at_close(Session& s) {
  s.g.key(0x1B, true);
  s.g.key(0x1B, false);
  const auto closed = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(closed);
  return closed->draft;
}

}  // namespace

TEST_CASE("chat: opened by the talk key, the box takes the mouse, its pointer at the input row's right end (§3.7)") {
  Session s(0, true, true);
  s.open();
  CHECK(s.g.holder_wants == kKeysMousePad);
  CHECK(s.o->surfaces()->mouse());
  REQUIRE(s.g.pointer_at.has_value());
  const surfaces::Hit input = hit(s, surfaces::HitKind::Input);
  const surfaces::Hit gear = hit(s, surfaces::HitKind::Gear);
  const auto [px, py] = *s.g.pointer_at;
  CHECK(px > input.x1);  // at the right end, on the gear (§3.6), never the screen's centre
  CHECK(px > gear.x0);
  CHECK(px < gear.x1);
  CHECK(py > gear.y0);
  CHECK(py < gear.y1);
  CHECK(py > input.y0);
  CHECK(py < input.y1);
  CHECK(s.g.pointer_shape == GRACEUI_POINTER_ARROW);
}

TEST_CASE("chat: the box of a question of the game's takes the mouse though no key opened it") {
  for (const bool pointer : {true, false}) {
    Session s(0, true, pointer);
    proto::UiModel m = open_box();
    m.chat.question = true;
    m.chat.offers = {"Carry the lamp", "Do not carry it"};
    REQUIRE(s.show(m).empty());
    REQUIRE(s.g.holding);
    CHECK(s.g.holder_wants == (pointer ? kKeysMousePad : kKeysPad));
    CHECK(s.o->surfaces()->mouse() == pointer);
    if (!pointer) continue;
    REQUIRE(s.g.pointer_at.has_value());
    const surfaces::Hit input = hit(s, surfaces::HitKind::Input);
    const auto [px, py] = *s.g.pointer_at;
    CHECK(px > input.x0);
    CHECK(px < input.x1);
    CHECK(py > input.y0);
    CHECK(py < input.y1);
    click(s, hit(s, surfaces::HitKind::Ask, 1));
    const auto said = find<proto::UiEvent::Submit>(s.poll());
    REQUIRE(said);
    CHECK(said->text == "Do not carry it");
  }
  // And any other box that opened by itself leaves it to the game, as before.
  Session s(0, true, true);
  REQUIRE(s.show(open_box()).empty());
  CHECK(s.g.holder_wants == kKeysPad);
}

TEST_CASE("chat: the mouse is the game's again in the frame in which its question ends by itself") {
  proto::UiModel m = open_box();
  m.chat.question = true;
  {  // the game's window went away, or the person did
    Session s(0, true, true);
    REQUIRE(s.show(m).empty());
    REQUIRE(s.o->surfaces()->mouse());
    const auto closed = find<proto::UiEvent::Close>(s.show(proto::UiModel{}));
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::Shut);
    CHECK_FALSE(s.g.holding);
    CHECK_FALSE(s.o->surfaces()->holding());
    CHECK_FALSE(s.o->surfaces()->mouse());
  }
  {  // another box in its place at once, which no key opened; and a question after that
    Session s(0, true, true);
    REQUIRE(s.show(m).empty());
    CHECK(s.show(open_box()).empty());
    REQUIRE(s.g.holding);
    CHECK(s.g.holder_wants == kKeysPad);
    CHECK_FALSE(s.o->surfaces()->mouse());
    CHECK(s.show(m).empty());
    REQUIRE(s.g.holding);
    CHECK(s.g.holder_wants == kKeysMousePad);
    CHECK(s.o->surfaces()->mouse());
  }
}

TEST_CASE("chat: opened by the pad chord, or with a GraceUI before the pointer, the box takes no mouse, as before") {
  {
    Session s(0, true, true);
    s.g.press("talk", 1, GRACEUI_HOTKEY_BY_CHORD);
    REQUIRE(find<proto::UiEvent::OpenChat>(s.poll()));
    REQUIRE(s.show(open_box()).empty());
    REQUIRE(s.g.holding);
    CHECK(s.g.holder_wants == kKeysPad);
    CHECK_FALSE(s.g.pointer_at.has_value());
    CHECK_FALSE(s.o->surfaces()->mouse());
  }
  {
    Session s;  // 0.2.126: no "pointer"
    s.open();
    CHECK(s.g.holder_wants == kKeysPad);
    CHECK_FALSE(s.g.pointer_at.has_value());
    CHECK_FALSE(s.o->surfaces()->mouse());
    s.g.key(0x11, true);  // Ctrl changes nothing without the mouse
    (void)s.poll();
    CHECK(s.g.wants_changes == 0);
  }
}

TEST_CASE("chat: a call-out's box: the camera stays the player's, 80 characters, no `@` list and no sheet (NPC §9.7)") {
  Session s(0, true, true, true);
  s.g.press("talk");
  REQUIRE(find<proto::UiEvent::OpenChat>(s.poll()));
  proto::UiModel m = open_box();
  m.chat.callout = true;
  m.chat.partner = "Castle soldier";
  m.chat.heard_by = {"Castle soldier"};
  m.chat.max_chars = proto::kCalloutMaxChars;
  m.chat.max_bytes = proto::kCalloutMaxBytes;
  REQUIRE(s.show(m).empty());
  REQUIRE(s.g.holding);
  CHECK(s.g.holder_wants == kKeysPad);  // the talk key opened it, and the mouse stays the game's
  CHECK_FALSE(s.g.pointer_at.has_value());
  s.g.pad(0x8000, true);  // Y: no sheet
  (void)s.poll();
  (void)s.show(m);
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  s.now += 1000;
  s.g.type("@c");
  (void)s.poll();
  (void)s.show(m);
  CHECK(s.o->surfaces()->addressing().offers.empty());
  s.g.type(std::string(100, 'a'));
  (void)s.poll();
  s.g.key(0x0D, true);
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "@c" + std::string(78, 'a'));
}

TEST_CASE("chat: the beam over the input, the arrow elsewhere; the wheel, the track, the thumb and Latest (§3.4)") {
  Session s(0, true, true);
  s.open();
  const proto::UiModel m = long_box();
  REQUIRE(redraw(s, m).empty());
  const auto& view = s.o->surfaces()->history();
  REQUIRE(view.total == 20);
  const std::size_t most = view.total - view.shown;
  const surfaces::Hit input = hit(s, surfaces::HitKind::Input);
  const auto [ix, iy] = middle(input);
  s.g.pointer(ix, iy);
  (void)s.poll();
  CHECK(s.g.pointer_shape == GRACEUI_POINTER_TEXT);
  s.g.pointer(ix, input.y0 - 40.0f);  // over the rows
  (void)s.poll();
  CHECK(s.g.pointer_shape == GRACEUI_POINTER_ARROW);
  // The wheel: three rows a notch over the box, earlier away from the player; nothing outside the box.
  s.g.wheel(ix, iy, 1.0f);
  (void)s.poll();
  CHECK(view.back == 3);
  s.g.wheel(-50.0f, iy, 1.0f);
  (void)s.poll();
  CHECK(view.back == 3);
  s.g.wheel(ix, iy, -1.0f);
  (void)s.poll();
  CHECK(view.back == 0);
  // A click on the track above the thumb: a page back.
  REQUIRE(redraw(s, m).empty());
  const surfaces::Hit track = hit(s, surfaces::HitKind::Track);
  const surfaces::Hit thumb = hit(s, surfaces::HitKind::Thumb);
  const float above = (track.y0 + thumb.y0) * 0.5f;  // between the track's top and the thumb, clear of the corner
  REQUIRE(above > surfaces::kCornerPx + 2.0f);
  s.g.click((track.x0 + track.x1) * 0.5f, above);
  (void)s.poll();
  CHECK(view.back == view.shown - 1);
  // "Latest ▾" back to the latest.
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Latest));
  (void)s.poll();
  CHECK(view.back == 0);
  // The thumb dragged to the top: the oldest rows; the view follows the pointer until the button is let go.
  REQUIRE(redraw(s, m).empty());
  const surfaces::Hit at_bottom = hit(s, surfaces::HitKind::Thumb);
  const float travel = s.o->surfaces()->hits().thumb_travel;
  const auto [tx, ty] = middle(at_bottom);
  s.g.button(tx, ty, true);
  s.g.pointer(tx + 300.0f, ty - travel * 0.5f);  // off the track: still the drag
  (void)s.poll();
  CHECK(view.back > 0);
  CHECK(view.back < most);
  s.g.pointer(tx, ty - travel - 50.0f);
  (void)s.poll();
  CHECK(view.back == most);
  s.g.button(tx, ty - travel - 50.0f, false);
  s.g.pointer(tx, ty);  // let go: the view stays
  (void)s.poll();
  CHECK(view.back == most);
  // The hint Earlier: a page back as PgUp.
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Latest));
  (void)s.poll();
  REQUIRE(view.back == 0);
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Hint, 2));
  (void)s.poll();
  CHECK(view.back == view.shown - 1);
}

TEST_CASE("chat: a clicked name in hearing replies to them, replacing the line's address; the foot's too (§3.8)") {
  Session s(0, true, true);
  s.open();
  proto::UiModel m = heard_box();
  m.chat.history.push_back(proto::HistoryLine{proto::HistoryLine::Who::Npc, "Wren", "Well met."});
  m.chat.history.push_back(proto::HistoryLine{proto::HistoryLine::Who::Npc, "Old Tam", "Ho."});  // no longer hears
  REQUIRE(redraw(s, m).empty());
  CHECK_FALSE(s.o->surfaces()->hits().find(surfaces::HitKind::Speaker, 1).has_value());
  s.g.type("hello");
  (void)s.poll();
  click(s, hit(s, surfaces::HitKind::Speaker, 0));
  (void)s.poll();
  REQUIRE(redraw(s, m).empty());
  // The foot's third name replaces Wren's address; the line is kept and goes to Weylin without it.
  click(s, hit(s, surfaces::HitKind::Foot, 2));
  (void)s.poll();
  s.g.key(0x0D, true);
  auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "hello");
  CHECK(sent->to == "weylin");
  // A name clicked over letters typed after '@' takes their place.
  s.g.key(0x0D, false);
  s.g.type("@wr there");
  (void)s.poll();
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Foot, 0));
  (void)s.poll();
  CHECK(draft_at_close(s) == "@Lantern-Keeper there");
}

TEST_CASE("chat: an entry of the partner's own list is said to them by a click, and the line begun stays (O285)") {
  Session s(0, true, true);
  s.open();
  proto::UiModel m = heard_box();
  m.chat.offers = {"See the lamps", "Ask after the ford"};  // invented
  REQUIRE(redraw(s, m).empty());
  s.g.type("hello");
  (void)s.poll();
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Ask, 1));
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "Ask after the ford");
  CHECK(sent->to == (m.chat.partner == "Lantern-Keeper" ? "lantern_keeper" : ""));
  CHECK(draft_at_close(s) == "hello");
}

TEST_CASE("chat: \"+N more\" lists every name in hearing; a row of the list completes it; a hint does its key's deed") {
  Session s(0, true, true);
  s.open();
  proto::UiModel m = open_box();
  m.chat.heard_by.clear();
  m.chat.heard_keys.clear();
  for (int i = 0; i < 9; ++i) {
    m.chat.heard_by.push_back("Somebody Long-Named " + std::to_string(i));  // invented
    m.chat.heard_keys.push_back("somebody_" + std::to_string(i));
  }
  m.chat.partner = m.chat.heard_by[0];
  REQUIRE(redraw(s, m).empty());
  s.g.type("a word");
  (void)s.poll();
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::FootMore));
  (void)s.poll();
  CHECK(s.o->surfaces()->addressing().offers.size() == 9);  // every one, not five
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Offer, 1));
  (void)s.poll();
  CHECK(s.o->surfaces()->addressing().offers.empty());
  // The hint Send sends as Enter: to the name completed, the line kept after it.
  REQUIRE(redraw(s, m).empty());
  click(s, hit(s, surfaces::HitKind::Hint, 0));
  const auto sent = find<proto::UiEvent::Submit>(s.poll());
  REQUIRE(sent);
  CHECK(sent->text == "a word");
  CHECK(sent->to == "somebody_1");
  // A press on one thing and its release on another clicks nothing; a right-click does nothing yet (§5).
  s.g.type("kept");
  (void)s.poll();
  REQUIRE(redraw(s, m).empty());
  const auto [fx, fy] = middle(hit(s, surfaces::HitKind::Foot, 0));
  const auto [hx, hy] = middle(hit(s, surfaces::HitKind::Hint, 1));
  s.g.button(fx, fy, true);
  s.g.button(hx, hy, false);
  s.g.button(hx, hy, true, GRACEUI_BUTTON_RIGHT);
  s.g.button(hx, hy, false, GRACEUI_BUTTON_RIGHT);
  CHECK(find<proto::UiEvent::Close>(s.poll()) == std::nullopt);
  CHECK(s.g.holding);
  // The hint Close closes as Esc, the draft kept.
  click(s, hit(s, surfaces::HitKind::Hint, 1));
  const auto closed = find<proto::UiEvent::Close>(s.poll());
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::Escape);
  CHECK(closed->draft == "kept");
  CHECK_FALSE(s.g.holding);
}

TEST_CASE("chat: the caret where the input is clicked; with Ctrl held the mouse is the game's, the keys the box's") {
  Session s(0, true, true);
  s.open();
  s.g.type("hello");
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  const surfaces::Hit input = hit(s, surfaces::HitKind::Input);
  const float text_x = s.o->surfaces()->hits().text_x;
  s.g.click(text_x + 0.5f, (input.y0 + input.y1) * 0.5f);  // before the first letter
  s.g.type("X");
  (void)s.poll();
  // Ctrl: the mouse to the game (no pointer events come), the keyboard kept (Ctrl's own key edits nothing).
  CHECK_FALSE(s.o->surfaces()->turns());
  s.g.key(0x11, true);
  (void)s.poll();
  CHECK(s.g.holder_wants == kKeysPad);
  CHECK(s.g.wants_changes == 1);
  CHECK_FALSE(s.o->surfaces()->mouse());
  CHECK(s.o->surfaces()->turns());
  s.g.key(0x11, true, true);  // its repeat changes nothing
  (void)s.poll();
  CHECK(s.g.wants_changes == 1);
  s.g.key(0x23, true);  // End, with Ctrl held: the caret to the line's end
  s.g.key(0x23, false);
  s.g.key(0x11, false);
  (void)s.poll();
  CHECK(s.g.holder_wants == kKeysMousePad);
  CHECK(s.g.wants_changes == 2);
  CHECK(s.o->surfaces()->mouse());
  CHECK_FALSE(s.o->surfaces()->turns());
  s.g.type("Y");
  (void)s.poll();
  CHECK(draft_at_close(s) == "XhelloY");
  CHECK_FALSE(s.o->surfaces()->mouse());
}

TEST_CASE(
    "chat: what the box is written in is baked smaller too where GraceUI can, and its small words drawn from it") {
  // Without the cap, with it, and with it in an atlas that had no room for them.
  for (const int how : {0, 1, 2}) {
    CAPTURE(how);
    Session s(how == 0 ? Session::Extra{} : Session::Extra{{GRACEUI_CAP_FACE_SIZES}});
    s.g.sizes_fit = how != 2;
    REQUIRE(s.g.faces.size() == 7);
    CHECK(s.r.surfaces.faces == 7);
    CHECK(s.r.surfaces.sizes == (how == 0 ? 0 : 4));
    for (std::size_t i = 0; i < 7; ++i) {
      CAPTURE(i);
      const bool of_box = i == 0 || i == 2 || i == 3 || i == 4;  // the text's, the ui's, the italic's and the label's
      CHECK(((s.g.faces[i].flags & GRACEUI_FACE_SMALLER) != 0) == (how != 0 && of_box));
    }
    s.open();
    surfaces::BoxStyle least;
    least.size_pct = surfaces::kBoxSizePct.lo;
    s.o->surfaces()->style(least);
    REQUIRE(redraw(s, open_box()).empty());
    const fake::Panel& box = s.g.panels.at(s.g.holder_panel);
    REQUIRE(box.lists != 0);
    REQUIRE(box.last_vertices != 0);
    CHECK((box.last_u > 0.05f) == (how == 1));  // the face's own stand at the atlas's start
    CHECK(s.g.refused_lists == 0);
  }
}

// ---- Proposal 0012 §3.9 (part 3b): moved, resized, attached, kept and reset ----

namespace {

const GraceUiPanelDesc& box_desc(Session& s) {
  REQUIRE(s.g.holding);
  return s.g.panels.at(s.g.holder_panel).desc;
}

}  // namespace

TEST_CASE("chat: the box moved by a drag on its ground: its bounds alone, kept where it is let go (§3.9)") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  const GraceUiPanelDesc first = box_desc(s);
  CHECK(first.x == 0);
  CHECK(first.y == 0);
  CHECK_FALSE(s.o->surfaces()->hits().find(surfaces::HitKind::Reset).has_value());
  const std::uint64_t lists = s.g.panels.at(s.g.holder_panel).lists;
  // A press on the ground (above the rows, away from the corners), then a move up and to the left.
  const float gx = first.width * 0.5f;
  const float gy = 4.0f;
  s.g.pointer(gx, gy);
  s.g.button(gx, gy, true);
  s.g.pointer(gx - 300.0f, gy - 200.0f);
  (void)s.poll();
  CHECK(s.g.pointer_shape == GRACEUI_POINTER_MOVE);
  // The DLL's settings, given again while the player drags, do not undo it.
  s.o->surfaces()->style(surfaces::BoxStyle{});
  REQUIRE(redraw(s, open_box()).empty());
  const GraceUiPanelDesc moved = box_desc(s);
  CHECK(moved.x == doctest::Approx(-300));
  CHECK(moved.y == doctest::Approx(200));
  CHECK(moved.width == first.width);
  CHECK(moved.height == first.height);
  // Away from home it is drawn once more, for Reset; moved again while away, its bounds alone change.
  CHECK(s.g.panels.at(s.g.holder_panel).lists == lists + 1);
  CHECK(s.o->surfaces()->hits().find(surfaces::HitKind::Reset).has_value());
  s.g.pointer(gx + 100.0f, gy);  // in the moved panel's pixels: 200 left of the press and 200 up, in all
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).x == doctest::Approx(-200));
  CHECK(box_desc(s).y == doctest::Approx(200));
  CHECK(s.g.panels.at(s.g.holder_panel).lists == lists + 1);
  CHECK_FALSE(s.o->surfaces()->take_placed().has_value());  // not before it is let go
  s.g.button(gx + 100.0f, gy, false);
  (void)s.poll();
  const auto kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->attach_x == surfaces::AttachX::Free);
  CHECK(kept->attach_y == surfaces::AttachY::Free);
  CHECK(kept->width_pct == 35);
  CHECK(kept->rows == 6);
  CHECK_FALSE(s.o->surfaces()->take_placed().has_value());  // once
  // Dragged near the left edge: attached there, flush; never past it.
  const float left_now = std::floor((1920.0f - first.width) * 0.5f) + box_desc(s).x;
  s.g.button(gx, gy, true);
  s.g.pointer(gx - left_now + 9.0f, gy);
  s.g.button(gx - left_now + 9.0f, gy, false);
  (void)s.poll();
  const auto at_left = s.o->surfaces()->take_placed();
  REQUIRE(at_left);
  CHECK(at_left->attach_x == surfaces::AttachX::Left);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).x == -std::floor((1920.0f - first.width) * 0.5f));
  s.g.button(gx, gy, true);
  s.g.pointer(gx - 500.0f, gy + 900.0f);  // past the left edge and the bottom
  s.g.button(gx - 500.0f, gy + 900.0f, false);
  (void)s.poll();
  const auto corner = s.o->surfaces()->take_placed();
  REQUIRE(corner);
  CHECK(corner->attach_x == surfaces::AttachX::Left);
  CHECK(corner->attach_y == surfaces::AttachY::Bottom);
}

TEST_CASE("chat: the box resized from a corner, the opposite one staying; Reset puts it back (§3.9)") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  const GraceUiPanelDesc first = box_desc(s);
  const float right = std::floor((1920.0f - first.width) * 0.5f) + first.width;
  s.g.pointer(3.0f, 3.0f);  // the top-left corner
  (void)s.poll();
  CHECK(s.g.pointer_shape == GRACEUI_POINTER_RESIZE_NWSE);
  CHECK_FALSE(s.o->surfaces()->hits().find(surfaces::HitKind::Reset).has_value());
  const std::uint64_t lists = s.g.panels.at(s.g.holder_panel).lists;
  s.g.button(3.0f, 3.0f, true);
  s.g.pointer(3.0f - 200.0f, 3.0f - 3 * 21.0f);  // wider by about a tenth of the screen, three rows higher
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  const GraceUiPanelDesc grown = box_desc(s);
  CHECK(grown.width > first.width + 150.0f);
  CHECK(grown.height == doctest::Approx(first.height + 3 * 21.0f));
  CHECK(std::floor((1920.0f - grown.width) * 0.5f) + grown.x + grown.width == doctest::Approx(right).epsilon(0.002));
  CHECK(grown.y == 0);  // still on the bottom edge
  CHECK(s.g.panels.at(s.g.holder_panel).lists > lists);  // a new size, a new list
  s.g.button(-197.0f, -60.0f, false);
  (void)s.poll();
  const auto kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->rows == 9);
  CHECK(kept->width_pct == 45);
  CHECK(kept->attach_y == surfaces::AttachY::Bottom);
  // Away from home: Reset shows at the input row's right end, and a click on it brings the box back.
  REQUIRE(redraw(s, open_box()).empty());
  click(s, hit(s, surfaces::HitKind::Reset));
  (void)s.poll();
  const auto home = s.o->surfaces()->take_placed();
  REQUIRE(home);
  CHECK(surfaces::at_home(*home));
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).width == first.width);
  CHECK(box_desc(s).height == first.height);
  CHECK(box_desc(s).x == 0);
  CHECK_FALSE(s.o->surfaces()->hits().find(surfaces::HitKind::Reset).has_value());
}

TEST_CASE("chat: a box that the screen's height holds back follows the corner all the same") {
  Session s(0, true, true);
  surfaces::BoxStyle big;
  big.size_pct = 200;
  big.rows = 16;
  big.text = 20;
  s.o->surfaces()->style(big);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).height == doctest::Approx(1080.0f).epsilon(0.002));
  s.g.button(3.0f, 3.0f, true);
  s.g.pointer(3.0f, 3.0f + 400.0f);  // from the top-left corner down
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  const float once = box_desc(s).height;
  CHECK(once == doctest::Approx(680.0f).epsilon(0.08));  // to the nearest whole row
  s.g.pointer(3.0f, 3.0f + once - 680.0f);  // the pointer where it was, seen from the box that has moved under it
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).height == once);
}

TEST_CASE("chat: a drag the holder's end or Ctrl cuts short is kept where it was") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  const float gx = box_desc(s).width * 0.5f;
  s.g.button(gx, 4.0f, true);
  s.g.pointer(gx + 120.0f, 4.0f - 150.0f);
  s.g.key(0x11, true);  // Ctrl: the mouse to the game, the drag ended
  (void)s.poll();
  const auto kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->attach_y == surfaces::AttachY::Free);
  s.g.key(0x11, false);
  (void)s.poll();  // the mouse taken back
  s.g.button(gx, 4.0f, true);
  s.g.pointer(gx - 80.0f, 4.0f);
  (void)s.poll();
  CHECK(draft_at_close(s).empty());  // Esc ends the holder mid-drag
  CHECK(s.o->surfaces()->take_placed().has_value());
}

// GraceUI 0.2.201 (D540; the owner, 2027-01-01): the camera while the right button is held. The mouse stays asked for,
// a drag ends where it is, and the line goes on.
TEST_CASE("chat: the camera turned with the right button held: the box stays, and a drag ends") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  CHECK((s.g.last_request.flags & GRACEUI_INPUT_LOOK) == 0);  // an older GraceUI isn't asked for it
  Session n(Session::Extra{{"input-look"}}, 0, true, true);
  n.open();
  REQUIRE(redraw(n, open_box()).empty());
  REQUIRE(n.g.holding);
  REQUIRE((n.g.last_request.flags & GRACEUI_INPUT_LOOK) != 0);
  CHECK((n.g.last_request.flags & GRACEUI_INPUT_POINTER_AT) != 0);
  const float gx = box_desc(n).width * 0.5f;
  n.g.button(gx, 4.0f, true);
  n.g.pointer(gx + 120.0f, 4.0f - 150.0f);
  CHECK_FALSE(n.o->surfaces()->turns());
  n.g.look(true);
  (void)n.poll();
  CHECK(n.o->surfaces()->turns());  // no tap of ours meanwhile
  CHECK(n.o->surfaces()->take_placed().has_value());
  CHECK(n.o->surfaces()->mouse());  // GraceUI takes the pointer away by itself, and gives it back
  CHECK(n.g.wants_changes == 0);
  n.g.type("hi");
  n.g.look(false);
  (void)n.poll();
  CHECK_FALSE(n.o->surfaces()->turns());
  CHECK(n.o->surfaces()->counts().looks == 1);
  // So short that it began and ended between two steps: this step knows it all the same, the next doesn't.
  n.g.look(true);
  n.g.look(false);
  (void)n.poll();
  CHECK(n.o->surfaces()->turns());
  (void)n.poll();
  CHECK_FALSE(n.o->surfaces()->turns());
  n.g.key(0x11, true);
  n.g.key(0x11, false);
  (void)n.poll();
  CHECK(n.o->surfaces()->turns());  // with Ctrl too
  CHECK(n.o->surfaces()->mouse());
  (void)n.poll();
  CHECK_FALSE(n.o->surfaces()->turns());
  n.g.look(true);
  (void)n.poll();
  CHECK(draft_at_close(n) == "hi");
  CHECK_FALSE(n.o->surfaces()->turns());  // the box gone in the middle of it
}

TEST_CASE("chat: the hover: a name brightens at once, its tooltip after 400 ms, a press puts it away (§3.3)") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  const std::uint64_t lists = s.g.panels.at(s.g.holder_panel).lists;
  const surfaces::Hit name = hit(s, surfaces::HitKind::Foot, 0);
  const auto [nx, ny] = middle(name);
  s.g.pointer(nx, ny);
  (void)s.poll();
  const std::uint64_t came = s.now;
  CHECK(s.o->surfaces()->hover().kind == surfaces::HitKind::Foot);
  CHECK_FALSE(s.o->surfaces()->hover().tip);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(s.g.panels.at(s.g.holder_panel).lists == lists + 1);  // drawn again, the name brightened
  const std::uint32_t plain = s.g.panels.at(s.g.holder_panel).last_vertices;
  // Not yet: 320 ms on it.
  s.now = came + 320;
  REQUIRE(s.show(open_box()).empty());
  CHECK_FALSE(s.o->surfaces()->hover().tip);
  CHECK(s.g.panels.at(s.g.holder_panel).lists == lists + 1);
  // 400 ms: the tooltip, where the pointer is.
  s.now = came + 420;
  REQUIRE(s.show(open_box()).empty());
  CHECK(s.o->surfaces()->hover().tip);
  CHECK(s.o->surfaces()->hover().tip_x == nx);
  CHECK(s.g.panels.at(s.g.holder_panel).lists == lists + 2);
  CHECK(s.g.panels.at(s.g.holder_panel).last_vertices > plain);
  // A press puts it away, and it does not come back while the pointer stays on the same name.
  s.g.button(nx, ny, true);
  (void)s.poll();
  CHECK_FALSE(s.o->surfaces()->hover().tip);
  s.g.button(nx, ny, false);
  (void)s.poll();
  s.now += 2000;
  (void)s.show(open_box());
  CHECK_FALSE(s.o->surfaces()->hover().tip);
  // Onto the ground: nothing hovered but the box; Ctrl: nothing at all.
  s.g.pointer(nx, 4.0f);
  (void)s.poll();
  CHECK(s.o->surfaces()->hover().over);
  CHECK(s.o->surfaces()->hover().kind == surfaces::HitKind::None);
  s.g.key(0x11, true);
  (void)s.poll();
  CHECK_FALSE(s.o->surfaces()->hover().over);
}

namespace {

// A panel's rectangle on the screen, from GraceUI's bottom anchor and its offsets (§3.9).
surfaces::BoxRect on_screen(const GraceUiPanelDesc& d) {
  surfaces::BoxRect r;
  r.width = d.width;
  r.height = d.height;
  r.left = std::floor((1920.0f - d.width) * 0.5f) + d.x;
  r.top = 1080.0f - d.height - d.y;
  return r;
}

const fake::Panel& sheet_of(Session& s) {
  const std::uint64_t id = s.o->surfaces()->sheet_panel();
  REQUIRE(id != 0);
  return s.g.panels.at(id);
}

// A click on the sheet's `kind` (row `row`), in the box panel's pixels, where the box's holder gets the pointer.
void click_sheet(Session& s, surfaces::HitKind kind, std::size_t row) {
  const std::optional<surfaces::Hit> h = s.o->surfaces()->sheet_hits().find(kind, row);
  REQUIRE(h.has_value());
  const auto [hx, hy] = middle(*h);
  const surfaces::BoxRect sheet = on_screen(sheet_of(s).desc);
  const surfaces::BoxRect box = on_screen(box_desc(s));
  const float x = sheet.left + hx - box.left;
  const float y = sheet.top + hy - box.top;
  s.g.pointer(x, y);
  s.g.click(x, y);
  (void)s.poll();
}

void pad_press(Session& s, std::uint32_t button) {
  s.g.pad(button, true);
  s.g.pad(button, false);
  (void)s.poll();
}

}  // namespace

TEST_CASE("chat: the gear opens its sheet above the box's right end; each step applies at once and is kept (§3.6)") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  const GraceUiPanelDesc first = box_desc(s);
  const std::size_t panels = s.g.panels.size();
  CHECK(s.o->surfaces()->sheet_panel() == 0);  // no panel for it until it opens
  click(s, hit(s, surfaces::HitKind::Gear));
  CHECK(s.poll().empty());
  CHECK(s.o->surfaces()->sheet_open());
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(s.g.panels.size() == panels + 1);
  CHECK(sheet_of(s).shown);
  CHECK(s.g.holder_panel != s.o->surfaces()->sheet_panel());  // the box keeps the input
  CHECK(s.o->surfaces()->sheet_hits().count == 12);
  const surfaces::BoxRect box = on_screen(first);
  surfaces::BoxRect sheet = on_screen(sheet_of(s).desc);
  CHECK(sheet.left + sheet.width == box.left + box.width);
  CHECK(sheet.top + sheet.height == doctest::Approx(box.top - 6.0f * 0.75f).epsilon(0.002));
  // + on Width: the box at once 36% wide, the sheet still at its right end, and the step kept as a drag's.
  click_sheet(s, surfaces::HitKind::SheetUp, 1);
  const auto wider = s.o->surfaces()->take_placed();
  REQUIRE(wider);
  CHECK(wider->width_pct == 36);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).width > first.width);
  sheet = on_screen(sheet_of(s).desc);
  const surfaces::BoxRect box2 = on_screen(box_desc(s));
  CHECK(sheet.left + sheet.width == box2.left + box2.width);
  CHECK(s.o->surfaces()->sheet_open());  // a step leaves it open
  // − on Opacity, and the DLL's settings given again before it took the step do not undo it.
  click_sheet(s, surfaces::HitKind::SheetDown, 4);
  s.o->surfaces()->style(*wider);  // as the DLL gives back what it kept: 80% still
  CHECK(s.o->surfaces()->style().opacity_pct == 75);
  const auto fainter = s.o->surfaces()->take_placed();
  REQUIRE(fainter);
  CHECK(fainter->opacity_pct == 75);
  CHECK(fainter->width_pct == 36);
  // Times off; Reset brings the place and size back and leaves the rest.
  REQUIRE(redraw(s, open_box()).empty());
  click_sheet(s, surfaces::HitKind::SheetRow, surfaces::kSheetTimes);
  const auto no_times = s.o->surfaces()->take_placed();
  REQUIRE(no_times);
  CHECK_FALSE(no_times->times);
  REQUIRE(redraw(s, open_box()).empty());
  click_sheet(s, surfaces::HitKind::SheetRow, surfaces::kSheetReset);
  const auto home = s.o->surfaces()->take_placed();
  REQUIRE(home);
  CHECK(surfaces::at_home(*home));
  CHECK(home->opacity_pct == 75);
  CHECK_FALSE(home->times);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).width == first.width);
  // Typed keys go nowhere while it is open: Esc closes the sheet, not the box, and the line is as it was.
  s.g.type("ab");
  s.g.key(0x1B, true);
  s.g.key(0x1B, false);
  CHECK(s.poll().empty());
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  CHECK(s.g.holding);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK_FALSE(sheet_of(s).shown);
  CHECK(draft_at_close(s).empty());
}

TEST_CASE("chat: the pad's Y opens the sheet, the D-pad walks and steps it, A toggles, B closes; a press outside it") {
  Session s(0, true, true);
  s.open();
  REQUIRE(redraw(s, open_box()).empty());
  pad_press(s, 0x8000);  // Y
  CHECK(s.o->surfaces()->sheet_open());
  CHECK(s.o->surfaces()->sheet_focus() == 0);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(sheet_of(s).shown);
  // Down to Times, A turns it off; up to Opacity, left a step down; the row walk goes round.
  for (std::size_t i = 0; i < surfaces::kSheetTimes; ++i) pad_press(s, 0x0002);
  CHECK(s.o->surfaces()->sheet_focus() == surfaces::kSheetTimes);
  pad_press(s, 0x1000);  // A
  auto kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK_FALSE(kept->times);
  pad_press(s, 0x0001);
  pad_press(s, 0x0004);  // left
  kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->opacity_pct == 75);
  pad_press(s, 0x0008);  // right: back to 80
  kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->opacity_pct == 80);
  for (int i = 0; i < 4; ++i) pad_press(s, 0x0001);
  CHECK(s.o->surfaces()->sheet_focus() == 0);
  pad_press(s, 0x0001);
  CHECK(s.o->surfaces()->sheet_focus() == surfaces::kSheetReset);
  pad_press(s, 0x0004);  // a step on Reset does nothing; at home, A does nothing either
  pad_press(s, 0x1000);
  CHECK_FALSE(s.o->surfaces()->take_placed().has_value());
  // The arrows and Enter as the D-pad and A.
  s.g.key(0x28, true);
  s.g.key(0x28, false);
  s.g.key(0x27, true);  // right on Size
  s.g.key(0x27, false);
  (void)s.poll();
  CHECK(s.o->surfaces()->sheet_focus() == 0);
  kept = s.o->surfaces()->take_placed();
  REQUIRE(kept);
  CHECK(kept->size_pct == 105);
  // B closes the sheet and keeps the box; Y opens it again, and Y closes it.
  pad_press(s, 0x2000);
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  CHECK(s.g.holding);
  pad_press(s, 0x8000);
  CHECK(s.o->surfaces()->sheet_open());
  pad_press(s, 0x8000);
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  // A press outside it, on the box's ground, closes it and starts no drag; the gear again closes it too.
  REQUIRE(redraw(s, open_box()).empty());
  click(s, hit(s, surfaces::HitKind::Gear));
  (void)s.poll();
  CHECK(s.o->surfaces()->sheet_open());
  const GraceUiPanelDesc before = box_desc(s);
  const float gx = before.width * 0.5f;
  s.g.pointer(gx, 4.0f);
  s.g.button(gx, 4.0f, true);
  s.g.pointer(gx - 200.0f, 4.0f - 100.0f);
  s.g.button(gx - 200.0f, 4.0f - 100.0f, false);
  (void)s.poll();
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  CHECK_FALSE(s.o->surfaces()->take_placed().has_value());
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(box_desc(s).x == before.x);
  CHECK(box_desc(s).y == before.y);
  click(s, hit(s, surfaces::HitKind::Gear));
  (void)s.poll();
  CHECK(s.o->surfaces()->sheet_open());
  click(s, hit(s, surfaces::HitKind::Gear));
  (void)s.poll();
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  // The holder's end closes it with the box.
  pad_press(s, 0x8000);
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(sheet_of(s).shown);
  s.g.key(0x1B, true);  // the first Esc the sheet's
  s.g.key(0x1B, false);
  CHECK(s.poll().empty());
  CHECK(draft_at_close(s).empty());  // the second the box's
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  CHECK_FALSE(sheet_of(s).shown);
}

namespace {

// The sheet's link clicked as the player would, and what the polls after it gave (the holder's end comes in its mail).
std::vector<proto::UiEvent> click_link(Session& s) {
  const std::optional<surfaces::Hit> h = s.o->surfaces()->sheet_hits().find(surfaces::HitKind::SheetLink, 0);
  REQUIRE(h.has_value());
  const auto [hx, hy] = middle(*h);
  const surfaces::BoxRect sheet = on_screen(sheet_of(s).desc);
  const surfaces::BoxRect box = on_screen(box_desc(s));
  const float x = sheet.left + hx - box.left;
  const float y = sheet.top + hy - box.top;
  s.g.pointer(x, y);
  s.g.click(x, y);
  std::vector<proto::UiEvent> ev = s.poll();
  for (proto::UiEvent& e : s.poll()) ev.push_back(std::move(e));
  return ev;
}

}  // namespace

TEST_CASE("chat: on a pad the box asks GraceUI for Steam's keyboard beside its line (NPC §5.6, D276)") {
  using K = surfaces::BoxHands::Keyboard;
  constexpr std::uint32_t kA = 0x1000, kB = 0x2000;
  const auto by_chord = [](Session& s, const proto::UiModel& m) {
    s.g.press("talk", 1, GRACEUI_HOTKEY_BY_CHORD);
    REQUIRE(find<proto::UiEvent::OpenChat>(s.poll()).has_value());
    REQUIRE(s.show(m).empty());
    REQUIRE(s.g.holding);
  };
  const auto press = [](Session& s, std::uint32_t button) {
    s.g.pad(button, true);
    s.g.pad(button, false);
    s.now += 20;
    return s.poll();
  };
  const auto with_keyboard = [](bool shows) {
    Session::Extra x;
    x.caps = {"pad-keyboard"};
    x.steam_keyboard = shows;
    return x;
  };
  {  // Opened by the chord: asked for at once, beside the input row, for the box's own panel.
    Session s(with_keyboard(true));
    by_chord(s, open_box());
    REQUIRE(s.g.keyboards.size() == 1);
    const GraceUiPadKeyboard k = s.g.keyboards.front();
    CHECK(k.mode == GRACEUI_PAD_KEYBOARD_LINE);
    CHECK(k.panel == s.g.holder_panel);
    const surfaces::Hit row = hit(s, surfaces::HitKind::Input);
    CHECK(k.x == row.x0);
    CHECK(k.y == row.y0);
    CHECK(k.width == row.x1 - row.x0);
    CHECK(k.height == row.y1 - row.y0);
    CHECK(s.o->surfaces()->take_keyboard() == GRACEUI_OK);
    CHECK_FALSE(s.o->surfaces()->take_keyboard().has_value());  // once
    CHECK(s.o->surfaces()->hands().pad);
    CHECK(s.o->surfaces()->hands().keyboard == K::Shown);
    // It types as keys do: the line takes them, and the box still names the pad's buttons.
    s.g.key('H', true);
    s.g.type("hello");
    (void)s.poll();
    CHECK(s.o->surfaces()->hands().pad);
    // A with words in the line sends them and asks for nothing; A with none asks again, and never sends.
    const auto sent = find<proto::UiEvent::Submit>(press(s, kA));
    REQUIRE(sent);
    CHECK(sent->text == "hello");
    CHECK(s.g.keyboards.size() == 1);
    CHECK_FALSE(find<proto::UiEvent::Submit>(press(s, kA)).has_value());
    CHECK(s.g.keyboards.size() == 2);
    // Its Enter sends too, and an empty Enter does nothing.
    s.g.type("more");
    s.g.key(0x0D, true);
    CHECK(find<proto::UiEvent::Submit>(s.poll()).has_value());
    s.g.key(0x0D, true);
    CHECK_FALSE(find<proto::UiEvent::Submit>(s.poll()).has_value());
    CHECK(s.g.keyboards.size() == 2);
    // B closes the box; GraceUI takes the keyboard down with its holder, and EldenNet asks for nothing more.
    const std::uint32_t calls = s.g.keyboard_calls;
    CHECK(find<proto::UiEvent::Close>(press(s, kB)).has_value());
    CHECK(s.g.keyboard_calls == calls);
    (void)s.show(proto::UiModel{});
    CHECK_FALSE(s.g.keyboard_up);
  }
  {  // Behind another window the box stays and its keyboard goes with GraceUI's holder: in front again, A asks anew.
    Session s(with_keyboard(true));
    by_chord(s, open_box());
    REQUIRE(s.o->surfaces()->hands().keyboard == K::Shown);
    s.g.end_input(GRACEUI_CLOSED_FOCUS_LOST);
    CHECK(s.poll().empty());
    REQUIRE(s.o->surfaces()->away());
    s.now += 300;
    CHECK(s.show(open_box()).empty());
    CHECK(s.g.holding);
    CHECK(s.o->surfaces()->hands().keyboard == K::Unasked);
    CHECK(s.g.keyboards.size() == 1);  // nothing comes up by itself
    (void)press(s, kA);
    CHECK(s.g.keyboards.size() == 2);
    CHECK(s.o->surfaces()->hands().keyboard == K::Shown);
  }
  {  // A call-out's box likewise (NPC §9.7).
    Session s(with_keyboard(true));
    proto::UiModel m = open_box();
    m.chat.callout = true;
    by_chord(s, m);
    CHECK(s.g.keyboards.size() == 1);
  }
  {  // Steam has none to show: the box says so and stays usable; A asks once more, for Big Picture may be on by then.
    Session s(with_keyboard(false));
    by_chord(s, open_box());
    CHECK(s.g.keyboard_calls == 1);
    CHECK(s.o->surfaces()->take_keyboard() == GRACEUI_UNAVAILABLE);
    CHECK(s.o->surfaces()->hands().keyboard == K::None);
    CHECK(s.g.holding);
    s.g.steam_keyboard = true;
    (void)press(s, kA);
    CHECK(s.o->surfaces()->hands().keyboard == K::Shown);
    CHECK(s.g.keyboards.size() == 1);
  }
  {  // ... and a key of a real keyboard brings the keys' names back.
    Session s(with_keyboard(false));
    by_chord(s, open_box());
    CHECK(s.o->surfaces()->hands().pad);
    s.g.key('H', true);
    s.g.type("h");
    (void)s.poll();
    CHECK_FALSE(s.o->surfaces()->hands().pad);
  }
  {  // Opened by the talk key: nothing asked for, until the pad's A is pressed on an empty line.
    Session s(with_keyboard(true));
    s.open();
    CHECK(s.g.keyboard_calls == 0);
    CHECK_FALSE(s.o->surfaces()->hands().pad);
    (void)press(s, kA);
    CHECK(s.g.keyboards.size() == 1);
    CHECK(s.o->surfaces()->hands().pad);
  }
  {  // A GraceUI without it: never called, and the box says how to type.
    Session s;
    by_chord(s, open_box());
    CHECK(s.g.keyboard_calls == 0);
    CHECK_FALSE(s.o->surfaces()->take_keyboard().has_value());
    CHECK(s.o->surfaces()->hands().keyboard == K::None);
  }
}

TEST_CASE("chat: the sheet's last line opens its settings' page in GraceUI's menu; the box closes, its draft kept (§3.6)") {
  Session s(0, true, true, true);  // GraceUI 0.2.140: open_page (D375)
  s.open();
  s.g.type("half a line");
  (void)s.poll();
  REQUIRE(redraw(s, open_box()).empty());
  click(s, hit(s, surfaces::HitKind::Gear));
  (void)s.poll();
  REQUIRE(s.o->surfaces()->sheet_open());
  REQUIRE(redraw(s, open_box()).empty());
  CHECK(s.o->surfaces()->sheet_hits().count == 13);  // the steps, the rows and the link
  // Not now (danger, loading, the game's menu): nothing changes, the sheet open and the box holding.
  s.g.open_page_answer = GRACEUI_INPUT_NOT_NOW;
  CHECK_FALSE(find<proto::UiEvent::Close>(click_link(s)).has_value());
  auto opened = s.o->surfaces()->take_opened_page();
  REQUIRE(opened);
  CHECK(opened->status == GRACEUI_OK);
  CHECK(opened->answer.answer == GRACEUI_INPUT_NOT_NOW);
  CHECK(opened->answer.why == GRACEUI_NOT_NOW_DANGER);
  CHECK(s.o->surfaces()->sheet_open());
  CHECK(s.g.holding);
  CHECK(s.g.menu_pages.empty());
  // Refused, naming another holder: the same.
  s.g.open_page_answer = GRACEUI_INPUT_REFUSED;
  s.g.holder_name = "another-mod";
  CHECK_FALSE(find<proto::UiEvent::Close>(click_link(s)).has_value());
  opened = s.o->surfaces()->take_opened_page();
  REQUIRE(opened);
  CHECK(opened->answer.answer == GRACEUI_INPUT_REFUSED);
  CHECK(opened->answer.holder_kind == GRACEUI_HOLDER_PANEL);
  CHECK(s.g.holding);
  // Granted: GraceUI's menu on Settings › Interface, the box's holder ended with GRACEUI_CLOSED_OPEN_PAGE, and the box
  // closed as the menu key closes it, its draft going back to the core.
  s.g.open_page_answer = GRACEUI_INPUT_GRANTED;
  const auto closed = find<proto::UiEvent::Close>(click_link(s));
  REQUIRE(closed);
  CHECK(closed->reason == proto::CloseReason::OpenPage);
  CHECK(closed->draft == "half a line");
  CHECK(s.g.menu_pages == std::vector<std::string>{"settings.interface"});
  CHECK(s.g.open_page_calls == 3);
  CHECK_FALSE(s.g.holding);
  CHECK_FALSE(s.o->surfaces()->sheet_open());
  opened = s.o->surfaces()->take_opened_page();
  REQUIRE(opened);
  CHECK(opened->answer.answer == GRACEUI_INPUT_GRANTED);
  CHECK_FALSE(s.o->surfaces()->take_opened_page().has_value());  // once
}

TEST_CASE("chat: with open_page the keys and the pad walk on to the sheet's link and open it; before it, words alone") {
  {
    Session s(0, true, true, true);
    s.open();
    REQUIRE(redraw(s, open_box()).empty());
    pad_press(s, 0x8000);  // Y
    for (std::size_t i = 0; i < surfaces::kSheetRows; ++i) pad_press(s, 0x0002);  // down past Place and size
    CHECK(s.o->surfaces()->sheet_focus() == surfaces::kSheetRows);
    REQUIRE(redraw(s, open_box()).empty());  // its ring drawn
    pad_press(s, 0x0008);                    // a step on the link does nothing
    CHECK(s.g.open_page_calls == 0);
    CHECK_FALSE(s.o->surfaces()->take_placed().has_value());
    pad_press(s, 0x0002);  // round to Width
    CHECK(s.o->surfaces()->sheet_focus() == 0);
    pad_press(s, 0x0001);  // up again: the link
    CHECK(s.o->surfaces()->sheet_focus() == surfaces::kSheetRows);
    s.g.key(0x0D, true);  // Enter, as A
    s.g.key(0x0D, false);
    std::vector<proto::UiEvent> ev = s.poll();
    for (proto::UiEvent& e : s.poll()) ev.push_back(std::move(e));
    const auto closed = find<proto::UiEvent::Close>(ev);
    REQUIRE(closed);
    CHECK(closed->reason == proto::CloseReason::OpenPage);
    CHECK(s.g.menu_pages == std::vector<std::string>{"settings.interface"});
  }
  {
    Session s(0, true, true, false);  // GraceUI 0.2.139: no open_page
    s.open();
    REQUIRE(redraw(s, open_box()).empty());
    pad_press(s, 0x8000);
    REQUIRE(redraw(s, open_box()).empty());
    CHECK(s.o->surfaces()->sheet_hits().count == 12);
    CHECK_FALSE(s.o->surfaces()->sheet_hits().find(surfaces::HitKind::SheetLink, 0).has_value());
    for (std::size_t i = 0; i < surfaces::kSheetRows; ++i) pad_press(s, 0x0002);  // round to Width
    CHECK(s.o->surfaces()->sheet_focus() == 0);
    CHECK(s.g.open_page_calls == 0);
    CHECK(s.g.holding);
  }
}

TEST_CASE("chat: the pick's name fades in over 120 ms, a step ahead, once its dots showed; one known sooner at once") {
  // NPC §5.1; proposal 0012 §3.5: at the pick, the name takes the dots' place, fading in over 120 ms.
  using Who = proto::HistoryLine::Who;
  const auto picking = [] {
    proto::HistoryLine l{Who::Tarnished, "", "Good evening."};
    l.picking = true;
    return l;
  };
  const auto picked = [](std::string listener) {
    proto::HistoryLine l{Who::Tarnished, "", "Good evening."};
    l.to = Who::Npc;
    l.listener = std::move(listener);
    return l;
  };
  const auto opened = [](Session& s) {
    s.g.press("talk");
    (void)s.poll();
    proto::UiModel m = open_box();
    m.chat.history = {{Who::Npc, "Lantern-Keeper", "Hm.", false}};
    REQUIRE(s.show(m).empty());
    REQUIRE(s.g.holding);
    return m;
  };
  SUBCASE("picked after the dots: the partner") {
    Session s;
    proto::UiModel m = opened(s);
    const Surfaces& sf = *s.o->surfaces();
    m.chat.history.push_back(picking());
    (void)s.show(m);
    s.now += 400;
    (void)s.show(m);
    CHECK(sf.history().dots == 1);
    CHECK(sf.history().fade_line == SIZE_MAX);
    m.chat.history.back() = picked("Lantern-Keeper");
    s.now += 100;
    (void)s.show(m);
    // A step ahead (T6's pace): the first list after the pick is drawn until the next, 100 ms on.
    CHECK(sf.history().fade_line == 1);
    CHECK(sf.history().fade == doctest::Approx(100.0f / 120.0f));
    s.now += 10;
    (void)s.show(m);
    CHECK(sf.history().fade == doctest::Approx(110.0f / 120.0f));
    s.now += 10;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);  // whole
    CHECK(sf.history().fade == doctest::Approx(1.0f));
    s.now += 100;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);  // and only once
  }
  SUBCASE("picked within 150 ms: the name at once") {
    Session s;
    proto::UiModel m = opened(s);
    const Surfaces& sf = *s.o->surfaces();
    m.chat.history.push_back(picking());
    (void)s.show(m);
    s.now += 100;
    m.chat.history.back() = picked("Lantern-Keeper");
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);
  }
  SUBCASE("another picked: the box moves, and the line comes back in its new conversation, then fades in") {
    Session s;
    proto::UiModel m = opened(s);
    const Surfaces& sf = *s.o->surfaces();
    m.chat.history.push_back(picking());
    (void)s.show(m);
    s.now += 500;
    (void)s.show(m);
    m.chat.history.pop_back();  // the first conversation ended; the next not open yet
    s.now += 100;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);
    s.now += 900;
    m.chat.conv = 2;
    m.chat.partner = "Moss-Weaver";
    m.chat.history.push_back(picked("Moss-Weaver"));
    (void)s.show(m);
    CHECK(sf.history().fade_line == 1);
    CHECK(sf.history().fade == doctest::Approx(100.0f / 120.0f));
  }
  SUBCASE("the same words said before: the older line never fades while the box moves") {
    Session s;
    proto::UiModel m = opened(s);
    const Surfaces& sf = *s.o->surfaces();
    m.chat.history.push_back(picked("Lantern-Keeper"));  // said before, word for word
    m.chat.history.push_back({Who::Npc, "Lantern-Keeper", "Evening.", false});
    (void)s.show(m);
    m.chat.history.push_back(picking());
    (void)s.show(m);
    s.now += 500;
    (void)s.show(m);
    m.chat.history.pop_back();
    s.now += 100;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);
    s.now += 400;
    m.chat.history.push_back(picked("Moss-Weaver"));
    (void)s.show(m);
    CHECK(sf.history().fade_line == 3);
  }
  SUBCASE("no one picked: \"You\" alone, nothing fades") {
    Session s;
    proto::UiModel m = opened(s);
    const Surfaces& sf = *s.o->surfaces();
    m.chat.history.push_back(picking());
    (void)s.show(m);
    s.now += 500;
    (void)s.show(m);
    m.chat.history.back().picking = false;
    s.now += 100;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);
    m.chat.history.back() = picked("Lantern-Keeper");  // the same words, later: not the pick's
    s.now += 100;
    (void)s.show(m);
    CHECK(sf.history().fade_line == SIZE_MAX);
  }
}
