#pragma once
// The launcher's window (O271; proposal 0020 §2): what stands in it, where, and what a key or a click means. It shows
// the copies of the game on this PC, how the chosen one is started, and one button, Launch. Everything here is plain
// data: win/home.cpp draws a View as it stands and hands back keys and clicks, so that the whole of the window's sense
// is tested without one. Sizes are at 96 dots an inch; colours are the Grace theme's (GraceUI's tokens/grace.toml).
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::launcher::home {

struct Box {
  float x = 0, y = 0, w = 0, h = 0;
  [[nodiscard]] constexpr float right() const noexcept { return x + w; }
  [[nodiscard]] constexpr float bottom() const noexcept { return y + h; }
  [[nodiscard]] constexpr bool has(float px, float py) const noexcept {
    return px >= x && px < right() && py >= y && py < bottom();
  }
  friend constexpr bool operator==(const Box&, const Box&) = default;
};

// ---- What is shown ----

enum class Tone : std::uint8_t { Plain, Good, Attention };

struct Choice {  // a way to start a copy
  std::string title;
  std::string detail;
};

// What the button on a copy's card does; None where there is no button.
enum class Act : std::uint8_t { None, Install, Update, Repair, Remove };

struct Card {  // a copy of the game
  std::string name;
  std::string path;
  Tone tone = Tone::Plain;
  std::string state;              // "Ready"
  std::string detail;             // "Game 2.7.2.0 · EldenNet up to date"
  std::vector<std::string> mods;  // the player's other mods found in it, by name
  Act act = Act::None;
  std::vector<Choice> choices;  // EldenNet alone comes first
  std::size_t chosen = 0;
  std::string hint;  // beside "Start it with": what to know of the mods
  bool can_start = true;
  std::string go = "Launch";  // the button at the foot: what it will do with this copy
};

// The Updates page, which stands where the copies do (O274; proposal 0021).
struct Updates {
  std::string grace;  // the GraceUI this EldenNet carries, "0.2.180"
  // What GitHub has, as far as it was asked.
  std::string there = "Not looked yet";
  std::string there_detail;
  bool looking = false;
  bool can_open = false;  // a version there has a page of its own
  bool fresh = false;     // one there is newer than this: a mark beside the page's name
  bool daily = true;      // the tick: the launcher looks by itself, once a day at most
  // The file the player gave.
  std::string file;
  Tone file_tone = Tone::Plain;
  std::string go;  // what the button at the foot does with it: "Update", "Repair"; empty where nothing can be done
};

// The Logs page, which stands there too (proposal 0020 §9): the folder, and all of it in one file to send.
struct Logs {
  std::string there;  // "23 files, 12.4 MB"
  std::string said;   // how the last packing went
  Tone tone = Tone::Plain;
};

// What stands in the window's middle.
enum class Page : std::uint8_t { Copies, Updates, Logs };

struct Look {
  std::string version;
  Page page = Page::Copies;
  Updates updates;
  Logs logs;
  std::vector<Card> cards;
  std::size_t at = 0;  // the chosen copy
  std::string note;    // a sentence over the list: what the search found, what went wrong
  Tone note_tone = Tone::Plain;
  bool searching = false;
  bool steam = false;
  bool at_once = false;             // "Next time, start this copy at once"
  std::optional<std::size_t> sure;  // the copy whose "Remove" was pressed once: the next press takes EldenNet out
  // A start under way: what it does now, how far it is (0 to 1), and whether Cancel still can stop it.
  bool starting = false;
  std::string doing;
  float part = 0;
  bool can_cancel = false;
};

// ---- What can be used ----

enum class Kind : std::uint8_t {
  Minimise,
  Close,
  Dashboard,
  Saves,
  Logs,
  Help,
  Search,
  Add,
  Copy,
  Act,
  Choice,
  Other,
  AtOnce,
  Launch,
  Cancel,
  // The Updates page.
  Updates,
  Copies,  // back to them, from any page
  LookNow,
  Daily,
  OpenRelease,
  AddFile,
  PutInPlace,
  Dropped,  // no control: a file let go over the window
  // The Logs page.
  LogsFolder,
  PackLogs,
};
struct Control {
  Kind kind = Kind::Launch;
  std::size_t index = 0;  // Copy and Act: which copy; Choice: which of the chosen copy's
  friend bool operator==(const Control&, const Control&) = default;
};
struct Place {
  Control control;
  Box box;
};

// ---- What is drawn ----

enum class Face : std::uint8_t {
  Title,
  Version,
  Nav,
  Eyebrow,
  Body,
  Button,
  Name,
  Path,
  Small,
  Label,
  Strong,
  Launch,
  Caption
};
enum class Align : std::uint8_t { Left, Right, Centre };
enum class Shape : std::uint8_t {
  Fill,    // a box, rounded by `round`
  Frame,   // its edge, `width` thick, inside the box
  Dashes,  // the same, broken: where a file can be dropped
  Down,    // a box whose colour goes from `ink` at the top to `ink2` at the bottom
  Along,   // the same from left to right
  Text,    // `text` in `face`, cut with an ellipsis where it doesn't fit; `lines` of it at most
  Ring,    // a circle's edge
  Disc,    // a whole one
  Tick,
  Cross,
  Dash,
  Sign,  // EldenNet's own: the program's icon
};
struct Paint {
  Shape shape = Shape::Fill;
  Box box;
  std::uint32_t ink = 0;  // 0xAARRGGBB
  std::uint32_t ink2 = 0;
  float round = 0;
  float width = 1;
  Face face = Face::Body;
  Align align = Align::Left;
  int lines = 1;
  bool in_list = false;  // cut at the list's edges
  std::string text;
};

// A file that the player holds over the window with the mouse, not let go yet.
enum class Held : std::uint8_t {
  Nothing,
  Window,  // a zip file, beside the drop zone: let go there it is taken all the same
  Zone,    // the same, over the zone
  Other,   // no zip file, or nothing can be taken now
};

struct View {
  float width = 0;
  float height = 0;
  Box zone;              // the drop zone, on the Updates page alone
  Box list;              // where the copies are; more than fit are scrolled
  float list_whole = 0;  // their height, whole
  std::vector<Paint> paints;
  std::vector<Place> places;  // in the order the Tab key goes; a copy scrolled out of sight has its place all the same
};

// How wide a text is in a face.
using Measure = std::function<float(Face, std::string_view)>;

inline constexpr float kWidth = 980;
inline constexpr float kCaption = 34;     // the caption's height: the part that moves the window
inline constexpr float kListLeast = 408;  // the middle part's height with few copies
inline constexpr float kListMost = 560;
inline constexpr float kHeightMost = kCaption + 78 + kListMost + 108;  // the head, the list and the foot

// ---- What the Logs page says ----

// "23 files, 12.4 MB"; of nothing, that there is nothing.
[[nodiscard]] std::string logs_there(std::size_t files, std::uint64_t bytes);
struct LogsPacked {  // how a packing went (en-logs' Packed, which this library doesn't link)
  bool ok = false;
  bool stopped = false;  // the player pressed Cancel
  std::string file;
  std::size_t files = 0;
  std::size_t unread = 0;  // that another program holds for itself
  std::size_t left = 0;    // a test's pictures there was no room for
  std::uint64_t bytes = 0;
  bool downloads = false;  // it stands in the PC's Downloads folder, not in the logs' own
};
[[nodiscard]] std::string logs_said(const LogsPacked& p);
// The name of a tester's packed files, without its ending: what it is, and the day ("2026-12-28").
[[nodiscard]] std::string steps_pack_name(std::string_view version, std::string_view day);

// ---- The window's own sense ----

enum class Key : std::uint8_t {
  Up,
  Down,
  Left,
  Right,
  Next,
  Back,
  Press,
  Enter,
  Escape,
  PageUp,
  PageDown,
  First,
  Last
};

class Home {
 public:
  Look look;

  // The height the window wants for what it shows, and the view at the height it got.
  [[nodiscard]] float wants() const;
  [[nodiscard]] View view(float height, const Measure& measure) const;

  // A key or a click: what the player asked for. A copy, a way to start it and the tick are settled here already, and
  // come back too, for launcher.toml. Nothing where there is nothing to do.
  std::optional<Control> key(Key k, const View& v);
  // The button of the mouse, down and up again: a control is pressed when both are on it.
  void down(float x, float y, const View& v);
  std::optional<Control> click(float x, float y, const View& v);
  // True where something looks different now.
  bool hover(float x, float y, const View& v);
  bool scroll(float by, const View& v);
  // A file held over the window, a zip or not, and one that is let go or taken away again. True where something looks
  // different now.
  bool hold(float x, float y, bool zip, const View& v);
  bool let_go();
  [[nodiscard]] Held held() const { return held_; }
  // Whether a file can be given now. While GitHub is asked it can.
  [[nodiscard]] bool takes_file() const { return !look.starting && !look.searching; }
  // The keyboard's place, shown once a key was used.
  [[nodiscard]] std::optional<Control> focus() const { return focus_; }
  // Brings the chosen copy into the list's sight.
  void show_chosen(const View& v);

 private:
  std::optional<Control> press(const Control& c);
  [[nodiscard]] float wants_middle() const;
  static std::optional<Control> at(float x, float y, const View& v);
  void bring(const Control& c, const View& v);

  std::optional<Control> focus_;
  std::optional<Control> down_;
  std::optional<Control> under_;  // the mouse's place
  Held held_ = Held::Nothing;
  float scrolled_ = 0;
};

// The view as an SVG picture, for the tests' eyes and the documents.
[[nodiscard]] std::string to_svg(const View& v);

}  // namespace en::launcher::home
