// The launcher's window without a window: what stands where, what a key or a click means (home.hpp), and what it says
// of each copy of the game (copies.hpp).
#include <doctest.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "en/launcher/copies.hpp"
#include "en/launcher/home.hpp"
#include "en/launcher/update.hpp"
#include "support.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using namespace en::launcher::home;
using en::launcher::test::read_file;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;

namespace {

float wide(Face f, std::string_view s) {
  const float per = f == Face::Title ? 23.0f : f == Face::Nav || f == Face::Eyebrow ? 9.3f : 7.4f;
  return per * static_cast<float>(s.size());
}

Card card(const std::string& name, std::size_t ways, Tone tone = Tone::Good) {
  Card c;
  c.name = name;
  c.path = "Games\\" + name + "\\Game";
  c.tone = tone;
  c.state = tone == Tone::Good ? "Ready" : "EldenNet isn't in this copy yet";
  c.detail = "Game 2.7.2.0 \u00b7 EldenNet up to date";
  c.choices.push_back({"EldenNet alone", "None of your other mods"});
  for (std::size_t i = 1; i < ways; ++i)
    c.choices.push_back({"ModEngine2 and EldenNet", "config_mods.toml, with all it loads"});
  return c;
}

Home two() {
  Home h;
  h.look.version = "0.1.0-prealpha.13";
  h.look.cards = {card("One", 2), card("Two", 1, Tone::Attention)};
  h.look.steam = true;
  return h;
}

struct Seen {
  Home& h;
  View v = h.view(h.wants(), wide);
  Seen& now() {
    v = h.view(h.wants(), wide);
    return *this;
  }
  std::optional<Control> key(Key k) {
    auto c = h.key(k, v);
    now();
    return c;
  }
  std::optional<Control> click(Kind k, std::size_t i = 0) {
    for (const Place& p : v.places) {
      if (p.control != Control{k, i}) continue;
      h.down(p.box.x + p.box.w / 2, p.box.y + 3, v);
      auto c = h.click(p.box.x + p.box.w / 2, p.box.y + 3, v);
      now();
      return c;
    }
    FAIL("no such place");
    return std::nullopt;
  }
  bool has(Kind k) const {
    for (const Place& p : v.places) {
      if (p.control.kind == k) return true;
    }
    return false;
  }
  bool says(const std::string& text) const {
    for (const Paint& p : v.paints) {
      if (p.shape == Shape::Text && p.text.find(text) != std::string::npos) return true;
    }
    return false;
  }
};

// EN_HOME_PICTURES=folder: the views as pictures, to be looked at.
void picture(const Home& h, const std::string& name) {
#ifdef _MSC_VER
  (void)h, (void)name;  // MSVC's library marks getenv unsafe; the pictures are the same from the other builds
#else
  if (const char* dir = std::getenv("EN_HOME_PICTURES"))
    write_file(fs::path(dir) / (name + ".svg"), to_svg(h.view(h.wants(), wide)));
#endif
}

}  // namespace

TEST_CASE("the window: every place lies in it, the listed ones in the list, and no text runs into another") {
  Home h = two();
  picture(h, "two");
  const View v = h.view(h.wants(), wide);
  CHECK(v.width == kWidth);
  for (const Place& p : v.places) {
    CHECK(p.box.x >= 0);
    CHECK(p.box.right() <= v.width);
    CHECK(p.box.bottom() <= v.height);
    const Kind k = p.control.kind;
    if (k != Kind::Copy && k != Kind::Act && k != Kind::Choice && k != Kind::Other) continue;
    CHECK(p.box.y >= v.list.y);
    CHECK(p.box.bottom() <= v.list.bottom());
  }
  // Texts on one line that start left of another one end before it does.
  for (const Paint& a : v.paints) {
    for (const Paint& b : v.paints) {
      if (a.shape != Shape::Text || b.shape != Shape::Text || &a == &b || a.align != Align::Left) continue;
      if (a.box.y + 6 >= b.box.bottom() - 6 || b.box.y + 6 >= a.box.bottom() - 6 || a.box.x >= b.box.x) continue;
      const float end = a.box.x + std::min(a.box.w, wide(a.face, a.text));
      CAPTURE(a.text);
      CAPTURE(b.text);
      CHECK(end <= b.box.x);
    }
  }
}

TEST_CASE("a copy's folder too long for its card keeps its beginning and its end, where two copies differ") {
  Home h = two();
  const std::string deep =
      "Library\\a folder of the player's own\\and one below it with a long name\\common\\Two\\Game";
  h.look.cards[1].path = deep;
  std::string shown;
  for (const Paint& p : h.view(h.wants(), wide).paints) {
    if (p.shape == Shape::Text && p.face == Face::Path) shown = p.text;
  }
  CHECK(shown.starts_with("Library\\\u2026\\"));
  CHECK(shown.ends_with("\\common\\Two\\Game"));
  h.look.cards[1].path = "onlyonenamewithoutanyseparatorthatislongerthantheroomforit" + std::string(60, 'x');
  for (const Paint& p : h.view(h.wants(), wide).paints) {
    if (p.shape == Shape::Text && p.face == Face::Path) shown = p.text;
  }
  CHECK(shown == h.look.cards[1].path);  // cut at its end by the drawing
}

TEST_CASE("the window by the keyboard alone: Enter launches, the arrows choose, Tab goes round, Escape closes") {
  Home h = two();
  Seen s{h};
  CHECK(s.key(Key::Enter) == Control{Kind::Launch, 0});  // as it opens
  CHECK(s.key(Key::Right) == Control{Kind::Choice, 1});
  CHECK(h.look.cards[0].chosen == 1);
  CHECK_FALSE(s.key(Key::Right).has_value());  // the last way
  CHECK(s.key(Key::Enter) == Control{Kind::Launch, 0});
  CHECK(s.key(Key::Down) == Control{Kind::Copy, 1});
  CHECK(h.look.at == 1);
  CHECK_FALSE(s.key(Key::Down).has_value());
  // Tab: the chosen copy, its way, Other, Search, Add, the tick, Launch, the five links, and round again.
  const Kind order[] = {Kind::Choice,    Kind::Other, Kind::Search,  Kind::Add,  Kind::AtOnce, Kind::Launch,
                        Kind::Dashboard, Kind::Saves, Kind::Logs, Kind::Updates, Kind::Help, Kind::Copy};
  for (const Kind k : order) {
    s.key(Key::Next);
    REQUIRE(h.focus().has_value());
    CHECK(h.focus()->kind == k);
  }
  s.key(Key::Back);
  CHECK(h.focus()->kind == Kind::Help);
  CHECK(s.key(Key::Press) == Control{Kind::Help, 0});
  CHECK(s.key(Key::Enter) == Control{Kind::Help, 0});
  CHECK(s.key(Key::Escape) == Control{Kind::Close, 0});
  picture(h, "keyboard");
}

TEST_CASE("the window by the mouse: a copy, a way to start it, the tick, Launch") {
  Home h = two();
  Seen s{h};
  CHECK(s.click(Kind::Choice, 1) == Control{Kind::Choice, 1});  // on its copy's card, which isn't what was meant
  CHECK(h.look.cards[0].chosen == 1);
  CHECK(s.click(Kind::Copy, 1) == Control{Kind::Copy, 1});
  CHECK(h.look.at == 1);
  CHECK(s.click(Kind::AtOnce) == Control{Kind::AtOnce, 0});
  CHECK(h.look.at_once);
  CHECK(s.click(Kind::Launch) == Control{Kind::Launch, 0});
  CHECK_FALSE(h.focus().has_value());  // no ring for somebody who uses the mouse
  CHECK_FALSE(h.click(500, 60, s.v).has_value());
  // Pressed in one place and let go in another: neither of them.
  const auto box = [&](Kind k) {
    return std::find_if(s.v.places.begin(), s.v.places.end(), [&](const Place& p) { return p.control.kind == k; })->box;
  };
  const Box launch = box(Kind::Launch), dashboard = box(Kind::Dashboard);
  h.down(dashboard.x + 5, dashboard.y + 5, s.v);
  CHECK_FALSE(h.click(launch.x + 5, launch.y + 5, s.v).has_value());
  CHECK_FALSE(h.click(launch.x + 5, launch.y + 5, s.v).has_value());  // and a button let go that was never pressed
  const View v = s.v;
  CHECK(h.hover(v.places.back().box.x + 2, 5, v));
  CHECK_FALSE(h.hover(v.places.back().box.x + 3, 5, v));
}

TEST_CASE("the window during a start: nothing but Cancel, and that only while it still can stop it") {
  Home h = two();
  h.look.starting = true;
  h.look.doing = "Copying your saves\u2026";
  h.look.part = 0.4f;
  h.look.can_cancel = true;
  picture(h, "starting");
  Seen s{h};
  CHECK_FALSE(s.has(Kind::Launch));
  CHECK_FALSE(s.has(Kind::Copy));
  CHECK(s.has(Kind::Cancel));
  CHECK(s.says("Copying your saves"));
  CHECK(s.key(Key::Escape) == Control{Kind::Cancel, 0});
  CHECK_FALSE(s.key(Key::Enter).has_value());
  CHECK_FALSE(s.key(Key::Down).has_value());
  h.look.can_cancel = false;
  s.now();
  CHECK_FALSE(s.has(Kind::Cancel));
  CHECK_FALSE(s.key(Key::Escape).has_value());
}

TEST_CASE("the Logs page: the folder, all of it in one file, and the way back") {
  Home h = two();
  h.look.logs.there = logs_there(23, 13'000'000);
  Seen s{h};
  CHECK_FALSE(s.has(Kind::PackLogs));
  CHECK(s.click(Kind::Logs) == Control{Kind::Logs, 0});
  picture(h, "logs");
  CHECK(s.says("23 files, 12.4 MB"));
  CHECK(s.says("Pack all logs puts them into one .7z file"));
  CHECK(s.says("Your keys and your saves are never in it"));
  for (const Kind k : {Kind::Copy, Kind::Launch, Kind::Search, Kind::AtOnce, Kind::AddFile, Kind::LookNow}) {
    CHECK_FALSE(s.has(k));
  }
  CHECK_FALSE(s.click(Kind::Logs).has_value());  // it is open already
  CHECK(s.click(Kind::LogsFolder) == Control{Kind::LogsFolder, 0});
  CHECK(s.click(Kind::PackLogs) == Control{Kind::PackLogs, 0});

  // Packing: how far, and Cancel alone.
  h.look.starting = h.look.can_cancel = true;
  h.look.doing = "Packing the logs\u2026";
  h.look.part = 0.4f;
  s.now();
  picture(h, "logs-busy");
  CHECK(s.says("Packing the logs"));
  for (const Kind k : {Kind::PackLogs, Kind::LogsFolder, Kind::Copies}) CHECK_FALSE(s.has(k));
  CHECK_FALSE(s.click(Kind::Updates).has_value());
  CHECK(s.key(Key::Escape) == Control{Kind::Cancel, 0});
  h.look.starting = h.look.can_cancel = false;

  // Every text has its room, the longest that is said among them, and every place lies in the window.
  LogsPacked longest{true, false, "EldenNet-logs-0.1.0-prealpha.100-2026-12-26-235959.7z", 1234, 12, 345, 1u << 29};
  h.look.logs.said = logs_said(longest);
  h.look.logs.tone = Tone::Good;
  s.now();
  picture(h, "logs-packed");
  for (const Place& p : s.v.places) CHECK((p.box.x >= 0 && p.box.right() <= s.v.width && p.box.bottom() <= s.v.height));
  for (const Paint& p : s.v.paints) {
    if (p.shape != Shape::Text) continue;
    CAPTURE(p.text);
    CHECK(wide(p.face, p.text) <= p.box.w * static_cast<float>(p.lines) + 1);
  }

  // The keyboard: Tab begins at the button the page is for, and the arrows choose no copy behind it.
  CHECK_FALSE(s.key(Key::Enter).has_value());
  CHECK_FALSE(s.key(Key::Down).has_value());
  CHECK(h.look.at == 0);
  CHECK_FALSE(s.key(Key::Next).has_value());
  CHECK(h.focus() == Control{Kind::PackLogs, 0});
  CHECK(s.key(Key::Enter) == Control{Kind::PackLogs, 0});
  s.key(Key::Next);
  CHECK(h.focus() == Control{Kind::LogsFolder, 0});

  // To the other page and to the copies.
  CHECK(s.now().click(Kind::Updates) == Control{Kind::Updates, 0});
  CHECK(h.look.page == Page::Updates);
  CHECK(s.now().click(Kind::Logs) == Control{Kind::Logs, 0});
  CHECK(s.now().key(Key::Escape) == Control{Kind::Copies, 0});
  CHECK(s.has(Kind::Launch));
}

TEST_CASE("the Logs page: what is there, and how a packing went") {
  CHECK(logs_there(0, 0) == "No log yet");
  CHECK(logs_there(1, 5) == "1 file, 1 KB");
  CHECK(logs_there(2, 1024 * 1024 - 1) == "2 files, 1024 KB");
  CHECK(logs_there(2, 1024 * 1024) == "2 files, 1.0 MB");
  LogsPacked p{true, false, "EldenNet-logs-1.7z", 23, 0, 0, 3 * 1024 * 1024 + 200 * 1024};
  CHECK(logs_said(p) == "Packed: EldenNet-logs-1.7z, 3.2 MB, with 23 files in it.");
  p.downloads = true;
  CHECK(logs_said(p) == "Packed: EldenNet-logs-1.7z, 3.2 MB, with 23 files in it. It is in your Downloads folder.");
  p.downloads = false;
  CHECK(steps_pack_name("0.1.0-prealpha.20", "2026-12-28") == "EldenNet-0.1.0-prealpha.20-steps-2026-12-28");
  p.unread = 1;
  p.left = 1;
  CHECK(logs_said(p) ==
        "Packed: EldenNet-logs-1.7z, 3.2 MB, with 23 files in it. 1 file couldn't be read. The oldest picture had no room.");
  p.left = 7;
  CHECK(logs_said(p).ends_with("The 7 oldest pictures had no room."));
  p.ok = false;
  CHECK(logs_said(p) == "The logs couldn't be packed. Look whether the disk is full, then try again.");
  p.stopped = true;
  CHECK(logs_said(p) == "The packing was stopped. Nothing of it is left.");
  CHECK(logs_said({}) == "There is no log to pack yet.");
  CHECK(logs_said({false, false, {}, 0, 2, 0, 0}) == "Another program holds the logs. Close it, then try again.");
}

TEST_CASE("the Updates page: what is here, what GitHub has, a file dropped or added, and the way back") {
  Home h = two();
  h.look.updates.grace = "0.2.180";
  Seen s{h};
  CHECK_FALSE(s.has(Kind::AddFile));
  CHECK(s.click(Kind::Updates) == Control{Kind::Updates, 0});
  picture(h, "updates");
  CHECK(s.says("EldenNet 0.1.0-prealpha.13"));
  CHECK(s.says("It carries GraceUI 0.2.180."));
  CHECK(s.says("Not looked yet"));
  CHECK(s.says("Drop EldenNet's zip file here"));
  for (const Kind k : {Kind::Copy, Kind::Launch, Kind::Search, Kind::AtOnce, Kind::PutInPlace, Kind::OpenRelease}) {
    CHECK_FALSE(s.has(k));
  }
  CHECK_FALSE(s.click(Kind::Updates).has_value());  // it is open already
  CHECK(s.click(Kind::LookNow) == Control{Kind::LookNow, 0});
  CHECK(s.click(Kind::AddFile) == Control{Kind::AddFile, 0});

  // The tick: the launcher looks by itself, once a day, until the player takes it away.
  CHECK(s.says("Look for a new version by itself, once a day"));
  CHECK(h.look.updates.daily);
  CHECK(s.click(Kind::Daily) == Control{Kind::Daily, 0});
  CHECK_FALSE(h.look.updates.daily);
  s.click(Kind::Daily);
  CHECK(h.look.updates.daily);

  // While GitHub is asked only its button waits: a file can be given, and the way back is open.
  h.look.updates.looking = true;
  s.now();
  CHECK_FALSE(s.has(Kind::LookNow));
  for (const Kind k : {Kind::Copies, Kind::AddFile, Kind::Daily}) CHECK(s.has(k));
  h.look.updates.looking = false;
  h.look.updates.there = "EldenNet 0.1.0-prealpha.14";
  h.look.updates.there_detail = "Published on 27 December 2026. A test version.";
  h.look.updates.can_open = true;
  h.look.updates.file = std::string(
      "EldenNet 0.1.0-prealpha.14, newer than yours. It isn't a file published on GitHub: use it only if you know who "
      "gave it to you.");
  h.look.updates.file_tone = Tone::Good;
  h.look.updates.go = "Update";
  s.now();
  picture(h, "updates-file");
  update::Given same;  // the longest that is said before GitHub was asked
  same.verdict = update::Verdict::Same;
  same.version = "0.1.0-prealpha.14";
  CHECK(wide(Face::Small, update::text(same, same.version, nullptr)) <= 2 * (kWidth - 2 * 32 - 80));
  CHECK(s.click(Kind::OpenRelease) == Control{Kind::OpenRelease, 0});
  CHECK(s.click(Kind::PutInPlace) == Control{Kind::PutInPlace, 0});

  // Every text has its room, and every place lies in the window.
  for (const Place& p : s.v.places) CHECK((p.box.x >= 0 && p.box.right() <= s.v.width && p.box.bottom() <= s.v.height));
  for (const Paint& p : s.v.paints) {
    if (p.shape != Shape::Text) continue;
    CAPTURE(p.text);
    CHECK(wide(p.face, p.text) <= p.box.w * static_cast<float>(p.lines) + 1);
  }

  // The keyboard: Tab begins at the file, Enter never launches from here, the arrows choose no copy behind the page.
  CHECK_FALSE(s.key(Key::Enter).has_value());
  CHECK_FALSE(s.key(Key::Down).has_value());
  CHECK(h.look.at == 0);
  CHECK_FALSE(s.key(Key::Next).has_value());
  CHECK(h.focus() == Control{Kind::AddFile, 0});
  s.key(Key::Next);
  CHECK(h.focus() == Control{Kind::PutInPlace, 0});
  CHECK(s.key(Key::Enter) == Control{Kind::PutInPlace, 0});

  // The file is read, or put in place.
  h.look.starting = true;
  h.look.doing = "Checking the file\u2026";
  h.look.part = 0.4f;
  s.now();
  picture(h, "updates-busy");
  CHECK(s.says("Checking the file"));
  for (const Kind k : {Kind::PutInPlace, Kind::AddFile, Kind::Cancel, Kind::LookNow}) CHECK_FALSE(s.has(k));
  h.look.starting = false;

  CHECK(s.now().key(Key::Escape) == Control{Kind::Copies, 0});
  CHECK(s.has(Kind::Launch));
  CHECK(s.key(Key::Escape) == Control{Kind::Close, 0});
  // It doesn't open over a search or a start.
  h.look.searching = true;
  CHECK_FALSE(s.now().click(Kind::Updates).has_value());
  CHECK(h.look.page == Page::Copies);
}

TEST_CASE("a file held over the window: the drop zone glows where it can be let go, and says so where it can't") {
  Home h = two();
  Seen s{h};
  const auto lights = [&] {  // the glow's lines, outside and inside the zone's edge
    return std::count_if(s.v.paints.begin(), s.v.paints.end(), [&](const Paint& p) {
      const float off = s.v.zone.x - p.box.x;
      return p.shape == Shape::Frame && off > -12 && off < 12 && p.box.y - s.v.zone.y == -off && (p.ink >> 24) < 0x60;
    });
  };
  // Over the copies there is no zone; a zip can be let go there all the same, and the page opens with it.
  CHECK(s.v.zone.w == 0);
  CHECK(h.hold(400, 300, true, s.v));
  CHECK(h.held() == Held::Window);
  CHECK(h.let_go());
  CHECK_FALSE(h.let_go());

  s.click(Kind::Updates);
  const Box zone = s.v.zone;
  const float x = zone.x + zone.w / 2, y = zone.y + zone.h / 2;
  REQUIRE(zone.has(x, y));
  CHECK(lights() == 0);
  // Beside the zone, then over it, then away again.
  CHECK(h.hold(x, zone.y - 40, true, s.v));
  CHECK(h.held() == Held::Window);
  s.now();
  CHECK(lights() == 0);
  CHECK(s.says("Drop EldenNet's zip file here"));
  CHECK(h.hold(x, y, true, s.v));
  CHECK_FALSE(h.hold(x + 5, y, true, s.v));  // nothing new to draw
  s.now();
  picture(h, "updates-held");
  CHECK(lights() == 14);
  CHECK(s.says("Let go to add this file"));
  CHECK_FALSE(s.says("Drop EldenNet's zip file here"));
  for (const Paint& p : s.v.paints) CHECK((p.box.x >= 0 && p.box.right() <= s.v.width));
  CHECK(h.let_go());
  s.now();
  CHECK(lights() == 0);

  // Not a zip, and a zip while a file is being read: no glow, and a word that says why. While GitHub is asked it can go.
  CHECK(h.hold(x, y, false, s.v));
  CHECK(h.held() == Held::Other);
  s.now();
  picture(h, "updates-held-other");
  CHECK(lights() == 0);
  CHECK(s.says("This isn't a zip file"));
  h.look.starting = true;
  CHECK_FALSE(h.hold(x, y, true, s.v));
  CHECK(s.now().says("Not now: EldenNet is at work"));
  h.look.starting = false;
  h.look.updates.looking = true;
  CHECK(h.hold(x, y, true, s.v));
  CHECK(h.held() == Held::Zone);
}

TEST_CASE("a newer version is out: a mark at the page's name and a sentence over the copies") {
  Home h = two();
  Seen s{h};
  const auto marks = [&] {
    return std::count_if(s.v.paints.begin(), s.v.paints.end(),
                         [](const Paint& p) { return p.shape == Shape::Disc && p.box.y < 130 && p.box.x > 400; });
  };
  const auto before = marks();
  h.look.updates.fresh = true;
  h.look.note = update::is_out("0.1.0-prealpha.15");
  h.look.note_tone = Tone::Good;
  s.now();
  picture(h, "newer-out");
  CHECK(marks() == before + 1);
  CHECK(s.says("EldenNet 0.1.0-prealpha.15 is out. Updates, at the top, shows it."));
  CHECK(s.has(Kind::Launch));  // nothing waits for it
  s.click(Kind::Updates);
  CHECK(marks() == before + 1);  // and it stays while the page is open
}

TEST_CASE("the window with nothing found, while it searches, without Steam and with a copy that can't be started") {
  Home h;
  h.look.version = "0.1.0";
  picture(h, "none");
  Seen s{h};
  CHECK(s.says("No copy of Elden Ring was found yet"));
  CHECK(s.says("Steam isn't running"));
  CHECK_FALSE(s.has(Kind::Launch));
  CHECK_FALSE(s.key(Key::Enter).has_value());
  CHECK_FALSE(s.key(Key::Down).has_value());
  h.look.searching = true;
  s.now();
  CHECK(s.says("Stop searching"));
  CHECK_FALSE(s.has(Kind::Add));
  CHECK(s.key(Key::Escape) == Control{Kind::Search, 0});  // stops the search, not the window

  Home stuck = two();
  stuck.look.cards[0].can_start = false;
  Seen t{stuck};
  CHECK_FALSE(t.has(Kind::Launch));
  CHECK_FALSE(t.key(Key::Enter).has_value());
}

TEST_CASE("the button on a copy's card: it installs and updates at once, and asks once more before it takes out") {
  Home h = two();
  h.look.cards[0].act = Act::Remove;
  h.look.cards[0].mods = {"ERSS", "ReShade", "ModEngine2"};
  h.look.cards[1].act = Act::Install;
  picture(h, "mods");
  Seen s{h};
  CHECK(s.says("ReShade"));
  CHECK(s.says("No other mods found here"));  // the second copy
  CHECK(s.click(Kind::Act, 1) == Control{Kind::Act, 1});
  CHECK(h.look.at == 1);  // its card is the chosen one now

  CHECK_FALSE(s.click(Kind::Act, 0).has_value());
  CHECK(s.says("Press again to remove"));
  picture(h, "sure");
  CHECK(s.click(Kind::Act, 0) == Control{Kind::Act, 0});
  CHECK_FALSE(s.says("Press again to remove"));
  // Anything else in between takes the question back.
  CHECK_FALSE(s.click(Kind::Act, 0).has_value());
  s.click(Kind::Copy, 1);
  CHECK_FALSE(s.click(Kind::Act, 0).has_value());
  CHECK_FALSE(s.key(Key::Escape).has_value());
  CHECK_FALSE(h.look.sure.has_value());
  CHECK(s.key(Key::Escape) == Control{Kind::Close, 0});

  // By the keyboard: the button is a stop of its own, and Enter there is not Launch.
  Home k = two();
  k.look.cards[0].act = Act::Update;
  Seen t{k};
  for (int i = 0; i < 12 && !(k.focus() && k.focus()->kind == Kind::Act); ++i) t.key(Key::Next);
  REQUIRE(k.focus() == Control{Kind::Act, 0});
  CHECK(t.key(Key::Enter) == Control{Kind::Act, 0});
  k.look.starting = true;
  t.now();
  CHECK_FALSE(t.has(Kind::Act));
}

TEST_CASE("more mods than a card has room for: the last chip counts the rest") {
  Home h = two();
  h.look.cards[0].act = Act::Install;
  h.look.cards[0].mods.assign(14, "Elden Mod Loader");
  const Seen s{h};
  float end = 0, button = 0;
  int shown = 0;
  std::string last;
  for (const Paint& p : s.v.paints) {
    if (p.shape != Shape::Text || p.box.y > h.view(h.wants(), wide).list.y + 114) continue;
    if (p.text == "Install EldenNet") button = p.box.x;
    if (p.text == "Elden Mod Loader") ++shown;
    if (p.text == "Elden Mod Loader" || p.text.starts_with("+")) end = p.box.right(), last = p.text;
  }
  CHECK(shown > 2);
  CHECK(last == "+" + std::to_string(14 - shown));
  CHECK(end < button);
}

TEST_CASE("the window with more copies than fit: the list scrolls, and the keyboard brings its copy into sight") {
  Home h = two();
  h.look.note = "2 more copies were found.";
  for (int i = 0; i < 9; ++i) h.look.cards.push_back(card("Copy " + std::to_string(i), 1));
  Seen s{h};
  CHECK(s.v.height == kHeightMost);
  CHECK(s.v.list_whole > s.v.list.h);
  // A click below the list's edge is no copy's.
  for (const Place& p : s.v.places) {
    if (p.control == Control{Kind::Copy, 10}) {
      CHECK(p.box.y > s.v.list.bottom());
      const auto hit = h.click(300, s.v.list.bottom() + 8, s.v);
      CHECK_FALSE(hit.has_value());
    }
  }
  s.key(Key::Last);
  CHECK(h.look.at == 10);
  s.now();
  h.show_chosen(s.v);
  s.now();
  for (const Place& p : s.v.places) {
    if (p.control != Control{Kind::Copy, 10}) continue;
    CHECK(p.box.y >= s.v.list.y);
    CHECK(p.box.bottom() <= s.v.list.bottom());
  }
  picture(h, "many");
  CHECK(h.scroll(-10000, s.v));
  s.now();
  CHECK_FALSE(h.scroll(-10, s.v));
}

// ---- What it says of a copy ----

namespace {

CopyFacts facts(HasEldenNet has, const std::string& version = "") {
  CopyFacts f;
  f.exe = fs::path("Invented") / "ELDEN RING" / "Game" / "eldenring.exe";
  f.gate.kind = GateOutcome::Kind::Passed;
  f.gate.version = "2.7.2.0";
  f.has = has;
  f.version = version;
  return f;
}

}  // namespace

TEST_CASE("a copy's card: its name, what it holds and what Launch will do") {
  Card c = card_of(facts(HasEldenNet::Own));
  CHECK(c.name == "ELDEN RING");
  CHECK(c.state == "Ready");
  CHECK(c.detail == "Game 2.7.2.0 \u00b7 EldenNet up to date");
  CHECK(c.tone == Tone::Good);
  REQUIRE(c.choices.size() == 1);
  CHECK(c.can_start);

  CopyFacts f = facts(HasEldenNet::None);
  f.by = FoundBy::Steam;
  c = card_of(f);
  CHECK(c.name == "ELDEN RING, from Steam");
  CHECK(c.state == "EldenNet isn't in this copy yet");
  CHECK(c.detail == "Game 2.7.2.0 \u00b7 Install it first");
  CHECK_FALSE(c.can_start);  // Launch starts the game with EldenNet: nothing to start yet

  f.starters.push_back(Starter{"launch.bat", {}, "ModEngine2", "config_mine.toml"});
  f.starters.push_back(Starter{"my own start.cmd", {}, "", ""});
  f.chosen = 1;
  c = card_of(f);
  CHECK(c.name == "ELDEN RING, with ModEngine2");
  REQUIRE(c.choices.size() == 3);
  CHECK(c.choices[1].title == "ModEngine2 and EldenNet");
  CHECK(c.choices[1].detail == "config_mine.toml, with all it loads");
  CHECK(c.choices[2].title == "my own start.cmd and EldenNet");
  CHECK(c.chosen == 1);

  CHECK(card_of(facts(HasEldenNet::None)).act == Act::Install);
  CHECK(card_of(facts(HasEldenNet::Older, "0.1.0-prealpha.12")).act == Act::Update);
  CHECK(card_of(facts(HasEldenNet::Older)).act == Act::Repair);
  CHECK(card_of(facts(HasEldenNet::Same)).act == Act::Remove);
  CHECK(card_of(facts(HasEldenNet::Own)).act == Act::None);  // it can't take itself away
  CHECK(card_of(facts(HasEldenNet::Newer, "1.0.0")).act == Act::None);
  CHECK(card_of(facts(HasEldenNet::Stranger)).act == Act::None);

  // What the game takes in by itself comes along whoever starts it: no "alone" there.
  CopyFacts m = facts(HasEldenNet::Same);
  m.mods.known = {Mod::Erss, Mod::ReShade, Mod::ModEngine2};
  c = card_of(m);
  CHECK(c.mods == std::vector<std::string>{"ERSS", "ReShade", "ModEngine2"});
  CHECK(c.choices[0].title == "The game and EldenNet");
  CHECK(c.choices[0].detail == "ERSS and ReShade come along by themselves");
  CHECK(c.hint.empty());
  m.mods.known = {Mod::ModLoader, Mod::SeamlessCoop};
  c = card_of(m);
  CHECK(c.choices[0].detail == "Elden Mod Loader comes along by itself");
  CHECK(c.hint == "EldenNet stays off while Seamless Co-op runs");
  m.mods = {{Mod::ModEngine2}, {}};
  CHECK(card_of(m).choices[0].title == "EldenNet alone");

  CHECK(card_of(facts(HasEldenNet::Older, "0.1.0-prealpha.12")).detail == "Game 2.7.2.0 \u00b7 Launch updates it");
  CHECK(card_of(facts(HasEldenNet::Older, "0.1.0-prealpha.12")).go == "Update and launch");
  CHECK(card_of(facts(HasEldenNet::Older)).state == "EldenNet is damaged here");
  CHECK(card_of(facts(HasEldenNet::Older)).go == "Repair and launch");
  CHECK(card_of(facts(HasEldenNet::Same)).go == "Launch");
  CHECK(card_of(facts(HasEldenNet::Newer, "1.0.0")).detail == "Game 2.7.2.0 \u00b7 Launch starts that one");
  CHECK_FALSE(card_of(facts(HasEldenNet::Stranger)).can_start);
  f = facts(HasEldenNet::Same);
  f.gate.kind = GateOutcome::Kind::Unknown;
  c = card_of(f);
  CHECK(c.state == "EldenNet doesn't know this version of the game yet");
  CHECK(c.can_start);  // E05 asks, as it always did
  f.gate.kind = GateOutcome::Kind::Unreadable;
  CHECK_FALSE(card_of(f).can_start);
  CHECK(card_of(f).act == Act::Remove);
  f.has = HasEldenNet::None;
  CHECK(card_of(f).act == Act::None);
}

TEST_CASE("a copy's card names the GraceUI that lies there, and what becomes of it") {
  CopyFacts f = facts(HasEldenNet::None);
  f.grace = {0, 2, 176};
  CHECK(card_of(f).mods == std::vector<std::string>{"GraceUI 0.2.176"});  // no download around this program
  f.grace_ours = {0, 2, 179};
  CHECK(card_of(f).mods == std::vector<std::string>{"GraceUI 0.2.176, older"});
  f.has = HasEldenNet::Older;
  f.version = "0.1.0-prealpha.12";
  CHECK(card_of(f).detail == "Game 2.7.2.0 \u00b7 Launch updates both");
  f.has = HasEldenNet::Same;
  CHECK(card_of(f).detail == "Game 2.7.2.0 \u00b7 Launch updates GraceUI");
  f.grace = {0, 2, 179};
  CHECK(card_of(f).mods == std::vector<std::string>{"GraceUI 0.2.179"});
  CHECK(card_of(f).detail == "Game 2.7.2.0 \u00b7 EldenNet up to date");
  f.grace = {0, 3, 0};
  CHECK(card_of(f).mods == std::vector<std::string>{"GraceUI 0.3.0, newer"});
  CHECK(card_of(f).detail == "Game 2.7.2.0 \u00b7 EldenNet up to date");
  f.grace = {0, 2, 179};
  f.grace_other = true;  // stays, as a mod's own or the player's
  CHECK(card_of(f).mods == std::vector<std::string>{"GraceUI 0.2.179, another build"});
  CHECK(card_of(f).detail == "Game 2.7.2.0 \u00b7 EldenNet up to date");
}

TEST_CASE("a copy's card says where an older GraceUI lies than the one that was there") {
  CopyFacts f = facts(HasEldenNet::Same);
  const auto back = [&] { return f.grace_back(); };
  f.grace_ours = {0, 2, 184};
  f.grace = {0, 2, 184};
  CHECK_FALSE(back());
  f.grace_most = {0, 2, 184};
  CHECK_FALSE(back());
  CHECK(card_of(f).hint.empty());
  // A zip unpacked by hand over a newer one.
  f.grace_most = {0, 3, 0};
  REQUIRE(back());
  CHECK(card_of(f).hint == "GraceUI was 0.3.0 here, now 0.2.184: if a mod doesn't show, unpack it again");
  // What Launch puts there counts, and makes it good where that is new enough.
  f.grace = {0, 2, 170};
  CHECK(back()->now == GraceVersion{0, 2, 184});
  f.grace.reset();
  CHECK(back()->now == GraceVersion{0, 2, 184});
  f.grace_ours = {0, 3, 0};
  CHECK_FALSE(back());
  f.grace_ours = {0, 4, 0};
  f.grace = {0, 2, 170};
  CHECK_FALSE(back());
  // A copy with a newer EldenNet is left to that one.
  f.has = HasEldenNet::Newer;
  CHECK(back()->now == GraceVersion{0, 2, 170});
  // Neither there nor in a download around this program: nothing can be said.
  f = facts(HasEldenNet::None);
  f.grace_most = {0, 3, 0};
  CHECK_FALSE(back());
  // Beside Seamless Co-op that EldenNet stays off comes first.
  f.grace = {0, 2, 170};
  f.mods.known = {Mod::SeamlessCoop};
  CHECK(card_of(f).hint == "EldenNet stays off while Seamless Co-op runs");
}

TEST_CASE("a copy read from its folder: which EldenNet lies there, and the start the player chose") {
  TempDir t;
  const fs::path top = t.path() / "Unpacked", game = t.path() / "ELDEN RING" / "Game", exe = game / "eldenring.exe";
  write_file(top / "EldenNet.exe", "0.2.0");
  write_file(exe, "not a program");
  const VersionOf version = [](const fs::path& f) -> std::optional<std::string> {
    std::error_code ec;
    if (!fs::is_regular_file(f, ec)) return std::nullopt;
    const std::string text = read_file(f);
    if (text.empty() || text[0] > '9') return std::nullopt;
    return text;
  };
  const CopySetting* none = nullptr;
  const auto read = [&](const CopySetting* setting = nullptr) {
    return read_copy(Copy{exe, FoundBy::Library}, top, "0.2.0", t.path() / "builds.toml", setting, elden_ring(),
                     version);
  };
  CHECK(read(none).has == HasEldenNet::None);
  CHECK(read(none).gate.kind == GateOutcome::Kind::Unreadable);
  fs::create_directories(game / "EldenNet" / "plugins");  // the player's folder alone
  CHECK(read().has == HasEldenNet::None);
  write_file(game / "EldenNet" / "eldennet.dll", "0.2.0");
  CHECK(read().has == HasEldenNet::Same);
  write_file(game / "EldenNet" / "eldennet.dll", "0.1.0-prealpha.12");
  CHECK(read().has == HasEldenNet::Older);
  write_file(game / "EldenNet" / "eldennet.dll", "0.3.0");
  CHECK(read().has == HasEldenNet::Newer);
  CHECK(read().version == "0.3.0");
  write_file(game / "EldenNet" / "eldennet.dll", "damaged");
  CHECK(read().has == HasEldenNet::Stranger);
  write_file(game / "EldenNet" / "SHA256SUMS", "ours");
  CHECK(read().has == HasEldenNet::Older);
  write_file(game / "EldenNet.exe", "somebody else's");
  CHECK(read().has == HasEldenNet::Stranger);
  CHECK(read_copy(Copy{exe, FoundBy::Beside}, game, "0.2.0", t.path() / "builds.toml", nullptr, elden_ring(),
                  version)
            .has == HasEldenNet::Own);

  // The start the player picked by hand comes first and is chosen; one gone since is forgotten.
  const fs::path mine = t.path() / "elsewhere" / "mine.bat";
  write_file(mine, "@echo off\n");
  CopySetting setting;
  setting.exe = exe;
  setting.starter = Starter{mine, {}, "", "mine.bat"};
  CopyFacts f = read(&setting);
  REQUIRE(f.starters.size() == 1);
  CHECK(f.chosen == 1);
  take_starter(f, *setting.starter);  // picked again
  CHECK(f.starters.size() == 1);
  fs::remove(mine);
  CHECK(read(&setting).chosen == 0);

  // GraceUI by the lists in the two folders, and by what launcher.toml keeps of this copy.
  const auto list = [](const fs::path& at, const std::string& version, char sum) {
    write_file(at / "GraceUI" / "graceui.toml",
               "graceui = \"" + version + "\"\nabi = [1, 26]\n[files]\n\"graceui.dll\" = { size = 3, sha256 = \"" +
                   std::string(64, sum) + "\" }\n");
  };
  CHECK_FALSE(read(&setting).grace);
  CHECK_FALSE(read(&setting).grace_most);
  list(game, "0.2.184", 'a');
  list(top, "0.2.184", 'a');
  CHECK(read(&setting).grace == GraceVersion{0, 2, 184});
  CHECK_FALSE(read(&setting).grace_other);
  list(top, "0.2.184", 'b');
  CHECK(read(&setting).grace_other);
  list(top, "0.2.185", 'b');
  CHECK_FALSE(read(&setting).grace_other);
  CHECK(read(&setting).grace_older());
  setting.graceui = {0, 3, 0};
  CHECK(read(&setting).grace_back()->was == GraceVersion{0, 3, 0});
}

TEST_CASE("the copy the window opens on: the one last started, else the one EldenNet.exe lies in, else the first") {
  std::vector<CopyFacts> copies(3, facts(HasEldenNet::None));
  copies[1].exe = "b/eldenring.exe";
  copies[2].exe = "c/eldenring.exe";
  LauncherConfig cfg;
  CHECK(first_choice(copies, cfg) == 0);
  copies[2].has = HasEldenNet::Own;
  CHECK(first_choice(copies, cfg) == 2);
  cfg.game = "b/eldenring.exe";
  CHECK(first_choice(copies, cfg) == 1);
  cfg.game = "gone/eldenring.exe";
  CHECK(first_choice(copies, cfg) == 2);
}
