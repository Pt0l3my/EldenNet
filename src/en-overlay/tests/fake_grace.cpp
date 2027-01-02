// The fake GraceUI's table (fake_grace.hpp).
#include "fake_grace.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <windows.h>

namespace fake {

namespace {

constexpr GraceUiConsumer kMe = 0x5EED;
constexpr std::uint64_t kAtlas = 0xA7;  // the shared atlas's texture id, once baked
constexpr std::uint32_t kNoticeFace = 1;
constexpr std::uint32_t kFirstModFace = 16;
Grace* g_fake = nullptr;

// The fake's glyph tables: an invented face per id, ASCII and a little more, 10 px advances at its baked size.
std::map<std::uint32_t, std::vector<GraceUiGlyph>>& tables() {
  static std::map<std::uint32_t, std::vector<GraceUiGlyph>> t;
  return t;
}

const std::vector<GraceUiGlyph>& glyphs_of(std::uint32_t face, float px) {
  auto& t = tables();
  auto it = t.find(face);
  if (it != t.end()) return it->second;
  std::vector<GraceUiGlyph> g;
  std::vector<std::uint32_t> cps;
  for (std::uint32_t c = 0x20; c < 0x7F; ++c) cps.push_back(c);
  for (const std::uint32_t c : {0xE9u, 0x2014u, 0x2026u, 0xFFFDu}) cps.push_back(c);
  for (const std::uint32_t c : cps) {
    GraceUiGlyph x{};
    x.code_point = c;
    x.advance = px / 2.0f;
    if (c != 0x20) {
      x.x0 = 1;
      x.y0 = 2;
      x.x1 = px / 2.0f - 1;
      x.y1 = px - 2;
      x.u0 = 0.1f * static_cast<float>(face >> 28 & 3u);  // a smaller cut's stand elsewhere in the atlas
      x.v0 = 0.0f;
      x.u1 = x.u0 + 0.01f;
      x.v1 = 0.01f;
    }
    g.push_back(x);
  }
  return t.emplace(face, std::move(g)).first->second;
}

void wake_mod(Grace& g) {
  if (g.wake != nullptr) SetEvent(static_cast<HANDLE>(g.wake));  // any event kept for the mod (D212)
}

void queue(Grace& g, const GraceUiEvent& e) {
  g.events.push_back(e);
  wake_mod(g);
}

// abi_table.cpp's: a struct the mod passes is read from its first size, as far as the smaller of its size and ours; one
// GraceUI fills is written as far as that too, its size field left as the mod set it.
constexpr std::uint32_t kConnectRequest10 = 64;
constexpr std::uint32_t kConnectAnswer10 = 32;
constexpr std::uint32_t kNotice10 = 32;
constexpr std::uint32_t kTexture10 = 32;
constexpr std::uint32_t kTile12 = 24;
constexpr std::uint32_t kFace10 = 40;
constexpr std::uint32_t kGlyphTable10 = 48;
constexpr std::uint32_t kPanel10 = 32;
constexpr std::uint32_t kDrawList10 = 48;
constexpr std::uint32_t kInputRequest10 = 24;
constexpr std::uint32_t kInputAnswer10 = 56;
constexpr std::uint32_t kWorldState10 = 8;
constexpr std::uint32_t kHotkey10 = 48;
constexpr std::uint32_t kEvent10 = 16;
constexpr std::uint32_t kEvent02 = 48;   // with the frame's fields (D169)
constexpr std::uint32_t kEvent11 = 104;  // with a holder's (D176)
constexpr std::uint32_t kEvent12 = 136;  // with the display's (D180)
constexpr std::uint32_t kEvent16 = 160;  // with a file's (D226)
constexpr std::uint32_t kSpaceDesc02 = 64;
constexpr std::uint32_t kCaret11 = 32;

template <class T>
bool read_in(const T* in, std::uint32_t first, T& out) {
  if (in == nullptr) return false;
  std::uint32_t size = 0;
  std::memcpy(&size, in, sizeof size);
  if (size < first) return false;
  out = T{};
  std::memcpy(static_cast<void*>(&out), in, size < sizeof(T) ? size : sizeof(T));
  out.size = static_cast<std::uint32_t>(sizeof(T));
  return true;
}

template <class T>
bool can_write(const T* out, std::uint32_t first, std::uint32_t& size) {
  if (out == nullptr) return false;
  std::memcpy(&size, out, sizeof size);
  return size >= first;
}

template <class T>
void write_out(T* out, std::uint32_t size, const T& value) {
  const std::size_t bytes = size < sizeof(T) ? size : sizeof(T);
  std::memcpy(reinterpret_cast<unsigned char*>(out) + sizeof size,
              reinterpret_cast<const unsigned char*>(&value) + sizeof size, bytes - sizeof size);
}

// GraceUI's notice text (grace-abi's valid_notice_text): UTF-8, no control character but a line feed.
bool notice_text(const std::string& t) {
  for (std::size_t i = 0; i < t.size();) {
    const auto b = static_cast<unsigned char>(t[i]);
    std::size_t n = 1;
    char32_t c = b;
    char32_t least = 0;
    if (b >= 0x80) {
      if ((b & 0xE0) == 0xC0) {
        n = 2, c = b & 0x1Fu, least = 0x80;
      } else if ((b & 0xF0) == 0xE0) {
        n = 3, c = b & 0x0Fu, least = 0x800;
      } else if ((b & 0xF8) == 0xF0) {
        n = 4, c = b & 0x07u, least = 0x10000;
      } else {
        return false;  // a continuation byte where a character starts
      }
    }
    if (i + n > t.size()) return false;
    for (std::size_t k = 1; k < n; ++k) {
      const auto x = static_cast<unsigned char>(t[i + k]);
      if ((x & 0xC0) != 0x80) return false;
      c = (c << 6) | (x & 0x3Fu);
    }
    if (c < least || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return false;
    if (c != U'\n' && (c < 0x20 || (c >= 0x7F && c <= 0x9F))) return false;
    i += n;
  }
  return true;
}

GraceUiEvent event_of(std::uint32_t kind) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = kind;
  return e;
}

std::string key_words(std::uint32_t vk) {
  if ((vk >= 0x41 && vk <= 0x5A) || (vk >= 0x30 && vk <= 0x39)) return std::string(1, static_cast<char>(vk));
  if (vk >= 0x70 && vk <= 0x87) return "F" + std::to_string(vk - 0x6F);
  if (vk == 0x09) return "Tab";
  if (vk == 0x13) return "Pause";
  return "Key " + std::to_string(vk);
}

// The close routine (D77, D176): with its events asked for, the holder's end goes after what it has, last.
void end_holder(Grace& g, std::uint32_t why) {
  if (!g.holding) return;
  g.holding = false;
  g.holder_panel = 0;
  g.holder_kind = 0;
  g.keyboard_up = false;  // GraceUI takes it down with the holder it was opened for (D276)
  if (!g.holder_events) return;
  Grace::Mail m;
  m.event = event_of(GRACEUI_EVENT_INPUT_ENDED);
  m.event.why = why;
  m.generation = g.generation;
  g.mail.push_back(m);
  wake_mod(g);
}

// A holder's event, kept only while it holds and asked for its events.
void post(Grace& g, const GraceUiEvent& e) {
  if (!g.holding || !g.holder_events) return;
  g.mail.push_back(Grace::Mail{e, g.generation});
  wake_mod(g);
}

std::string text_of(const char* p, std::uint64_t n) { return p == nullptr ? std::string() : std::string(p, n); }

uint32_t has_cap(const char* name, uint64_t length) {
  const std::string cap = text_of(name, length);
  if (g_fake->serve_only) {  // grace-host's list (session.cpp)
    return cap == "pages" || cap == "tiles" || cap == "world-state" || cap == "wake" || cap == "log" ||
                   cap == "browser-view" ||
                   (cap == "files" && std::find(g_fake->caps.begin(), g_fake->caps.end(), cap) != g_fake->caps.end())
               ? 1
               : 0;
  }
  for (const std::string& c : g_fake->caps) {
    if (c == cap) return 1;
  }
  return 0;
}

bool granted(std::string_view cap) { return has_cap(cap.data(), cap.size()) != 0; }

// Whether this GraceUI has 0.2.61's Plain text for mods (D268).
bool plain_cap() { return has_cap(GRACEUI_CAP_PLAIN_TEXT, std::strlen(GRACEUI_CAP_PLAIN_TEXT)) != 0; }

GraceUiStatus connect(const GraceUiConnectRequest* request, GraceUiConnectAnswer* answer) {
  Grace& g = *g_fake;
  GraceUiConnectRequest in{};
  std::uint32_t answer_size = 0;
  if (!can_write(answer, kConnectAnswer10, answer_size) || !read_in(request, kConnectRequest10, in)) {
    return GRACEUI_REFUSED;
  }
  ++g.connects;
  g.id = text_of(in.id, in.id_length);
  g.name = text_of(in.name, in.name_length);
  g.mod_caps = text_of(in.caps, in.caps_length);
  g.floor = in.floor;
  g.mod_version = in.version;
  GraceUiConnectAnswer out{};
  out.status = g.connect_status;
  out.reason = g.connect_reason;
  // Its caps: within GraceUI's bound, and (the tests' own rule) none twice.
  std::vector<std::string> named;
  std::istringstream words(g.mod_caps);
  for (std::string word; words >> word;) named.push_back(word);
  std::sort(named.begin(), named.end());
  if (g.mod_caps.size() > GRACEUI_CAPS_MAX || std::adjacent_find(named.begin(), named.end()) != named.end()) {
    out.status = GRACEUI_REFUSED;
    out.reason = GRACEUI_REFUSED_CAPS;
    write_out(answer, answer_size, out);
    return out.status;
  }
  out.graceui_version = g.version;
  out.abi_minor = GRACEUI_ABI1_MINOR;
  out.floor = g.connect_status == GRACEUI_TOO_OLD ? in.floor : 0;
  out.consumer = g.connect_status == GRACEUI_OK || g.connect_status == GRACEUI_INACTIVE ? kMe : 0;
  out.ui_scale = 1.25f;  // ABI 1.2's, written as far as the mod's answer reaches
  out.ui_scale_default = 1.25f;
  out.display_width = g.display_width;
  out.display_height = g.display_height;
  // ABI 1.9's (D268), with the cap: the player's Plain text; without it the mod's bytes are left as the mod set them.
  if (plain_cap()) {
    out.plain_text = g.plain_text;
  } else if (answer_size >= sizeof(GraceUiConnectAnswer)) {
    out.plain_text = answer->plain_text;
  }
  write_out(answer, answer_size, out);
  return g.connect_status;
}

GraceUiStatus disconnect(GraceUiConsumer) { return GRACEUI_OK; }

bool notice_only() { return g_fake->connect_status == GRACEUI_INACTIVE; }

// Why GraceUI is inactive now (GRACEUI_INACTIVE_*), or 0: as connect said, or off mid-session (render dead).
std::uint32_t inactive() {
  if (g_fake->render_dead) return GRACEUI_INACTIVE_RENDER_DEAD;
  if (g_fake->stopped) return GRACEUI_INACTIVE_STOPPED;
  return notice_only() ? (g_fake->connect_reason != 0 ? g_fake->connect_reason : GRACEUI_INACTIVE_ANTI_CHEAT) : 0;
}

// Every slot answers inactive in any inactive mode (D88); notice alone is callable in the notice-only one.
GraceUiStatus admitted(GraceUiConsumer me) {
  if (me != kMe) return GRACEUI_NOT_CONNECTED;
  if (inactive() != 0) return GRACEUI_INACTIVE;
  return GRACEUI_OK;
}

// Drawing, input, hotkeys and notices, where there is no game to have them in (D408).
GraceUiStatus in_game(GraceUiConsumer me) {
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (!g_fake->serve_only) return GRACEUI_OK;
  ++g_fake->off_calls;
  return GRACEUI_INACTIVE;
}

// The event written back as far as the mod's size reaches, with the mod's own buffers and, from a GraceUI before
// 0.2.61, its own Plain text bytes.
GraceUiStatus give(GraceUiEvent* to, std::uint32_t size, GraceUiEvent out, GraceUiStatus status = GRACEUI_OK) {
  GraceUiEvent mods{};
  (void)read_in(to, kEvent10, mods);
  out.size = sizeof out;
  out.frame = size >= kEvent02 ? mods.frame : nullptr;
  out.frame_capacity = size >= kEvent02 && mods.frame != nullptr ? mods.frame_capacity : 0;
  out.file = size >= kEvent16 ? mods.file : nullptr;
  out.file_capacity = size >= kEvent16 && mods.file != nullptr ? mods.file_capacity : 0;
  if (!plain_cap()) out.plain_text = mods.plain_text;  // a GraceUI before 0.2.61 leaves the mod's bytes
  write_out(to, size, out);
  return status;
}

bool space_kind(std::uint32_t kind) {
  return kind == GRACEUI_EVENT_WATCHED || kind == GRACEUI_EVENT_UNWATCHED || kind == GRACEUI_EVENT_COMMAND ||
         kind == GRACEUI_EVENT_TILE;
}

// grace-host's poll (surfaces.cpp): a holder's events first, then the display's newest, then a hotkey, then a hotkey
// changed, then the space's events (and any later kind), each as far as the event's size takes it (abi_table.cpp).
GraceUiStatus poll(GraceUiConsumer me, GraceUiEvent* event) {
  Grace& g = *g_fake;
  ++g.polls;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (g.poll_status != GRACEUI_OK) return g.poll_status;
  std::uint32_t size = 0;
  if (!can_write(event, kEvent10, size)) return GRACEUI_REFUSED;
  ++g.poll_sizes[size];
  // The holder mail (D176): what a holder that has ended left untaken is discarded, and its end comes.
  while (size >= kEvent11 && !g.mail.empty()) {
    const Grace::Mail m = g.mail.front();
    g.mail.pop_front();
    if (m.event.kind != GRACEUI_EVENT_INPUT_ENDED && (!g.holding || m.generation != g.generation)) {
      ++g.mail_discarded;
      continue;
    }
    if (m.event.kind == GRACEUI_EVENT_LIST) {
      GraceUiEvent mods{};
      (void)read_in(event, kEvent10, mods);
      if (mods.frame == nullptr || mods.frame_capacity < m.words.size()) return give(event, size, m.event, GRACEUI_FULL);
      std::memcpy(mods.frame, m.words.data(), m.words.size());
    }
    return give(event, size, m.event);
  }
  const auto take = [&](auto&& which) {
    const auto it = std::find_if(g.events.begin(), g.events.end(), which);
    if (it == g.events.end()) return false;
    const GraceUiEvent e = *it;
    g.events.erase(it);
    (void)give(event, size, e);
    return true;
  };
  if (size >= kEvent12 && take([](const GraceUiEvent& e) { return e.kind == GRACEUI_EVENT_DISPLAY; })) {
    return GRACEUI_OK;
  }
  if (take([](const GraceUiEvent& e) { return e.kind == GRACEUI_EVENT_HOTKEY; })) return GRACEUI_OK;
  if (take([](const GraceUiEvent& e) { return e.kind == GRACEUI_EVENT_HOTKEY_CHANGED; })) return GRACEUI_OK;
  if (size >= kEvent02) {
    const auto it = std::find_if(g.events.begin(), g.events.end(), [](const GraceUiEvent& e) {
      return e.kind != GRACEUI_EVENT_DISPLAY && e.kind != GRACEUI_EVENT_HOTKEY && e.kind != GRACEUI_EVENT_HOTKEY_CHANGED;
    });
    if (it != g.events.end()) {
      GraceUiEvent out = event_of(it->kind);
      if (!space_kind(it->kind)) {  // a later GraceUI's kind: no frame
        if (it->kind == GRACEUI_EVENT_CAPTURED) {  // its ticket and how it went (D369); told, its place frees
          out = *it;
          if (g.captures_waiting > 0) --g.captures_waiting;
        }
        if (it->kind == GRACEUI_EVENT_PICTURE || it->kind == GRACEUI_EVENT_HOTKEY_RELEASED ||
            it->kind == GRACEUI_EVENT_TAP) {
          out = *it;
        }
        g.events.erase(it);
        return give(event, size, out);
      }
      // Its frame into the mod's buffer; one too small answers full with the size needed, the event kept.
      GraceUiEvent mods{};
      (void)read_in(event, kEvent10, mods);
      const std::string text = g.frames.front();
      out.reply = it->reply;
      out.frame_length = text.size();
      // The file that came with it (ABI 1.6, D228), beside the frame: both or neither.
      const auto up = g.uploads.find(it->reply);
      if (up != g.uploads.end()) out.file_length = up->second.size();
      if (mods.frame == nullptr || mods.frame_capacity < text.size() ||
          (up != g.uploads.end() && (size < kEvent16 || mods.file == nullptr || mods.file_capacity < up->second.size()))) {
        return give(event, size, out, GRACEUI_FULL);
      }
      std::memcpy(mods.frame, text.data(), text.size());
      if (up != g.uploads.end()) {
        std::memcpy(mods.file, up->second.data(), up->second.size());
        g.uploads.erase(up);
      }
      if (it->kind == GRACEUI_EVENT_COMMAND) {
        // Its deadline from now (the registry's poll): a slow command's is GRACEUI_SLOW_ANSWER_DEADLINE_MS (D216).
        const nlohmann::json f = nlohmann::json::parse(text, nullptr, false);
        const std::string name = f.is_object() ? f.value("name", "") : std::string();
        const bool slow = std::find(g.slow_commands.begin(), g.slow_commands.end(), name) != g.slow_commands.end();
        g.deadlines[it->reply] = g.now_ms + (slow ? GRACEUI_SLOW_ANSWER_DEADLINE_MS : GRACEUI_ANSWER_DEADLINE_MS);
      }
      g.frames.pop_front();
      g.events.erase(it);
      return give(event, size, out);
    }
  }
  return give(event, size, event_of(GRACEUI_EVENT_NONE));
}

GraceUiStatus register_texture(GraceUiConsumer me, const GraceUiTextureDesc* desc, uint64_t* id) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  if (g.window_closed) {
    ++g.texture_too_late;
    return GRACEUI_TOO_LATE;
  }
  GraceUiTextureDesc in{};
  const GraceUiTextureDesc* t = read_in(desc, kTexture10, in) ? &in : nullptr;
  if (g.refuse_textures || t == nullptr || t->format != GRACEUI_TEXTURE_RGBA8 || t->width == 0 || t->height == 0 ||
      t->width > GRACEUI_TEXTURE_SIDE_MAX || t->height > GRACEUI_TEXTURE_SIDE_MAX || t->row_bytes < t->width * 4 ||
      t->pixels == nullptr) {
    return GRACEUI_REFUSED;
  }
  *id = 0x7E00 + g.textures.size();
  g.textures.push_back(*id);
  return GRACEUI_OK;
}

// A face before warm-up (D139): a file of some bytes (the fake reads no font), 6 to 128 px; too late after it. A mod
// may register two (GRACEUI_FACES_PER_MOD), and EldenNet (the id `eldennet`) eight (GRACEUI_FACES_ELDENNET).
GraceUiStatus register_face(GraceUiConsumer me, const GraceUiFaceDesc* desc, uint32_t* id) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  if (g.warmed) {
    ++g.faces_too_late;
    return GRACEUI_TOO_LATE;
  }
  GraceUiFaceDesc in{};
  const GraceUiFaceDesc* face = read_in(desc, kFace10, in) ? &in : nullptr;
  if (face == nullptr || id == nullptr || face->data == nullptr || face->data_length < 4 || face->pixel_height < 6 ||
      face->pixel_height > 128 ||
      (face->flags & ~(GRACEUI_FACE_SCALED | (granted("face-edges") ? GRACEUI_FACE_EDGE : 0u) |
                       (granted("face-sizes") ? GRACEUI_FACE_SMALLER : 0u))) != 0) {
    return GRACEUI_REFUSED;
  }
  if (g.faces.size() >= (g.id == "eldennet" ? GRACEUI_FACES_ELDENNET : GRACEUI_FACES_PER_MOD)) return GRACEUI_FULL;
  g.faces.push_back(Face{face->pixel_height, face->flags, face->data_length});
  *id = kFirstModFace + static_cast<std::uint32_t>(g.faces.size() - 1);
  return GRACEUI_OK;
}

GraceUiStatus glyph_table(GraceUiConsumer me, uint32_t face, GraceUiGlyphTable* out) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  std::uint32_t size = 0;
  if (!can_write(out, kGlyphTable10, size)) return GRACEUI_REFUSED;
  GraceUiGlyphTable t{};
  GraceUiGlyphTable* table = &t;
  if (!g.warmed) return GRACEUI_NOT_READY;
  float px = 15.0f;  // the notices' face
  constexpr std::array<float, 4> kShares = {1.0f, 0.71f, 0.5f, 0.35f};
  const std::uint32_t step = face >> 28;
  if (const std::uint32_t of = face & 0x0FFF'FFFFu; step >= 1 && step <= 3) {  // GRACEUI_FACE_SMALLER_OF
    if (of < kFirstModFace || of - kFirstModFace >= g.faces.size() || !g.sizes_fit ||
        (g.faces[of - kFirstModFace].flags & GRACEUI_FACE_SMALLER) == 0) {
      return GRACEUI_REFUSED;
    }
    px = std::round(static_cast<float>(g.faces[of - kFirstModFace].pixel_height) * kShares[step]);
  } else if (const std::uint32_t edge_of = face & 0x7FFF'FFFFu; edge_of != face) {  // GRACEUI_FACE_EDGES_OF
    if (edge_of < kFirstModFace || edge_of - kFirstModFace >= g.faces.size() || !g.edges_fit ||
        (g.faces[edge_of - kFirstModFace].flags & GRACEUI_FACE_EDGE) == 0) {
      return GRACEUI_REFUSED;
    }
    px = static_cast<float>(g.faces[edge_of - kFirstModFace].pixel_height);
  } else if (face != kNoticeFace) {
    if (face < kFirstModFace || face - kFirstModFace >= g.faces.size()) return GRACEUI_REFUSED;
    px = static_cast<float>(g.faces[face - kFirstModFace].pixel_height);  // baked at a content scale of 1
  }
  const std::vector<GraceUiGlyph>& glyphs = glyphs_of(face, px);
  table->generation = 1;
  table->face_id = face;
  table->glyph_count = static_cast<std::uint32_t>(glyphs.size());
  table->pixel_height = px;
  table->ascent = px * 0.8f;
  table->descent = -px * 0.2f;
  table->line_gap = 0;
  table->atlas = kAtlas;
  table->glyphs = glyphs.data();
  write_out(out, size, t);
  ++g.glyph_tables;
  ++g.glyph_tables_of[face];
  return GRACEUI_OK;
}

// grace-abi's valid_panel, as far as a fake needs it: bounds of 1 to 16384 pixels, a known layer and anchor.
bool valid_panel(const GraceUiPanelDesc& d) {
  return d.width >= 1 && d.height >= 1 && d.width <= 16384 && d.height <= 16384 &&
         (d.layer == GRACEUI_LAYER_HUD || d.layer == GRACEUI_LAYER_PANEL || d.layer == GRACEUI_LAYER_MODAL) &&
         d.anchor <= GRACEUI_ANCHOR_BOTTOM_RIGHT;
}

GraceUiStatus create_panel(GraceUiConsumer me, const GraceUiPanelDesc* desc, uint64_t* id) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  GraceUiPanelDesc in{};
  if (!read_in(desc, kPanel10, in) || !valid_panel(in)) return GRACEUI_REFUSED;
  if (g.panels.size() >= GRACEUI_PANELS_PER_MOD) return GRACEUI_FULL;  // never freed while the mod is connected
  *id = 0xA000 + g.panels.size() + 1;
  g.panels[*id].desc = in;
  return GRACEUI_OK;
}

// ABI 1.15 (D350; grace-abi's Panels::set_bounds): the mod's panel moved or resized in place, its layer and flags its
// own; its id, whether it shows, its last list and its holder kept, and no panel taken.
GraceUiStatus set_panel_bounds(GraceUiConsumer me, uint64_t panel, const GraceUiPanelDesc* bounds) {
  Grace& g = *g_fake;
  ++g.bounds_calls;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  GraceUiPanelDesc in{};
  const auto it = g.panels.find(panel);
  if (!read_in(bounds, kPanel10, in) || !valid_panel(in) || it == g.panels.end() ||
      it->second.desc.layer != in.layer || it->second.desc.flags != in.flags) {
    ++g.bounds_refused;
    return GRACEUI_REFUSED;
  }
  GraceUiPanelDesc& d = it->second.desc;
  d.anchor = in.anchor;
  d.x = in.x;
  d.y = in.y;
  d.width = in.width;
  d.height = in.height;
  return GRACEUI_OK;
}

// GraceUI's checks on a list (graceui.h's submit; D76, D137, D152), as far as a fake needs them.
bool list_ok(const Grace& g, const Panel& p, const GraceUiDrawList& list, std::string& why) {
  GraceUiDrawList l{};
  if (!read_in(&list, kDrawList10, l)) return why = "size", false;
  if (l.command_size < sizeof(GraceUiDrawCommand) || l.command_size > GRACEUI_DRAW_COMMAND_SIZE_MAX) {
    return why = "command_size", false;
  }
  if (std::uint64_t{l.vertex_count} * sizeof(GraceUiDrawVert) > GRACEUI_DRAW_VERTEX_BYTES_MAX) {
    return why = "vertices", false;
  }
  if (std::uint64_t{l.index_count} * sizeof(uint16_t) > GRACEUI_DRAW_INDEX_BYTES_MAX) return why = "indices", false;
  if (l.command_count == 0 || l.command_count > GRACEUI_DRAW_COMMANDS_MAX) return why = "commands", false;
  if (l.vertices == nullptr || l.indices == nullptr || l.commands == nullptr) return why = "null", false;
  const auto* bytes = static_cast<const unsigned char*>(static_cast<const void*>(l.commands));
  for (uint32_t i = 0; i < l.command_count; ++i) {
    const auto& c = *static_cast<const GraceUiDrawCommand*>(static_cast<const void*>(bytes + i * l.command_size));
    if (c.vertex_count > 65536 || std::uint64_t{c.vertex_offset} + c.vertex_count > l.vertex_count) {
      return why = "vertex_range", false;
    }
    if (std::uint64_t{c.index_offset} + c.index_count > l.index_count || c.index_count % 3 != 0) {
      return why = "index_range", false;
    }
    for (uint32_t k = 0; k < c.index_count; ++k) {
      if (l.indices[c.index_offset + k] >= c.vertex_count) return why = "index", false;
    }
    if (!(c.clip_x0 >= 0 && c.clip_y0 >= 0 && c.clip_x1 <= p.desc.width && c.clip_y1 <= p.desc.height &&
          c.clip_x0 <= c.clip_x1 && c.clip_y0 <= c.clip_y1)) {
      return why = "clip", false;
    }
    bool known = g.warmed && c.texture == kAtlas;
    for (std::uint64_t t : g.textures) known = known || t == c.texture;
    if (!known) return why = "texture", false;
    if (c.texture == kAtlas && l.atlas_generation != 1) return why = "generation", false;
  }
  return true;
}

GraceUiStatus submit(GraceUiConsumer me, uint64_t panel, const GraceUiDrawList* list) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  ++g.submits;
  g.window_closed = true;  // the first submit closes the registration window
  auto it = g.panels.find(panel);
  std::string why;
  if (it == g.panels.end() || list == nullptr || !list_ok(g, it->second, *list, why)) {
    ++g.refused_lists;
    g.last_refusal = it == g.panels.end() ? "panel" : list == nullptr ? "null" : why;
    return GRACEUI_REFUSED;
  }
  ++it->second.lists;
  it->second.last_vertices = list->vertex_count;
  it->second.last_commands = list->command_count;
  it->second.last_u = 0;
  for (std::uint32_t c = 0; c < list->command_count; ++c) {
    const GraceUiDrawCommand& command = list->commands[c];
    if (command.texture != kAtlas) continue;
    for (std::uint32_t v = 0; v < command.vertex_count; ++v) {
      it->second.last_u = std::max(it->second.last_u, list->vertices[command.vertex_offset + v].u);
    }
  }
  return GRACEUI_OK;
}

GraceUiStatus show_panel(GraceUiConsumer me, uint64_t panel) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  auto it = g.panels.find(panel);
  if (it == g.panels.end()) return GRACEUI_REFUSED;
  it->second.shown = true;
  return GRACEUI_OK;
}

GraceUiStatus hide_panel(GraceUiConsumer me, uint64_t panel) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  auto it = g.panels.find(panel);
  if (it == g.panels.end()) return GRACEUI_REFUSED;
  it->second.shown = false;
  if (g.holding && g.holder_panel == panel) end_holder(g, GRACEUI_CLOSED_RELEASED);  // hiding it ends its holder
  return GRACEUI_OK;
}

// One holder at a time, answered at once, as grace-host's request_input and grace-input's Capture::request answer it
// (D77): the mod's own panel that takes input, on the modal layer for GRACEUI_HOLDER_MODAL and on another for
// GRACEUI_HOLDER_PANEL, or refused; hidden, not now (not ready); while a holder holds, the same kind granted again to
// its mod and anything else refused, naming the holder; otherwise the conditions (`input_answer`: another holder named
// `holder_name`, or not now for `not_now_why`) or a grant. The holder's events only with GRACEUI_INPUT_EVENTS (D176).
GraceUiStatus request_input(GraceUiConsumer me, const GraceUiInputRequest* request, GraceUiInputAnswer* answer) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  ++g.requests;
  GraceUiInputRequest req{};
  std::uint32_t answer_size = 0;
  if (!read_in(request, kInputRequest10, req) || !can_write(answer, kInputAnswer10, answer_size)) {
    return GRACEUI_REFUSED;
  }
  g.last_request = req;
  const bool modal = req.kind == GRACEUI_HOLDER_MODAL;
  const auto it = g.panels.find(req.panel);
  if ((req.kind != GRACEUI_HOLDER_PANEL && !modal) || req.wants == 0 || (req.wants & ~7u) != 0 ||
      (req.flags & ~(GRACEUI_INPUT_EVENTS | GRACEUI_INPUT_POINTER_AT | GRACEUI_INPUT_LOOK)) != 0 ||
      it == g.panels.end() || (it->second.desc.flags & GRACEUI_PANEL_TAKES_INPUT) == 0 ||
      modal != (it->second.desc.layer == GRACEUI_LAYER_MODAL)) {
    return GRACEUI_REFUSED;
  }
  // ABI 1.30 (D540): the camera with the right button held, with the mouse alone.
  if ((req.flags & GRACEUI_INPUT_LOOK) != 0 &&
      ((req.wants & GRACEUI_WANT_MOUSE) == 0 ||
       std::find(g.caps.begin(), g.caps.end(), "input-look") == g.caps.end())) {
    return GRACEUI_REFUSED;
  }
  // ABI 1.19: where the pointer starts, with the mouse, inside the panel, in a request of 1.19's size.
  if ((req.flags & GRACEUI_INPUT_POINTER_AT) != 0) {
    const bool pointer = std::find(g.caps.begin(), g.caps.end(), "pointer") != g.caps.end();
    if (!pointer || req.size < sizeof(GraceUiInputRequest) || (req.wants & GRACEUI_WANT_MOUSE) == 0 ||
        req.pointer_x < 0 || req.pointer_y < 0 || req.pointer_x >= it->second.desc.width ||
        req.pointer_y >= it->second.desc.height) {
      return GRACEUI_REFUSED;
    }
  }
  GraceUiInputAnswer out{};
  if (!it->second.shown) {
    out.answer = GRACEUI_INPUT_NOT_NOW;
    out.why = GRACEUI_NOT_NOW_NOT_READY;  // a hidden view cannot be shown holding input
  } else if (g.holding && g.holder_kind == req.kind) {
    out.answer = GRACEUI_INPUT_GRANTED;  // its own holder, granted again: the same holder, now for this panel
    // ABI 1.31 (D550): another panel takes what this request wants; the same one keeps its wants, as before 1.31.
    if (g.holder_panel != req.panel && std::find(g.caps.begin(), g.caps.end(), "pointer-list") != g.caps.end()) {
      g.holder_wants = req.wants;
    }
    g.holder_panel = req.panel;
    ++g.grants;
  } else if (g.holding) {
    out.answer = GRACEUI_INPUT_REFUSED;
    out.holder_kind = g.holder_kind;
    std::snprintf(out.holder, sizeof out.holder, "%s", g.id.c_str());
  } else if (g.input_answer == GRACEUI_INPUT_REFUSED) {
    out.answer = GRACEUI_INPUT_REFUSED;
    out.holder_kind = g.holder_name == "graceui" ? GRACEUI_HOLDER_MENU : GRACEUI_HOLDER_PANEL;
    std::snprintf(out.holder, sizeof out.holder, "%s", g.holder_name.c_str());
  } else if (g.input_answer == GRACEUI_INPUT_NOT_NOW) {
    out.answer = GRACEUI_INPUT_NOT_NOW;
    out.why = g.not_now_why;
  } else {
    out.answer = GRACEUI_INPUT_GRANTED;
    g.holding = true;
    g.holder_panel = req.panel;
    g.holder_kind = req.kind;
    g.holder_events = (req.flags & GRACEUI_INPUT_EVENTS) != 0;
    g.holder_wants = req.wants;
    g.pointer_shape = GRACEUI_POINTER_ARROW;
    g.pointer_at.reset();
    if ((req.flags & GRACEUI_INPUT_POINTER_AT) != 0) g.pointer_at = std::make_pair(req.pointer_x, req.pointer_y);
    ++g.generation;
    ++g.grants;
  }
  write_out(answer, answer_size, out);
  return GRACEUI_OK;
}

// ABI 1.19 (D374): the holder's devices changed, its hold kept; OK while it holds nothing (nothing done).
GraceUiStatus set_input_wants(GraceUiConsumer me, uint32_t wants) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "pointer") == g.caps.end()) return GRACEUI_NOT_YET;
  if (wants == 0 || (wants & ~7u) != 0) return GRACEUI_REFUSED;
  if (g.holding && g.holder_wants != wants) {
    g.holder_wants = wants;
    ++g.wants_changes;
  }
  return GRACEUI_OK;
}

GraceUiStatus set_pointer_shape(GraceUiConsumer me, uint32_t shape) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "pointer") == g.caps.end()) return GRACEUI_NOT_YET;
  if (shape > GRACEUI_POINTER_RESIZE_NESW) return GRACEUI_REFUSED;
  if (g.holding && (g.holder_wants & GRACEUI_WANT_MOUSE) != 0) g.pointer_shape = shape;
  return GRACEUI_OK;
}

// ABI 1.20 (D375): GraceUI's menu opened on one of the mod's pages in game, answered at once as request_input is; a
// holder of the mod's handed to the menu in one step, its end GRACEUI_CLOSED_OPEN_PAGE; refused or not now, nothing done.
GraceUiStatus open_page(GraceUiConsumer me, const char* page, uint64_t page_length, GraceUiInputAnswer* answer) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "open-page") == g.caps.end()) return GRACEUI_NOT_YET;
  ++g.open_page_calls;
  std::uint32_t answer_size = 0;
  if (page == nullptr || page_length == 0 || page_length > 64 || !can_write(answer, kInputAnswer10, answer_size)) {
    return GRACEUI_REFUSED;
  }
  const std::string id(page, static_cast<std::size_t>(page_length));
  if (std::find(g.game_pages.begin(), g.game_pages.end(), id) == g.game_pages.end()) return GRACEUI_REFUSED;
  GraceUiInputAnswer out{};
  out.answer = g.open_page_answer;
  if (out.answer == GRACEUI_INPUT_REFUSED) {
    out.holder_kind = g.holder_name == "graceui" ? GRACEUI_HOLDER_MENU : GRACEUI_HOLDER_PANEL;
    std::snprintf(out.holder, sizeof out.holder, "%s", g.holder_name.c_str());
  } else if (out.answer == GRACEUI_INPUT_NOT_NOW) {
    out.why = g.not_now_why;
  } else {
    g.menu_pages.push_back(id);
    end_holder(g, GRACEUI_CLOSED_OPEN_PAGE);  // nothing if it holds nothing
  }
  write_out(answer, answer_size, out);
  return GRACEUI_OK;
}

// ABI 1.10 (D276): Steam's floating keyboard beside a field of the mod's that holds input with the keyboard, as
// GraceUI's host answers it; a null one closes it.
GraceUiStatus pad_keyboard(GraceUiConsumer me, const GraceUiPadKeyboard* k) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "pad-keyboard") == g.caps.end()) return GRACEUI_NOT_YET;
  ++g.keyboard_calls;
  if (k == nullptr) {
    g.keyboard_up = false;
    return GRACEUI_OK;
  }
  const auto finite = [](float v) { return v > -1e6f && v < 1e6f; };
  if (k->size < sizeof(GraceUiPadKeyboard) || !g.holding || k->panel != g.holder_panel ||
      k->mode > GRACEUI_PAD_KEYBOARD_NUMERIC || !finite(k->x) || !finite(k->y) || !finite(k->width) ||
      !finite(k->height) || !(k->width > 0) || !(k->height > 0)) {
    return GRACEUI_REFUSED;
  }
  if (!g.steam_keyboard) return GRACEUI_UNAVAILABLE;
  g.keyboard_up = true;
  g.keyboards.push_back(*k);
  return GRACEUI_OK;
}

GraceUiStatus release_input(GraceUiConsumer me) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (g.holding) ++g.releases;
  end_holder(g, GRACEUI_CLOSED_RELEASED);  // nothing if it holds nothing
  return GRACEUI_OK;
}

GraceUiStatus register_hotkey(GraceUiConsumer me, const GraceUiHotkeyDesc* hotkey, uint32_t* id) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  GraceUiHotkeyDesc in{};
  const GraceUiHotkeyDesc* desc = read_in(hotkey, kHotkey10, in) ? &in : nullptr;
  if (desc == nullptr || desc->modifiers != 0 || desc->key == 0x1B) return GRACEUI_REFUSED;
  const bool chords = std::find(g.caps.begin(), g.caps.end(), "pad-chords") != g.caps.end();
  if (desc->pad_chord != 0 && !chords) return GRACEUI_NOT_YET;  // a GraceUI before 0.2.14 (D204)
  if (desc->pad_chord != 0 && ((desc->pad_chord >> 16) == 0 || (desc->pad_chord & 0xFFFFu) == 0 ||
                               (desc->pad_chord >> 16) == (desc->pad_chord & 0xFFFFu))) {
    return GRACEUI_REFUSED;  // two different buttons
  }
  const std::string action = text_of(desc->action, desc->action_length);
  for (const Hotkey& h : g.hotkeys) {
    if (h.action == action) return GRACEUI_REFUSED;
  }
  if (g.hotkeys.size() >= GRACEUI_HOTKEYS_PER_MOD) return GRACEUI_FULL;
  const auto kept = g.kept_keys.find(action);
  const std::uint32_t key = kept != g.kept_keys.end() ? kept->second : desc->key;  // the player's, over the default
  const bool taken = std::find(g.taken_keys.begin(), g.taken_keys.end(), key) != g.taken_keys.end();
  g.hotkeys.push_back(Hotkey{action, text_of(desc->name, desc->name_length), key, desc->pad_chord, !taken});
  *id = static_cast<uint32_t>(g.hotkeys.size());
  return taken ? GRACEUI_UNBOUND : GRACEUI_OK;  // registered either way, with its id (D164)
}

// grace-host's notice (session.cpp) and grace-abi's Notices::post: callable in the notice-only mode (D88) but inactive
// in any other; a text of 1 to 512 bytes of UTF-8, or empty to withdraw the key's; shown until replaced, withdrawn or
// past its duration on the fake's clock; at most four of the mod's showing (GRACEUI_NOTICES_PER_MOD).
GraceUiStatus notice(GraceUiConsumer me, const GraceUiNotice* notice_in) {
  Grace& g = *g_fake;
  if (me != kMe) return GRACEUI_NOT_CONNECTED;
  GraceUiNotice in{};
  if (!read_in(notice_in, kNotice10, in) || in.text_length > GRACEUI_NOTICE_TEXT_MAX ||
      (in.text == nullptr && in.text_length != 0)) {
    return GRACEUI_REFUSED;
  }
  if (inactive() != 0 && inactive() != GRACEUI_INACTIVE_ANTI_CHEAT) return GRACEUI_INACTIVE;
  const std::string text = text_of(in.text, in.text_length);
  if ((text.empty() && in.key == 0) || (!text.empty() && !notice_text(text)) || in.tone > GRACEUI_TONE_DANGER) {
    return GRACEUI_REFUSED;
  }
  for (auto it = g.notice_expires.begin(); it != g.notice_expires.end();) {  // past their duration: gone
    if (it->second <= g.now_ms) {
      g.notices.erase(it->first);
      it = g.notice_expires.erase(it);
    } else {
      ++it;
    }
  }
  g.notice_calls.emplace_back(in.key, text);
  if (text.empty()) {
    g.notices.erase(in.key);
    g.notice_expires.erase(in.key);
    return GRACEUI_OK;
  }
  if (g.notices.count(in.key) == 0 && g.notices.size() >= GRACEUI_NOTICES_PER_MOD) return GRACEUI_FULL;
  g.notices[in.key] = text;
  if (in.duration_ms != 0) {
    g.notice_expires[in.key] = g.now_ms + in.duration_ms;
  } else {
    g.notice_expires.erase(in.key);
  }
  return GRACEUI_OK;
}

GraceUiStatus set_world_state(GraceUiConsumer me, const GraceUiWorldState* world) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  GraceUiWorldState in{};
  if (!read_in(world, kWorldState10, in) || (in.flags & ~0x3Fu) != 0) return GRACEUI_REFUSED;
  g.world_calls.push_back(in.flags);
  return GRACEUI_OK;
}

// A line in GraceUI's log (D323, ABI 1.14): not yet before the cap, inactive in the notice-only mode, refused past its
// checks (a level of GRACEUI_LOG_*, a text of 1 to 4096 bytes), full past the budget; every line kept, as the mock's.
GraceUiStatus log_line(GraceUiConsumer me, uint32_t level, const char* text, uint64_t length) {
  Grace& g = *g_fake;
  if (has_cap("log", 3) == 0) return GRACEUI_NOT_YET;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (level > GRACEUI_LOG_ERROR || text == nullptr || length == 0 || length > 4096) return GRACEUI_REFUSED;
  if (g.log_full) return GRACEUI_FULL;
  g.log_lines.emplace_back(level, text_of(text, length));
  return GRACEUI_OK;
}
GraceUiStatus register_pages(GraceUiConsumer me, const GraceUiSpaceDesc* desc) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;  // no server beside an anti-cheat
  ++g.register_calls;
  GraceUiSpaceDesc in{};
  const GraceUiSpaceDesc* space = read_in(desc, kSpaceDesc02, in) ? &in : nullptr;
  if (space == nullptr || space->views == 0 ||
      (space->views & ~(GRACEUI_VIEW_GAME | GRACEUI_VIEW_BROWSER)) != 0) {
    return GRACEUI_REFUSED;
  }
  if (!g.space_pages.empty()) return GRACEUI_DUPLICATE_ID;
  const std::string pages = text_of(space->pages, space->pages_length);
  const std::string settings = text_of(space->settings, space->settings_length);
  const nlohmann::json p = nlohmann::json::parse(pages, nullptr, false);
  const nlohmann::json s = nlohmann::json::parse(settings, nullptr, false);
  if (p.is_discarded() || s.is_discarded() || !p.is_object() || p.value("space", "") != g.id || !s.is_object() ||
      g.id == "graceui") {
    return GRACEUI_REFUSED;
  }
  // GraceUI 0.2.5's (D183): no topic named "pages", and a destructive action only with its confirmation's text.
  for (const nlohmann::json& t : p.value("topics", nlohmann::json::array())) {
    if (t.value("id", "") == "pages") return GRACEUI_REFUSED;
  }
  for (const nlohmann::json& page : p.value("pages", nlohmann::json::array())) {
    for (const nlohmann::json& a : page.value("actions", nlohmann::json::array())) {
      if (a.value("tone", "") == "destructive" && a.value("confirm", "").empty()) return GRACEUI_REFUSED;
    }
  }
  g.space_views = space->views;
  g.space_version = space->version;
  g.space_pages = pages;
  g.space_settings = settings;
  g.space_increment = text_of(space->increment, space->increment_length);
  g.slow_commands.clear();
  for (const nlohmann::json& c : p.value("slow_commands", nlohmann::json::array())) {
    if (c.is_string()) g.slow_commands.push_back(c.get<std::string>());
  }
  return GRACEUI_OK;
}

GraceUiStatus publish(GraceUiConsumer me, const char* frame, uint64_t length) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (g.space_pages.empty()) return GRACEUI_NOT_YET;
  const nlohmann::json f = nlohmann::json::parse(text_of(frame, length), nullptr, false);
  bool declared = false;
  if (!f.is_discarded() && f.is_object() && (f.value("t", "") == "state" || f.value("t", "") == "rows")) {
    const std::string shape = f.value("t", "") == "state" ? "state" : "stream";
    const nlohmann::json pages = nlohmann::json::parse(g.space_pages);
    // A topic of its own, never a family itself; or a family's member, `<family>/<key>` (GraceUI 0.2.19, D215): the
    // key of a-z, 0-9, '.', '_' and '-', the whole id at most 64 bytes, a state.
    const std::string topic = f.value("topic", "");
    const std::size_t slash = topic.find('/');
    const std::string key = slash == std::string::npos ? std::string() : topic.substr(slash + 1);
    const bool good_key = !key.empty() && topic.size() <= 64 && std::all_of(key.begin(), key.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
    });
    for (const nlohmann::json& t : pages["topics"]) {
      const bool family = t.value("family", false);
      declared = declared || (!family && t.value("id", "") == topic && t.value("shape", "") == shape) ||
                 (family && slash != std::string::npos && good_key && shape == "state" &&
                  t.value("id", "") == topic.substr(0, slash));
    }
  }
  // GraceUI 0.2.5's (D183): the settings topic's schema and description, if sent, are the registered ones.
  if (declared && f.value("topic", "") == "settings" && f.contains("body") && f["body"].is_object()) {
    const nlohmann::json registered = nlohmann::json::parse(g.space_settings);
    const nlohmann::json& body = f["body"];
    if ((body.contains("schema") && body["schema"] != registered["schema"]) ||
        (body.contains("description") && body["description"] != registered["settings"])) {
      declared = false;
    }
  }
  if (length > GRACEUI_FRAME_TO_PAGE_MAX || !declared || f.value("space", "") != g.id) {
    ++g.publish_refused;
    return GRACEUI_REFUSED;
  }
  g.published.push_back(text_of(frame, length));
  return GRACEUI_OK;
}

// A result for a command polled and not yet answered, within its deadline from the poll (the registry's answer): one
// past it GraceUI has answered internal itself, and the mod's is refused.
GraceUiStatus answer(GraceUiConsumer me, uint64_t reply, const char* frame, uint64_t length) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  const nlohmann::json f = nlohmann::json::parse(text_of(frame, length), nullptr, false);
  const bool result = !f.is_discarded() && f.is_object() && f.value("t", "") == "result" &&
                      (f.value("ok", false) || f.contains("error"));
  const auto pending = g.deadlines.find(reply);
  if (pending != g.deadlines.end() && pending->second < g.now_ms) {
    g.deadlines.erase(pending);
    ++g.answers_late;
    ++g.answer_refused;
    return GRACEUI_REFUSED;
  }
  if (!result || pending == g.deadlines.end()) {
    ++g.answer_refused;
    return GRACEUI_REFUSED;
  }
  g.deadlines.erase(pending);
  g.answers[reply] = text_of(frame, length);
  return GRACEUI_OK;
}
// The same with a file for the browser (D464): refused, the command still waits.
GraceUiStatus answer_file(GraceUiConsumer me, uint64_t reply, const char* frame, uint64_t length,
                          const GraceUiFile* file) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  const nlohmann::json f = nlohmann::json::parse(text_of(frame, length), nullptr, false);
  if (g.file_refused || file == nullptr || file->size < sizeof(GraceUiFile) || file->name_length == 0 ||
      file->name_length > GRACEUI_FILE_NAME_MAX || file->bytes == nullptr || file->length == 0 ||
      file->length > GRACEUI_FILE_MAX || f.is_discarded() || !f.is_object() || !f.value("ok", false)) {
    return GRACEUI_REFUSED;
  }
  const GraceUiStatus answered = answer(me, reply, frame, length);
  if (answered == GRACEUI_OK) {
    g.files[reply] = Grace::File{text_of(file->name, file->name_length),
                                 std::string(reinterpret_cast<const char*>(file->bytes), file->length)};
  }
  return answered;
}
// A tile's answer (D298): of a request of the mod's still waiting, once, its bytes an image tile's with BYTES and none
// otherwise; past its ten seconds too late.
GraceUiStatus answer_tile(GraceUiConsumer me, uint64_t reply, const GraceUiTile* tile_in) {
  Grace& g = *g_fake;
  if (has_cap(GRACEUI_CAP_TILES, std::strlen(GRACEUI_CAP_TILES)) == 0) return GRACEUI_NOT_YET;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  GraceUiTile in{};
  const auto waiting = g.tiles_waiting.find(reply);
  const bool bytes = read_in(tile_in, kTile12, in) && in.status == GRACEUI_TILE_BYTES;
  if (in.status < GRACEUI_TILE_BYTES || in.status > GRACEUI_TILE_STALE || waiting == g.tiles_waiting.end() ||
      (bytes ? in.bytes == nullptr || in.length != GRACEUI_TILE_IMAGE_LENGTH : in.bytes != nullptr || in.length != 0)) {
    ++g.tiles_refused;
    return GRACEUI_REFUSED;
  }
  const bool late = waiting->second < g.now_ms;
  g.tiles_waiting.erase(waiting);
  if (late) {
    ++g.tiles_late;
    return GRACEUI_TOO_LATE;
  }
  g.tiles[reply] = {in.status, bytes ? std::string(reinterpret_cast<const char*>(in.bytes), in.length) : std::string()};
  return GRACEUI_OK;
}
// The caret, while its mod holds input and for the holding panel; one set otherwise is ignored (D176).
GraceUiStatus set_caret(GraceUiConsumer me, const GraceUiCaret* caret_in) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  GraceUiCaret in{};
  const GraceUiCaret* caret = read_in(caret_in, kCaret11, in) ? &in : nullptr;
  if (caret == nullptr) return GRACEUI_REFUSED;
  if (!g.holding || caret->panel != g.holder_panel) {
    ++g.carets_ignored;
    return GRACEUI_OK;
  }
  g.carets.push_back(*caret);
  return GRACEUI_OK;
}

GraceUiStatus describe_hotkey(GraceUiConsumer me, uint32_t id, GraceUiHotkeyBinding* b) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (b == nullptr || b->size < sizeof(GraceUiHotkeyBinding) || id == 0 || id > g.hotkeys.size()) {
    return GRACEUI_REFUSED;
  }
  const Hotkey& h = g.hotkeys[id - 1];
  b->bound = h.bound ? (h.key != 0 ? GRACEUI_HOTKEY_KEY_BOUND : 0u) | (h.chord != 0 ? GRACEUI_HOTKEY_CHORD_BOUND : 0u)
                     : 0u;
  b->key = h.key;
  b->modifiers = 0;
  b->pad_chord = h.chord;
  std::snprintf(b->key_text, sizeof b->key_text, "%s", h.key != 0 ? key_words(h.key).c_str() : "");
  std::snprintf(b->chord_text, sizeof b->chord_text, "%s", h.chord != 0 ? "D-pad Up, then View" : "");
  return GRACEUI_OK;
}

GraceUiStatus set_hotkey_enabled(GraceUiConsumer me, uint32_t id, uint32_t enabled) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (id == 0 || id > g.hotkeys.size()) return GRACEUI_REFUSED;
  ++g.pauses_asked;
  g.hotkeys[id - 1].enabled = enabled != 0;
  return GRACEUI_OK;
}

GraceUiStatus wake_event(GraceUiConsumer me, void** event) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (event == nullptr) return GRACEUI_REFUSED;
  ++g.wakes_asked;
  if (g.wake == nullptr) g.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  SetEvent(static_cast<HANDLE>(g.wake));  // once when asked for: the first wait polls what may be there already
  HANDLE mine = nullptr;
  DuplicateHandle(GetCurrentProcess(), static_cast<HANDLE>(g.wake), GetCurrentProcess(), &mine, SYNCHRONIZE, FALSE, 0);
  *event = mine;
  return GRACEUI_OK;
}

// ABI 1.29's (D530): one tap of one key for the game's own list, of a mod that names the cap among its own.
GraceUiStatus tap_list(GraceUiConsumer me, const GraceUiListTap* tap, GraceUiTapAnswer* answer) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (tap == nullptr || answer == nullptr || tap->size < sizeof(GraceUiListTap) || answer->size < sizeof(GraceUiTapAnswer) ||
      tap->action < GRACEUI_TAP_UP || tap->key == 0 || tap->key > 0xFE) {
    return GRACEUI_REFUSED;
  }
#ifdef GRACEUI_TAP_ON_GOODS
  const bool goods = tap->where == GRACEUI_TAP_ON_GOODS;
  if (tap->where > GRACEUI_TAP_ON_GOODS || tap->action > (goods ? GRACEUI_TAP_NEXT_KIND : GRACEUI_TAP_CHOOSE)) {
    return GRACEUI_REFUSED;
  }
#else
  const bool goods = false;
  if (tap->reserved != 0 || tap->action > GRACEUI_TAP_CHOOSE) return GRACEUI_REFUSED;
#endif
  g.taps.emplace_back(tap->action, tap->key);
  if (goods) ++g.goods_taps;
  answer->answer = (" " + g.mod_caps + " ").find(goods ? " tap-goods " : " list-taps ") == std::string::npos
                       ? std::uint32_t{GRACEUI_TAP_NOT_ALLOWED} : g.tap_answer;
  answer->ticket = answer->answer == GRACEUI_TAP_TAKEN ? g.next_ticket++ : 0;
  return GRACEUI_OK;
}

// The player held back for it, likewise.
GraceUiStatus hold_back_player(GraceUiConsumer me, GraceUiTapAnswer* answer) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (answer == nullptr || answer->size < sizeof(GraceUiTapAnswer)) return GRACEUI_REFUSED;
  ++g.held_back;
  answer->answer = (" " + g.mod_caps + " ").find(" list-taps ") == std::string::npos
                       ? std::uint32_t{GRACEUI_TAP_NOT_ALLOWED} : g.tap_answer;
  answer->ticket = 0;
  return GRACEUI_OK;
}

// ABI 1.31 (D549): the list that the mouse reaches while the mod's holder is another of its panels.
GraceUiStatus set_pointer_list(GraceUiConsumer me, uint64_t panel) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  const auto it = g.panels.find(panel);
  if (panel != 0 && (it == g.panels.end() || it->second.list.empty())) return GRACEUI_REFUSED;
  g.pointer_list = panel;
  return GRACEUI_OK;
}

// ABI 1.17's (D369): a capture of the frame under a key of 1 to 64 of a-z, 0-9, '.', '_' and '-', answered at once.
bool picture_key(const char* key, std::uint64_t length) {
  if (key == nullptr || length < 1 || length > 64) return false;
  for (std::uint64_t i = 0; i < length; ++i) {
    const char c = key[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return false;
  }
  return true;
}

GraceUiStatus capture(GraceUiConsumer me, const GraceUiCaptureRequest* request, uint64_t* ticket) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "pictures") == g.caps.end()) return GRACEUI_NOT_YET;
  if (request == nullptr || ticket == nullptr || request->size < sizeof(GraceUiCaptureRequest) ||
      (request->flags & ~(GRACEUI_CAPTURE_CROP | GRACEUI_CAPTURE_PANEL)) != 0 ||
      !picture_key(request->key, request->key_length)) {
    return GRACEUI_REFUSED;
  }
  std::optional<std::array<float, 4>> crop;
  if ((request->flags & GRACEUI_CAPTURE_CROP) != 0) {
    // GraceUI's rule (grace-pictures' valid_crop): finite, a sixteenth each way at least, inside the frame within 0.001.
    crop = std::array<float, 4>{request->crop_x, request->crop_y, request->crop_w, request->crop_h};
    for (const float v : *crop) {
      if (!std::isfinite(v)) return GRACEUI_REFUSED;
    }
    if (request->crop_x < 0 || request->crop_y < 0 || request->crop_w < 1.0f / 16 || request->crop_h < 1.0f / 16 ||
        request->crop_x + request->crop_w > 1.001f || request->crop_y + request->crop_h > 1.001f) {
      return GRACEUI_REFUSED;
    }
  }
  if (g.capture_answer != GRACEUI_OK) return g.capture_answer;
  if (g.captures_waiting >= 3) return GRACEUI_BUSY;
  ++g.captures_waiting;
  *ticket = g.next_ticket++;
  g.captures.emplace_back(std::string(request->key, request->key_length), *ticket);
  g.crops.push_back(crop);
  if ((request->flags & GRACEUI_CAPTURE_PANEL) != 0) g.for_panels.push_back(g.captures.back().first);
  return GRACEUI_OK;
}

// ABI 1.23's (D434): one of the mod's kept pictures for its own panels, the same texture whichever it shows; how it went
// is told by Grace::picture_told. A key of no length shows none.
GraceUiStatus show_picture(GraceUiConsumer me, const GraceUiPictureRequest* request, uint64_t* texture_id) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "panel-picture") == g.caps.end()) return GRACEUI_NOT_YET;
  if (request == nullptr || texture_id == nullptr || request->size < sizeof(GraceUiPictureRequest)) return GRACEUI_REFUSED;
  if (request->key_length > 0 && (!picture_key(request->key, request->key_length) ||
                                  (request->longest_side != 0 && (request->longest_side < 16 || request->longest_side > 512)))) {
    return GRACEUI_REFUSED;
  }
  std::erase_if(g.events, [](const GraceUiEvent& e) { return e.kind == GRACEUI_EVENT_PICTURE; });  // the newest ask's alone
  g.shown.emplace_back(request->key_length > 0 ? std::string(request->key, request->key_length) : std::string(),
                       request->longest_side);
  if (g.picture_texture == 0) g.picture_texture = g.picture();
  *texture_id = g.picture_texture;
  return GRACEUI_OK;
}

GraceUiStatus forget_pictures(GraceUiConsumer me, const char* prefix, uint64_t length) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "pictures") == g.caps.end()) return GRACEUI_NOT_YET;
  if (length > 64 || (length > 0 && !picture_key(prefix, length))) return GRACEUI_REFUSED;
  g.forgotten.emplace_back(prefix, length);
  return GRACEUI_OK;
}

// ABI 1.22's (D408).
GraceUiStatus browser_view(GraceUiConsumer me, GraceUiBrowserView* view) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  if (view == nullptr || view->size < sizeof(GraceUiBrowserView)) return GRACEUI_REFUSED;
  *view = GraceUiBrowserView{sizeof(GraceUiBrowserView), g.port, g.tabs, g.serve_only ? 1u : 0u,
                             g.tabs != 0 ? 0 : GRACEUI_NO_TAB_YET};
  return GRACEUI_OK;
}

GraceUiStatus stop_serving(GraceUiConsumer me) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = admitted(me); a != GRACEUI_OK) return a;
  ++g.stops;
  if (!g.serve_only) return GRACEUI_REFUSED;
  g.stopped = g.stop_answer == GRACEUI_OK;
  g.port = g.stopped ? 0 : g.port;
  return g.stop_answer;
}

// ABI 1.8's (D259): a panel's callback, kept with its capacities, or cleared; it closes the registration window.
GraceUiStatus set_on_present(GraceUiConsumer me, uint64_t panel, const GraceUiPresentHook* hook) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  if (std::find(g.caps.begin(), g.caps.end(), "on-present") == g.caps.end()) return GRACEUI_REFUSED;
  ++g.present_sets;
  const auto it = g.panels.find(panel);
  if (it == g.panels.end() || hook == nullptr || hook->size < sizeof(GraceUiPresentHook)) return GRACEUI_REFUSED;
  if (hook->callback == nullptr) {
    it->second.hook = GraceUiPresentHook{};
    return GRACEUI_OK;
  }
  if (hook->vertex_capacity == 0 || hook->vertex_capacity > GRACEUI_DRAW_VERTEX_BYTES_MAX / sizeof(GraceUiDrawVert) ||
      hook->index_capacity == 0 || hook->index_capacity > GRACEUI_DRAW_INDEX_BYTES_MAX / sizeof(uint16_t) ||
      hook->command_capacity == 0 || hook->command_capacity > GRACEUI_DRAW_COMMANDS_MAX) {
    return GRACEUI_REFUSED;
  }
  std::uint32_t hooks = 0;
  for (const auto& [id, p] : g.panels) hooks += id != panel && p.hook.callback != nullptr ? 1u : 0u;
  if (hooks >= GRACEUI_PRESENT_HOOKS_PER_MOD) return GRACEUI_FULL;
  g.window_closed = true;
  it->second.hook = *hook;
  return GRACEUI_OK;
}

// ABI 1.27's (D519): where one of the mod's panels stands in the world; a null lays it on the display again.
GraceUiStatus set_panel_place(GraceUiConsumer me, uint64_t panel, const GraceUiPlace* place) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  const auto it = g.panels.find(panel);
  if (it == g.panels.end()) return GRACEUI_REFUSED;
  if (place == nullptr) {
    it->second.place.reset();
    return GRACEUI_OK;
  }
  if (place->size < sizeof(GraceUiPlace) || !(place->fov_y > 0.0f)) return GRACEUI_REFUSED;
  if (place->object_size != 0.0f && !(place->object_size >= 0.25f && place->object_size <= 4.0f))
    return GRACEUI_REFUSED;
  if (it->second.place && place->frame != 0 && place->frame < it->second.place->frame) return GRACEUI_OK;  // let go
  it->second.place = *place;
  return GRACEUI_OK;
}

// ABI 1.27's (D520): a list GraceUI draws; only that it is there is looked at.
GraceUiStatus set_panel_list(GraceUiConsumer me, uint64_t panel, const char* json, uint64_t length) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  const auto it = g.panels.find(panel);
  if (it == g.panels.end() || length > GRACEUI_LIST_BYTES_MAX) return GRACEUI_REFUSED;
  it->second.list = json == nullptr ? std::string() : std::string(json, static_cast<std::size_t>(length));
  ++it->second.lists_given;
  return GRACEUI_OK;
}

// ABI 1.28's (D524): the pictures of the mod's lists; only that the sheet could be one is looked at.
GraceUiStatus set_list_pictures(GraceUiConsumer me, const GraceUiPictureSheet* sheet) {
  Grace& g = *g_fake;
  if (const GraceUiStatus a = in_game(me); a != GRACEUI_OK) return a;
  if (sheet == nullptr) {
    g.sheet_there = false;
    return GRACEUI_OK;
  }
  if (sheet->size < sizeof(GraceUiPictureSheet) || sheet->pixels == nullptr || sheet->width == 0 || sheet->height == 0 ||
      sheet->width > GRACEUI_SHEET_SIDE_MAX || sheet->height > GRACEUI_SHEET_SIDE_MAX || sheet->cell_width < 16 ||
      sheet->cell_height < 16 || sheet->cell_width > 512 || sheet->cell_height > 512 ||
      sheet->row_bytes < sheet->width * 4) {
    return GRACEUI_REFUSED;
  }
  ++g.sheets;
  g.sheet_there = true;
  return GRACEUI_OK;
}

}  // namespace

void Grace::frame(std::uint64_t time_us) {
  bool any = false;
  for (const auto& [id, p] : panels) any = any || p.shown;
  if (!any) return;
  ++present_frames;
  for (auto& [id, p] : panels) {
    p.drawn.clear();
    if (!p.shown || p.hook.callback == nullptr) continue;
    GraceUiPresentFrame f{};
    f.size = sizeof f;
    f.panel = id;
    f.frame = present_frames;
    f.time_us = static_cast<int64_t>(time_us);
    f.delta_seconds = 1.0f / 60.0f;
    f.width = p.desc.width;
    f.height = p.desc.height;
    GraceUiDrawList list{};
    list.size = sizeof list;
    list.command_size = sizeof(GraceUiDrawCommand);
    if (p.hook.callback(p.hook.user, &f, &list) != GRACEUI_PRESENT_DRAW) continue;
    std::string why;
    if (list.vertex_count > p.hook.vertex_capacity || list.index_count > p.hook.index_capacity ||
        list.command_count > p.hook.command_capacity) {
      why = "capacity";
    }
    if (!why.empty() || !list_ok(*this, p, list, why)) {
      ++refused_lists;
      last_refusal = "frame: " + why;
      continue;
    }
    p.drawn.assign(list.vertices, list.vertices + list.vertex_count);
  }
}

Grace::Grace() {
  g_fake = this;
  table.abi_minor = GRACEUI_ABI1_MINOR;
  table.has_cap = &has_cap;
  table.connect = &connect;
  table.disconnect = &disconnect;
  table.register_pages = &register_pages;
  table.publish = &publish;
  table.poll = &poll;
  table.answer = &answer;
  table.register_texture = &register_texture;
  table.register_face = &register_face;
  table.glyph_table = &glyph_table;
  table.create_panel = &create_panel;
  table.submit = &submit;
  table.show_panel = &show_panel;
  table.hide_panel = &hide_panel;
  table.set_panel_bounds = &set_panel_bounds;
  table.request_input = &request_input;
  table.release_input = &release_input;
  table.register_hotkey = &register_hotkey;
  table.notice = &notice;
  table.set_world_state = &set_world_state;
  table.log = &log_line;
  table.set_caret = &set_caret;
  table.answer_tile = &answer_tile;
  table.answer_file = &answer_file;
  table.describe_hotkey = &describe_hotkey;
  table.set_hotkey_enabled = &set_hotkey_enabled;
  table.wake_event = &wake_event;
  table.set_on_present = &set_on_present;
  table.set_panel_place = &set_panel_place;
  table.set_panel_list = &set_panel_list;
  table.set_list_pictures = &set_list_pictures;
  table.capture = &capture;
  table.tap_list = &tap_list;
  table.hold_back_player = &hold_back_player;
  table.set_pointer_list = &set_pointer_list;
  table.forget_pictures = &forget_pictures;
  table.show_picture = &show_picture;
  table.set_input_wants = &set_input_wants;
  table.set_pointer_shape = &set_pointer_shape;
  table.open_page = &open_page;
  table.pad_keyboard = &pad_keyboard;
  table.browser_view = &browser_view;
  table.stop_serving = &stop_serving;
  tables().clear();
}

Grace::~Grace() {
  if (wake != nullptr) CloseHandle(static_cast<HANDLE>(wake));
  if (g_fake == this) g_fake = nullptr;
}

const GraceUiApi1* Grace::api() {
  table.size = table_size;
  table.graceui_version = version;
  return &table;
}

void Grace::press(const std::string& action, std::uint32_t count, std::uint32_t by) {
  // A hotkey fires only while no holder has input (D77), or a panel with the mouse alone (D550); and by its key for a
  // panel whose list has the keyboard, before the list's own keys (D520).
  const bool lists = std::find(caps.begin(), caps.end(), "pointer-list") != caps.end();
  const auto held = panels.find(holder_panel);
  const bool of_list = held != panels.end() && !held->second.list.empty() && by == GRACEUI_HOTKEY_BY_KEY &&
                       (holder_wants & GRACEUI_WANT_KEYBOARD) != 0;
  if (holding && !of_list && !(lists && holder_wants == GRACEUI_WANT_MOUSE)) return;
  for (std::size_t i = 0; i < hotkeys.size(); ++i) {
    if (hotkeys[i].action == action && hotkeys[i].enabled) {
      GraceUiEvent e = event_of(GRACEUI_EVENT_HOTKEY);
      e.hotkey_id = static_cast<std::uint32_t>(i + 1);
      e.count = count;
      e.hotkey_by = std::find(caps.begin(), caps.end(), "hotkey-by") != caps.end() ? by : 0u;
      queue(*this, e);
    }
  }
}

void Grace::let_go(const std::string& action) {
  if (std::find(caps.begin(), caps.end(), "hotkey-release") == caps.end()) return;
  for (std::size_t i = 0; i < hotkeys.size(); ++i) {
    if (hotkeys[i].action != action || !hotkeys[i].enabled) continue;
    GraceUiEvent e = event_of(GRACEUI_EVENT_HOTKEY_RELEASED);
    e.hotkey_id = static_cast<std::uint32_t>(i + 1);
    queue(*this, e);
  }
}

void Grace::warm_up() {
  warmed = true;
  if (display_width == 0) {
    display_width = 1920;
    display_height = 1080;
  }
  display(display_width, display_height);
}

void Grace::key(std::uint32_t vk, bool down, bool repeat) {
  GraceUiEvent e = event_of(GRACEUI_EVENT_KEY);
  e.key = vk;
  e.pressed = down ? 1 : 0;
  e.repeat = repeat ? 1 : 0;
  post(*this, e);
}

void Grace::look(bool begun) {
  if (!holding || (last_request.flags & GRACEUI_INPUT_LOOK) == 0) return;
  GraceUiEvent e = event_of(GRACEUI_EVENT_LOOK);
  e.pressed = begun ? 1 : 0;
  post(*this, e);
}

void Grace::choose(std::uint32_t what, const std::string& id) {
  if (!holding || !holder_events) return;
  Mail m;
  m.event = event_of(GRACEUI_EVENT_LIST);
  m.event.panel_id = holder_panel;
  m.event.list_event = what;
  m.event.frame_length = id.size();
  m.generation = generation;
  m.words = id;
  mail.push_back(std::move(m));
  wake_mod(*this);
}

void Grace::click_beside(const std::string& id) {
  const bool there = holding && holder_kind == GRACEUI_HOLDER_PANEL && (holder_wants & GRACEUI_WANT_MOUSE) != 0;
  if (!there || pointer_list == 0 || pointer_list == holder_panel) return;
  Mail m;
  m.event = event_of(GRACEUI_EVENT_LIST);
  m.event.panel_id = pointer_list;
  m.event.list_event = GRACEUI_LIST_ROW;
  m.event.frame_length = id.size();
  m.generation = generation;
  m.words = id;
  mail.push_back(std::move(m));
  wake_mod(*this);
}

void Grace::pointer(float x, float y) {
  if ((holder_wants & GRACEUI_WANT_MOUSE) == 0) return;
  GraceUiEvent e = event_of(GRACEUI_EVENT_POINTER);
  e.x = x;
  e.y = y;
  post(*this, e);
}

void Grace::button(float x, float y, bool down, std::uint32_t which) {
  if ((holder_wants & GRACEUI_WANT_MOUSE) == 0) return;
  GraceUiEvent e = event_of(GRACEUI_EVENT_POINTER);
  e.x = x;
  e.y = y;
  e.button = which;
  e.button_event = 1;
  e.pressed = down ? 1 : 0;
  post(*this, e);
}

void Grace::wheel(float x, float y, float notches) {
  if ((holder_wants & GRACEUI_WANT_MOUSE) == 0) return;
  GraceUiEvent e = event_of(GRACEUI_EVENT_POINTER);
  e.x = x;
  e.y = y;
  e.wheel_y = notches;
  post(*this, e);
}

void Grace::type(const std::string& utf8) {
  for (std::size_t i = 0; i < utf8.size();) {
    const auto b = static_cast<unsigned char>(utf8[i]);
    const std::size_t n = b < 0x80 ? 1 : (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : 4;
    std::uint32_t c = n == 1 ? b : n == 2 ? (b & 0x1Fu) : n == 3 ? (b & 0x0Fu) : (b & 0x07u);
    for (std::size_t k = 1; k < n && i + k < utf8.size(); ++k) {
      c = (c << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3Fu);
    }
    GraceUiEvent e = event_of(GRACEUI_EVENT_CHARACTER);
    e.code_point = c;
    post(*this, e);
    i += n;
  }
}

void Grace::pad(std::uint32_t button, bool down) {
  GraceUiEvent e = event_of(GRACEUI_EVENT_PAD);
  e.button = button;
  e.pressed = down ? 1 : 0;
  post(*this, e);
}

void Grace::end_input(std::uint32_t why) { end_holder(*this, why); }

void Grace::rebind(const std::string& action, std::uint32_t key) {
  for (std::size_t i = 0; i < hotkeys.size(); ++i) {
    if (hotkeys[i].action == action) {
      hotkeys[i].key = key;
      hotkeys[i].bound = true;
      GraceUiEvent e = event_of(GRACEUI_EVENT_HOTKEY_CHANGED);
      e.hotkey_id = static_cast<std::uint32_t>(i + 1);
      queue(*this, e);
    }
  }
}

bool Grace::woken() { return wake != nullptr && WaitForSingleObject(static_cast<HANDLE>(wake), 0) == WAIT_OBJECT_0; }

const Panel* Grace::holder() const {
  const auto it = panels.find(holder_panel);
  return holding && it != panels.end() ? &it->second : nullptr;
}

void Grace::watch(const std::string& topic) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_WATCHED;
  queue(*this, e);  // the registry wakes the mod for each (D212)
  frames.push_back(R"({"v":1,"t":"sub","space":"eldennet","id":0,"topic":")" + topic + "\"}");
}

void Grace::unwatch(const std::string& topic) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_UNWATCHED;
  queue(*this, e);
  frames.push_back(R"({"v":1,"t":"unsub","space":"eldennet","id":0,"topic":")" + topic + "\"}");
}

std::uint64_t Grace::command(const std::string& name, const std::string& args_json, const std::string& view) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_COMMAND;
  e.reply = next_reply++;
  queue(*this, e);
  frames.push_back(R"({"v":1,"t":"cmd","space":"eldennet","id":)" + std::to_string(e.reply) + R"(,"name":")" + name +
                   R"(","args":)" + args_json + (view.empty() ? "" : R"(,"view":")" + view + "\"") + "}");
  return e.reply;
}

std::uint64_t Grace::upload(const std::string& name, const std::string& args_json, std::vector<std::uint8_t> bytes) {
  const std::uint64_t reply = command(name, args_json, "browser");
  uploads[reply] = std::move(bytes);
  return reply;
}

std::uint64_t Grace::tile(const std::string& map, std::uint64_t rev, std::uint32_t level, std::uint32_t x,
                          std::uint32_t y, const std::string& kind) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_TILE;
  e.reply = next_reply++;
  queue(*this, e);
  frames.push_back(nlohmann::json{{"v", 1}, {"t", "tile"}, {"space", "eldennet"}, {"map", map}, {"kind", kind},
                                  {"rev", rev}, {"level", level}, {"x", x}, {"y", y}}.dump());
  tiles_waiting[e.reply] = now_ms + GRACEUI_TILE_DEADLINE_MS;
  return e.reply;
}

std::vector<std::string> Grace::published_of(const std::string& topic) const {
  std::vector<std::string> out;
  for (const std::string& f : published) {
    if (nlohmann::json::parse(f).value("topic", "") == topic) out.push_back(f);
  }
  return out;
}

void Grace::display(std::uint32_t width, std::uint32_t height, float content_scale) {
  // Once a revision: a change not yet polled is replaced by the newest (D180).
  events.erase(std::remove_if(events.begin(), events.end(),
                              [](const GraceUiEvent& x) { return x.kind == GRACEUI_EVENT_DISPLAY; }),
               events.end());
  display_width = width;
  display_height = height;
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_DISPLAY;
  e.display_width = width;
  e.display_height = height;
  e.ui_scale = 1.25f;
  e.ui_scale_default = 1.25f;
  e.scale = 1.25f;
  e.content_scale = content_scale;
  e.faces_scale = faces.empty() ? 0.0f : 1.0f;
  e.plain_text = plain_text;  // poll writes it only with the cap
  queue(*this, e);
}

void Grace::go_inactive() {
  render_dead = true;
  end_holder(*this, GRACEUI_CLOSED_FAULT);  // posted, but no poll can take it now
}

void Grace::set_plain_text(bool on) {
  plain_text = on ? 1u : 0u;
  display();
}

void Grace::tapped(std::uint64_t ticket, std::uint32_t end) {
  GraceUiEvent e = event_of(GRACEUI_EVENT_TAP);
  e.ticket = ticket;
  e.tap_end = end;
  queue(*this, e);
}

void Grace::captured(std::uint64_t ticket, std::uint32_t status, std::uint32_t width, std::uint32_t height) {
  GraceUiEvent e = event_of(GRACEUI_EVENT_CAPTURED);
  e.ticket = ticket;
  e.capture_status = status;
  e.picture_width = status == GRACEUI_CAPTURE_OK ? width : 0u;
  e.picture_height = status == GRACEUI_CAPTURE_OK ? height : 0u;
  queue(*this, e);
}

void Grace::picture_told(std::uint32_t status, std::uint32_t side) {
  GraceUiEvent e = event_of(GRACEUI_EVENT_PICTURE);
  e.picture_status = status;
  e.picture_width = e.picture_height = status == GRACEUI_PICTURE_READY ? side : 0u;
  queue(*this, e);
}

std::uint64_t Grace::panel_of(const std::string&) const { return panels.size() == 1 ? panels.begin()->first : 0; }

}  // namespace fake
