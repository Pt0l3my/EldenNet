// en-overlay's connection against the fake GraceUI (fake_grace.hpp; the Windows builds): connect's answers, the banner
// and the badge as notices, the world-state claims, the F11 view on Dear ImGui's core (its atlas in the registration
// window, a hidden panel, F11 through poll, lists that pass GraceUI's checks), the Mark's hotkey, and either hotkey
// registered unbound (D164); and Grace's ABI review of 0.2.126: either hotkey read again when the player rebinds it, a
// notice cut on a character's start and a note's duration, answers within GraceUI's deadlines, and the fake's own
// fidelity (each struct read and written as far as its size, a hidden panel's input not now).
#include <doctest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "en/overlay/overlay.hpp"
#include "en/overlay/setup.hpp"
#include "en/overlay/surfaces.hpp"
#include "devkit_fixture.hpp"
#include "fake_grace.hpp"
#include "samples_fixture.hpp"

using namespace en::overlay;

namespace {

Options options(bool view, bool mark = false) {
  Options o;
  o.version = {0, 1, 0};
  o.view = view;
  o.mark = mark;
  return o;
}

ViewStatus status() {
  ViewStatus s;
  s.version = {0, 1, 0};
  s.init = "ready";
  s.phase = "title";
  s.level = "L2";
  s.snapshots = 42;
  return s;
}

std::unique_ptr<Overlay> connect(fake::Grace& g, const Options& o, Report& r) {
  return std::unique_ptr<Overlay>(Overlay::connect(graceui::Api(g.api()), o, r));
}

}  // namespace

TEST_CASE("overlay: connect as eldennet, with EldenNet's floor and the caps it uses") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  CHECK(r.outcome == Outcome::Connected);
  CHECK(g.id == "eldennet");
  CHECK(g.name == "EldenNet");
  CHECK(g.floor == GRACEUI_VERSION_PACK(0, 2, 201));  // GraceUI 0.2.201: protocol 1.45's pages (D543)
  CHECK(g.mod_version == GRACEUI_VERSION_PACK(0, 1, 0));
  CHECK(g.mod_caps == "notices world-state hotkeys hotkey-bindings log");
  CHECK(std::string(r.view) == "off");
  CHECK(r.world);
  CHECK(r.hotkeys);
  CHECK(g.panels.empty());
  CHECK(g.hotkeys.empty());
  CHECK(g.textures.empty());
  CHECK_FALSE(o->notices_only());
}

TEST_CASE("overlay: a failed connect leaves EldenNet headless, each answer named") {
  struct Case {
    GraceUiStatus status;
    std::uint32_t reason;
    Outcome outcome;
  };
  for (const Case c : {Case{GRACEUI_TOO_OLD, 0, Outcome::TooOld}, Case{GRACEUI_DUPLICATE_ID, 0, Outcome::DuplicateId},
                       Case{GRACEUI_REFUSED, GRACEUI_REFUSED_CAPS, Outcome::Refused},
                       Case{GRACEUI_INACTIVE, GRACEUI_INACTIVE_HOST_FAILED, Outcome::Inactive},
                       Case{GRACEUI_INACTIVE, GRACEUI_INACTIVE_RENDER_DEAD, Outcome::Inactive}}) {
    fake::Grace g;
    g.connect_status = c.status;
    g.connect_reason = c.reason;
    Report r;
    auto o = connect(g, options(true), r);
    CHECK(o == nullptr);
    CHECK(r.outcome == c.outcome);
    CHECK(r.reason == c.reason);
    CHECK(g.notice_calls.empty());
  }
  Report r;
  CHECK(Overlay::connect(graceui::Api(), options(true), r) == nullptr);
  CHECK(r.outcome == Outcome::Absent);
  // An older table without connect's slot answers not_yet, and nothing is called.
  fake::Grace g;
  g.table_size = 16;
  CHECK(connect(g, options(true), r) == nullptr);
  CHECK(r.outcome == Outcome::NotYet);
  CHECK(g.connects == 0);
  CHECK(std::string(to_string(Outcome::NoticesOnly)) == "notices_only");
}

TEST_CASE("overlay: the banner is one notice under EldenNet's key, replaced in place and withdrawn by an empty text") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  CHECK(o->banner("EldenNet inactive: game build 3.14.15.0 not supported yet") == GRACEUI_OK);
  CHECK(o->banner("EldenNet inactive: game build 3.14.15.0 not supported yet") == GRACEUI_OK);  // the same: no call
  CHECK(g.notice_calls.size() == 1);
  CHECK(g.notices.at(kBannerKey) == "EldenNet inactive: game build 3.14.15.0 not supported yet");
  CHECK(o->banner("EldenNet inactive: the game did not finish starting") == GRACEUI_OK);
  CHECK(g.notices.size() == 1);
  CHECK(g.notices.at(kBannerKey) == "EldenNet inactive: the game did not finish starting");
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_OK);
  CHECK(g.notices.at(kBadgeKey) == "EldenNet paused (multiplayer)");
  CHECK(o->badge("") == GRACEUI_OK);
  CHECK(g.notices.count(kBadgeKey) == 0);
  CHECK(o->badge("") == GRACEUI_OK);  // nothing showing: nothing called
  CHECK(o->banner("") == GRACEUI_OK);
  CHECK(g.notices.empty());
  CHECK(g.notice_calls.size() == 5);
  // A text past 512 bytes is cut to fit, never refused.
  CHECK(o->banner(std::string(600, 'a')) == GRACEUI_OK);
  CHECK(g.notices.at(kBannerKey).size() == GRACEUI_NOTICE_TEXT_MAX);
}

TEST_CASE("overlay: a banner or badge GraceUI answers full is not kept, so the same text again calls GraceUI") {
  // WHY§900: GraceUI's four notices a mod (D329), here the badge's, the toasts' and the content's. A full answer was
  // not shown, so the text is not kept and the DLL's next tick posts it again; once a key is free it shows.
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_OK);
  g.notices[3] = "a toast";
  g.notices[4] = "another toast";
  g.notices[5] = "the content's problem";
  CHECK(o->banner("EldenNet inactive: the game did not finish starting") == GRACEUI_FULL);
  CHECK(g.notices.count(kBannerKey) == 0);
  const std::size_t calls = g.notice_calls.size();
  CHECK(o->banner("EldenNet inactive: the game did not finish starting") == GRACEUI_FULL);  // called again
  CHECK(g.notice_calls.size() == calls + 1);
  g.notices.erase(5);  // the content's notice ran out
  CHECK(o->banner("EldenNet inactive: the game did not finish starting") == GRACEUI_OK);
  CHECK(g.notices.at(kBannerKey) == "EldenNet inactive: the game did not finish starting");
  CHECK(o->banner("EldenNet inactive: the game did not finish starting") == GRACEUI_OK);  // shown now: no call
  CHECK(g.notice_calls.size() == calls + 2);
  // The badge likewise.
  CHECK(o->badge("") == GRACEUI_OK);
  g.notices[5] = "the content's problem";
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_FULL);
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_FULL);
  CHECK(g.notice_calls.size() == calls + 5);
  g.notices.erase(4);
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_OK);
  CHECK(g.notices.at(kBadgeKey) == "EldenNet paused (multiplayer)");
}

TEST_CASE("overlay: EldenNet's own lines in GraceUI's log at connect, behind the cap, each one line of GraceUI's") {
  // S13.2.l (D323): the outcome of each part asked for, the view's hotkey left unbound, in fixed words.
  const auto fits = [](const std::pair<std::uint32_t, std::string>& line) {
    return std::string("eldennet warning: ").size() + line.second.size() <= 160;  // GraceUI's line, uncut
  };
  SUBCASE("connected, nothing amiss: one line") {
    fake::Grace g;
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK(o->grace_logs());
    REQUIRE(g.log_lines.size() == 1);
    CHECK(g.log_lines[0].first == GRACEUI_LOG_INFO);
    CHECK(g.log_lines[0].second == "connected: debug view ready");
  }
  SUBCASE("the version in full goes first (O263)") {
    fake::Grace g;
    Report r;
    Options with = options(true);
    with.label = "0.1.0-prealpha.8";
    auto o = connect(g, with, r);
    REQUIRE(o != nullptr);
    REQUIRE(g.log_lines.size() == 2);
    CHECK(g.log_lines[0].first == GRACEUI_LOG_INFO);
    CHECK(g.log_lines[0].second == "EldenNet 0.1.0-prealpha.8");
    CHECK(g.log_lines[1].second == "connected: debug view ready");
  }
  SUBCASE("F11 taken first: the view is made, and a warning says what its unbound hotkey means") {
    fake::Grace g;
    g.taken_keys = {kKeyF11};
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    REQUIRE(g.log_lines.size() == 2);
    CHECK(g.log_lines[0].first == GRACEUI_LOG_INFO);
    CHECK(g.log_lines[0].second == "connected: debug view made");
    CHECK(g.log_lines[1].first == GRACEUI_LOG_WARNING);
    CHECK(g.log_lines[1].second.find("(F11) is unbound") != std::string::npos);
    for (const auto& line : g.log_lines) CHECK(fits(line));
  }
  SUBCASE("a GraceUI before 0.2.100: no cap, no line, and grace_log answers not yet") {
    fake::Grace g;
    g.caps.erase(std::find(g.caps.begin(), g.caps.end(), "log"));
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK_FALSE(o->grace_logs());
    CHECK(g.log_lines.empty());
    CHECK(o->grace_log(GRACEUI_LOG_INFO, "a line") == GRACEUI_NOT_YET);
  }
  SUBCASE("the notice-only mode: GraceUI's log is inactive, so nothing is written") {
    fake::Grace g;
    g.connect_status = GRACEUI_INACTIVE;
    g.connect_reason = GRACEUI_INACTIVE_ANTI_CHEAT;
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK(o->grace_log(GRACEUI_LOG_INFO, "a line") == GRACEUI_NOT_YET);
    CHECK(g.log_lines.empty());
  }
}

TEST_CASE("overlay: GraceUI's refusals in its log, at the first and at most once a minute after it") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true), r);
  REQUIRE(o != nullptr);
  g.log_lines.clear();
  g.panels.clear();  // the view's panel gone: its submit and its show refused
  g.press("debug-view");
  Overlay::Step s = o->step(status(), nullptr, nullptr, 1000);
  CHECK(s.refused == GRACEUI_REFUSED);
  CHECK(g.log_lines.empty());  // written at the next step
  (void)o->step(status(), nullptr, nullptr, 1100);
  REQUIRE(g.log_lines.size() == 1);
  CHECK(g.log_lines[0].first == GRACEUI_LOG_WARNING);
  CHECK(g.log_lines[0].second == "GraceUI refused 2 of EldenNet's draw lists and panel calls this session");
  g.press("debug-view");
  (void)o->step(status(), nullptr, nullptr, 2000);
  (void)o->step(status(), nullptr, nullptr, 30000);
  CHECK(g.log_lines.size() == 1);  // within the minute: nothing more
  g.log_full = true;               // past GraceUI's budget: dropped, tried again
  (void)o->step(status(), nullptr, nullptr, 61100);
  CHECK(g.log_lines.size() == 1);
  g.log_full = false;
  (void)o->step(status(), nullptr, nullptr, 61200);
  REQUIRE(g.log_lines.size() == 2);
  CHECK(g.log_lines[1].second == "GraceUI refused 4 of EldenNet's draw lists and panel calls this session");
  (void)o->step(status(), nullptr, nullptr, 200000);
  CHECK(g.log_lines.size() == 2);  // nothing new refused: nothing written
}

TEST_CASE("overlay: the anti-cheat's notice-only mode shows the banner and nothing else") {
  fake::Grace g;
  g.connect_status = GRACEUI_INACTIVE;
  g.connect_reason = GRACEUI_INACTIVE_ANTI_CHEAT;
  Report r;
  auto o = connect(g, options(true, true), r);
  REQUIRE(o != nullptr);
  CHECK(r.outcome == Outcome::NoticesOnly);
  CHECK(o->notices_only());
  CHECK(std::string(r.view) == "no_caps");
  CHECK_FALSE(r.mark);
  CHECK(g.panels.empty());
  CHECK(g.textures.empty());
  CHECK(g.hotkeys.empty());
  CHECK(o->banner("EldenNet inactive: Easy Anti-Cheat is running.") == GRACEUI_OK);
  CHECK(g.notices.at(kBannerKey) == "EldenNet inactive: Easy Anti-Cheat is running.");
  CHECK(o->world(GRACEUI_WORLD_ANTI_CHEAT) == GRACEUI_NOT_YET);  // no provider in this mode
  CHECK(g.world_calls.empty());
  const Overlay::Step s = o->step(status());
  CHECK(s.marks == 0);
  CHECK_FALSE(s.lost);
  CHECK(g.polls == 0);
}

TEST_CASE("overlay: the world-state claims, sent when they change") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  CHECK(o->world(0) == GRACEUI_OK);  // the first claim makes EldenNet a provider, even with none set
  CHECK(o->world(0) == GRACEUI_OK);
  CHECK(o->world(GRACEUI_WORLD_TITLE) == GRACEUI_OK);
  CHECK(o->world(GRACEUI_WORLD_TITLE) == GRACEUI_OK);
  CHECK(o->world(GRACEUI_WORLD_DANGER | GRACEUI_WORLD_MULTIPLAYER) == GRACEUI_OK);
  REQUIRE(g.world_calls.size() == 3);
  CHECK(g.world_calls[1] == GRACEUI_WORLD_TITLE);
  // A GraceUI without the cap: no claim is made.
  fake::Grace h;
  h.caps = {"notices", "hotkeys"};
  auto p = connect(h, options(false), r);
  REQUIRE(p != nullptr);
  CHECK_FALSE(r.world);
  CHECK(p->world(GRACEUI_WORLD_TITLE) == GRACEUI_NOT_YET);
  CHECK(h.world_calls.empty());
}

TEST_CASE("overlay: the F11 view: its atlas before any submit, a hidden panel, F11, then lists GraceUI accepts") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true), r);
  REQUIRE(o != nullptr);
  CHECK(std::string(r.view) == "ready");
  CHECK(g.mod_caps == "notices world-state hotkeys hotkey-bindings log panels textures");
  REQUIRE(g.textures.size() == 1);  // Dear ImGui's atlas, in the registration window
  CHECK_FALSE(g.window_closed);
  REQUIRE(g.panels.size() == 1);
  const std::uint64_t panel = g.panel_of();
  const fake::Panel& p = g.panels.at(panel);
  CHECK_FALSE(p.shown);
  CHECK(p.desc.layer == GRACEUI_LAYER_PANEL);
  CHECK(p.desc.anchor == GRACEUI_ANCHOR_TOP_LEFT);
  CHECK(p.desc.width == kViewWidth);
  CHECK(p.desc.height == kViewHeight);
  CHECK(p.desc.flags == 0);  // it takes no input (D142)
  REQUIRE(g.hotkeys.size() == 1);
  CHECK(g.hotkeys[0].action == "debug-view");
  CHECK(g.hotkeys[0].key == kKeyF11);
  CHECK(o->view_ready());

  // Nothing pressed: polled, nothing submitted, still hidden.
  Overlay::Step s = o->step(status());
  CHECK(g.polls >= 1);
  CHECK(g.submits == 0);
  CHECK_FALSE(o->view_open());

  // F11 once: one list submitted, then shown.
  g.press("debug-view");
  s = o->step(status());
  CHECK(s.view_presses == 1);
  CHECK(s.refused == GRACEUI_OK);
  CHECK(o->view_open());
  CHECK(p.shown);
  CHECK(p.lists == 1);
  CHECK(g.refused_lists == 0);
  CHECK(g.last_refusal.empty());
  CHECK(p.last_vertices > 100);  // the ground, the ribbon and the text
  CHECK(g.texture_too_late == 0);

  // Open: a list every step.
  s = o->step(status());
  s = o->step(status());
  CHECK(p.lists == 3);
  CHECK(g.refused_lists == 0);

  // F11 again: hidden; nothing more submitted.
  g.press("debug-view");
  s = o->step(status());
  CHECK_FALSE(o->view_open());
  CHECK_FALSE(p.shown);
  const std::uint64_t lists = p.lists;
  s = o->step(status());
  CHECK(p.lists == lists);

  // Two presses since the last look: an even count leaves it as it was (D155); three toggle it.
  g.press("debug-view", 2);
  s = o->step(status());
  CHECK(s.view_presses == 2);
  CHECK_FALSE(o->view_open());
  g.press("debug-view", 3);
  s = o->step(status());
  CHECK(o->view_open());
  CHECK(g.present_sets == 0);  // its lists are submitted, never drawn each frame (ABI 1.8's on_present, D259)
}

TEST_CASE("overlay: a view that cannot be made leaves the connection as it is") {
  SUBCASE("a GraceUI without panels") {
    fake::Grace g;
    g.caps = {"notices", "world-state", "hotkeys"};
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK(std::string(r.view) == "no_caps");
    CHECK(g.textures.empty());
    CHECK_FALSE(o->view_ready());
    CHECK(o->banner("text") == GRACEUI_OK);
  }
  SUBCASE("the atlas refused") {
    fake::Grace g;
    g.refuse_textures = true;
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK(std::string(r.view) == "atlas");
    CHECK(g.panels.empty());
    g.press("debug-view");
    (void)o->step(status());
    CHECK(g.submits == 0);
  }
}

TEST_CASE("overlay: the Mark's hotkey on Pause, at once or later, its presses counted") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true, true), r);
  REQUIRE(o != nullptr);
  CHECK(r.mark);
  REQUIRE(g.hotkeys.size() == 2);
  CHECK(g.hotkeys[1].action == "mark");
  CHECK(g.hotkeys[1].key == kKeyPause);
  CHECK(o->register_mark() == GRACEUI_OK);  // once only
  CHECK(g.hotkeys.size() == 2);
  g.press("mark");
  g.press("mark", 2);
  const Overlay::Step s = o->step(status());
  CHECK(s.marks == 3);
  CHECK(s.view_presses == 0);
  CHECK_FALSE(o->view_open());

  fake::Grace h;
  auto p = connect(h, options(false), r);
  REQUIRE(p != nullptr);
  CHECK_FALSE(p->mark_registered());
  CHECK(p->register_mark() == GRACEUI_OK);
  CHECK(p->mark_registered());
  h.press("mark");
  CHECK(p->step(status()).marks == 1);
}

TEST_CASE("overlay: poll passes over the display's event and any kind it does not use, and goes on") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true, true), r);
  REQUIRE(o != nullptr);
  g.display();  // GraceUI 0.2.2's, after warm-up (D180)
  g.press("mark");
  GraceUiEvent later{};
  later.size = sizeof later;
  later.kind = 77;  // a kind of a later GraceUI's
  g.events.push_back(later);
  g.display();
  g.press("debug-view");
  const Overlay::Step s = o->step(status());
  CHECK(s.marks == 1);
  CHECK(s.view_presses == 1);
  CHECK(o->view_open());
  CHECK(g.events.empty());  // everything waiting was taken
  // Asked at the vendored header's size, ABI 1.9's (the event grown by Plain text since 1.8, D268).
  CHECK(g.poll_sizes.count(static_cast<std::uint32_t>(sizeof(GraceUiEvent))) == 1);

  // A GraceUI without the holder's events is asked at 0.1's size, and never gives the display's.
  fake::Grace h;
  h.caps = {"notices", "panels", "textures", "world-state", "hotkeys"};
  auto p = connect(h, options(false, true), r);
  REQUIRE(p != nullptr);
  h.display();
  h.press("mark");
  CHECK(p->step(status()).marks == 1);
  CHECK(h.poll_sizes.count(16u) == 1);
  CHECK(h.events.size() == 1);  // the display's, which an event of 0.1's size never gets
}

TEST_CASE("overlay: a hotkey another mod took registers unbound, with its id (GraceUI D164)") {
  SUBCASE("F11: the view is made, nothing opens it until the player binds F11") {
    fake::Grace g;
    g.taken_keys = {kKeyF11};
    Report r;
    auto o = connect(g, options(true), r);
    REQUIRE(o != nullptr);
    CHECK(std::string(r.view) == "unbound");
    REQUIRE(g.panels.size() == 1);
    REQUIRE(g.hotkeys.size() == 1);
    CHECK_FALSE(g.hotkeys[0].bound);
    CHECK(o->view_ready());
    CHECK_FALSE(o->view_bound());
    (void)o->step(status());
    CHECK_FALSE(o->view_open());
    // Bound later on GraceUI's Hotkeys page, its presses come under the same id: the view opens.
    g.press("debug-view");
    (void)o->step(status());
    CHECK(o->view_open());
  }
  SUBCASE("Pause: the Mark is registered and unbound, so the launcher keeps Pause") {
    fake::Grace g;
    g.taken_keys = {kKeyPause};
    Report r;
    auto o = connect(g, options(true, true), r);
    REQUIRE(o != nullptr);
    CHECK(std::string(r.view) == "ready");
    CHECK(o->view_bound());
    CHECK(r.mark);
    CHECK_FALSE(r.mark_bound);
    CHECK(o->mark_registered());
    CHECK_FALSE(o->mark_bound());
    REQUIRE(g.hotkeys.size() == 2);
    CHECK_FALSE(g.hotkeys[1].bound);
    CHECK(o->register_mark() == GRACEUI_UNBOUND);  // asked again: the same answer, GraceUI not called
    CHECK(g.hotkeys.size() == 2);

    fake::Grace h;
    h.taken_keys = {kKeyPause};
    auto later = connect(h, options(false), r);
    REQUIRE(later != nullptr);
    CHECK_FALSE(r.mark);
    CHECK(later->register_mark() == GRACEUI_UNBOUND);
    CHECK(later->mark_registered());
    CHECK_FALSE(later->mark_bound());
  }
  SUBCASE("both free: bound") {
    fake::Grace g;
    Report r;
    auto o = connect(g, options(true, true), r);
    REQUIRE(o != nullptr);
    CHECK(o->view_bound());
    CHECK(r.mark_bound);
    CHECK(o->mark_bound());
    CHECK(o->register_mark() == GRACEUI_OK);
  }
}

TEST_CASE("overlay: GraceUI gone: lost once, nothing more is called") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(true), r);
  REQUIRE(o != nullptr);
  g.poll_status = GRACEUI_NOT_CONNECTED;
  CHECK(o->step(status()).lost);
  const std::uint32_t polls = g.polls;
  CHECK(o->step(status()).lost);
  CHECK(g.polls == polls);
  CHECK(o->banner("text") == GRACEUI_NOT_CONNECTED);
  CHECK(g.notice_calls.empty());
}

// ---- EldenNet's space through ABI 1's protocol slots (D169, eldennet-changes §23).

namespace {

Options with_space(std::uint32_t views = GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER) {
  Options o = options(true, false);
  o.space_views = views;
  return o;
}

nlohmann::json parsed(const std::string& text) { return nlohmann::json::parse(text); }

}  // namespace

TEST_CASE("overlay: the space registered once at connect, for both views, at its increment") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  CHECK(g.mod_caps == "notices world-state hotkeys hotkey-bindings log panels textures pages browser-view");
  CHECK(r.pages == GRACEUI_OK);
  CHECK(o->pages());
  CHECK(g.register_calls == 1);
  CHECK(g.space_views == (GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER));
  CHECK(g.space_version == GRACEUI_VERSION_PACK(0, 1, 0));
  CHECK(g.space_increment == std::string(kIncrement));  // 0.2 since the AI pages
  CHECK(g.space_pages == described(false, Does{}).pages);  // a build that leaves the game's own talk alone
  CHECK(g.space_settings == described(false, Does{}).settings);
  CHECK(std::string(r.view) == "ready");  // the rest as before

  // The banner path's: the game's view alone (PAGES §4.4).
  fake::Grace h;
  auto p = connect(h, with_space(GRACEUI_VIEW_GAME), r);
  REQUIRE(p != nullptr);
  CHECK(h.space_views == GRACEUI_VIEW_GAME);

  // Without the pages cap (a GraceUI before 0.2), and in the notice-only mode, nothing is registered.
  fake::Grace old;
  old.caps = {"notices", "panels", "textures", "world-state", "hotkeys"};
  auto q = connect(old, with_space(), r);
  REQUIRE(q != nullptr);
  CHECK(r.pages == GRACEUI_NOT_YET);
  CHECK_FALSE(q->pages());
  CHECK(old.register_calls == 0);
  fake::Grace ac;
  ac.connect_status = GRACEUI_INACTIVE;
  ac.connect_reason = GRACEUI_INACTIVE_ANTI_CHEAT;
  auto n = connect(ac, with_space(), r);
  REQUIRE(n != nullptr);
  CHECK(n->notices_only());
  CHECK(ac.register_calls == 0);

  // The floor's version, GraceUI 0.2.201, with the table of the floor before it, 0.2.70's (ABI 1.10, before 1.11's
  // set_hotkey_enabled, D280): the space and the view as with the vendored header's, since EldenNet calls no slot
  // after 1.9's but behind its has_cap.
  fake::Grace floor;
  floor.version = GRACEUI_VERSION_PACK(0, 2, 201);
  floor.table_size = static_cast<std::uint32_t>(offsetof(GraceUiApi1, set_hotkey_enabled));
  auto f = connect(floor, with_space(), r);
  REQUIRE(f != nullptr);
  CHECK(r.outcome == Outcome::Connected);
  CHECK(r.pages == GRACEUI_OK);
  CHECK(f->pages());
  CHECK(floor.register_calls == 1);
  CHECK(std::string(r.view) == "ready");
}

TEST_CASE("overlay: watched topics published, each command answered once at once, nothing while unwatched") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  space.log_line("init state=ready", 10, LogLevel::Info);
  SpaceFacts facts;
  facts.version = {0, 1, 0};
  facts.graceui = g.version;
  facts.init = en::proto::watch::InitState::Ready;
  facts.level = Level::Observing;
  facts.where = Where::Title;

  // Nothing watched: nothing published.
  Overlay::Step s = o->step(status(), &space, &facts, 1000);
  CHECK(s.published == 0);
  CHECK(g.published.empty());

  // The menu watches the settings, a browser the status and the logs, with the display's event among them.
  g.watch("settings");
  g.display();
  g.watch("status");
  g.watch("logs");
  g.press("debug-view");
  s = o->step(status(), &space, &facts, 1000);
  CHECK(s.view_presses == 1);  // hotkeys as before
  CHECK(s.published == 3);
  CHECK(s.page_refused == GRACEUI_OK);
  REQUIRE(g.published_of("settings").size() == 1);
  CHECK(parsed(g.published_of("settings")[0])["body"]["values"]["debug.log_level"] == "info");
  CHECK(parsed(g.published_of("status")[0])["body"]["word"] == "Waiting for a character");
  CHECK(parsed(g.published_of("logs")[0])["rows"][0]["line"] == "init state=ready");
  CHECK(g.events.empty());

  // A command: answered at once, exactly once, through the space's one command path; its change published.
  const std::uint64_t ok = g.command("settings.set", R"({"key":"debug.log_level","value":"debug"})");
  const std::uint64_t bad = g.command("settings.set", R"({"key":"debug.log_level","value":"loud"})");
  const std::uint64_t unknown = g.command("voice.sample", "{}");
  s = o->step(status(), &space, &facts, 1100);
  CHECK(s.commands == 3);
  CHECK(g.answer_refused == 0);
  REQUIRE(g.answers.size() == 3);
  CHECK(parsed(g.answers[ok])["ok"] == true);
  CHECK(parsed(g.answers[bad])["error"] == "invalid_value");
  CHECK(parsed(g.answers[unknown])["error"] == "unknown_command");
  REQUIRE(g.published_of("settings").size() == 2);
  CHECK(parsed(g.published_of("settings")[1])["body"]["values"]["debug.log_level"] == "debug");
  const auto changes = space.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "debug.log_level");

  // Unwatched: nothing more, though it changes.
  g.unwatch("status");
  g.unwatch("settings");
  g.unwatch("logs");
  (void)o->step(status(), &space, &facts, 1200);
  const std::size_t before = g.published.size();
  facts.level = Level::Inactive;
  facts.stop = Stop::TaskTripped;
  facts.stop_text = "EldenNet stopped reading the game after an error. Your game is not affected.";
  space.log_line("tripped group=camera", 1300, LogLevel::Warning);
  (void)o->step(status(), &space, &facts, 5000);
  CHECK(g.published.size() == before);
  CHECK_FALSE(space.watching("status"));

  // A command with no space to answer it (a defect) is answered all the same: internal.
  const std::uint64_t orphan = g.command("settings.set", R"({"key":"debug.panel","value":true})");
  s = o->step(status());
  CHECK(s.commands == 1);
  CHECK(parsed(g.answers[orphan])["error"] == "internal");
}

TEST_CASE("overlay: a page's data that GraceUI refuses is told by its topic and its length, and by no member's name") {
  CHECK(topic_of(R"({"v":1,"t":"state","space":"eldennet","topic":"status","rev":3,"body":{}})") == "status");
  CHECK(topic_of(R"({"v":1,"t":"state","space":"eldennet","topic":"encyclopedia/12","rev":3,"body":{}})") == "encyclopedia");
  CHECK(topic_of(R"({"dropped":0,"rows":[{"line":"said \"topic\":\"no\""}],"topic":"logs","v":1})") == "logs");
  CHECK(topic_of(R"({"v":1,"body":{"topic":"of a talk"}})").empty());
  CHECK(topic_of("{").empty());

  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);
  SpaceFacts facts;
  g.watch("status");
  g.id = "another";  // from here on GraceUI takes the frame for another mod's
  const Overlay::Step s = o->step(status(), &space, &facts, 1000);
  CHECK(s.published == 0);
  CHECK(s.page_refused == GRACEUI_REFUSED);
  CHECK(s.refused_topic == "status");
  CHECK(s.refused_bytes > 60);
}

TEST_CASE("overlay: a map's tile answered once: now with none or as a stale one, or later with its pixels (D298)") {
  fake::Grace g;
  g.serve_only = true;
  Report r;
  Options closed;
  closed.space_views = GRACEUI_VIEW_BROWSER;
  closed.closed = true;
  auto o = connect(g, closed, r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  space.set_value("debug.panel", true);
  const DevkitFacts devkit = test::devkit_fixture();
  SpaceFacts facts;
  facts.devkit = &devkit;
  const std::string map(kDevkitSheets[0]);
  const std::uint64_t early = g.tile(map, 0, 0, 1, 2);
  (void)g.command(std::string(kDevkitAgree), R"({"on":true})");
  g.watch(map);
  Overlay::Step s = o->step(status(), &space, &facts, 1000);
  CHECK(s.page_refused == GRACEUI_OK);
  CHECK(g.tiles.at(early).status == GRACEUI_TILE_NONE);
  REQUIRE(g.published_of(map).size() == 1);
  CHECK(parsed(g.published_of(map)[0])["body"]["rev"] == 1);

  const std::uint64_t a = g.tile(map, 1, 0, 1, 2), b = g.tile(map, 1, 2, 8, 8), old = g.tile(map, 7, 0, 1, 2);
  s = o->step(status(), &space, &facts, 1100);
  CHECK(g.tiles.size() == 2);
  CHECK(g.tiles.at(old).status == GRACEUI_TILE_STALE);
  const auto tiles = space.take_devkit_tiles();
  REQUIRE(tiles.size() == 2);
  CHECK(tiles[0].reply == a);
  CHECK(tiles[1].tile == DevkitTile{DevkitSheet::Base, 2, 8, 8});
  const std::vector<std::uint8_t> pixels(GRACEUI_TILE_IMAGE_LENGTH, 0x7f), few(11, 0x7f);
  CHECK(o->answer_tile(a, pixels));
  CHECK(g.tiles.at(a).status == GRACEUI_TILE_BYTES);
  CHECK(g.tiles.at(a).bytes == std::string(pixels.begin(), pixels.end()));
  CHECK(o->answer_tile(b, {}));
  CHECK(g.tiles.at(b).status == GRACEUI_TILE_NONE);
  CHECK_FALSE(o->answer_tile(a, pixels));  // answered already

  const std::uint64_t late = g.tile(map, 1, 0, 3, 3), odd = g.tile(map, 1, 0, 3, 4);
  (void)o->step(status(), &space, &facts, 1200);
  CHECK(o->answer_tile(odd, few));  // no tile's length: none
  CHECK(g.tiles.at(odd).status == GRACEUI_TILE_NONE);
  g.advance(GRACEUI_TILE_DEADLINE_MS + 1);
  CHECK_FALSE(o->answer_tile(late, pixels));
  CHECK(g.tiles_late == 1);

  // With no space to ask (a defect), none.
  const std::uint64_t orphan = g.tile(map, 1, 0, 1, 2);
  (void)o->step(status());
  CHECK(g.tiles.at(orphan).status == GRACEUI_TILE_NONE);
}

TEST_CASE("overlay: the profile editor's commands answered later, once each, with their reply handles (S7.2.b)") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  CharacterFacts characters;
  ProfileRow kale;
  kale.key = "persona.test";
  kale.name = "Invented";
  characters.rows = {kale};
  characters.draft_provider = "box";
  SpaceFacts facts;
  facts.characters = &characters;
  g.watch("profiles/persona.test");
  const std::uint64_t save = g.command("profile.save", R"({"target":"persona.test","rev":0,"doc":{}})");
  const std::uint64_t draft = g.command("profile.draft", R"({"target":"persona.test","notes":"a test"})");
  const std::uint64_t bad = g.command("profile.save", R"({"target":"persona.none","rev":0,"doc":{}})");
  Overlay::Step s = o->step(status(), &space, &facts, 1000);
  CHECK(s.commands == 3);
  // The refusal at once; the two taken wait for the DLL, answered by nobody yet.
  CHECK(g.answers.size() == 1);
  CHECK(parsed(g.answers[bad])["error"] == "invalid_value");
  CHECK(parsed(g.published_of("profiles/persona.test")[0])["body"]["rev"] == 0);
  std::vector<ProfileRequest> taken = space.take_profile_requests();
  REQUIRE(taken.size() == 2);
  ProfileAnswer saved;
  saved.chosen = "persona.test";
  space.answer_profile(taken[0], saved);
  CHECK(o->answer_later(space) == 1);  // the DLL's at once, not at the next step
  CHECK(parsed(g.answers[save])["body"]["chosen"] == "persona.test");
  ProfileAnswer drafted;
  drafted.draft = {{"instructions", "Invented words."}};
  space.answer_profile(taken[1], drafted);
  s = o->step(status(), &space, &facts, 1100);  // or at the next step, before anything is published
  CHECK(parsed(g.answers[draft])["body"]["draft"]["instructions"] == "Invented words.");
  CHECK(g.answer_refused == 0);
  CHECK(o->answer_later(space) == 0);  // each once
}

TEST_CASE("overlay: the packed logs go to the browser with their answer, once, or are answered without them (D464)") {
  fake::Grace g;
  g.caps.push_back("files");
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  CHECK(o->files());
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  SpaceFacts facts;
  facts.files = o->files();
  const auto press = [&](std::uint64_t now) {
    const std::uint64_t reply = g.command("logs.pack", "{}", "browser");
    (void)o->step(status(), &space, &facts, now);
    REQUIRE(space.take_logs_pack() == LogsTo::Browser);
    return reply;
  };
  const std::uint64_t first = press(1000);
  CHECK(g.answers.empty());
  space.logs_packed("EldenNet-logs-0.1.0-2026-12-25-013000.7z", 9, 4, {'7', 'z', 0xbc, 0xaf});
  Overlay::Step s = o->step(status(), &space, &facts, 1100);
  CHECK(s.page_refused == GRACEUI_OK);
  CHECK(parsed(g.answers[first])["ok"] == true);
  CHECK(g.files.at(first).name == "EldenNet-logs-0.1.0-2026-12-25-013000.7z");
  CHECK(g.files.at(first).bytes == "7z\xbc\xaf");
  // One GraceUI takes no file of: the command still waits, and is told that it failed.
  g.file_refused = true;
  const std::uint64_t second = press(1200);
  space.logs_packed("EldenNet-logs-0.1.0-2026-12-25-013100.7z", 9, 4, {'7', 'z', 0xbc, 0xaf});
  CHECK(o->answer_later(space) == 1);
  CHECK(parsed(g.answers[second])["error"] == "internal");
  CHECK_FALSE(g.files.contains(second));
  CHECK(g.answer_refused == 0);
}

TEST_CASE("overlay: a voice file from the browser comes whole with its command, once, and its answer waits (O277)") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);
  SampleFacts samples = en::overlay::test::files_world();
  SpaceFacts facts;
  facts.samples = &samples;
  std::vector<std::uint8_t> bytes(300'000);
  for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<std::uint8_t>(i * 7);
  const auto send = [&](const nlohmann::json& args, std::vector<std::uint8_t> file, std::uint64_t now) {
    const std::uint64_t reply = g.upload("voice.add", args.dump(), std::move(file));
    (void)o->step(status(), &space, &facts, now);
    return reply;
  };
  const auto detail = [&](std::uint64_t reply) { return parsed(g.answers.at(reply)).value("detail", std::string()); };
  const nlohmann::json named{{"name", "Old Marrec.mp3"}}, nameless = nlohmann::json::object();
  const std::uint64_t first = send(named, bytes, 1000);
  CHECK(g.answers.empty());
  const auto file = space.take_voice_file();
  REQUIRE(file);
  CHECK(file->name == "Old Marrec.mp3");
  CHECK(file->bytes == bytes);
  CHECK_FALSE(space.take_voice_file());
  // One at a time: the next is told so while the first is read.
  CHECK(detail(send(named, bytes, 1100)) == "Another file is still being read.");
  space.voice_file_ended({FileEnd::Kept, "Old Marrec 2", 58'000, true, true});
  CHECK(o->answer_later(space) == 1);
  CHECK(parsed(g.answers.at(first))["ok"] == true);
  CHECK(detail(first) ==
        "Added as “Old Marrec 2”. Its best 0:58 are kept. Only its first ten minutes were read.");
  space.voice_file_ended({FileEnd::NoVoice, {}});  // nothing waits
  CHECK(o->answer_later(space) == 0);

  const std::uint64_t mine = send(nameless, bytes, 1200);
  const auto unnamed = space.take_voice_file();
  REQUIRE(unnamed);
  CHECK(unnamed->name.empty());
  space.voice_file_ended({FileEnd::NoVoice, {}});
  CHECK(o->answer_later(space) == 1);
  CHECK(parsed(g.answers.at(mine))["error"] == "invalid_value");
  CHECK(detail(mine) == "Nobody is heard speaking in it for 3 seconds on end.");

  while (samples.files.size() < kFilesMost) samples.files.push_back(samples.files.back());
  CHECK(detail(send(named, bytes, 1500)) == "200 voices are the most EldenNet keeps. Remove one first.");
  samples = en::overlay::test::files_world();
  // A command of that name with no file, which GraceUI itself refuses to bring.
  const std::uint64_t bare = g.command("voice.add", R"({"name":"a.wav"})");
  (void)o->step(status(), &space, &facts, 1600);
  CHECK(detail(bare) == "The file is empty.");
  CHECK_FALSE(space.take_voice_file());
  CHECK(g.uploads.empty());
  CHECK(g.answer_refused == 0);
}

TEST_CASE("overlay: whether files go to the browser is GraceUI's word, in game and with the game closed (D464)") {
  for (const bool closed : {false, true}) {
    CAPTURE(closed);
    fake::Grace g;
    g.serve_only = closed;
    Options options = with_space();
    if (closed) options.space_views = GRACEUI_VIEW_BROWSER;
    options.closed = closed;
    Report r;
    auto o = connect(g, options, r);
    REQUIRE(o != nullptr);
    CHECK_FALSE(o->files());  // an older GraceUI, without the cap
    g.caps.push_back("files");
    CHECK(connect(g, options, r)->files());
  }
}

TEST_CASE("overlay: a space's event too large for the buffer is kept, never answered twice nor lost") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  SpaceFacts facts;
  // A view's command whose frame is larger than the buffer: GraceUI answers full and keeps it; the step goes on, and
  // nothing is lost or answered twice (EldenNet's own buffer is GRACEUI_FRAME_FROM_PAGE_MAX, which always suffices).
  g.command("settings.set", R"({"key":"debug.panel","value":true,"pad":")" + std::string(20000, 'x') + R"("})");
  g.press("debug-view");
  const Overlay::Step s = o->step(status(), &space, &facts, 10);
  CHECK(s.commands == 0);
  CHECK(g.answers.empty());
  CHECK(s.view_presses == 1);   // GraceUI gives a hotkey before a space's events, so it was taken first
  CHECK(g.events.size() == 1);  // the command, kept
}

// ---- Grace's ABI review of 0.2.126 (eldennet-changes §154).

TEST_CASE("overlay: F11 and the Mark read again when the player rebinds them on GraceUI's Hotkeys page (point 7)") {
  fake::Grace g;
  g.taken_keys = {kKeyF11, kKeyPause};
  Report r;
  auto o = connect(g, options(true, true), r);
  REQUIRE(o != nullptr);
  CHECK(std::string(r.view) == "unbound");
  CHECK_FALSE(o->view_bound());
  CHECK_FALSE(o->mark_bound());
  g.rebind(std::string(kActionView), 0x7B);  // F12
  (void)o->step(status());
  CHECK(o->view_bound());
  CHECK_FALSE(o->mark_bound());
  g.rebind(std::string(kActionMark), 0x91);  // Scroll Lock
  (void)o->step(status());
  CHECK(o->mark_bound());
  CHECK(o->register_mark() == GRACEUI_OK);  // asked again: bound now, GraceUI not called
  CHECK(g.hotkeys.size() == 2);
  // Cleared on the Hotkeys page: unbound again, as GraceUI says.
  g.hotkeys[0].bound = false;
  GraceUiEvent changed{};
  changed.size = sizeof changed;
  changed.kind = GRACEUI_EVENT_HOTKEY_CHANGED;
  changed.hotkey_id = 1;
  g.events.push_back(changed);
  (void)o->step(status());
  CHECK_FALSE(o->view_bound());
  CHECK(o->mark_bound());
}

TEST_CASE("overlay: a notice's text cut on a character's start, never inside one; a note's duration kept (point 4)") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  // A 2-, 3- and 4-byte character across the 512-byte limit, by one byte: the text up to it is shown, and GraceUI,
  // which refuses text that is not UTF-8, is never handed half of one.
  struct Case {
    std::string character;
    std::size_t kept;
  };
  for (const Case& c : {Case{"\xC3\xA9", 511}, Case{"\xE2\x82\xAC", 510}, Case{"\xF0\x9F\x8C\x99", 509}}) {
    const std::string text = std::string(c.kept, 'a') + c.character + "tail";
    CHECK(o->banner(text) == GRACEUI_OK);
    CHECK(g.notices.at(kBannerKey) == std::string(c.kept, 'a'));
    CHECK(o->note(3, text, 0) == GRACEUI_OK);
    CHECK(g.notices.at(3) == std::string(c.kept, 'a'));
  }
  // One that ends on the limit is kept whole.
  const std::string whole = std::string(GRACEUI_NOTICE_TEXT_MAX - 2, 'b') + "\xC3\xA9";
  CHECK(o->banner(whole) == GRACEUI_OK);
  CHECK(g.notices.at(kBannerKey) == whole);
  CHECK(surfaces::utf8_fit(whole + "c", GRACEUI_NOTICE_TEXT_MAX) == GRACEUI_NOTICE_TEXT_MAX);
  // A note with a duration is taken, and goes when it has run (GraceUI's clock).
  CHECK(o->note(3, "The model did not answer in time", 15000) == GRACEUI_OK);
  CHECK(g.notice_expires.at(3) == g.now_ms + 15000);
  g.advance(15001);
  CHECK(o->badge("EldenNet paused (multiplayer)") == GRACEUI_OK);
  CHECK(g.notices.count(3) == 0);
  CHECK(g.notices.count(kBannerKey) == 1);  // no duration: shown until replaced
}

TEST_CASE("overlay: the setup's invitation names the menu's key where GraceUI can (D393)") {
  fake::Grace g;
  Report r;
  auto o = connect(g, options(false), r);
  REQUIRE(o != nullptr);
  // A GraceUI before 0.2.147 draws a notice's text as it is written, so it gets the key's default in words.
  CHECK_FALSE(o->names_menu_key());
  CHECK(setup_invite(o->names_menu_key()).find("Press F5:") != std::string_view::npos);
  fake::Grace newer;
  newer.caps.emplace_back(GRACEUI_CAP_NOTICE_KEYS);
  auto n = connect(newer, options(false), r);
  REQUIRE(n != nullptr);
  CHECK(n->names_menu_key());
  CHECK(setup_invite(n->names_menu_key()).find("Press {menu_key}:") != std::string_view::npos);
}

TEST_CASE("overlay: an answer within GraceUI's deadline from the command's poll, the draft's the slow one (D216)") {
  fake::Grace g;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  REQUIRE(std::find(g.slow_commands.begin(), g.slow_commands.end(), "profile.draft") != g.slow_commands.end());
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  CharacterFacts characters;
  ProfileRow row;
  row.key = "persona.test";
  row.name = "Invented";
  characters.rows = {row};
  characters.draft_provider = "box";
  SpaceFacts facts;
  facts.characters = &characters;
  const std::uint64_t save = g.command("profile.save", R"({"target":"persona.test","rev":0,"doc":{}})");
  const std::uint64_t draft = g.command("profile.draft", R"({"target":"persona.test","notes":"a test"})");
  (void)o->step(status(), &space, &facts, 1000);
  std::vector<ProfileRequest> taken = space.take_profile_requests();
  REQUIRE(taken.size() == 2);
  REQUIRE(g.deadlines.at(save) == g.now_ms + GRACEUI_ANSWER_DEADLINE_MS);
  REQUIRE(g.deadlines.at(draft) == g.now_ms + GRACEUI_SLOW_ANSWER_DEADLINE_MS);
  g.advance(30000);  // past the save's ten seconds, within the draft's ninety
  ProfileAnswer saved;
  saved.chosen = "persona.test";
  space.answer_profile(taken[0], saved);
  ProfileAnswer drafted;
  drafted.draft = {{"instructions", "Invented words."}};
  space.answer_profile(taken[1], drafted);
  CHECK(o->answer_later(space) == 1);
  CHECK(g.answers_late == 1);
  CHECK(g.answers.count(save) == 0);  // GraceUI answered it itself at its deadline
  REQUIRE(g.answers.count(draft) == 1);
  CHECK(parsed(g.answers[draft])["body"]["draft"]["instructions"] == "Invented words.");
}

TEST_CASE("fake GraceUI: each struct read and written as far as its size, and a hidden panel's input not now") {
  // The fake's own fidelity (Grace's ABI review, point 10), through its table as a mod built against an older
  // graceui.h would call it.
  fake::Grace g;
  const GraceUiApi1* t = g.api();
  GraceUiConnectRequest req{};
  req.size = sizeof req;
  req.abi_minor = GRACEUI_ABI1_MINOR;
  req.id = "test-mod";
  req.id_length = 8;
  req.name = "Test";
  req.name_length = 4;
  GraceUiConnectAnswer ans{};
  ans.size = sizeof ans;
  REQUIRE(t->connect(&req, &ans) == GRACEUI_OK);
  const GraceUiConsumer me = ans.consumer;
  // A hotkey from before ABI 1.13: 48 bytes, read to name_length; shorter, refused.
  GraceUiHotkeyDesc hk{};
  hk.size = 48;
  hk.key = 0x7A;
  hk.action = "view";
  hk.action_length = 4;
  hk.name = "View";
  hk.name_length = 4;
  std::uint32_t id = 0;
  CHECK(t->register_hotkey(me, &hk, &id) == GRACEUI_OK);
  CHECK(id == 1);
  hk.size = 40;
  hk.action = "other";
  hk.action_length = 5;
  CHECK(t->register_hotkey(me, &hk, &id) == GRACEUI_REFUSED);
  // A panel that takes input, hidden: its input asked for answers not now, not ready.
  GraceUiPanelDesc pd{};
  pd.size = sizeof pd;
  pd.layer = GRACEUI_LAYER_PANEL;
  pd.anchor = GRACEUI_ANCHOR_CENTRE;
  pd.width = 400;
  pd.height = 200;
  pd.flags = GRACEUI_PANEL_TAKES_INPUT;
  std::uint64_t panel = 0;
  REQUIRE(t->create_panel(me, &pd, &panel) == GRACEUI_OK);
  GraceUiInputRequest in{};
  in.size = 24;  // ABI 1.0's, before the holder's events
  in.kind = GRACEUI_HOLDER_PANEL;
  in.wants = GRACEUI_WANT_KEYBOARD;
  in.panel = panel;
  in.flags = GRACEUI_INPUT_EVENTS;  // past its size: not read
  GraceUiInputAnswer out{};
  out.size = sizeof out;
  CHECK(t->request_input(me, &in, &out) == GRACEUI_OK);
  CHECK(out.answer == GRACEUI_INPUT_NOT_NOW);
  CHECK(out.why == GRACEUI_NOT_NOW_NOT_READY);
  CHECK_FALSE(g.holding);
  // Shown, granted, with no events for its holder; the modal kind on a panel-layer panel refused.
  REQUIRE(t->show_panel(me, panel) == GRACEUI_OK);
  CHECK(t->request_input(me, &in, &out) == GRACEUI_OK);
  CHECK(out.answer == GRACEUI_INPUT_GRANTED);
  CHECK(g.holding);
  CHECK_FALSE(g.holder_events);
  g.key(0x41, true);
  CHECK(g.mail.empty());
  in.kind = GRACEUI_HOLDER_MODAL;
  CHECK(t->request_input(me, &in, &out) == GRACEUI_REFUSED);
  CHECK(t->release_input(me) == GRACEUI_OK);
  CHECK(g.mail.empty());  // no end either, as it asked for no events
  // A poll with ABI 0.2's 48-byte event: no display's (ABI 1.2's), but the space's command, its frame written.
  g.display();
  const std::uint64_t reply = g.command("settings.set", "{}");
  char frame[256] = {};
  GraceUiEvent ev{};
  ev.size = 48;
  ev.frame = frame;
  ev.frame_capacity = sizeof frame;
  REQUIRE(t->poll(me, &ev) == GRACEUI_OK);
  CHECK(ev.kind == GRACEUI_EVENT_COMMAND);
  CHECK(ev.reply == reply);
  CHECK(ev.frame_length > 0);
  CHECK(ev.display_width == 0);  // past its size: not written
  REQUIRE(t->poll(me, &ev) == GRACEUI_OK);
  CHECK(ev.kind == GRACEUI_EVENT_NONE);
  // The whole event: the display's, kept for it.
  GraceUiEvent full{};
  full.size = sizeof full;
  REQUIRE(t->poll(me, &full) == GRACEUI_OK);
  CHECK(full.kind == GRACEUI_EVENT_DISPLAY);
  CHECK(full.display_width == 1920);
  // Below ABI 1.0's 16 bytes: refused.
  GraceUiEvent tiny{};
  tiny.size = 8;
  CHECK(t->poll(me, &tiny) == GRACEUI_REFUSED);
}

// ---- The journey's pictures (S14.3.e; WHY§1129; GraceUI D369, ABI 1.17).

TEST_CASE("overlay: a tap in the game's own list only in a build that answers it, and its end in the step") {
  for (const bool answers : {false, true}) {
    for (const bool offered : {false, true}) {
      CAPTURE(answers);
      CAPTURE(offered);
      fake::Grace g;
      if (offered) g.caps.emplace_back("list-taps");
      Options o = options(false, false);
      o.surfaces = true;
      o.does.answers = answers;
      Report r;
      const auto ov = connect(g, o, r);
      REQUIRE(ov != nullptr);
      CHECK((g.mod_caps.find("list-taps") != std::string::npos) == answers);
      CHECK((g.mod_caps.find("tap-talk") != std::string::npos) == answers);
      GraceUiTapAnswer a{};
      const GraceUiStatus st = ov->tap_list(GRACEUI_TAP_DOWN, 0x28, a);
      if (!answers || !offered) {
        CHECK(st == GRACEUI_NOT_YET);
        CHECK(g.taps.empty());
        CHECK(ov->hold_back_player(a) == GRACEUI_NOT_YET);
        CHECK(g.held_back == 0);
        continue;
      }
      REQUIRE(st == GRACEUI_OK);
      CHECK(a.answer == GRACEUI_TAP_TAKEN);
      CHECK(g.taps == std::vector<std::pair<std::uint32_t, std::uint32_t>>{{GRACEUI_TAP_DOWN, 0x28}});
      CHECK(ov->step(status()).tapped.empty());
      g.tapped(a.ticket, GRACEUI_TAP_END_UNREAD);
      const Overlay::Step s = ov->step(status());
      REQUIRE(s.tapped.size() == 1);
      CHECK(s.tapped[0].ticket == a.ticket);
      CHECK(s.tapped[0].end == GRACEUI_TAP_END_UNREAD);
      g.tap_answer = GRACEUI_TAP_NOT_ALLOWED;
      CHECK(ov->tap_list(GRACEUI_TAP_CHOOSE, 0x45, a) == GRACEUI_OK);
      CHECK(a.answer == GRACEUI_TAP_NOT_ALLOWED);
      CHECK(a.ticket == 0);
      g.tap_answer = GRACEUI_TAP_TAKEN;
      CHECK(ov->hold_back_player(a) == GRACEUI_OK);
      CHECK(a.answer == GRACEUI_TAP_TAKEN);
      CHECK(g.held_back == 1);
    }
  }
}

TEST_CASE("overlay: a tap on the game's page of goods only in a build that buys, and never as a list's") {
  for (const bool buys : {false, true}) {
    for (const bool offered : {false, true}) {
      CAPTURE(buys);
      CAPTURE(offered);
      fake::Grace g;
      g.caps.emplace_back("list-taps");
      if (offered) g.caps.emplace_back("tap-goods");
      Options o = options(false, false);
      o.surfaces = true;
      o.does.answers = true;
      o.does.buys = buys;
      Report r;
      const auto ov = connect(g, o, r);
      REQUIRE(ov != nullptr);
      CHECK((g.mod_caps.find("tap-goods") != std::string::npos) == buys);
      GraceUiTapAnswer a{};
      const GraceUiStatus st = ov->tap_list(GRACEUI_TAP_DOWN, 0x28, a, true);
#ifdef GRACEUI_TAP_ON_GOODS
      if (offered) {
        REQUIRE(st == GRACEUI_OK);
        CHECK(a.answer == (buys ? std::uint32_t{GRACEUI_TAP_TAKEN} : std::uint32_t{GRACEUI_TAP_NOT_ALLOWED}));
        CHECK(g.goods_taps == 1);
        CHECK(ov->tap_list(GRACEUI_TAP_BACK, 0x51, a, true) == GRACEUI_OK);
        CHECK(ov->tap_list(GRACEUI_TAP_BACK, 0x51, a) == GRACEUI_REFUSED);  // a list has no key for back
        CHECK(g.goods_taps == 2);
        continue;
      }
#endif
      CHECK(st == GRACEUI_NOT_YET);  // from a header or a GraceUI without them nothing is asked, and no list's tap in its place
      CHECK(g.taps.empty());
    }
  }
}

TEST_CASE("overlay: pictures only where GraceUI offers them; a capture's end in the step, its ticket and its size") {
  fake::Grace none;  // a GraceUI without the cap (0.2.135 and older)
  Report r;
  auto a = connect(none, options(false, true), r);
  REQUIRE(a != nullptr);
  CHECK_FALSE(a->pictures());
  std::uint64_t ticket = 7;
  CHECK(a->capture("j1.s41", std::nullopt, ticket) == GRACEUI_NOT_YET);
  CHECK(ticket == 0);
  CHECK(a->forget_pictures("j1.") == GRACEUI_NOT_YET);
  CHECK(none.captures.empty());

  fake::Grace g;
  g.caps.push_back("pictures");
  auto o = connect(g, options(false, true), r);
  REQUIRE(o != nullptr);
  REQUIRE(o->pictures());
  REQUIRE(o->capture("j1.s41", std::nullopt, ticket) == GRACEUI_OK);
  CHECK(ticket == 1);
  REQUIRE(g.captures.size() == 1);
  CHECK(g.captures[0].first == "j1.s41");
  std::uint64_t t2 = 0;
  std::uint64_t t3 = 0;
  std::uint64_t t4 = 0;
  CHECK(g.crops[0] == std::nullopt);  // the whole frame
  // A crop (pictures.hpp's crop_of) goes as GraceUI's crop, flagged; the fake holds it to GraceUI's rule.
  CHECK(o->capture("j1.s42", en::overlay::Crop{0.25f, 0.4f, 0.5f, 0.5f}, t2) == GRACEUI_OK);
  REQUIRE(g.crops.size() == 2);
  REQUIRE(g.crops[1].has_value());
  CHECK(*g.crops[1] == std::array<float, 4>{0.25f, 0.4f, 0.5f, 0.5f});
  CHECK(o->capture("j1.s47", en::overlay::Crop{0.75f, 0.0f, 0.5f, 0.5f}, t3) == GRACEUI_REFUSED);  // past the edge
  CHECK(o->capture("j1.s43", std::nullopt, t3) == GRACEUI_OK);
  // Three wait already: dropped by the caller, never retried.
  CHECK(o->capture("j1.s44", std::nullopt, t4) == GRACEUI_BUSY);
  CHECK(o->capture("J1.S45", std::nullopt, t4) == GRACEUI_REFUSED);
  g.press("mark");
  g.captured(1, GRACEUI_CAPTURE_OK, 512, 288);
  g.captured(t2, GRACEUI_CAPTURE_OFF);
  const Overlay::Step s = o->step(status());
  CHECK(s.marks == 1);
  REQUIRE(s.captured.size() == 2);
  CHECK(s.captured[0].ticket == 1);
  CHECK(s.captured[0].status == GRACEUI_CAPTURE_OK);
  CHECK(s.captured[0].width == 512);
  CHECK(s.captured[0].height == 288);
  CHECK(s.captured[1].ticket == t2);
  CHECK(s.captured[1].status == GRACEUI_CAPTURE_OFF);
  CHECK(g.events.empty());
  CHECK(o->capture("j1.s44", std::nullopt, t4) == GRACEUI_OK);  // told, their places free
  CHECK(o->forget_pictures("j1.") == GRACEUI_OK);
  REQUIRE(g.forgotten.size() == 1);
  CHECK(g.forgotten[0] == "j1.");

  // GraceUI gone: nothing more is asked.
  g.poll_status = GRACEUI_NOT_CONNECTED;
  CHECK(o->step(status()).lost);
  CHECK_FALSE(o->pictures());
  CHECK(o->capture("j1.s46", std::nullopt, t4) == GRACEUI_NOT_YET);
}

TEST_CASE("overlay: a picture is kept for the panels only where GraceUI can draw one there (O243; D434)") {
  std::uint64_t ticket = 0;
  Report r;
  fake::Grace old;  // pictures, and none in a panel (0.2.160 and older)
  old.caps.push_back("pictures");
  auto a = connect(old, options(false, true), r);
  REQUIRE(a != nullptr);
  CHECK_FALSE(a->portraits());
  CHECK(a->capture("j1.p.wren", en::overlay::Crop{0.25f, 0.25f, 0.3f, 0.5f}, ticket, true) == GRACEUI_OK);
  CHECK(old.for_panels.empty());
}

TEST_CASE("overlay: the dashboard with the game closed: a space's events with no hotkey, its port and tabs, its end (O76)") {
  fake::Grace g;
  g.serve_only = true;
  g.port = 8642;
  Report r;
  Options closed = options(false);
  closed.space_views = GRACEUI_VIEW_BROWSER;
  closed.closed = true;
  auto o = connect(g, closed, r);
  REQUIRE(o != nullptr);
  CHECK(r.outcome == Outcome::Connected);
  CHECK(r.pages == GRACEUI_OK);
  CHECK_FALSE(r.hotkeys);
  CHECK(r.world);
  CHECK(g.mod_caps == "notices world-state hotkeys hotkey-bindings log pages browser-view tiles wake");
  CHECK(o->wake() != nullptr);  // T6 waits for a view's press as in the game
  CHECK(g.woken());             // set once as it is asked for
  CHECK_FALSE(g.woken());

  // What a tab watches and asks comes, though GraceUI names no hotkeys: they are the pages' events.
  Space space(described(false, Does{}).settings);  // as the pages registered at connect
  space.log_line("off_game state=open", 10, LogLevel::Info);
  SpaceFacts facts;
  facts.version = {0, 1, 0};
  facts.graceui = g.version;
  facts.init = en::proto::watch::InitState::Ready;
  g.watch("logs");
  CHECK(g.woken());
  const std::uint64_t reply = g.command("settings.set", R"({"key":"nothing.here","value":true})");
  const Overlay::Step s = o->step(status(), &space, &facts, 1000);
  CHECK_FALSE(s.lost);
  CHECK(s.commands == 1);
  CHECK(g.answers.count(reply) == 1);
  CHECK_FALSE(g.published_of("logs").empty());
  CHECK(o->world(0) == GRACEUI_OK);

  g.tabs = 2;
  CHECK(o->served().port == 8642);
  CHECK(o->served().tabs == 2);
  CHECK(g.off_calls == 0);  // nothing asked that a closed game does not have

  // The end: the port given back, and nothing asked of GraceUI after it.
  CHECK(o->stop_serving() == GRACEUI_OK);
  CHECK(o->served().port == 0);
  CHECK(o->served().tabs == 0);
  const std::uint32_t polls = g.polls;
  CHECK(o->step(status(), &space, &facts, 2000).lost);
  CHECK(g.polls == polls);
  CHECK(o->stop_serving() == GRACEUI_NOT_CONNECTED);
  CHECK(g.stops == 1);
}

TEST_CASE("overlay: the browser view's state in the game, and from a GraceUI that has none (D408)") {
  fake::Grace g;
  g.caps.push_back("browser-view");
  g.port = 8642;
  g.tabs = 1;
  Report r;
  auto o = connect(g, with_space(), r);
  REQUIRE(o != nullptr);
  CHECK(o->wake() == nullptr);  // the surfaces' alone, where the game runs
  CHECK(o->served().port == 8642);
  CHECK(o->served().tabs == 1);
  CHECK(o->stop_serving() == GRACEUI_REFUSED);  // other mods' pages are served there too
  CHECK(o->served().port == 8642);              // and nothing is lost by the asking

  fake::Grace old;  // 0.2.149's table
  old.port = 8642;
  old.table_size = static_cast<std::uint32_t>(offsetof(GraceUiApi1, browser_view));
  auto p = connect(old, with_space(), r);
  REQUIRE(p != nullptr);
  CHECK(p->served().port == 0);
  CHECK(p->stop_serving() == GRACEUI_NOT_YET);
}

TEST_CASE("overlay: no pictures for a connection that never polls (notices only)") {
  fake::Grace g;
  g.caps.push_back("pictures");
  g.caps.erase(std::find(g.caps.begin(), g.caps.end(), "hotkeys"));
  Report r;
  auto o = connect(g, options(false, false), r);
  REQUIRE(o != nullptr);
  CHECK_FALSE(o->pictures());
}
