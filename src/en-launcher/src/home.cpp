// The launcher's window: what stands where, and what a key or a click means (home.hpp).
#include "en/launcher/home.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace en::launcher::home {
namespace {

using Ink = std::uint32_t;
constexpr Ink with(Ink colour, std::uint32_t alpha) { return (colour & 0x00FFFFFFu) | (alpha << 24); }
constexpr Ink kWell = 0xFF0B0A08, kGround0 = 0xFF100E0B, kGround1 = 0xFF161410, kGround2 = 0xFF1D1A15,
              kGround3 = 0xFF26221B, kGround4 = 0xFF2F2A21;
constexpr Ink kHi = 0xFFE8E2D0, kBody = 0xFFCFC6B1, kMute = 0xFFA69D89, kFaint = 0xFF9A927F;
constexpr Ink kGold = 0xFFC9A65A, kGoldHi = 0xFFE3C579, kGoldDeep = 0xFF8C6F35, kOnGold = 0xFF15120C;
constexpr Ink kEdge = 0xFF7E7460, kMoss = 0xFFA3B37E, kEmber = 0xFFDB9550;
constexpr Ink kRule = with(kGold, 0x24);

constexpr float kSide = 32;
constexpr float kRight = kWidth - kSide;
constexpr float kHeadTop = kCaption;
constexpr float kHeadBottom = kHeadTop + 78;
constexpr float kListHead = kHeadBottom + 22;  // the line with the two buttons
constexpr float kListTop = kListHead + 32 + 12;
constexpr float kFoot = 108;
constexpr float kCardGap = 12;
constexpr float kCardSmall = 114;
constexpr float kCardOpen = 237;
constexpr float kOther = 118;
constexpr int kGlow = 7;  // the drop zone's glow: so many lines of light, outside and inside its edge

Ink of(Tone t) { return t == Tone::Good ? kMoss : t == Tone::Attention ? kEmber : kMute; }

struct Drawer {
  View& v;
  const Measure& measure;
  bool in_list = false;

  Paint& add(Shape s, Box b, Ink ink) {
    Paint p;
    p.shape = s;
    p.box = b;
    p.ink = ink;
    p.in_list = in_list;
    v.paints.push_back(std::move(p));
    return v.paints.back();
  }
  void fill(Box b, Ink ink, float round = 0) { add(Shape::Fill, b, ink).round = round; }
  void frame(Box b, Ink ink, float round, float width = 1) {
    Paint& p = add(Shape::Frame, b, ink);
    p.round = round;
    p.width = width;
  }
  void text(Box b, Face f, Ink ink, std::string s, Align a = Align::Left, int lines = 1) {
    Paint& p = add(Shape::Text, b, ink);
    p.face = f;
    p.align = a;
    p.lines = lines;
    p.text = std::move(s);
  }
  void place(Kind k, Box b, std::size_t index = 0) { v.places.push_back({{k, index}, b}); }
  [[nodiscard]] float wide(Face f, std::string_view s) const {
    return measure ? measure(f, s) : 7.0f * float(s.size());
  }
};

// In the list: drawn and pressed only where the list shows.
bool listed(Kind k) { return k == Kind::Copy || k == Kind::Act || k == Kind::Choice || k == Kind::Other; }

const char* act_text(Act a, bool sure) {
  switch (a) {
    case Act::Install:
      return "Install EldenNet";
    case Act::Update:
      return "Update";
    case Act::Repair:
      return "Repair";
    case Act::Remove:
      return sure ? "Press again to remove" : "Remove";
    case Act::None:
      break;
  }
  return "";
}

// Round the control the keyboard is at.
void focus_ring(Drawer& d, Box b, float round) {
  d.frame({b.x - 3, b.y - 3, b.w + 6, b.h + 6}, kGoldHi, round + 3, 1.5f);
}

float card_height(const Look& l, std::size_t i) {
  return i == l.at && !l.cards[i].choices.empty() ? kCardOpen : kCardSmall;
}

float cards_height(const Look& l) {
  float h = 0;
  for (std::size_t i = 0; i < l.cards.size(); ++i) h += card_height(l, i) + (i == 0 ? 0 : kCardGap);
  return h;
}

float note_height(const Look& l) { return l.note.empty() ? 0.0f : 46.0f; }

const char* no_copy_text() {
  return "No copy of Elden Ring was found yet. \"Search this PC\" looks through your drives; \"Add a folder\u2026\" "
         "takes "
         "the folder you show it.";
}

}  // namespace

// ---- What the Logs page says ----

namespace {

std::string files_text(std::size_t n) { return n == 1 ? "1 file" : std::to_string(n) + " files"; }

// "12.4 MB", "310 KB"; less than one, "1 KB".
std::string size_text(std::uint64_t bytes) {
  constexpr std::uint64_t kKilo = 1024, kMega = kKilo * 1024;
  if (bytes < kMega) return std::to_string(std::max<std::uint64_t>(1, (bytes + kKilo / 2) / kKilo)) + " KB";
  const std::uint64_t tenths = (bytes * 10 + kMega / 2) / kMega;
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
}

}  // namespace

std::string logs_there(std::size_t files, std::uint64_t bytes) {
  return files == 0 ? "No log yet" : files_text(files) + ", " + size_text(bytes);
}

std::string logs_said(const LogsPacked& p) {
  if (p.stopped) return "The packing was stopped. Nothing of it is left.";
  if (!p.ok) {
    if (p.files == 0) {
      return p.unread == 0 ? "There is no log to pack yet." : "Another program holds the logs. Close it, then try again.";
    }
    return "The logs couldn't be packed. Look whether the disk is full, then try again.";
  }
  std::string out = "Packed: " + p.file + ", " + size_text(p.bytes) + ", with " + files_text(p.files) + " in it.";
  if (p.unread != 0) out += " " + files_text(p.unread) + " couldn't be read.";
  if (p.left == 1) out += " The oldest picture had no room.";
  if (p.left > 1) out += " The " + std::to_string(p.left) + " oldest pictures had no room.";
  if (p.downloads) out += " It is in your Downloads folder.";
  return out;
}
std::string steps_pack_name(std::string_view version, std::string_view day) {
  return "EldenNet-" + std::string(version) + "-steps-" + std::string(day);
}

float Home::wants_middle() const {
  if (look.page != Page::Copies) return kListLeast;
  return std::clamp(cards_height(look) + 26.0f + note_height(look) + (kListTop - kHeadBottom), kListLeast, kListMost);
}
float Home::wants() const { return kHeadBottom + wants_middle() + kFoot; }

// A folder's path within `room`: its beginning and as much of its end as fits, for copies differ at the end.
static std::string short_path(const std::string& path, float room, const Drawer& d) {
  if (d.wide(Face::Path, path) <= room) return path;
  const std::size_t root = path.find_first_of("\\/");
  if (root == std::string::npos) return path;
  for (std::size_t at = path.find_first_of("\\/", root + 1); at != std::string::npos;
       at = path.find_first_of("\\/", at + 1)) {
    std::string shorter = path.substr(0, root + 1) + "\u2026" + path.substr(at);
    if (d.wide(Face::Path, shorter) <= room) return shorter;
  }
  return path;
}

View Home::view(float height, const Measure& measure) const {
  View v;
  v.width = kWidth;
  v.height = height;
  Drawer d{v, measure};
  const bool busy = look.starting;
  const auto here = [&](Kind k, std::size_t i = 0) { return focus_ && *focus_ == Control{k, i}; };
  const auto over = [&](Kind k, std::size_t i = 0) { return under_ && *under_ == Control{k, i}; };

  // The caption.
  d.fill({0, 0, kWidth, height}, kGround1);
  d.fill({0, 0, kWidth, kCaption}, kGround0);
  d.add(Shape::Sign, {12, 9, 16, 16}, kGold);
  d.text({36, 0, 300, kCaption}, Face::Caption, kMute, "EldenNet");
  const Box minimise{kWidth - 92, 0, 46, kCaption};
  const Box close{kWidth - 46, 0, 46, kCaption};
  if (over(Kind::Minimise)) d.fill(minimise, kGround4);
  if (over(Kind::Close)) d.fill(close, 0xFF8F3A2F);
  d.add(Shape::Dash, {minimise.x + 17.5f, 11.5f, 11, 11}, kMute);
  d.add(Shape::Cross, {close.x + 17.5f, 11.5f, 11, 11}, over(Kind::Close) ? kHi : kMute);

  // The head: the name, the version, the four links.
  {
    Paint& p = d.add(Shape::Down, {0, kHeadTop, kWidth, kHeadBottom - kHeadTop}, kGround0);
    p.ink2 = kGround1;
  }
  const float title = d.wide(Face::Title, "EldenNet");
  d.text({kSide, kHeadTop + 20, title + 8, 40}, Face::Title, kHi, "EldenNet");
  d.text({kSide + title + 18, kHeadTop + 34, 320, 20}, Face::Version, kFaint, look.version);
  const struct {
    Kind kind;
    const char* text;
  } links[] = {{Kind::Dashboard, "DASHBOARD"},
               {Kind::Saves, "SAVES"},
               {Kind::Logs, "LOGS"},
               {Kind::Updates, "UPDATES"},
               {Kind::Help, "HELP"}};
  float x = kRight;
  std::vector<Place> nav;
  for (int i = 4; i >= 0; --i) {
    const float w = d.wide(Face::Nav, links[i].text);
    x -= w;
    const Box b{x - 6, kHeadTop + 30, w + 12, 26};
    d.text({x, kHeadTop + 33, w + 4, 20}, Face::Nav,
           over(links[i].kind) || here(links[i].kind) ? kGoldHi
           : (links[i].kind == Kind::Updates && look.page == Page::Updates) ||
                   (links[i].kind == Kind::Logs && look.page == Page::Logs)
               ? kGold
               : kMute,
           links[i].text);
    if (links[i].kind == Kind::Updates && look.updates.fresh) d.add(Shape::Disc, {b.right() - 3, b.y + 1, 7, 7}, kGoldHi);
    if (here(links[i].kind)) focus_ring(d, b, 3);
    nav.push_back({{links[i].kind, 0}, b});
    x -= 26;
  }
  {
    Paint& p = d.add(Shape::Along, {kSide, kHeadBottom - 1, kRight - kSide, 1}, with(kGold, 0x66));
    p.ink2 = with(kGold, 0x00);
  }

  const auto button = [&](Kind k, Box b, const std::string& text, bool on = true) {
    d.fill(b, over(k) && on ? kGround4 : kGround2, 4);
    d.frame(b, on ? kEdge : with(kEdge, 0x55), 4);
    d.text(b, Face::Button, on ? kBody : kFaint, text, Align::Centre);
    if (on && here(k)) focus_ring(d, b, 4);
  };
  const float foot_top = height - kFoot;
  const auto foot = [&] {
    d.fill({0, foot_top, kWidth, kFoot}, kGround0);
    d.fill({0, foot_top, kWidth, 1}, kRule);
  };
  const Box go{kRight - 226, foot_top + 25, 226, 58};
  const auto go_button = [&](Kind k, bool can, const std::string& says) {
    if (can) {
      Paint& p = d.add(Shape::Down, go, over(k) ? 0xFFE3C579 : 0xFFD6B469);
      p.ink2 = over(k) ? kGold : 0xFFBE9A4C;
      p.round = 5;
    } else {
      d.fill(go, kGround3, 5);
    }
    d.frame(go, can ? kGoldDeep : with(kEdge, 0x55), 5);
    // A longer word in the names' face, where the big one has no room for it.
    const Face face = d.wide(Face::Launch, says) <= go.w - 24 ? Face::Launch : Face::Name;
    d.text(go, face, can ? kOnGold : kFaint, says, Align::Centre);
    if (can && here(k)) focus_ring(d, go, 5);
  };
  const auto fact = [&](float at, bool good, const std::string& text) {
    if (good) {
      d.add(Shape::Tick, {kSide, at + 4, 13, 13}, kMoss).width = 2;
    } else {
      d.add(Shape::Dash, {kSide + 1, at + 5, 11, 11}, kEmber).width = 2;
    }
    d.text({kSide + 22, at, 560, 22}, Face::Small, good ? kMute : kEmber, text);
  };
  const Box tick_row{kSide - 4, foot_top + 66, 370, 28};
  const auto tick = [&](Kind k, bool on, const std::string& text) {
    const Box b{kSide, foot_top + 72, 16, 16};
    d.fill(b, kWell, 3);
    d.frame(b, over(k) ? kGoldHi : kEdge, 3);
    if (on) d.add(Shape::Tick, {b.x + 2, b.y + 2, 12, 12}, kGoldHi).width = 2;
    d.text({kSide + 25, foot_top + 69, 341, 22}, Face::Small, kBody, text);
    if (here(k)) focus_ring(d, tick_row, 3);
  };
  const auto doing = [&] {
    const float bar = go.x - kSide - 30;
    d.text({kSide, foot_top + 28, bar, 24}, Face::Strong, kBody, look.doing);
    d.fill({kSide, foot_top + 62, bar, 3}, kWell, 1.5f);
    d.fill({kSide, foot_top + 62, bar * std::clamp(look.part, 0.02f, 1.0f), 3}, kGold, 1.5f);
    if (look.can_cancel) {
      d.fill(go, over(Kind::Cancel) ? kGround4 : kGround3, 5);
      d.frame(go, with(kEdge, 0x88), 5);
      d.text(go, Face::Strong, kBody, "Cancel", Align::Centre);
      if (here(Kind::Cancel)) focus_ring(d, go, 5);
    }
  };
  // The order of the Tab key ends the same on every page.
  const auto close_up = [&] {
    for (auto it = nav.rbegin(); it != nav.rend(); ++it) v.places.push_back(*it);
    d.place(Kind::Minimise, minimise);
    d.place(Kind::Close, close);
  };

  const std::string back = "Back to your copies";
  const float back_w = d.wide(Face::Button, back) + 30;
  const Box back_box{kRight - back_w, kListHead, back_w, 32};
  const auto page_head = [&](const char* title) {
    d.text({kSide, kListHead + 8, 420, 16}, Face::Eyebrow, kFaint, title);
    button(Kind::Copies, back_box, back, !busy);
  };

  if (look.page == Page::Logs) {
    page_head("LOGS");
    const Logs& l = look.logs;
    const Box here_{kSide, kListTop, kRight - kSide, 138};
    const Box send{kSide, here_.bottom() + kCardGap, here_.w, foot_top - 16 - here_.bottom() - kCardGap};
    for (const Box& b : {here_, send}) {
      d.fill(b, kGround2, 6);
      d.frame(b, kRule, 6);
    }
    const float in = here_.w - 40;
    d.text({here_.x + 20, here_.y + 14, in, 20}, Face::Label, kMute, "On this PC");
    d.text({here_.x + 20, here_.y + 36, in, 28}, Face::Name, kHi, l.there);
    d.text({here_.x + 20, here_.y + 64, in, 20}, Face::Small, kMute,
           "What EldenNet, this launcher and GraceUI wrote at the last starts, with any crash records and test answers.");
    const std::string folder = "Open the logs folder";
    const Box folder_box{here_.x + 20, here_.y + 94, d.wide(Face::Button, folder) + 30, 30};
    button(Kind::LogsFolder, folder_box, folder, !busy);

    d.text({send.x + 20, send.y + 14, in, 20}, Face::Label, kMute, "To send them");
    d.text({send.x + 20, send.y + 36, in, 20}, Face::Small, kBody,
           "Pack all logs puts them into one .7z file and opens the folder it is in. EldenNet sends it to nobody.");
    d.text({send.x + 20, send.y + 58, in, 20}, Face::Small, kBody,
           "Everything you and the characters said is in it, so give it only to somebody you trust with that.");
    if (!l.said.empty()) d.text({send.x + 20, send.y + 90, in, 38}, Face::Small, of(l.tone), l.said, Align::Left, 2);

    foot();
    if (busy) {
      doing();
      if (look.can_cancel) d.place(Kind::Cancel, go);
    } else {
      fact(foot_top + 18, true, "Your keys and your saves are never in it");
      fact(foot_top + 40, true, "Only the last one is kept: a new one takes its place");
      go_button(Kind::PackLogs, true, "Pack all logs");
      d.place(Kind::PackLogs, go);
      d.place(Kind::LogsFolder, folder_box);
      d.place(Kind::Copies, back_box);
    }
    close_up();
    return v;
  }

  if (look.page == Page::Updates) {
    page_head("UPDATES");
    const Updates& u = look.updates;
    const bool calm = !busy;
    const bool may_look = calm && !u.looking;  // GitHub is asked beside the window, and the rest goes on meanwhile

    // What is here, and what GitHub has.
    const float half = (kRight - kSide - kCardGap) / 2;
    const Box yours{kSide, kListTop, half, 138};
    const Box there{yours.right() + kCardGap, kListTop, half, 138};
    for (const Box& b : {yours, there}) {
      d.fill(b, kGround2, 6);
      d.frame(b, kRule, 6);
    }
    d.text({yours.x + 20, yours.y + 14, half - 40, 20}, Face::Label, kMute, "Yours");
    d.text({yours.x + 20, yours.y + 36, half - 40, 28}, Face::Name, kHi, "EldenNet " + look.version);
    if (!u.grace.empty()) {
      d.text({yours.x + 20, yours.y + 64, half - 40, 20}, Face::Small, kMute, "It carries GraceUI " + u.grace + ".");
    }
    d.text({there.x + 20, there.y + 14, half - 40, 20}, Face::Label, kMute, "On GitHub");
    d.text({there.x + 20, there.y + 36, half - 40, 28}, Face::Name, kHi, u.there);
    d.text({there.x + 20, there.y + 64, half - 40, 20}, Face::Small, kMute, u.there_detail);
    const std::string look_now = u.looking ? "Looking\u2026" : "Look for a new version";
    const Box look_box{there.x + 20, there.y + 94, d.wide(Face::Button, look_now) + 30, 30};
    button(Kind::LookNow, look_box, look_now, may_look);
    const std::string page = "Open its page";
    const Box page_box{look_box.right() + 10, look_box.y, d.wide(Face::Button, page) + 30, 30};
    if (u.can_open) button(Kind::OpenRelease, page_box, page, calm);

    // The file: dropped anywhere on the window, or shown by hand.
    const float zone_top = yours.bottom() + kCardGap;
    const Box zone{kSide, zone_top, kRight - kSide, foot_top - 16 - zone_top};
    v.zone = zone;
    // A file held over it: the zone glows and says that it can be let go. Beside it, still over the window, the edge
    // alone turns gold; a file that can't be taken gets a plain word.
    const bool ready = held_ == Held::Zone;
    const bool wrong = held_ == Held::Other;
    if (ready) {
      for (int i = kGlow; i > 0; --i) {
        const float out = static_cast<float>(i) * 1.5f;
        const auto much = static_cast<Ink>(0x40 * (kGlow + 1 - i) * (kGlow + 1 - i) / (kGlow * kGlow));
        d.frame({zone.x - out, zone.y - out, zone.w + 2 * out, zone.h + 2 * out}, with(kGoldHi, much), 6 + out, 1.5f);
      }
    }
    d.fill(zone, kGround0, 6);
    if (ready) {
      d.fill(zone, with(kGold, 0x1C), 6);
      for (int i = 0; i < kGlow; ++i) {
        const float in = static_cast<float>(i) * 1.5f;
        const auto much = static_cast<Ink>(0x40 * (kGlow - i) * (kGlow - i) / (kGlow * kGlow));
        d.frame({zone.x + in, zone.y + in, zone.w - 2 * in, zone.h - 2 * in}, with(kGoldHi, much), 6, 1.5f);
      }
    }
    {
      const bool gold = ready || held_ == Held::Window;
      Paint& p = d.add(Shape::Dashes, zone, ready ? kGoldHi : gold ? kGold : wrong ? kEmber : kEdge);
      p.round = 6;
      p.width = ready ? 2.0f : 1.5f;
    }
    const bool told = !u.file.empty();
    const float line = zone.y + (told ? 22.0f : 44.0f);
    d.text({zone.x + 20, line, zone.w - 40, 28}, Face::Name, ready ? kGoldHi : wrong ? kEmber : kHi,
           ready   ? "Let go to add this file"
           : wrong ? (takes_file() ? "This isn't a zip file" : "Not now: EldenNet is at work")
                   : "Drop EldenNet's zip file here",
           Align::Centre);
    const std::string add = "Add file\u2026";
    const float add_w = d.wide(Face::Button, add) + 40;
    const Box add_box{zone.x + (zone.w - add_w) / 2, line + 40, add_w, 32};
    button(Kind::AddFile, add_box, add, calm);
    if (told) {
      d.text({zone.x + 40, line + 86, zone.w - 80, 38}, Face::Small, of(u.file_tone), u.file, Align::Centre, 2);
    }

    foot();
    if (busy) {
      doing();
      if (look.can_cancel) d.place(Kind::Cancel, go);
    } else {
      fact(foot_top + 18, true, "Your settings, memories and saves stay as they are");
      fact(foot_top + 40, true, "Each copy of the game gets the new version when you next launch it");
      tick(Kind::Daily, u.daily, "Look for a new version by itself, once a day");
      const bool can = calm && !u.go.empty();
      go_button(Kind::PutInPlace, can, u.go.empty() ? "Update" : u.go);
      if (calm) {
        d.place(Kind::AddFile, add_box);
        if (can) d.place(Kind::PutInPlace, go);
        if (may_look) d.place(Kind::LookNow, look_box);
        if (u.can_open) d.place(Kind::OpenRelease, page_box);
        d.place(Kind::Daily, tick_row);
        d.place(Kind::Copies, back_box);
      }
    }
    close_up();
    return v;
  }

  // The list's head.
  d.text({kSide, kListHead + 8, 420, 16}, Face::Eyebrow, kFaint, "YOUR COPIES OF ELDEN RING");
  const std::string search = look.searching ? "Stop searching" : "Search this PC";
  const std::string add = "Add a folder\u2026";
  const float add_w = d.wide(Face::Button, add) + 30;
  const float search_w = d.wide(Face::Button, search) + 30;
  const Box add_box{kRight - add_w, kListHead, add_w, 32};
  const Box search_box{add_box.x - 10 - search_w, kListHead, search_w, 32};
  button(Kind::Search, search_box, search, !busy);
  button(Kind::Add, add_box, add, !busy && !look.searching);

  // The copies.
  float top = kListTop;
  if (!look.note.empty()) {
    d.text({kSide, top, kRight - kSide, 38}, Face::Small, of(look.note_tone), look.note, Align::Left, 2);
    top += note_height(look);
  }
  v.list = {kSide - 4, top - 4, kRight - kSide + 8, foot_top - top - 6};
  v.list_whole = cards_height(look) + 8;
  std::vector<Place> list;
  d.in_list = true;
  if (look.cards.empty()) {
    d.text({kSide, top + 18, kRight - kSide, 60}, Face::Body, kMute, no_copy_text(), Align::Left, 2);
  }
  float y = top - std::clamp(scrolled_, 0.0f, std::max(0.0f, v.list_whole - v.list.h));
  for (std::size_t i = 0; i < look.cards.size(); ++i) {
    const Card& c = look.cards[i];
    const bool on = i == look.at;
    const Box b{kSide, y, kRight - kSide, card_height(look, i)};
    y += b.h + kCardGap;
    d.fill(b, on ? kGround3 : over(Kind::Copy, i) && !busy ? kGround4 : kGround2, 6);
    d.frame(b, on ? kGoldDeep : kRule, 6);
    if (on) d.fill({b.x, b.y, 4, b.h}, kGold, 2);
    d.add(Shape::Ring, {b.x + 22, b.y + 21, 18, 18}, on ? kGoldHi : kEdge).width = 1.5f;
    if (on) d.add(Shape::Disc, {b.x + 26.5f, b.y + 25.5f, 9, 9}, kGoldHi);
    const float state_w = std::max(d.wide(Face::Small, c.state), d.wide(Face::Small, c.detail)) + 6;
    const float left = b.x + 55;
    const float room = b.right() - 20 - state_w - 16 - left;
    d.text({left, b.y + 15, room, 28}, Face::Name, kHi, c.name);
    d.text({left, b.y + 43, room, 20}, Face::Path, kMute, short_path(c.path, room, d));
    d.text({b.right() - 20 - state_w, b.y + 17, state_w, 20}, Face::Small, of(c.tone), c.state, Align::Right);
    d.text({b.right() - 20 - state_w, b.y + 37, state_w, 20}, Face::Small, kFaint, c.detail, Align::Right);
    if (here(Kind::Copy, i) && !busy) focus_ring(d, b, 6);
    if (!busy) list.push_back({{Kind::Copy, i}, b});
    // The third line: the mods found in it, and the button that puts EldenNet there or takes it out.
    float mods_end = b.right() - 20;
    if (c.act != Act::None) {
      const bool sure = c.act == Act::Remove && look.sure == i;
      const bool wanted = c.act != Act::Remove && !busy;
      // The one way forward while Launch has nothing to start: gold as Launch is.
      const bool first = c.act == Act::Install && on && !busy;
      const std::string says = act_text(c.act, sure);
      const float w = d.wide(Face::Button, says) + 28;
      const Box o{b.right() - 20 - w, b.y + 70, w, 30};
      if (first) {
        Paint& p = d.add(Shape::Down, o, over(Kind::Act, i) ? 0xFFE3C579 : 0xFFD6B469);
        p.ink2 = over(Kind::Act, i) ? kGold : 0xFFBE9A4C;
        p.round = 4;
      } else {
        d.fill(o, over(Kind::Act, i) && !busy ? kGround4 : kGround1, 4);
      }
      d.frame(o, busy ? with(kEdge, 0x55) : sure ? kEmber : wanted ? kGold : with(kEdge, 0x88), 4);
      d.text(o, Face::Button,
             busy     ? kFaint
             : sure   ? kEmber
             : first  ? kOnGold
             : wanted ? kGoldHi
                      : kMute,
             says, Align::Centre);
      if (here(Kind::Act, i) && !busy) focus_ring(d, o, 4);
      if (!busy) list.push_back({{Kind::Act, i}, o});
      mods_end = o.x - 14;
    }
    if (c.mods.empty()) {
      d.text({left, b.y + 74, mods_end - left, 20}, Face::Small, kFaint, "No other mods found here");
    } else {
      float mx = left;
      for (std::size_t n = 0; n < c.mods.size(); ++n) {
        const std::size_t after = c.mods.size() - n - 1;
        const std::string more = "+" + std::to_string(c.mods.size() - n);
        const float w = d.wide(Face::Small, c.mods[n]) + 20;
        const float room_after = after > 0 ? d.wide(Face::Small, "+9") + 28 : 0.0f;
        const bool fits = mx + w + room_after <= mods_end;
        const Box chip{mx, b.y + 72, fits ? w : d.wide(Face::Small, more) + 20, 25};
        d.fill(chip, kGround1, 12);
        d.frame(chip, with(kEdge, 0x88), 12);
        d.text(chip, Face::Small, kBody, fits ? c.mods[n] : more, Align::Centre);
        if (!fits) break;
        mx = chip.right() + 8;
      }
    }
    if (!on || c.choices.empty()) continue;
    const float in = b.right() - 20;
    d.fill({left, b.y + 112, in - left, 1}, kRule);
    d.text({left, b.y + 126, 160, 20}, Face::Label, kMute, "Start it with");
    if (!c.hint.empty()) {
      d.text({left + 170, b.y + 126, in - left - 170, 20}, Face::Small, kEmber, c.hint, Align::Right);
    }
    const float each = (in - left - kOther - 10 * float(c.choices.size())) / float(c.choices.size());
    const auto option = [&](Kind k, std::size_t n, Box o, const Choice& what, bool chosen) {
      d.fill(o, chosen ? 0xFF332C1Eu : over(k, n) && !busy ? kGround3 : kGround1, 5);
      d.frame(o, chosen ? kGold : with(kEdge, 0x88), 5, chosen ? 1.5f : 1);
      d.text({o.x + 14, o.y + 10, o.w - 26, 20}, Face::Strong, chosen ? kGoldHi : kBody, what.title);
      d.text({o.x + 14, o.y + 31, o.w - 26, 20}, Face::Small, kMute, what.detail);
      if (here(k, n) && !busy) focus_ring(d, o, 5);
      if (!busy) list.push_back({{k, n}, o});
    };
    float ox = left;
    for (std::size_t n = 0; n < c.choices.size(); ++n) {
      option(Kind::Choice, n, {ox, b.y + 155, each, 62}, c.choices[n], n == c.chosen);
      ox += each + 10;
    }
    option(Kind::Other, 0, {ox, b.y + 155, kOther, 62}, {"Other\u2026", "Your own file"}, false);
  }
  if (v.list_whole > v.list.h + 1) {
    const float part = v.list.h / v.list_whole;
    const float at = std::clamp(scrolled_, 0.0f, v.list_whole - v.list.h) / v.list_whole;
    d.fill({kRight + 12, v.list.y, 4, v.list.h}, kWell, 2);
    d.fill({kRight + 12, v.list.y + at * v.list.h, 4, part * v.list.h}, kEdge, 2);
  }
  d.in_list = false;

  // The foot.
  foot();
  const bool can = !busy && look.at < look.cards.size() && look.cards[look.at].can_start;
  if (busy) {
    doing();
  } else {
    fact(foot_top + 18, look.steam, look.steam ? "Steam is running" : "Steam isn't running: start it first");
    fact(foot_top + 40, true, "Your saves are copied before every start");
    tick(Kind::AtOnce, look.at_once, "Next time, start this copy at once");
    go_button(Kind::Launch, can, look.at < look.cards.size() ? look.cards[look.at].go : std::string("Launch"));
  }

  // The order of the Tab key: the way a start takes, then the rest.
  v.places = std::move(list);
  if (busy) {
    if (look.can_cancel) d.place(Kind::Cancel, go);
  } else {
    d.place(Kind::Search, search_box);
    if (!look.searching) d.place(Kind::Add, add_box);
    d.place(Kind::AtOnce, tick_row);
    if (can) d.place(Kind::Launch, go);
  }
  close_up();
  return v;
}

std::optional<Control> Home::press(const Control& c) {
  const std::optional<std::size_t> was_sure = std::exchange(look.sure, std::nullopt);
  switch (c.kind) {
    case Kind::Act:
      if (c.index >= look.cards.size() || look.cards[c.index].act == Act::None) return std::nullopt;
      look.at = c.index;
      if (look.cards[c.index].act == Act::Remove && was_sure != c.index) {
        look.sure = c.index;  // asked once more, on the button itself
        return std::nullopt;
      }
      return c;
    case Kind::Copy:
      if (c.index >= look.cards.size() || c.index == look.at) return std::nullopt;
      look.at = c.index;
      return c;
    case Kind::Choice:
      if (look.at >= look.cards.size() || c.index >= look.cards[look.at].choices.size()) return std::nullopt;
      if (look.cards[look.at].chosen == c.index) return std::nullopt;
      look.cards[look.at].chosen = c.index;
      return c;
    case Kind::AtOnce:
      look.at_once = !look.at_once;
      return c;
    case Kind::Daily:
      look.updates.daily = !look.updates.daily;
      return c;
    case Kind::Updates:
    case Kind::Logs: {
      const Page to = c.kind == Kind::Logs ? Page::Logs : Page::Updates;
      if (look.page == to || look.searching || look.starting) return std::nullopt;
      look.page = to;
      return c;
    }
    case Kind::Copies:
      look.page = Page::Copies;
      return c;
    default:
      return c;
  }
}

void Home::bring(const Control& c, const View& v) {
  if (!listed(c.kind)) return;
  for (const Place& p : v.places) {
    if (p.control != c) continue;
    if (p.box.y < v.list.y + 4) scrolled_ -= v.list.y + 4 - p.box.y;
    if (p.box.bottom() > v.list.bottom() - 4) scrolled_ += p.box.bottom() - (v.list.bottom() - 4);
  }
  scrolled_ = std::clamp(scrolled_, 0.0f, std::max(0.0f, v.list_whole - v.list.h));
}

void Home::show_chosen(const View& v) { bring({Kind::Copy, look.at}, v); }

std::optional<Control> Home::key(Key k, const View& v) {
  const auto is_tab_stop = [&](const Control& c) {
    // The copies and the ways to start one are each one stop, at the chosen one; the arrows go on from there.
    if (c.kind == Kind::Copy) return c.index == look.at;
    if (c.kind == Kind::Choice) return look.at < look.cards.size() && c.index == look.cards[look.at].chosen;
    return c.kind != Kind::Minimise && c.kind != Kind::Close;
  };
  const auto at = [&]() -> std::size_t {
    for (std::size_t i = 0; focus_ && i < v.places.size(); ++i) {
      if (v.places[i].control == *focus_) return i;
    }
    return v.places.size();
  }();
  const auto go = [&](const Control& c) {
    focus_ = c;
    bring(c, v);
  };
  const auto step = [&](int by) {
    const int n = static_cast<int>(v.places.size());
    int i = at < v.places.size() ? static_cast<int>(at) : by > 0 ? -1 : n;
    for (int tries = 0; tries < n; ++tries) {
      i = (i + by + n) % n;
      if (is_tab_stop(v.places[static_cast<std::size_t>(i)].control)) {
        go(v.places[static_cast<std::size_t>(i)].control);
        return;
      }
    }
  };
  if (k != Key::Press && k != Key::Enter && std::exchange(look.sure, std::nullopt) && k == Key::Escape) {
    return std::nullopt;  // the question on the button is taken back, and no more
  }
  switch (k) {
    case Key::Next:
      step(1);
      return std::nullopt;
    case Key::Back:
      step(-1);
      return std::nullopt;
    case Key::Escape:
      if (look.starting) return look.can_cancel ? std::optional<Control>({Kind::Cancel, 0}) : std::nullopt;
      if (look.searching) return Control{Kind::Search, 0};
      if (look.page != Page::Copies) return press({Kind::Copies, 0});
      return Control{Kind::Close, 0};
    case Key::PageUp:
      scroll(-0.8f * v.list.h, v);
      return std::nullopt;
    case Key::PageDown:
      scroll(0.8f * v.list.h, v);
      return std::nullopt;
    case Key::Enter:
    case Key::Press: {
      if (look.starting) {
        const bool on_it = focus_ && focus_->kind == Kind::Cancel && look.can_cancel;
        return on_it ? focus_ : std::nullopt;
      }
      // Enter starts the chosen copy from wherever the keyboard is in the list, as the button would.
      const bool in_list =
          look.page == Page::Copies && (!focus_ || focus_->kind == Kind::Copy || focus_->kind == Kind::Choice);
      if (k == Key::Enter && in_list) {
        const bool can = look.at < look.cards.size() && look.cards[look.at].can_start;
        return can ? std::optional<Control>({Kind::Launch, 0}) : std::nullopt;
      }
      if (!focus_ || at >= v.places.size()) return std::nullopt;
      return press(*focus_);
    }
    default:
      break;
  }
  if (look.starting || look.page != Page::Copies || look.cards.empty()) return std::nullopt;
  // The arrows: up and down among the copies, left and right among the ways to start the chosen one.
  const bool sideways = k == Key::Left || k == Key::Right;
  if (sideways) {
    const Card& c = look.cards[look.at];
    if (c.choices.empty()) return std::nullopt;
    const std::size_t to =
        k == Key::Left ? (c.chosen == 0 ? 0 : c.chosen - 1) : std::min(c.chosen + 1, c.choices.size() - 1);
    go({Kind::Choice, to});
    return press({Kind::Choice, to});
  }
  std::size_t to = look.at;
  if (k == Key::Up && to > 0) --to;
  if (k == Key::Down && to + 1 < look.cards.size()) ++to;
  if (k == Key::First) to = 0;
  if (k == Key::Last) to = look.cards.size() - 1;
  go({Kind::Copy, to});
  return press({Kind::Copy, to});
}

// The last of them first: a way to start a copy lies on the copy's own card.
std::optional<Control> Home::at(float x, float y, const View& v) {
  for (auto it = v.places.rbegin(); it != v.places.rend(); ++it) {
    if (it->box.has(x, y) && (!listed(it->control.kind) || v.list.has(x, y))) return it->control;
  }
  return std::nullopt;
}

void Home::down(float x, float y, const View& v) { down_ = at(x, y, v); }

std::optional<Control> Home::click(float x, float y, const View& v) {
  focus_.reset();
  const auto was = std::exchange(down_, std::nullopt);
  const auto now = at(x, y, v);
  if (!now || now != was) return std::nullopt;
  return press(*now);
}

bool Home::hover(float x, float y, const View& v) {
  const std::optional<Control> now = at(x, y, v);
  const bool changed = now != under_;
  under_ = now;
  return changed;
}

bool Home::hold(float x, float y, bool zip, const View& v) {
  const Held was = held_;
  held_ = !zip || !takes_file() ? Held::Other : v.zone.w > 0 && v.zone.has(x, y) ? Held::Zone : Held::Window;
  return held_ != was;
}

bool Home::let_go() { return std::exchange(held_, Held::Nothing) != Held::Nothing; }

bool Home::scroll(float by, const View& v) {
  const float to = std::clamp(scrolled_ + by, 0.0f, std::max(0.0f, v.list_whole - v.list.h));
  const bool changed = to != scrolled_;
  scrolled_ = to;
  return changed;
}

// ---- A picture ----

namespace {

struct FaceLook {
  const char* family;
  int weight;
  float size;
  float spacing;
};
FaceLook svg_face(Face f) {
  switch (f) {
    case Face::Title:
      return {"Cinzel", 400, 34, 1.7f};
    case Face::Launch:
      return {"Cinzel", 700, 21, 1.9f};
    case Face::Name:
      return {"EB Garamond", 600, 20, 0};
    case Face::Path:
      return {"Noto Sans Mono", 400, 13, 0};
    case Face::Nav:
      return {"Noto Sans", 600, 12.5f, 1.1f};
    case Face::Eyebrow:
      return {"Noto Sans", 600, 12, 1.7f};
    case Face::Strong:
      return {"Noto Sans", 600, 14.5f, 0};
    case Face::Body:
      return {"Noto Sans", 400, 14.5f, 0};
    case Face::Caption:
      return {"Noto Sans", 400, 12.5f, 0};
    case Face::Version:
      return {"Noto Sans", 400, 13, 0};
    default:
      return {"Noto Sans", 400, 13.5f, 0};
  }
}

std::string hex(Ink ink) {
  char b[48];
  std::snprintf(b, sizeof b, "rgba(%u,%u,%u,%.3f)", ink >> 16 & 255u, ink >> 8 & 255u, ink & 255u,
                double(ink >> 24) / 255.0);
  return b;
}

std::string escaped(std::string_view s) {
  std::string out;
  for (const char c : s) {
    if (c == '&')
      out += "&amp;";
    else if (c == '<')
      out += "&lt;";
    else
      out += c;
  }
  return out;
}

}  // namespace

std::string to_svg(const View& v) {
  std::string out;
  char b[512];
  const auto put = [&](const char* format, auto... args) {
    std::snprintf(b, sizeof b, format, args...);
    out += b;
  };
  put("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%g\" height=\"%g\"><defs><clipPath id=\"l\"><rect x=\"%g\" "
      "y=\"%g\" width=\"%g\" height=\"%g\"/></clipPath></defs>\n",
      double(v.width), double(v.height), double(v.list.x), double(v.list.y), double(v.list.w + 30), double(v.list.h));
  int shades = 0;
  for (const Paint& p : v.paints) {
    const double x = double(p.box.x), y = double(p.box.y), w = double(p.box.w), h = double(p.box.h);
    const std::string ink = hex(p.ink);
    out += p.in_list ? "<g clip-path=\"url(#l)\">" : "<g>";
    switch (p.shape) {
      case Shape::Fill:
        put("<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" rx=\"%g\" fill=\"%s\"/>", x, y, w, h, double(p.round),
            ink.c_str());
        break;
      case Shape::Frame:
        put("<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" rx=\"%g\" fill=\"none\" stroke=\"%s\" "
            "stroke-width=\"%g\"/>",
            x + double(p.width) / 2, y + double(p.width) / 2, w - double(p.width), h - double(p.width), double(p.round),
            ink.c_str(), double(p.width));
        break;
      case Shape::Dashes:
        put("<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" rx=\"%g\" fill=\"none\" stroke=\"%s\" "
            "stroke-width=\"%g\" stroke-dasharray=\"7 5\"/>",
            x + double(p.width) / 2, y + double(p.width) / 2, w - double(p.width), h - double(p.width), double(p.round),
            ink.c_str(), double(p.width));
        break;
      case Shape::Down:
      case Shape::Along:
        ++shades;
        put("<linearGradient id=\"s%d\" x2=\"%d\" y2=\"%d\"><stop stop-color=\"%s\"/>", shades,
            p.shape == Shape::Along ? 1 : 0, p.shape == Shape::Down ? 1 : 0, ink.c_str());
        put("<stop offset=\"1\" stop-color=\"%s\"/></linearGradient>", hex(p.ink2).c_str());
        put("<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" rx=\"%g\" fill=\"url(#s%d)\"/>", x, y, w, h,
            double(p.round), shades);
        break;
      case Shape::Ring:
        put("<circle cx=\"%g\" cy=\"%g\" r=\"%g\" fill=\"none\" stroke=\"%s\" stroke-width=\"%g\"/>", x + w / 2,
            y + h / 2, w / 2 - double(p.width) / 2, ink.c_str(), double(p.width));
        break;
      case Shape::Disc:
        put("<circle cx=\"%g\" cy=\"%g\" r=\"%g\" fill=\"%s\"/>", x + w / 2, y + h / 2, w / 2, ink.c_str());
        break;
      case Shape::Tick:
        put("<path d=\"M%g %gL%g %gL%g %g\" fill=\"none\" stroke=\"%s\" stroke-width=\"%g\"/>", x + w * 0.08,
            y + h * 0.55, x + w * 0.38, y + h * 0.85, x + w * 0.95, y + h * 0.15, ink.c_str(), double(p.width));
        break;
      case Shape::Cross:
        put("<path d=\"M%g %gL%g %gM%g %gL%g %g\" stroke=\"%s\" stroke-width=\"%g\"/>", x, y, x + w, y + h, x + w, y, x,
            y + h, ink.c_str(), double(p.width));
        break;
      case Shape::Dash:
        put("<path d=\"M%g %gL%g %g\" stroke=\"%s\" stroke-width=\"%g\"/>", x, y + h / 2, x + w, y + h / 2, ink.c_str(),
            double(p.width));
        break;
      case Shape::Sign:  // its strokes alone (icon/draw.js)
        for (const auto& [x1, y1, x2, y2] : std::initializer_list<std::array<double, 4>>{{0, -1, 0, 1},
                                                                                         {0, -0.8, 0.94, 0.8},
                                                                                         {0.94, -1, 0.94, 1},
                                                                                         {-0.98, -0.62, 0, -0.86},
                                                                                         {-0.9, 0.14, 0, -0.07},
                                                                                         {-0.98, 0.92, 0, 0.7}}) {
          put("<path d=\"M%g %gL%g %g\" stroke=\"%s\"/>", x + w * (0.5 + 0.365 * x1), y + h * (0.5 + 0.365 * y1),
              x + w * (0.5 + 0.365 * x2), y + h * (0.5 + 0.365 * y2), ink.c_str());
        }
        break;
      case Shape::Text: {
        const FaceLook f = svg_face(p.face);
        const char* const align = p.align == Align::Left ? "left" : p.align == Align::Right ? "right" : "center";
        put("<foreignObject x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\"><div xmlns=\"http://www.w3.org/1999/xhtml\" "
            "style=\"font:%d %gpx/%gpx '%s';letter-spacing:%gpx;",
            x, y, w, h, f.weight, double(f.size), p.lines > 1 ? 19.0 : h, f.family, double(f.spacing));
        put("color:%s;text-align:%s;%s\">", ink.c_str(), align,
            p.lines > 1 ? "" : "white-space:nowrap;overflow:hidden;text-overflow:ellipsis");
        out += escaped(p.text) + "</div></foreignObject>";
        break;
      }
    }
    out += "</g>\n";
  }
  return out + "</svg>\n";
}

}  // namespace en::launcher::home
