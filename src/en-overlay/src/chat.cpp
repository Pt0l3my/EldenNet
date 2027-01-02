// The conversation's surfaces through GraceUI (chat.hpp), Windows only.
#include "en/overlay/chat.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#include "graceui_imgui.hpp"
#include "imgui.h"
#include "imgui_internal.h"  // the input line's state (its caret and selection), and its focus

namespace en::overlay {

namespace {

constexpr float kEditorWidth = 2048.0f;  // the editor's own window: wide enough that nothing scrolls it
constexpr float kEditorHeight = 64.0f;
// A tooltip's wait that never ends (§3.3): after a press, until the pointer is over another thing.
constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max() / 2;

// NPC §8.5's characters (code points, not bytes): a line past them loses what was typed last, before the caret.
int on_edit(ImGuiInputTextCallbackData* d) {
  const std::size_t max = *static_cast<const std::size_t*>(d->UserData);
  std::size_t n = surfaces::chars(std::string_view(d->Buf, static_cast<std::size_t>(d->BufTextLen)));
  while (n > max && d->CursorPos > 0) {
    int at = d->CursorPos - 1;
    while (at > 0 && (static_cast<unsigned char>(d->Buf[at]) & 0xC0) == 0x80) --at;
    d->DeleteChars(at, d->CursorPos - at);
    --n;
  }
  return 0;
}

const char* not_now_word(std::uint32_t why) noexcept {
  switch (why) {
    case GRACEUI_NOT_NOW_NOT_READY: return "not_ready";
    case GRACEUI_NOT_NOW_DANGER: return "danger";
    case GRACEUI_NOT_NOW_LOADING: return "loading";
    case GRACEUI_NOT_NOW_GAME_MENU: return "game_menu";
    default: return "not_now";
  }
}

// The events go into `out` built in place (emplace_back of the alternative): a UiEvent temporary moved into the
// vector makes GCC 13 at -O2 warn that the variant's move reads the strings of alternatives it never holds
// (maybe-uninitialized, a false positive of its jump table); built in place, there is no move to read. close_event's
// is built by a function of its own, which GCC reads as initialised.
proto::UiEvent close_event(proto::CloseReason reason, std::string draft, std::string detail = {}) {
  return proto::UiEvent{proto::UiEvent::Close{reason, std::move(draft), std::move(detail)}};
}

}  // namespace

// ---- The editor ----

Editor::Editor() {
  ImGuiContext* previous = ImGui::GetCurrentContext();
  ctx_ = ImGui::CreateContext();
  ImGui::SetCurrentContext(ctx_);
  ImGuiIO& io = ImGui::GetIO();
  graceui::imgui::prepare(io);
  io.ConfigInputTrickleEventQueue = false;  // one event a frame already
  io.Fonts->AddFontDefaultBitmap();
  // Baked here and never registered with GraceUI: the editor is never drawn (the box draws from GraceUI's glyphs).
  ImFontAtlasBuildMain(io.Fonts);
  if (ImTextureData* atlas = io.Fonts->TexData) {
    atlas->SetTexID(static_cast<ImTextureID>(1));
    atlas->SetStatus(ImTextureStatus_OK);
  }
  ImGui::SetCurrentContext(previous);
}

Editor::~Editor() {
  if (ctx_ != nullptr) ImGui::DestroyContext(ctx_);
}

void Editor::frame(std::uint64_t now) {
  ImGuiContext* previous = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = ImVec2(kEditorWidth, kEditorHeight);
  // Real time between frames, so that Dear ImGui's own key repeat follows a held key as its Win32 backend's would.
  const std::uint64_t since = last_ != 0 && now > last_ ? now - last_ : 16;
  io.DeltaTime = std::clamp(static_cast<float>(since) / 1000.0f, 0.001f, 0.5f);
  last_ = now;
  ImGui::NewFrame();
  ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
  ImGui::SetNextWindowSize(ImVec2(kEditorWidth, kEditorHeight));
  ImGui::Begin("eldennet-chat-line", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoScrollWithMouse);
  if (focus_) ImGui::SetKeyboardFocusHere();
  ImGui::SetNextItemWidth(kEditorWidth - 32.0f);
  (void)ImGui::InputText("##line", buf_.data(), max_bytes_ + 1, ImGuiInputTextFlags_CallbackEdit, &on_edit,
                         &max_chars_);
  id_ = ImGui::GetItemID();
  ImGui::End();
  ImGui::EndFrame();
  const int before[3] = {cursor_, select_start_, select_end_};
  if (ImGuiInputTextState* st = ImGui::GetInputTextState(id_)) {
    focus_ = false;
    if (to_end_) {
      // Activated by focus, Dear ImGui selects the whole line: a kept draft is to be typed on, not replaced.
      to_end_ = false;
      st->SetSelection(st->TextLen, st->TextLen);
    }
    cursor_ = st->GetCursorPos();
    select_start_ = st->GetSelectionStart();
    select_end_ = st->GetSelectionEnd();
  }
  if (before[0] != cursor_ || before[1] != select_start_ || before[2] != select_end_) ++edits_;
  ImGui::SetCurrentContext(previous);
}

void Editor::set(std::string_view text, std::size_t max_chars, std::size_t max_bytes) {
  max_bytes_ = std::clamp<std::size_t>(max_bytes, 1, proto::kLineMaxBytes);
  max_chars_ = std::max<std::size_t>(max_chars, 1);
  // The draft within the limits, cut at a character's start.
  std::size_t n = std::min(text.size(), max_bytes_);
  while (n > 0 && n < text.size() && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) --n;
  std::string_view kept = text.substr(0, n);
  while (surfaces::chars(kept) > max_chars_) {
    std::size_t at = kept.size() - 1;
    while (at > 0 && (static_cast<unsigned char>(kept[at]) & 0xC0) == 0x80) --at;
    kept = kept.substr(0, at);
  }
  std::memcpy(buf_.data(), kept.data(), kept.size());
  buf_[kept.size()] = '\0';
  cursor_ = select_start_ = select_end_ = static_cast<int>(kept.size());
  ++edits_;
  ImGuiContext* previous = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  ImGuiInputTextState* st = ImGui::GetInputTextState(id_);
  if (st != nullptr) st->ReloadUserBufAndMoveToEnd();
  ImGui::SetCurrentContext(previous);
  focus_ = st == nullptr;
  to_end_ = st == nullptr;
  const std::uint64_t now = last_ + 16;
  for (int i = 0; i < 4 && (focus_ || i == 0); ++i) frame(now);
}

void Editor::feed(const GraceUiEvent& e, std::uint64_t now) {
  ImGuiContext* previous = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  if (ImGui::GetInputTextState(id_) == nullptr) {
    focus_ = true;  // the field lost its focus (it never should): taken again before the event, the caret kept
  }
  (void)graceui::imgui::feed(ImGui::GetIO(), e);
  ImGui::SetCurrentContext(previous);
  const std::string before(buf_.data());
  frame(now);
  if (before != buf_.data()) ++edits_;
}

void Editor::place(std::size_t at) {
  const std::size_t len = std::strlen(buf_.data());
  std::size_t n = std::min(at, len);
  while (n > 0 && n < len && (static_cast<unsigned char>(buf_[n]) & 0xC0) == 0x80) --n;
  ImGuiContext* previous = ImGui::GetCurrentContext();
  ImGui::SetCurrentContext(ctx_);
  if (ImGuiInputTextState* st = ImGui::GetInputTextState(id_)) {
    st->SetSelection(static_cast<int>(n), static_cast<int>(n));
    st->CursorAnimReset();
  }
  ImGui::SetCurrentContext(previous);
  frame(last_ + 16);
}

std::string Editor::text() const { return std::string(buf_.data()); }

surfaces::EditView Editor::view() const noexcept {
  surfaces::EditView v;
  v.text = std::string_view(buf_.data());
  v.cursor = static_cast<std::size_t>(std::max(0, cursor_));
  v.select_start = static_cast<std::size_t>(std::max(0, select_start_));
  v.select_end = static_cast<std::size_t>(std::max(0, select_end_));
  return v;
}

// ---- The surfaces ----

Surfaces::Surfaces(const graceui::Api& api, GraceUiConsumer me) : api_(api), me_(me) {}

Surfaces::~Surfaces() {
  // GraceUI lets go of a callback, and only then of what it draws from; where it doesn't answer so, that stays.
  GraceUiPresentHook none{};
  none.size = sizeof none;
  if (follower_ && api_.table()->set_on_present(me_, over_.id, &none) != GRACEUI_OK) (void)follower_.release();
  if (teller_ && api_.table()->set_on_present(me_, steps_.id, &none) != GRACEUI_OK) (void)teller_.release();
}

std::unique_ptr<Surfaces> Surfaces::make(const graceui::Api& api, GraceUiConsumer me, const Fonts& fonts,
                                         const GraceUiConnectAnswer& answer, SurfacesReport& report) {
  report = SurfacesReport{};
  for (const char* cap : {GRACEUI_CAP_PANELS, GRACEUI_CAP_TEXTURES, GRACEUI_CAP_HOTKEYS, GRACEUI_CAP_INPUT,
                          GRACEUI_CAP_HOLDER_EVENTS, GRACEUI_CAP_DISPLAY, GRACEUI_CAP_FACES}) {
    if (!api.has_cap(cap)) {
      report.state = "no_caps";
      return nullptr;
    }
  }
  std::unique_ptr<Surfaces> s(new Surfaces(api, me));
  if (!s->make_look(fonts, answer, report)) return nullptr;
  // The hotkeys (§48, §49): stable action ids, players' names; the chord with the talk key where GraceUI has chords.
  const GraceUiApi1* t = api.table();
  GraceUiHotkeyDesc talk{};
  talk.size = sizeof talk;
  talk.key = kKeyTalk;
  talk.pad_chord = api.has_cap(GRACEUI_CAP_PAD_CHORDS) ? kTalkChord : 0u;
  talk.action = kActionTalk.data();
  talk.action_length = kActionTalk.size();
  talk.name = kNameTalk.data();
  talk.name_length = kNameTalk.size();
  GraceUiStatus st = GRACEUI_API1_COVERS(t, register_hotkey) ? t->register_hotkey(me, &talk, &s->talk_)
                                                              : GRACEUI_NOT_YET;
  report.chord = talk.pad_chord != 0 ? "asked" : "no_cap";
  if (st != GRACEUI_OK && st != GRACEUI_UNBOUND && talk.pad_chord != 0) {
    talk.pad_chord = 0;  // the key alone, then
    report.chord = "refused";
    st = t->register_hotkey(me, &talk, &s->talk_);
  }
  if ((st != GRACEUI_OK && st != GRACEUI_UNBOUND) || s->talk_ == 0) {
    report.state = "hotkey";
    return nullptr;
  }
  report.talk = st == GRACEUI_OK ? "bound" : "unbound";
  if (const GraceUiStatus k = api.register_hotkey(me, kActionSkip, kNameSkip, kKeySkip, 0, s->skip_);
      k != GRACEUI_OK && k != GRACEUI_UNBOUND) {
    s->skip_ = 0;  // no skip key: the pages hold their time
  }
  // ABI 1.27 (D519 to D521): a list of GraceUI's drawing, stood in the world, and a key told of as it is let go. Without
  // the three there is no screen beside anybody, and no key for it.
  if (api.has_cap(GRACEUI_CAP_WORLD_PANELS) && api.has_cap(GRACEUI_CAP_LIST_PANELS) &&
      api.has_cap(GRACEUI_CAP_HOTKEY_RELEASE)) {
    if (const GraceUiStatus k = api.register_hotkey(me, kActionMenu, kNameMenu, kKeyMenu, 0, s->menu_);
        k != GRACEUI_OK && k != GRACEUI_UNBOUND) {
      s->menu_ = 0;  // no key: the screen by the setting alone
    }
  }
  s->take_wake(report);
  s->hotkey_by_ = api.has_cap(GRACEUI_CAP_HOTKEY_BY);  // ABI 1.7 (D243): what pressed a hotkey
  // ABI 1.15 (D350): one set of panels for the session, moved in place at each display.
  s->bounds_cap_ = api.has_cap(GRACEUI_CAP_PANEL_BOUNDS) && GRACEUI_API1_COVERS(t, set_panel_bounds);
  // ABI 1.8 (D259): Floating Text's callback for each frame, set at its first use.
  s->on_present_cap_ = api.has_cap(GRACEUI_CAP_ON_PRESENT) && GRACEUI_API1_COVERS(t, set_on_present);
  // ABI 1.19 (D374): the pointer's start, the holder's wants changed in place and the pointer's shape (proposal 0012
  // §3.7); without them the box takes the keyboard and the pad alone, as before.
  s->look_cap_ = api.has_cap(GRACEUI_CAP_INPUT_LOOK);  // ABI 1.30 (D540): the camera with the right button held
  s->pointer_list_cap_ = api.has_cap(GRACEUI_CAP_POINTER_LIST) && GRACEUI_API1_COVERS(t, set_pointer_list);
  // NOLINTNEXTLINE(misc-redundant-expression): the macro looks for the table each time
  s->pointer_cap_ = api.has_cap(GRACEUI_CAP_POINTER) && GRACEUI_API1_COVERS(t, set_input_wants) &&
                    GRACEUI_API1_COVERS(t, set_pointer_shape);
  // ABI 1.20 (D375): the sheet's last line opens the box's settings' page in GraceUI's menu (§3.6); without it the line
  // is plain words.
  s->open_page_cap_ = api.has_cap(GRACEUI_CAP_OPEN_PAGE) && GRACEUI_API1_COVERS(t, open_page);
  // ABI 1.10 (D276): Steam's floating keyboard for the line, on a pad (NPC §5.6); without it the box says how to type.
  s->keyboard_cap_ = api.has_cap(GRACEUI_CAP_PAD_KEYBOARD) && GRACEUI_API1_COVERS(t, pad_keyboard);
  s->take_display(answer);
  s->describe_talk();
  s->describe_menu();
  s->keys(false);  // the game's, until a world is there to talk in
  report.state = "ready";
  return s;
}

std::unique_ptr<Surfaces> Surfaces::make_steps(const graceui::Api& api, GraceUiConsumer me, const Fonts& fonts,
                                               const GraceUiConnectAnswer& answer, SurfacesReport& report) {
  report = SurfacesReport{};
  for (const char* cap : {GRACEUI_CAP_PANELS, GRACEUI_CAP_TEXTURES, GRACEUI_CAP_DISPLAY, GRACEUI_CAP_FACES,
                          GRACEUI_CAP_PANEL_BOUNDS, GRACEUI_CAP_ON_PRESENT}) {
    if (!api.has_cap(cap)) {
      report.state = "no_caps";
      return nullptr;
    }
  }
  std::unique_ptr<Surfaces> s(new Surfaces(api, me));
  if (!s->make_look(fonts, answer, report)) return nullptr;
  const GraceUiApi1* t = api.table();
  s->take_wake(report);
  s->bounds_cap_ = GRACEUI_API1_COVERS(t, set_panel_bounds);
  s->take_display(answer);
  report.state = "ready";
  return s;
}

// What everything EldenNet draws is drawn with: its white and its faces. False (and `report` says so) without the white.
bool Surfaces::make_look(const Fonts& fonts, const GraceUiConnectAnswer& answer, SurfacesReport& report) {
  const graceui::Api& api = api_;
  const GraceUiConsumer me = me_;
  Surfaces* const s = this;
  // A white texture of EldenNet's own for the solid shapes, in its registration window (before any submit).
  static constexpr std::array<std::uint32_t, 16> kWhite = {
      0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
      0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  GraceUiTextureDesc white{};
  white.size = sizeof white;
  white.format = GRACEUI_TEXTURE_RGBA8;
  white.width = 4;
  white.height = 4;
  white.row_bytes = 16;
  white.pixels = kWhite.data();
  if (api.register_texture(me, white, s->white_) != GRACEUI_OK || s->white_ == 0) {
    report.state = "texture";
    return false;
  }
  // EldenNet's faces: GraceUI's own fonts, scaled with the display, before warm-up (§33 item 2), of the type GraceUI's
  // Plain text asks for at connect (O134, D268; an older GraceUI, without the cap, leaves plain_text as graceui-sys
  // zeroed it). Only that type's files are read and registered: a change of Plain text in the session waits for the
  // next launch. After warm-up they answer too_late, and the surfaces draw GraceUI's notices' face (face 1) instead.
  s->plain_cap_ = api.has_cap(GRACEUI_CAP_PLAIN_TEXT);
  s->type_ = surfaces::type_at_connect(s->plain_cap_, answer.plain_text);
  s->plain_now_ = s->type_ == surfaces::Type::Plain;
  report.plain_cap = s->plain_cap_;
  report.type = s->type_;
  s->edges_ = api.has_cap(GRACEUI_CAP_FACE_EDGES);
  s->sizes_ = api.has_cap(GRACEUI_CAP_FACE_SIZES);
  std::string_view last_file;
  std::string bytes;  // the last file read: Plain text's Noto Sans Regular serves the text and the ui
  for (const surfaces::FaceFile& f : surfaces::faces_of(s->type_)) {
    if (f.file != last_file) {
      bytes = fonts ? fonts(f.file) : std::string();
      last_file = f.file;
      if (!bytes.empty()) ++report.files;
    }
    std::uint32_t& id = f.role == surfaces::Role::Text        ? s->text_face_
                        : f.role == surfaces::Role::Ui        ? s->ui_face_
                        : f.role == surfaces::Role::Italic    ? s->italic_face_
                        : f.role == surfaces::Role::Label     ? s->label_face_
                        : f.role == surfaces::Role::Large     ? s->large_face_
                        : f.role == surfaces::Role::Bold      ? s->bold_face_
                        : f.role == surfaces::Role::BoldLarge ? s->bold_large_face_
                                                              : s->name_face_;
    if (bytes.empty()) continue;
    GraceUiFaceDesc d{};
    d.size = sizeof d;
    d.pixel_height = static_cast<std::uint32_t>(f.px);
    d.data = bytes.data();
    d.data_length = bytes.size();
    // What stands over people's heads is baked with a soft edge too, where GraceUI has them (D491).
    const bool edge = s->edges_ && (f.role == surfaces::Role::Text || f.role == surfaces::Role::Name ||
                                    f.role == surfaces::Role::Large || f.role == surfaces::Role::Bold ||
                                    f.role == surfaces::Role::BoldLarge);
    // What the chat box is written in is baked smaller too (D548): at the box's least size its words are drawn at a
    // third of what these faces are baked at, where a letter would lose whole strokes.
    const bool sizes = s->sizes_ && (f.role == surfaces::Role::Text || f.role == surfaces::Role::Ui ||
                                     f.role == surfaces::Role::Italic || f.role == surfaces::Role::Label);
    d.flags = GRACEUI_FACE_SCALED | (edge ? GRACEUI_FACE_EDGE : 0u) | (sizes ? GRACEUI_FACE_SMALLER : 0u);
    report.face_status = api.register_face(me, d, id);
    if (report.face_status == GRACEUI_OK && id != 0) {
      ++report.faces;
      if (edge) ++report.edges;
      if (sizes) ++report.sizes;
    } else {
      id = 0;
    }
  }
  static_assert(GRACEUI_FACES_ELDENNET >= 7, "the surfaces' seven faces are within what GraceUI gives EldenNet (D139)");
  report.italic = s->italic_face_ != 0;
  const auto file_of = [&](surfaces::Role role) -> std::string_view {
    for (const surfaces::FaceFile& f : surfaces::faces_of(s->type_)) {
      if (f.role == role) return surfaces::face_name(f.file);
    }
    return {};
  };
  using surfaces::Role;
  report.text = s->text_face_ != 0 ? file_of(Role::Text) : std::string_view("graceui");
  report.ui = s->ui_face_ != 0 ? file_of(Role::Ui) : std::string_view("graceui");
  report.name = s->name_face_ != 0 ? file_of(Role::Name) : report.text;
  report.tarnished = s->italic_face_ != 0 ? file_of(Role::Italic) : report.text;
  return true;
}

// GraceUI's wait handle (ABI 1.5, D212): T6 waits on it, with its 100 ms as the fallback.
void Surfaces::take_wake(SurfacesReport& report) {
  const GraceUiApi1* t = api_.table();
  if (api_.has_cap(GRACEUI_CAP_WAKE) && GRACEUI_API1_COVERS(t, wake_event)) {
    void* event = nullptr;
    if (t->wake_event(me_, &event) == GRACEUI_OK && event != nullptr) wake_ = event;
  }
  report.wake = wake_ != nullptr;
}

void Surfaces::take_display(const GraceUiConnectAnswer& answer) noexcept {
  if (answer.display_width == 0 || answer.display_height == 0 || answer.ui_scale_default <= 0) return;
  display_.width = static_cast<float>(answer.display_width);
  display_.height = static_cast<float>(answer.display_height);
  display_.content_scale =
      static_cast<float>(answer.display_height) / 1080.0f * answer.ui_scale / answer.ui_scale_default;
}

void Surfaces::describe_menu() {
  menu_words_.clear();
  const GraceUiApi1* t = api_.table();
  if (menu_ == 0 || !api_.has_cap(GRACEUI_CAP_HOTKEY_BINDINGS) || !GRACEUI_API1_COVERS(t, describe_hotkey)) return;
  GraceUiHotkeyBinding b{};
  b.size = sizeof b;
  if (t->describe_hotkey(me_, menu_, &b) != GRACEUI_OK) return;
  b.key_text[sizeof b.key_text - 1] = '\0';
  b.chord_text[sizeof b.chord_text - 1] = '\0';
  menu_words_ = (b.bound & GRACEUI_HOTKEY_KEY_BOUND) != 0     ? b.key_text
                : (b.bound & GRACEUI_HOTKEY_CHORD_BOUND) != 0 ? b.chord_text
                                                              : "";
}

void Surfaces::describe_talk() {
  const GraceUiApi1* t = api_.table();
  if (talk_ == 0 || !api_.has_cap(GRACEUI_CAP_HOTKEY_BINDINGS) || !GRACEUI_API1_COVERS(t, describe_hotkey)) return;
  GraceUiHotkeyBinding b{};
  b.size = sizeof b;
  if (t->describe_hotkey(me_, talk_, &b) != GRACEUI_OK) return;
  b.key_text[sizeof b.key_text - 1] = '\0';
  b.chord_text[sizeof b.chord_text - 1] = '\0';
  pad_words_ = (b.bound & GRACEUI_HOTKEY_CHORD_BOUND) != 0 ? b.chord_text : "";
  if ((b.bound & GRACEUI_HOTKEY_KEY_BOUND) != 0) {
    key_words_ = b.key_text;
    talk_vk_ = b.key;
  } else if ((b.bound & GRACEUI_HOTKEY_CHORD_BOUND) != 0) {
    key_words_ = b.chord_text;
    talk_vk_ = 0;
  } else {
    key_words_.clear();  // unbound: the hint names no key
    talk_vk_ = 0;
  }
}

bool Surfaces::keys(bool live) noexcept {
  const GraceUiApi1* t = api_.table();
  if (live == keys_live_ || !api_.has_cap(GRACEUI_CAP_HOTKEY_PAUSE) || !GRACEUI_API1_COVERS(t, set_hotkey_enabled)) {
    return false;
  }
  for (const std::uint32_t id : {talk_, skip_, menu_}) {
    if (id != 0 && t->set_hotkey_enabled(me_, id, live ? 1u : 0u) != GRACEUI_OK) return false;  // asked again next time
  }
  keys_live_ = live;
  return true;
}

bool Surfaces::take(const GraceUiEvent& e, std::uint64_t now, std::vector<proto::UiEvent>& out) {
  switch (e.kind) {
    case GRACEUI_EVENT_HOTKEY:
      if (e.hotkey_id != 0 && e.hotkey_id == talk_) {
        // What pressed it (ABI 1.7, D243): the chord alone opens by the chord, and arms no swallow (it types nothing);
        // the key, or both, by the key. 0, as an older GraceUI writes, is taken as the key, as before.
        const std::uint32_t by = hotkey_by_ ? e.hotkey_by : 0u;
        const bool chord = (by & GRACEUI_HOTKEY_BY_KEY) == 0 && (by & GRACEUI_HOTKEY_BY_CHORD) != 0;
        pressed_ = now;
        pressed_by_key_ = by == 0 || (by & GRACEUI_HOTKEY_BY_KEY) != 0;
        out.emplace_back(proto::UiEvent::OpenChat{chord ? proto::OpenVia::PadChord : proto::OpenVia::TalkKey});
        return true;
      }
      if (e.hotkey_id != 0 && e.hotkey_id == skip_) {
        const auto& page = lower_.current();
        if (page && page->kind != proto::PageKind::Failure) {
          out.emplace_back(proto::UiEvent::Skip{page->id});
        }
        return true;
      }
      if (e.hotkey_id != 0 && e.hotkey_id == menu_) {
        if (menu_up_ && goods_up_) out.emplace_back(proto::UiEvent::PutAway{});  // the goods go with it
        menu_asked_.press(menu_up_);
        return true;
      }
      return false;
    case GRACEUI_EVENT_HOTKEY_RELEASED:
      return e.hotkey_id != 0 && (e.hotkey_id == talk_ || e.hotkey_id == skip_ || e.hotkey_id == menu_);
    case GRACEUI_EVENT_LIST:
      if (beside_.id == 0 || e.panel_id != beside_.id) return false;
      if (beside_wants_ == 0 && !(holding_ && pointer_listed_)) return true;  // let go of meanwhile
      if (e.list_event == GRACEUI_LIST_BACK) {
        release_beside();
        out.emplace_back(proto::UiEvent::PutAway{});
      } else if (e.list_event == GRACEUI_LIST_TAB && goods_tab_ && e.frame != nullptr) {
        goods_tab_(std::string_view(e.frame, static_cast<std::size_t>(e.frame_length)));
      } else if (e.list_event == GRACEUI_LIST_ROW && e.frame != nullptr) {
        const std::string_view row(e.frame, static_cast<std::size_t>(e.frame_length));
        const auto good = beside::good_of(row);
        if (!good) {
          press_entry(row, out);
        } else if (press_cap_) {  // an older GraceUI's press of a good is passed over: its list promised nothing
          out.emplace_back(proto::UiEvent::Buy{*good});
        }
      }
      return true;
    case GRACEUI_EVENT_LOOK:  // the camera turns while the right button is held (D540), the pointer hidden
      looking_ = e.pressed != 0;
      if (looking_) {
        turned_ = true;
        ++counts_.looks;
        rest_pointer();
      }
      return true;
    case GRACEUI_EVENT_HOTKEY_CHANGED:
      if (e.hotkey_id != 0 && e.hotkey_id == menu_) describe_menu();
      if (e.hotkey_id != 0 && e.hotkey_id == talk_) describe_talk();
      return e.hotkey_id != 0 && (e.hotkey_id == talk_ || e.hotkey_id == skip_ || e.hotkey_id == menu_);
    case GRACEUI_EVENT_DISPLAY:
      display_.width = static_cast<float>(e.display_width);
      display_.height = static_cast<float>(e.display_height);
      display_.content_scale = e.content_scale > 0 ? e.content_scale : 1.0f;
      display_.faces_scale = e.faces_scale;
      // Plain text as the player has it now (D268): noted for the log, and no face registered or changed for it; the
      // faces chosen at connect stay until the next launch (O134; GraceUI's invariant 11).
      if (plain_cap_ && (e.plain_text == 1) != plain_now_) {
        plain_now_ = e.plain_text == 1;
        ++plain_changes_;
      }
      return false;  // the overlay's other parts may read it too
    case GRACEUI_EVENT_KEY:
    case GRACEUI_EVENT_CHARACTER:
    case GRACEUI_EVENT_POINTER:
    case GRACEUI_EVENT_PAD:
    case GRACEUI_EVENT_INPUT_ENDED: {
      // For the oldest grant whose end has not come (D176's order), not for whatever holds now: after one holder's
      // release and the next's grant, the first's `released` end still comes first (Grace's ABI review, point 6).
      if (grants_count_ == 0) return true;  // no grant of EldenNet's waits for an event: a late one
      const std::uint32_t grant = grants_[grants_first_];
      if (e.kind == GRACEUI_EVENT_INPUT_ENDED) {
        grants_first_ = (grants_first_ + 1) % grants_.size();
        --grants_count_;
      }
      if (beside_wants_ != 0 && grant == beside_grant_) {
        if (e.kind == GRACEUI_EVENT_INPUT_ENDED) {
          beside_wants_ = 0;
          looking_ = false;
          beside_asked_ = now;  // asked for again, where the screen stays
          // Behind another window goods stay, as the box does, and take the input again once the game is in front: the
          // key that opens the steps' note closed them (the owner, 2027-01-01). So they do while the camera looks
          // elsewhere, which GraceUI ends the hold for after 2 s. Danger, the menu and the player's own way out put
          // them away; and that way out the entries too, or the mouse would be taken again at once.
          const bool later = e.why == GRACEUI_CLOSED_FOCUS_LOST || e.why == GRACEUI_CLOSED_NO_RENDER;
          if (goods_up_ && !later) out.emplace_back(proto::UiEvent::PutAway{});
          if (e.why == GRACEUI_CLOSED_PLAYER) menu_asked_.press(true);
        }
        return true;
      }
      if (choice_holding_ && grant == choice_grant_) {
        take_choice(e, out);
        return true;
      }
      if (!holding_ || grant != box_grant_) return true;  // a holder EldenNet let go: its `released` end
      if (e.kind == GRACEUI_EVENT_POINTER) {
        take_pointer(e, out, now);  // proposal 0012 §3.7, §3.8
        return true;
      }
      if (e.kind == GRACEUI_EVENT_KEY) take_ctrl(e);  // Ctrl held: the mouse to the game, the key still the line's
      take_hands(e);  // NPC §5.6: whose buttons the box names
      if (take_sheet(e)) return true;   // the gear's sheet while it is open, and the pad's Y (proposal 0012 §3.6)
      if (take_offers(e)) return true;  // the `@` list's keys while it shows (proposal 0012 §3.5)
      const surfaces::InputMap::Mapped m = input_.map(e, now);
      if (m.swallowed) ++counts_.swallowed;
      using A = surfaces::InputMap::Action;
      switch (m.action) {
        case A::None: break;
        case A::Edit: editor_.feed(e, now); break;
        case A::Submit:
          // The pad's A with nothing written: Steam's keyboard again (it goes after each line), never an empty line.
          if (e.kind == GRACEUI_EVENT_PAD && editor_.text().empty()) {
            ask_keyboard();
          } else {
            submit_line(out);
          }
          break;
        case A::Scroll: {
          using S = surfaces::InputMap::Scroll;
          const std::size_t was = history_.back;
          switch (m.scroll) {
            case S::PageUp: history_.page(1); break;
            case S::PageDown: history_.page(-1); break;
            case S::RowUp: history_.by(1); break;
            case S::RowDown: history_.by(-1); break;
          }
          if (history_.back != was) ++history_moves_;
          break;
        }
        case A::End:
          if (history_.back != 0) {
            history_.latest();
            ++history_moves_;
          } else {
            editor_.feed(e, now);
          }
          break;
        case A::Escape: release(&out, proto::CloseReason::Escape); break;
        case A::Skip: {
          const auto& page = lower_.current();
          if (page && page->kind != proto::PageKind::Failure) {
            out.emplace_back(proto::UiEvent::Skip{page->id});
          }
          break;
        }
        case A::Ended: {
          // Behind another window the box stays, for a picture of the screen (the owner's first test, point 2).
          const bool away = m.reason == proto::CloseReason::FocusLost;
          const bool mouse = mouse_asked_;
          holding_ = false;
          caret_ = {};
          forget_pointer();
          close_sheet();
          if (away) {
            away_ = true;
            away_mouse_ = mouse;
            away_ask_ = now + kAwayAskMs;
          } else if (m.reason) {
            out.push_back(close_event(*m.reason, editor_.text()));
          }
          break;
        }
      }
      return true;
    }
    default:
      return false;
  }
}

// ---- Proposal 0012 §3.5: `@` and the addressee ----

namespace {
constexpr std::uint32_t kVkUp = 0x26;
constexpr std::uint32_t kVkDown = 0x28;
constexpr std::uint32_t kVkTabKey = 0x09;
constexpr std::uint32_t kVkReturnKey = 0x0D;
constexpr std::uint32_t kVkEscapeKey = 0x1B;
constexpr std::uint32_t kPadDpadUp = 0x0001;
constexpr std::uint32_t kPadDpadDown = 0x0002;
constexpr std::uint32_t kPadButtonA = 0x1000;
}  // namespace

std::vector<std::size_t> Surfaces::offers() const {
  if (!holding_) return {};
  const std::uint32_t at = editor_.edits();
  if (dismissed_at_ && *dismissed_at_ == at) return {};  // Esc put it away until the line changes
  if (everyone_at_ && *everyone_at_ == at) {  // "+N more" clicked: every name in hearing, until the line changes
    std::vector<std::size_t> all(heard_names_.size());
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = i;
    return all;
  }
  const surfaces::EditView v = editor_.view();
  return surfaces::offers_for(v.text, v.cursor, heard_names_);
}

surfaces::Addressing Surfaces::addressing() const {
  surfaces::Addressing a;
  const std::vector<std::size_t> list = offers();
  for (const std::size_t i : list) a.offers.emplace_back(heard_names_[i]);
  a.chosen = chosen_at_ == editor_.edits() && !list.empty() ? std::min(chosen_, list.size() - 1) : 0;
  if (!note_.empty() && note_at_ == editor_.edits()) a.note = note_;
  return a;
}

bool Surfaces::take_offers(const GraceUiEvent& e) {
  const std::vector<std::size_t> list = offers();
  if (list.empty()) return false;
  const std::uint32_t at = editor_.edits();
  if (chosen_at_ != at) {
    chosen_ = 0;  // the line changed: the list's first again
    chosen_at_ = at;
  }
  const auto move = [&](int by) {
    const std::size_t n = list.size();
    const std::size_t was = std::min(chosen_, n - 1);
    chosen_ = by > 0 ? (was + 1) % n : (was + n - 1) % n;  // round the list
    ++address_moves_;
  };
  if (e.kind == GRACEUI_EVENT_KEY) {
    if (e.pressed == 0) return e.key == kVkUp || e.key == kVkDown || e.key == kVkTabKey || e.key == kVkReturnKey ||
                               e.key == kVkEscapeKey;  // their releases, the list's too
    if (e.key == kVkUp) return move(-1), true;
    if (e.key == kVkDown) return move(1), true;
    if (e.repeat != 0) return e.key == kVkTabKey || e.key == kVkReturnKey || e.key == kVkEscapeKey;
    if (e.key == kVkTabKey || e.key == kVkReturnKey) return complete(list), true;
    if (e.key == kVkEscapeKey) {
      dismissed_at_ = at;  // the list first, the box at the next Esc
      ++address_moves_;
      return true;
    }
    return false;
  }
  if (e.kind == GRACEUI_EVENT_PAD) {
    if (e.button == kPadDpadUp) return e.pressed != 0 ? (move(-1), true) : true;
    if (e.button == kPadDpadDown) return e.pressed != 0 ? (move(1), true) : true;
    if (e.button == kPadButtonA) return e.pressed != 0 ? (complete(list), true) : true;
  }
  return false;
}

void Surfaces::complete(const std::vector<std::size_t>& list) {
  const std::size_t pick = list[std::min(chosen_, list.size() - 1)];
  const surfaces::EditView v = editor_.view();
  std::string_view rest = v.text.substr(std::min(v.cursor, v.text.size()));
  while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
  std::string line = "@" + heard_names_[pick] + " ";
  line += rest;
  editor_.set(line, max_chars_, max_bytes_);  // "@Mirel the Weaver ", the caret at its end
  chosen_ = 0;
  ++address_moves_;
}

void Surfaces::submit_line(std::vector<proto::UiEvent>& out) {
  const std::string line = editor_.text();
  if (line.empty()) return;
  const surfaces::Addressed to = surfaces::addressed(line, heard_names_);
  if (last_box_ && last_box_->callout) {
    out.emplace_back(proto::UiEvent::Submit{line});  // NPC §9.7: to the one called, whatever it starts with
    // (its box goes with the line at any setting)
  } else if (to.who) {
    if (to.rest.empty()) return;  // a name alone says nothing
    out.emplace_back(proto::UiEvent::Submit{std::string(to.rest), heard_keys_[*to.who], !style_.stay});
  } else if (const surfaces::Addressed gone = surfaces::addressed(line, known_names_); gone.who) {
    note_ = known_names_[*gone.who] + " cannot hear you now.";  // the line stays in the input
    note_at_ = editor_.edits();
    ++address_moves_;
    return;
  } else {
    // No name the box knows: the line as typed, the rules' pick.
    out.emplace_back(proto::UiEvent::Submit{line, std::string(), !style_.stay});
  }
  editor_.clear();
  if (history_.back != 0) ++history_moves_;
  history_.latest();  // sending always returns to the latest (proposal 0012 §3.4)
}

// ---- Proposal 0012 §3.7, §3.8: the pointer ----

namespace {
constexpr std::uint32_t kVkControl = 0x11;
constexpr std::uint32_t kVkLControl = 0xA2;
constexpr std::uint32_t kVkRControl = 0xA3;
constexpr float kWheelRows = 3.0f;  // §3.4: the wheel scrolls three rows a notch

// The line without a leading address, as a clicked name replaces it: '@' and a whole name the box knows (in hearing, or
// one it has shown), with the mark and the spaces after it; or '@' and the letters typed of one, to the first space.
std::string without_address(std::string_view text, const std::vector<std::string>& heard,
                            const std::vector<std::string>& known) {
  if (text.empty() || text.front() != '@') return std::string(text);
  if (const surfaces::Addressed a = surfaces::addressed(text, heard); a.who) return std::string(a.rest);
  if (const surfaces::Addressed a = surfaces::addressed(text, known); a.who) return std::string(a.rest);
  const std::size_t space = text.find(' ');
  std::string_view rest = space == std::string_view::npos ? std::string_view{} : text.substr(space);
  while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
  return std::string(rest);
}
}  // namespace

void Surfaces::shape(std::uint32_t s) {
  if (s == shape_) return;
  shape_ = s;
  (void)api_.table()->set_pointer_shape(me_, s);
}

void Surfaces::style(const surfaces::BoxStyle& s) noexcept {
  surfaces::BoxStyle next = surfaces::clamped(s);
  if (placed_) {  // the player's place, size and the sheet's steps (§3.6), until the DLL has taken them
    next.text = style_.text;
    next.opacity_pct = style_.opacity_pct;
    next.times = style_.times;
  }
  if (drag_ != Drag::None || placed_) {  // the player's place and size, until the DLL has taken them
    next.size_pct = style_.size_pct;
    next.width_pct = style_.width_pct;
    next.rows = style_.rows;
    next.x = style_.x;
    next.y = style_.y;
    next.attach_x = style_.attach_x;
    next.attach_y = style_.attach_y;
  }
  style_ = next;
}

std::optional<surfaces::BoxStyle> Surfaces::take_placed() noexcept {
  std::optional<surfaces::BoxStyle> p = placed_;
  placed_.reset();
  return p;
}

std::optional<Surfaces::OpenedPage> Surfaces::take_opened_page() noexcept {
  std::optional<OpenedPage> o = opened_page_;
  opened_page_.reset();
  return o;
}

namespace {
surfaces::BoxRect bottom_rect(const surfaces::Display& d, const GraceUiPanelDesc& p) noexcept {
  surfaces::BoxRect r;
  r.width = p.width;
  r.height = p.height;
  r.left = std::floor((d.width - r.width) * 0.5f) + p.x;  // the bottom anchor's offsets (§3.9)
  r.top = d.height - r.height - p.y;
  return r;
}
}  // namespace

surfaces::BoxRect Surfaces::box_on_screen() const noexcept { return bottom_rect(display_, box_.desc); }

surfaces::BoxRect Surfaces::sheet_on_screen() const noexcept { return bottom_rect(display_, sheet_.desc); }

std::optional<std::uint8_t> Surfaces::corner_at(float x, float y) const noexcept {
  const float c = surfaces::kCornerPx * surfaces::at_size(display_, style_).content_scale;
  const float w = box_.desc.width;
  const float h = box_.desc.height;
  if (x < 0 || y < 0 || x >= w || y >= h) return std::nullopt;
  const bool left = x < c;
  const bool right = x >= w - c;
  const bool top = y < c;
  const bool bottom = y >= h - c;
  if ((!left && !right) || (!top && !bottom)) return std::nullopt;
  return static_cast<std::uint8_t>((right ? 1u : 0u) | (bottom ? 2u : 0u));
}

void Surfaces::let_go() noexcept {
  if (drag_ == Drag::None) return;
  drag_ = Drag::None;
  placed_ = style_;  // kept where it was left, the holder's end or Ctrl included
}

void Surfaces::forget_pointer() noexcept {
  let_go();
  mouse_asked_ = false;
  mouse_ = false;
  looking_ = false;  // a holder's end ends it, with no word of its own
  turned_ = false;
  ctrl_held_ = 0;
  shape_ = GRACEUI_POINTER_ARROW;  // each holder starts with the arrow (D374)
  press_.reset();
  drag_y_.reset();
  wheel_rows_ = 0;
  everyone_at_.reset();
  if (hover_ != surfaces::BoxHover{}) {
    hover_ = {};
    ++hover_moves_;
  }
}

void Surfaces::take_ctrl(const GraceUiEvent& e) {
  if (!mouse_asked_ || e.repeat != 0) return;
  const std::uint32_t bit = e.key == kVkControl ? 1u : e.key == kVkLControl ? 2u : e.key == kVkRControl ? 4u : 0u;
  if (bit == 0) return;
  const bool was = ctrl_held_ != 0;
  ctrl_held_ = e.pressed != 0 ? ctrl_held_ | bit : ctrl_held_ & ~bit;
  const bool held = ctrl_held_ != 0;
  if (held == was) return;
  // §3.7: held, the pointer hides and the mouse is the game's (the camera turns); let go, it comes back where it was.
  // The keyboard stays the box's either way, so Ctrl with a letter still edits the line.
  const std::uint32_t wants = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD | (held ? 0u : GRACEUI_WANT_MOUSE);
  if (api_.table()->set_input_wants(me_, wants) != GRACEUI_OK) return;
  mouse_ = !held;
  turned_ = turned_ || held;
  rest_pointer();
  if (sheet_open_) ++sheet_moves_;  // the sheet's tint goes with the pointer, and comes back with it
}

// The camera has the mouse for a while, and the pointer is hidden.
void Surfaces::rest_pointer() noexcept {
  press_.reset();  // a press seen before goes with the mouse: its release, if it comes, clicks nothing
  drag_y_.reset();
  let_go();  // a move or a resize ends where it is
  if (hover_ != surfaces::BoxHover{}) {  // the corners' marks go with the pointer
    hover_ = {};
    ++hover_moves_;
  }
}

void Surfaces::take_pointer(const GraceUiEvent& e, std::vector<proto::UiEvent>& out, std::uint64_t now) {
  if (!mouse_) return;  // Ctrl gave the mouse to the game: a press seen before still ends here, and does nothing
  using K = surfaces::HitKind;
  const auto moved = [&](std::size_t was) {
    if (history_.back != was) ++history_moves_;
  };
  const surfaces::BoxRect at = box_on_screen();
  const float sx = at.left + e.x;
  const float sy = at.top + e.y;
  if (sheet_open_) {  // §3.6: the sheet's, wherever the pointer is (a press outside it closes it)
    sheet_pointer(e, sx, sy);
    return;
  }
  if (drag_y_) {
    // The thumb's drag (§3.4): the view follows the pointer, wherever it goes, until the button is let go.
    if (e.button_event != 0 && e.button == GRACEUI_BUTTON_LEFT && e.pressed == 0) {
      drag_y_.reset();
      press_.reset();
    } else if (e.button_event == 0 && hits_.thumb_travel > 0 && history_.total > history_.shown) {
      const float most = static_cast<float>(history_.total - history_.shown);
      const long rows = std::lround((e.y - *drag_y_) / hits_.thumb_travel * most);
      const std::size_t was = history_.back;
      history_.back = drag_back_;
      history_.by(-rows);  // down the track is later: fewer rows back
      moved(was);
    }
    return;
  }
  // §3.9: the box moved or resized, the pointer on the screen, from the press; let go, it stays (take_placed).
  if (drag_ != Drag::None) {
    if (e.button_event != 0) {
      if (e.button == GRACEUI_BUTTON_LEFT && e.pressed == 0) let_go();
      return;
    }
    if (drag_ == Drag::Move) {
      surfaces::BoxRect r = at;
      r.left = from_rect_.left + sx - from_x_;
      r.top = from_rect_.top + sy - from_y_;
      style_ = surfaces::place_of(surfaces::at_size(display_, style_), style_, r);
      return;
    }
    // From a corner, the opposite one staying: the width follows the pointer within its bounds, the rows the nearest
    // whole number.
    const bool right = (corner_ & 1u) != 0;
    const bool bottom = (corner_ & 2u) != 0;
    const float want_w = right ? sx - from_rect_.left : from_rect_.left + from_rect_.width - sx;
    const float want_h = bottom ? sy - from_rect_.top : from_rect_.top + from_rect_.height - sy;
    surfaces::BoxStyle next = style_;
    surfaces::BoxStyle low = style_;  // with the fewest rows no box is held back by the screen's height
    low.rows = surfaces::kBoxRowsRange.lo;
    const float whole = display_.width * static_cast<float>(next.size_pct) / 100.0f;  // what a width of 100 would be
    const float pct = whole > 0 ? std::max(0.0f, want_w) / whole * 100.0f : static_cast<float>(next.width_pct);
    next.width_pct = std::clamp(static_cast<std::uint32_t>(std::lround(pct)), surfaces::kBoxWidthPct.lo,
                                surfaces::kBoxWidthPct.hi);
    next.rows = surfaces::rows_for(surfaces::at_size(display_, low), want_h, next.text);
    const surfaces::Display on = surfaces::at_size(display_, next);
    const surfaces::BoxRect size = surfaces::box_rect(on, next);
    surfaces::BoxRect r;
    r.width = size.width;
    r.height = size.height;
    r.left = right ? from_rect_.left : from_rect_.left + from_rect_.width - r.width;
    r.top = bottom ? from_rect_.top : from_rect_.top + from_rect_.height - r.height;
    style_ = surfaces::place_of(on, next, r);
    return;
  }
  const surfaces::Hit over = hits_.at(e.x, e.y);
  const std::optional<std::uint8_t> corner = corner_at(e.x, e.y);
  if (corner) {
    shape(*corner == 0 || *corner == 3 ? GRACEUI_POINTER_RESIZE_NWSE : GRACEUI_POINTER_RESIZE_NESW);
  } else {
    shape(over.kind == K::Input ? GRACEUI_POINTER_TEXT : GRACEUI_POINTER_ARROW);
  }
  const bool on_box = e.x >= 0 && e.y >= 0 && e.x < static_cast<float>(box_.desc.width) &&
                      e.y < static_cast<float>(box_.desc.height);
  pointer_x_ = e.x;
  pointer_y_ = e.y;
  // §3.3: what it is over, a corner first; a change draws the box again and starts the tooltip's wait.
  const surfaces::HitKind kind = on_box && !corner ? over.kind : K::None;
  const std::size_t index = kind != K::None ? over.index : 0;
  if (hover_.over != on_box || hover_.corner != corner || hover_.kind != kind || hover_.index != index) {
    hover_ = surfaces::BoxHover{on_box, corner, kind, index};
    hover_since_ = now;
    ++hover_moves_;
  }
  if (e.wheel_y != 0 && on_box) {
    wheel_rows_ += e.wheel_y * kWheelRows;
    const long rows = static_cast<long>(wheel_rows_);  // whole rows; a part waits for the next notch's
    wheel_rows_ -= static_cast<float>(rows);
    const std::size_t was = history_.back;
    history_.by(rows);  // away from the player: earlier
    moved(was);
  }
  if (e.button_event != 0 && e.pressed != 0) {  // a press puts the tooltip away until the pointer is over another thing
    hover_since_ = kNever;
    if (hover_.tip) {
      hover_.tip = false;
      ++hover_moves_;
    }
  }
  if (e.button_event == 0 || e.button != GRACEUI_BUTTON_LEFT) return;  // a move or the wheel; a right-click: §5
  if (e.pressed != 0) {
    const auto begin = [&](Drag d) {
      drag_ = d;
      from_x_ = sx;
      from_y_ = sy;
      from_rect_ = at;
      press_.reset();
    };
    if (corner) {  // a corner first, before the names and the thumb near it (§3.9)
      corner_ = *corner;
      begin(Drag::Resize);
      return;
    }
    press_ = over;
    switch (over.kind) {
      case K::Input:  // the caret where it is clicked (§3.8)
        editor_.place(surfaces::caret_index(faces_.text, hits_.text_px, editor_.text(), e.x - hits_.text_x));
        break;
      case K::Thumb:
        drag_y_ = e.y;
        drag_back_ = history_.back;
        break;
      case K::Track: {  // a page towards the click
        const std::optional<surfaces::Hit> thumb = hits_.find(K::Thumb);
        const std::size_t was = history_.back;
        history_.page(thumb && e.y < thumb->y0 ? 1 : -1);
        moved(was);
        break;
      }
      case K::None:  // anywhere else on the box: a move (§3.9)
        if (on_box) {
          begin(Drag::Move);
          shape(GRACEUI_POINTER_MOVE);
        }
        break;
      default:
        break;
    }
    return;
  }
  const std::optional<surfaces::Hit> pressed = press_;
  press_.reset();
  // A click is a press and its release on the same thing; anything else, or outside the box, does nothing.
  if (!pressed || over.kind == K::None || pressed->kind != over.kind || pressed->index != over.index) return;
  click(over, out);
}

void Surfaces::click(const surfaces::Hit& h, std::vector<proto::UiEvent>& out) {
  using K = surfaces::HitKind;
  switch (h.kind) {
    case K::Speaker:
    case K::Listener: {  // reply to them (§3.5), if they hear the player still
      if (!last_box_ || h.index >= last_box_->history.size()) return;
      const proto::HistoryLine& l = last_box_->history[h.index];
      const std::string& name = h.kind == K::Speaker ? l.speaker : l.listener;
      const auto it = std::find(heard_names_.begin(), heard_names_.end(), name);
      if (it != heard_names_.end()) address(static_cast<std::size_t>(it - heard_names_.begin()));
      return;
    }
    case K::Foot:
      if (h.index < heard_names_.size()) address(h.index);
      return;
    case K::FootMore: {
      // The `@` list with every name in hearing: '@' at the line's start and the caret after it, the line kept after
      // a space; the list's first is chosen, and a completion puts the name before the kept line.
      const std::string rest = without_address(editor_.text(), heard_names_, known_names_);
      editor_.set(rest.empty() ? std::string("@") : "@ " + rest, max_chars_, max_bytes_);
      editor_.place(1);
      everyone_at_ = editor_.edits();
      dismissed_at_.reset();
      chosen_ = 0;
      chosen_at_ = editor_.edits();
      ++address_moves_;
      return;
    }
    case K::Hint:  // as its key: Send, Close, Earlier
      if (h.index == 0) {
        submit_line(out);
      } else if (h.index == 1) {
        release(&out, proto::CloseReason::Escape);
      } else if (h.index == 2) {
        const std::size_t was = history_.back;
        history_.page(1);
        if (history_.back != was) ++history_moves_;
      }
      return;
    case K::Latest:
      if (history_.back != 0) {
        history_.latest();
        ++history_moves_;
      }
      return;
    case K::Offer: {  // that name, completed
      const std::vector<std::size_t> list = offers();
      if (h.index >= list.size()) return;
      chosen_ = h.index;
      chosen_at_ = editor_.edits();
      complete(list);
      return;
    }
    case K::Ask:  // an entry of the partner's own list (O285): said to them as it stands; the line begun is kept
      if (!last_box_ || h.index >= last_box_->offers.size()) return;
      if (heard_names_.empty() || heard_names_.front() != last_box_->partner) return;  // they don't hear the player now
      out.emplace_back(proto::UiEvent::Submit{last_box_->offers[h.index], heard_keys_.front(), !style_.stay});
      if (history_.back != 0) ++history_moves_;
      history_.latest();
      return;
    case K::Reset:  // the first place and size (§3.9), kept as a drag's
      style_ = surfaces::homed(style_);
      placed_ = style_;
      return;
    case K::Gear:  // the settings' sheet (§3.6)
      open_sheet(false);
      return;
    default:
      return;  // the input, the thumb and its track: theirs was done at the press
  }
}

// ---- Proposal 0012 §3.6: the gear's sheet ----

namespace {
constexpr std::uint32_t kVkLeftKey = 0x25;
constexpr std::uint32_t kVkRightKey = 0x27;
constexpr std::uint32_t kVkSpaceKey = 0x20;
constexpr std::uint32_t kPadDpadLeft = 0x0004;
constexpr std::uint32_t kPadDpadRight = 0x0008;
constexpr std::uint32_t kPadButtonB = 0x2000;
constexpr std::uint32_t kPadButtonY = 0x8000;  // free in the box (A, B, the D-pad, LB and RB are its own): the sheet
}  // namespace

void Surfaces::open_sheet(bool by_keys) {
  if (sheet_open_ || !display_.known()) return;
  if (sheet_.id == 0) {
    // A panel of the set, made at the first opening (a session that never opens the sheet makes no panel for it).
    Panel p;
    p.desc = surfaces::bottom_panel(display_, surfaces::sheet_rect(surfaces::at_size(display_, style_), style_));
    if (api_.create_panel(me_, p.desc, p.id) != GRACEUI_OK) {
      ++counts_.refused;
      return;
    }
    sheet_ = std::move(p);
  }
  sheet_open_ = true;
  sheet_focus_ = 0;
  sheet_keys_ = by_keys;
  sheet_over_ = surfaces::HitKind::None;
  sheet_press_.reset();
  sheet_style_.reset();  // drawn at the next show
  ++sheet_moves_;
  // What the box's pointer was doing ends here: a press waiting, the thumb's drag, a move, the hover and its tooltip.
  press_.reset();
  drag_y_.reset();
  let_go();
  shape(GRACEUI_POINTER_ARROW);
  if (hover_ != surfaces::BoxHover{}) {
    hover_ = {};
    ++hover_moves_;
  }
}

void Surfaces::close_sheet() noexcept {
  if (!sheet_open_) return;
  sheet_open_ = false;
  sheet_press_.reset();
  sheet_over_ = surfaces::HitKind::None;
  hide(sheet_);
}

void Surfaces::sheet_do(surfaces::HitKind kind, std::size_t row) {
  using K = surfaces::HitKind;
  if (kind == K::SheetLink) {
    open_settings_page();
    return;
  }
  if (row >= surfaces::kSheetRows) return;
  // Reset only by its button, Enter or A: never by a step.
  if (row == surfaces::kSheetReset && kind != K::SheetRow) return;
  const int dir = kind == K::SheetDown ? -1 : 1;
  const surfaces::BoxStyle next = surfaces::sheet_step(style_, row, dir);
  if (next == style_) return;  // at its bound
  style_ = next;
  placed_ = style_;  // kept as a drag's (§3.9): the DLL writes chat.* at the next tick
  ++sheet_moves_;
}

// §3.6: the sheet's last line opens the box's settings' one home, Settings › Interface, in GraceUI's menu (open_page,
// ABI 1.20, D375). Granted, GraceUI hands the box's input to the menu in one step, and the holder's end,
// GRACEUI_CLOSED_OPEN_PAGE, closes the box as the menu key does, its draft kept; refused or not now, nothing changes and
// the sheet stays open. Its status and answer go to the DLL's log.
void Surfaces::open_settings_page() {
  if (!open_page_cap_ || !holding_) return;
  static constexpr std::string_view kPage = "settings.interface";
  OpenedPage o;
  o.answer.size = sizeof o.answer;
  o.status = api_.table()->open_page(me_, kPage.data(), kPage.size(), &o.answer);
  opened_page_ = o;
}

void Surfaces::take_hands(const GraceUiEvent& e) {
  // A pad's button turns the hints to the pad's. A key turns them back, unless Steam's keyboard is up: it types as keys
  // do, and nothing tells the two apart.
  const bool pad = e.kind == GRACEUI_EVENT_PAD && e.pressed != 0;
  const bool key = (e.kind == GRACEUI_EVENT_KEY && e.pressed != 0) || e.kind == GRACEUI_EVENT_CHARACTER;
  if (pad == hands_.pad || (!pad && !key)) return;
  if (key && hands_.keyboard == surfaces::BoxHands::Keyboard::Shown) return;
  hands_.pad = pad;
  ++address_moves_;
}

void Surfaces::ask_keyboard() {
  using K = surfaces::BoxHands::Keyboard;
  hands_.keyboard = K::None;
  ++address_moves_;
  const std::optional<surfaces::Hit> line = hits_.find(surfaces::HitKind::Input);  // the input row, as last drawn
  if (!holding_ || !keyboard_cap_ || !line) return;
  GraceUiPadKeyboard k{};
  k.size = sizeof k;
  k.mode = GRACEUI_PAD_KEYBOARD_LINE;
  k.panel = box_.id;
  k.x = line->x0;
  k.y = line->y0;
  k.width = std::max(1.0f, line->x1 - line->x0);
  k.height = std::max(1.0f, line->y1 - line->y0);
  // GraceUI closes it whenever the box's holder ends, whatever ends it, so nothing here ever does.
  const GraceUiStatus st = api_.table()->pad_keyboard(me_, &k);
  keyboard_ = st;
  if (st == GRACEUI_OK) hands_.keyboard = K::Shown;
}

std::optional<GraceUiStatus> Surfaces::take_keyboard() noexcept {
  const std::optional<GraceUiStatus> k = keyboard_;
  keyboard_.reset();
  return k;
}

bool Surfaces::take_sheet(const GraceUiEvent& e) {
  if (!sheet_open_) {
    // The pad's Y opens it; its release goes with it. A call-out's box has no gear (NPC §9.7).
    if (e.kind != GRACEUI_EVENT_PAD || e.button != kPadButtonY || (last_box_ && last_box_->callout)) return false;
    if (e.pressed != 0) open_sheet(true);
    return true;
  }
  // Open, it takes every key, character and pad button: nothing reaches the line or the history behind it.
  const auto move = [&](int by) {
    const std::size_t n = surfaces::kSheetRows + (open_page_cap_ ? 1 : 0);  // the link a stop after the rows
    sheet_focus_ = by > 0 ? (sheet_focus_ + 1) % n : (sheet_focus_ + n - 1) % n;
    sheet_keys_ = true;
    ++sheet_moves_;
  };
  const auto step = [&](int dir) {
    sheet_keys_ = true;
    ++sheet_moves_;
    if (sheet_focus_ < 5) sheet_do(dir < 0 ? surfaces::HitKind::SheetDown : surfaces::HitKind::SheetUp, sheet_focus_);
  };
  const auto activate = [&]() {
    sheet_keys_ = true;
    ++sheet_moves_;
    if (sheet_focus_ == surfaces::kSheetRows) {
      sheet_do(surfaces::HitKind::SheetLink, 0);
    } else if (sheet_focus_ >= 4) {
      sheet_do(surfaces::HitKind::SheetRow, sheet_focus_);
    }
  };
  if (e.kind == GRACEUI_EVENT_KEY) {
    if (e.pressed == 0) return true;
    switch (e.key) {
      case kVkUp: move(-1); break;
      case kVkDown: move(1); break;
      case kVkLeftKey: step(-1); break;
      case kVkRightKey: step(1); break;
      case kVkReturnKey:
      case kVkSpaceKey:
        if (e.repeat == 0) activate();
        break;
      case kVkEscapeKey:
        if (e.repeat == 0) close_sheet();
        break;
      default: break;
    }
    return true;
  }
  if (e.kind == GRACEUI_EVENT_PAD) {
    if (e.pressed == 0) return true;
    switch (e.button) {
      case kPadDpadUp: move(-1); break;
      case kPadDpadDown: move(1); break;
      case kPadDpadLeft: step(-1); break;
      case kPadDpadRight: step(1); break;
      case kPadButtonA: activate(); break;
      case kPadButtonB:
      case kPadButtonY: close_sheet(); break;
      default: break;
    }
    return true;
  }
  return e.kind == GRACEUI_EVENT_CHARACTER;
}

void Surfaces::sheet_pointer(const GraceUiEvent& e, float sx, float sy) {
  using K = surfaces::HitKind;
  shape(GRACEUI_POINTER_ARROW);
  const surfaces::BoxRect at = sheet_on_screen();
  const float x = sx - at.left;
  const float y = sy - at.top;
  const bool on = x >= 0 && y >= 0 && x < sheet_.desc.width && y < sheet_.desc.height;
  const surfaces::Hit over = on ? sheet_hits_.at(x, y) : surfaces::Hit{};
  if (over.kind != sheet_over_ || over.index != sheet_over_index_) {
    sheet_over_ = over.kind;
    sheet_over_index_ = over.index;
    ++sheet_moves_;
  }
  if (e.button_event == 0 || e.button != GRACEUI_BUTTON_LEFT) return;  // a move, the wheel or another button
  if (e.pressed != 0) {
    if (!on) {
      close_sheet();  // a press outside it, the gear's included, closes it and does nothing else
      return;
    }
    sheet_press_ = over;
    return;
  }
  const std::optional<surfaces::Hit> pressed = sheet_press_;
  sheet_press_.reset();
  if (!pressed || over.kind == K::None || pressed->kind != over.kind || pressed->index != over.index) return;
  sheet_focus_ = over.kind == K::SheetLink ? surfaces::kSheetRows : over.index;
  sheet_do(over.kind, over.index);
}

void Surfaces::show_sheet(std::uint64_t now) {
  if (!sheet_open_ || sheet_.id == 0) return;
  // Beside the box wherever it is: moved in place (D350) when the box moved or its size or text did.
  const GraceUiPanelDesc want =
      surfaces::bottom_panel(display_, surfaces::sheet_rect(surfaces::at_size(display_, made_style_), made_style_));
  if (want.x != sheet_.desc.x || want.y != sheet_.desc.y || want.width != sheet_.desc.width ||
      want.height != sheet_.desc.height) {
    if (!bounds_cap_ || !resize(sheet_, want)) {
      close_sheet();  // a GraceUI that cannot move it: closed, opened again where the box is now
      return;
    }
  }
  const bool changed = !sheet_.shown || sheet_.resized || sheet_moves_ != sheet_drawn_ || !sheet_style_ ||
                       *sheet_style_ != made_style_;
  if (!changed || !due(sheet_, now)) return;
  sheet_.painter.reset(sheet_.desc.width, sheet_.desc.height, white_, 0.5f, 0.5f);
  surfaces::SheetView v;
  v.focus = sheet_focus_;
  v.focus_shown = sheet_keys_;
  v.hover_kind = mouse_ ? sheet_over_ : surfaces::HitKind::None;
  v.hover_index = sheet_over_index_;
  v.link = open_page_cap_;
  surfaces::paint_sheet(sheet_.painter, faces_, surfaces::at_size(display_, made_style_), made_style_, v,
                        &sheet_painted_);
  sheet_drawn_ = sheet_moves_;
  if (submit(sheet_, now, true)) {
    sheet_style_ = made_style_;
    sheet_hits_ = sheet_painted_;
  }
}

void Surfaces::show_portrait(const proto::UiModel& model, std::uint64_t now) {
  const proto::ChatBox& box = model.chat;
  const bool by_box = bounds_cap_ && box_.shown && !box.callout && box.view != proto::BoxView::Closed;
  // The box leaves with the line sent (O253), and the answer is subtitles alone: the portrait then stands beside them.
  const bool by_words = bounds_cap_ && !box.callout && box.view == proto::BoxView::Closed && !box.portrait.empty();
  const GraceUiPanelDesc beside = by_box ? box_.desc : surfaces::page_block(display_);
  const surfaces::Display on = by_box ? surfaces::at_size(display_, style_) : display_;
  if (!by_box && !by_words) {
    portrait_px_ = 0;
  } else if (portrait_px_ == 0 || (by_box && drag_ == Drag::None)) {
    // Asked at the box's size and kept at it beside the words, so that the picture isn't asked again as the box leaves.
    const auto at = surfaces::portrait_panel(on, beside);
    const float pad = std::round(surfaces::kPortraitPadPx * on.content_scale);
    portrait_px_ = at ? static_cast<std::uint32_t>(std::clamp(std::round(at->width - 2.0f * pad), 16.0f, 512.0f)) : 0;
  }
  const bool speaking = model.page && model.page->speaker == box.partner &&
                        (by_box || model.page->surface == proto::Surface::LowerThird);
  // Beside words alone it comes with them and fades as they go; beside the box it stays between them.
  const bool here = portrait_texture_ != 0 && (by_box || (by_words && (speaking || portrait_by_words_)));
  if (here && speaking) portrait_spoke_ = box.conv;
  const bool quiet = by_box && portrait_spoke_ == box.conv;
  portrait_fade_.update(here, here && speaking, quiet ? surfaces::kPortraitQuiet : 0.0f, now);
  if (!portrait_fade_.on(now)) {
    hide(portrait_);
    portrait_side_.reset();
    portrait_by_words_ = false;
    return;
  }
  portrait_by_words_ = !by_box;
  // The side is chosen where the box stands, and kept while the player drags or resizes it.
  if (drag_ == Drag::None || !portrait_side_) portrait_side_ = surfaces::portrait_side(on, beside);
  const auto want = surfaces::portrait_panel(on, beside, portrait_side_);
  if (!want) {
    hide(portrait_);  // no room there now
    return;
  }
  if (portrait_.id == 0) {
    portrait_.desc = *want;
    if (api_.create_panel(me_, *want, portrait_.id) != GRACEUI_OK) {
      portrait_.id = 0;
      ++counts_.refused;
      portrait_texture_ = 0;  // asked once: the talk goes on without it
      return;
    }
  } else if (want->x != portrait_.desc.x || want->y != portrait_.desc.y || want->width != portrait_.desc.width ||
             want->height != portrait_.desc.height) {
    if (want->width == portrait_.desc.width && want->height == portrait_.desc.height) {
      // Moved alone: its bounds, and its list as it is.
      if (api_.set_panel_bounds(me_, portrait_.id, *want) == GRACEUI_OK) {
        portrait_.desc = *want;
      } else {
        ++counts_.refused;
      }
    } else if (!resize(portrait_, *want)) {
      hide(portrait_);
      return;
    }
  }
  // A step ahead, as the box's fades are: a list is drawn until the next, at most kSubmitEveryMs on.
  const float alpha = portrait_fade_.alpha(now + surfaces::kSubmitEveryMs);
  const bool changed = !portrait_.shown || portrait_.resized || portrait_drawn_ != portrait_texture_ ||
                       portrait_alpha_ != alpha;
  if (!changed || !due(portrait_, now)) return;
  portrait_.painter.reset(portrait_.desc.width, portrait_.desc.height, white_, 0.5f, 0.5f);
  surfaces::paint_portrait(portrait_.painter, on, portrait_.desc.width, portrait_.desc.height, portrait_texture_,
                           alpha);
  if (submit(portrait_, now, false)) {
    portrait_drawn_ = portrait_texture_;
    portrait_alpha_ = alpha;
  }
}

void Surfaces::stand(beside::Stand* s) noexcept {
  const GraceUiApi1* t = api_.table();
  if (s == nullptr || !api_.has_cap(GRACEUI_CAP_WORLD_PANELS) || !GRACEUI_API1_COVERS(t, set_panel_place) ||
      !api_.has_cap(GRACEUI_CAP_LIST_PANELS) || !GRACEUI_API1_COVERS(t, set_panel_list)) {
    return;
  }
  s->through(t->set_panel_place, me_);
  stand_ = s;
  goods_work_ = api_.has_cap(GRACEUI_CAP_LIST_PICTURES) && GRACEUI_API1_COVERS(t, set_list_pictures);
  press_cap_ = api_.has_cap(GRACEUI_CAP_LIST_PRESS);
}

bool Surfaces::goods_pictures(const GraceUiPictureSheet* sheet) {
  if (!goods_work_) return false;
  const bool taken = api_.table()->set_list_pictures(me_, sheet) == GRACEUI_OK;
  if (!taken) ++counts_.refused;
  return taken;
}

void Surfaces::hold_beside(std::uint32_t wants, std::uint64_t now) {
  constexpr std::uint64_t kAgainMs = 250;  // GraceUI gives none while the screen can't be seen, or somebody else holds it
  if (beside_wants_ == wants) return;
  if (beside_wants_ != 0) {
    if (api_.table()->set_input_wants(me_, wants) == GRACEUI_OK) beside_wants_ = wants;
    return;
  }
  if (holding_ || away_ || choice_holding_) return;
  if (beside_asked_ && now < *beside_asked_ + kAgainMs) return;
  beside_asked_ = now;
  GraceUiInputRequest req{};
  req.size = sizeof req;
  req.kind = GRACEUI_HOLDER_PANEL;
  req.wants = wants;
  req.panel = beside_.id;
  req.flags = GRACEUI_INPUT_EVENTS | look_flag();
  GraceUiInputAnswer a{};
  if (api_.request_input(me_, req, a) != GRACEUI_OK || a.answer != GRACEUI_INPUT_GRANTED) return;
  beside_wants_ = wants;
  beside_grant_ = granted();
}

// The box is done and the screen beside somebody still stands: the same holder goes back to it, with the mouse alone.
// The next show takes the keys too, where goods are up.
bool Surfaces::hand_to_beside() {
  if (!pointer_listed_ || !menu_up_ || !beside_.shown) return false;
  GraceUiInputRequest req{};
  req.size = sizeof req;
  req.kind = GRACEUI_HOLDER_PANEL;
  req.wants = GRACEUI_WANT_MOUSE;
  req.panel = beside_.id;
  req.flags = GRACEUI_INPUT_EVENTS | look_flag();
  GraceUiInputAnswer a{};
  if (api_.request_input(me_, req, a) != GRACEUI_OK || a.answer != GRACEUI_INPUT_GRANTED) return false;
  beside_wants_ = GRACEUI_WANT_MOUSE;
  beside_grant_ = box_grant_;
  return true;
}

void Surfaces::release_beside() {
  beside_asked_.reset();
  if (beside_wants_ == 0) return;
  (void)api_.release_input(me_);
  beside_wants_ = 0;
  looking_ = false;
}

// An entry on the screen beside somebody was pressed: said to them, whether the chat box is open or not. A box that is
// open stays as it is, with what is typed in it.
void Surfaces::press_entry(std::string_view row, std::vector<proto::UiEvent>& out) {
  const auto at = beside::entry_of(row);
  if (!at || *at >= beside_entries_.size()) return;  // of a list that has changed since
  out.emplace_back(proto::UiEvent::Ask{beside_who_.body, beside_entries_[*at]});
}

void Surfaces::show_beside(const proto::UiModel& model, const barks::Camera& camera, std::uint64_t now) {
  if (stand_ == nullptr) return;
  const auto gone = [&] {
    release_beside();
    goods_up_ = false;
    beside_entries_.clear();
    if (beside_who_ != beside::Who{}) stand_->who(beside_who_ = {});
    hide(beside_);
  };
  menu_asked_.look(model.person, now);
  if (model.person && model.person->fight) menu_asked_.forget();
  menu_up_ = model.person && beside::shows(beside_when_, *model.person, menu_asked_.asked());
  if (!menu_up_) return gone();
  if (beside_.id == 0) {
    // Its size and its place are GraceUI's from its first list and its first place on.
    GraceUiPanelDesc d{};
    d.size = sizeof d;
    d.layer = GRACEUI_LAYER_PANEL;
    d.anchor = GRACEUI_ANCHOR_CENTRE;
    d.flags = goods_work_ || pointer_list_cap_ ? GRACEUI_PANEL_TAKES_INPUT : 0u;
    d.width = std::round(460.0f * display_.content_scale);
    d.height = std::round(200.0f * display_.content_scale);
    beside_.desc = d;
    if (api_.create_panel(me_, d, beside_.id) != GRACEUI_OK) {
      beside_.id = 0;
      ++counts_.refused;
      stand_ = nullptr;  // asked once: the chat box has the same entries
      return;
    }
  }
  goods_up_ = goods_work_ && model.person->open && !goods_list_.empty();
  // The player's hands on it: all of them for goods, and while the game's own page is being opened; else the mouse
  // alone, which GraceUI must then let turn the camera (the owner, 2027-01-01).
  constexpr std::uint32_t kAll = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD | GRACEUI_WANT_MOUSE;
  const bool points = pointer_list_cap_ && pointer_cap_ && look_cap_;
  const std::uint32_t wants = goods_up_ || (points && model.person->leads) ? kAll : points ? GRACEUI_WANT_MOUSE : 0u;
  if (wants == 0) release_beside();
  const bool buys = goods_up_ && press_cap_ && model.person->way_in;
  std::string list = buys        ? beside::to_buy(goods_list_, model.person->selling, model.person->buys)
                     : goods_up_ ? goods_list_
                                 : beside::list_of(*model.person);
  if (list != beside_list_) {
    if (api_.set_panel_list(me_, beside_.id, list) != GRACEUI_OK) {
      ++counts_.refused;
      return gone();  // GraceUI's log says what it refused
    }
    beside_list_ = std::move(list);
  }
  // Named once, for the time when the box has the input: a click on the screen reaches it then too.
  if (points && !pointer_listed_) {
    pointer_listed_ = api_.table()->set_pointer_list(me_, beside_.id) == GRACEUI_OK;
  }
  beside_entries_ = goods_up_ ? std::vector<std::string>() : model.person->entries;
  const floating::Stature is = floating::tall_of(tall_, model.person->body);
  const beside::Who who{beside_.id, model.person->body, is.tall_m * is.share, beside_scale_,
                        beside_faces_ || model.person->turns};
  if (who != beside_who_) stand_->who(beside_who_ = who);
  if (beside_.shown) {
    if (wants != 0) hold_beside(wants, now);
    return;
  }
  // Shown once it has a place, so that it never lies on the display first; until the feed has them, the next show tries.
  if (!camera.usable(now) || !stand_->first(*camera.feed, who)) return;
  if (api_.show_panel(me_, beside_.id) == GRACEUI_OK) {
    beside_.shown = true;
  } else {
    ++counts_.refused;
  }
}

void Surfaces::address(std::size_t who) {
  // "@Name " at the line's start, replacing an address it had, the caret at the line's end (§3.5).
  std::string line = "@" + heard_names_[who] + " ";
  line += without_address(editor_.text(), heard_names_, known_names_);
  editor_.set(line, max_chars_, max_bytes_);
  ++address_moves_;
}

// Input for the box, whose panel is shown: `holding_` once it is granted, with the pointer when `mouse`.
GraceUiStatus Surfaces::take_input(bool mouse, GraceUiInputAnswer& a) {
  // The box has it before the screen beside somebody, which has it again once the box is done: the same holder goes
  // over where GraceUI can (D550), so that the mouse is never the game's in between.
  const bool over = beside_wants_ != 0 && pointer_list_cap_;
  if (!over) release_beside();
  GraceUiInputRequest req{};
  req.size = sizeof req;
  req.kind = GRACEUI_HOLDER_PANEL;
  req.wants = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD | (mouse ? GRACEUI_WANT_MOUSE : 0u);
  req.panel = box_.id;
  req.flags = GRACEUI_INPUT_EVENTS | (mouse ? GRACEUI_INPUT_POINTER_AT | look_flag() : 0u);
  if (mouse) {
    const float w = static_cast<float>(box_.desc.width);
    const float h = static_cast<float>(box_.desc.height);
    const std::optional<surfaces::Hit> in = hits_.find(surfaces::HitKind::Input);
    const float x = !in        ? w * 0.5f
                    : on_line_ ? (in->x0 + in->x1) * 0.5f
                               : hits_.row_x1 - 16.0f * surfaces::at_size(display_, style_).content_scale;  // the gear's
    const float y = in ? (in->y0 + in->y1) * 0.5f : h * 0.5f;
    req.pointer_x = std::clamp(x, 0.0f, std::max(0.0f, w - 1.0f));
    req.pointer_y = std::clamp(y, 0.0f, std::max(0.0f, h - 1.0f));
  }
  GraceUiStatus st = api_.request_input(me_, req, a);
  if (mouse && st == GRACEUI_REFUSED) {  // a GraceUI that will not place the pointer: no mouse, as before
    mouse = false;
    req.wants = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD;
    req.flags = GRACEUI_INPUT_EVENTS;
    req.pointer_x = req.pointer_y = 0;
    a = GraceUiInputAnswer{};
    st = api_.request_input(me_, req, a);
  }
  if (st == GRACEUI_OK && a.answer == GRACEUI_INPUT_GRANTED) {
    holding_ = true;
    forget_pointer();
    mouse_asked_ = mouse_ = mouse;
    box_grant_ = over ? beside_grant_ : granted();
    if (over) beside_wants_ = 0;
    caret(caret_);
  }
  return st;
}

void Surfaces::release(std::vector<proto::UiEvent>* out, std::optional<proto::CloseReason> reason) {
  if (!holding_ && !away_) return;
  if (holding_ && !hand_to_beside()) (void)api_.release_input(me_);
  holding_ = false;
  away_ = false;
  caret_ = {};
  forget_pointer();
  close_sheet();
  if (out != nullptr && reason) out->push_back(close_event(*reason, editor_.text()));
}

void Surfaces::fault() noexcept {
  // First, then the report (NPC §5.5: ffi_guard releases input first).
  if (holding_ || choice_holding_ || beside_wants_ != 0) (void)api_.release_input(me_);
  holding_ = false;
  away_ = false;
  choice_holding_ = false;
  beside_wants_ = 0;
  faulted_ = true;
  forget_pointer();
  close_sheet();
}

void Surfaces::lost(std::vector<proto::UiEvent>& out) {
  if (holding_ || away_) out.push_back(close_event(proto::CloseReason::InputLost, editor_.text()));
  if (choice_holding_ && last_choice_) {
    out.emplace_back(proto::UiEvent::ChoiceClosed{last_choice_->id, proto::CloseReason::InputLost, std::string()});
  }
  if (beside_wants_ != 0 && goods_up_) out.emplace_back(proto::UiEvent::PutAway{});
  beside_wants_ = 0;
  holding_ = false;
  away_ = false;
  choice_holding_ = false;
  caret_ = {};
  forget_pointer();
  close_sheet();
  grants_count_ = 0;  // no end of theirs will come
}

std::uint32_t Surfaces::granted() {
  const std::uint32_t grant = ++next_grant_;
  if (grants_count_ == grants_.size()) {  // never with one holder at a time and a poll each step; the oldest goes
    grants_first_ = (grants_first_ + 1) % grants_.size();
    --grants_count_;
  }
  grants_[(grants_first_ + grants_count_) % grants_.size()] = grant;
  ++grants_count_;
  return grant;
}

void Surfaces::release_choice() {
  if (!choice_holding_) return;
  (void)api_.release_input(me_);
  choice_holding_ = false;
}

void Surfaces::take_choice(const GraceUiEvent& e, std::vector<proto::UiEvent>& out) {
  const surfaces::ChoiceInput::Mapped m = surfaces::ChoiceInput::map(e);
  using A = surfaces::ChoiceInput::Action;
  const std::size_t n = last_choice_ ? last_choice_->answers.size() : 0;
  switch (m.action) {
    case A::None: break;
    case A::Previous:
      if (n != 0 && choice_focus_ > 0) {
        --choice_focus_;
        choice_dirty_ = true;
      }
      break;
    case A::Next:
      if (n != 0 && choice_focus_ + 1 < n) {
        ++choice_focus_;
        choice_dirty_ = true;
      }
      break;
    case A::Answer:
      if (last_choice_ && choice_focus_ < n) {
        out.emplace_back(proto::UiEvent::Choose{last_choice_->id, static_cast<proto::ChoiceAnswer>(choice_focus_)});
      }
      break;
    case A::Ended:
      choice_holding_ = false;
      hide(choice_);
      if (m.reason && last_choice_) {
        out.emplace_back(proto::UiEvent::ChoiceClosed{last_choice_->id, *m.reason, std::string()});
      }
      last_choice_.reset();
      break;
  }
}

void Surfaces::show_choice(const proto::UiModel& model, std::uint64_t now, std::vector<proto::UiEvent>& out) {
  if (!model.choice) {
    release_choice();
    hide(choice_);
    last_choice_.reset();
    choice_asked_ = 0;
    return;
  }
  const proto::ChoicePanel& c = *model.choice;
  if (choice_.id != 0 && choice_for_ != display_ && bounds_cap_ &&
      resize(choice_, surfaces::choice_panel(display_))) {
    choice_for_ = display_;  // the same panel, holding or not (D350)
    choice_dirty_ = true;
  }
  if (choice_.id == 0 || (choice_for_ != display_ && !choice_holding_)) {
    Panel made;
    made.desc = surfaces::choice_panel(display_);
    if (api_.create_panel(me_, made.desc, made.id) != GRACEUI_OK) {
      ++counts_.refused;
      if (choice_.id == 0) {
        if (choice_asked_ != c.id) {
          choice_asked_ = c.id;
          out.emplace_back(proto::UiEvent::ChoiceClosed{c.id, proto::CloseReason::NotNow, "not_ready"});
        }
        return;
      }
    } else {
      hide(choice_);
      choice_ = std::move(made);
      choice_for_ = display_;
    }
  }
  const bool fresh = !last_choice_ || last_choice_->id != c.id;
  if (fresh) {
    choice_focus_ = 0;  // "Forget what came after" has the focus as it opens
    choice_dirty_ = true;
  }
  if (fresh || choice_dirty_ || *last_choice_ != c || !choice_.shown || choice_.resized) {
    choice_.painter.reset(choice_.desc.width, choice_.desc.height, white_, 0.5f, 0.5f);
    surfaces::paint_choice(choice_.painter, faces_, display_, c, choice_focus_);
    if (submit(choice_, now, true)) {
      last_choice_ = c;
      choice_dirty_ = false;
    }
  }
  if (choice_holding_ || choice_asked_ == c.id) return;
  choice_asked_ = c.id;
  if (!choice_.shown) {
    out.emplace_back(proto::UiEvent::ChoiceClosed{c.id, proto::CloseReason::NotNow, "not_ready"});
    return;
  }
  release_beside();
  // The modal layer's holder, the keyboard and the pad with the holder's events (D176): EldenNet moves its own focus.
  GraceUiInputRequest req{};
  req.size = sizeof req;
  req.kind = GRACEUI_HOLDER_MODAL;
  req.wants = GRACEUI_WANT_KEYBOARD | GRACEUI_WANT_PAD;
  req.panel = choice_.id;
  req.flags = GRACEUI_INPUT_EVENTS;
  GraceUiInputAnswer a{};
  const GraceUiStatus st = api_.request_input(me_, req, a);
  if (st == GRACEUI_OK && a.answer == GRACEUI_INPUT_GRANTED) {
    choice_holding_ = true;
    choice_grant_ = granted();
    return;
  }
  hide(choice_);
  last_choice_.reset();
  if (st == GRACEUI_OK && a.answer == GRACEUI_INPUT_REFUSED) {
    a.holder[sizeof a.holder - 1] = '\0';
    out.emplace_back(proto::UiEvent::ChoiceClosed{c.id, proto::CloseReason::Refused, std::string(a.holder)});
  } else {
    out.emplace_back(proto::UiEvent::ChoiceClosed{c.id, proto::CloseReason::NotNow,
                                                  st == GRACEUI_OK ? not_now_word(a.why) : "not_now"});
  }
}

std::optional<Surfaces::Opened> Surfaces::take_opened() noexcept {
  std::optional<Opened> o = opened_;
  opened_.reset();
  return o;
}

bool Surfaces::due(const Panel& p, std::uint64_t now) const noexcept {
  return !p.submitted || now >= p.last_submit + surfaces::kSubmitEveryMs;
}

void Surfaces::hide(Panel& p) {
  if (p.id != 0 && p.shown) (void)api_.hide_panel(me_, p.id);
  p.shown = false;
}

bool Surfaces::submit(Panel& p, std::uint64_t now, bool force) {
  if (!force && !due(p, now)) return false;
  if (p.painter.empty()) {
    hide(p);  // nothing to draw: GraceUI refuses a list with no command
    return false;
  }
  const GraceUiStatus st = api_.submit(me_, p.id, p.painter.view());
  if (st != GRACEUI_OK) {
    ++counts_.refused;
    return false;
  }
  ++counts_.submits;
  p.submitted = true;
  p.resized = false;
  p.last_submit = now;
  if (!p.shown) {
    // Shown once it holds a list, so it never shows empty.
    if (api_.show_panel(me_, p.id) == GRACEUI_OK) {
      p.shown = true;
    } else {
      ++counts_.refused;
    }
  }
  return true;
}

// A panel moved or resized in place (ABI 1.15, D350): its id, whether it shows, its holder and its last list kept, and
// a new list due at once, drawn for its new bounds. A refusal (a defect) is counted, and the panel stays as it was.
bool Surfaces::resize(Panel& p, const GraceUiPanelDesc& desc) {
  if (api_.set_panel_bounds(me_, p.id, desc) != GRACEUI_OK) {
    ++counts_.refused;
    return false;
  }
  p.desc = desc;
  p.resized = true;
  p.submitted = false;  // due now, not 100 ms after its last list
  return true;
}

bool Surfaces::panels(std::uint64_t) {
  if (!display_.known()) return false;
  // The box's settings changed (proposal 0012 §3.6): moved in place where GraceUI can; before ABI 1.15, they wait for
  // the next display's new set.
  if (page_.id != 0 && display_ == made_for_ && (style_ == made_style_ || !bounds_cap_)) return true;
  if (page_.id != 0 && bounds_cap_ && display_ == made_for_) {
    // §3.9: moved alone, its size the same: its bounds, and no new list (the lower third follows in show).
    const GraceUiPanelDesc box_at = surfaces::box_panel(surfaces::at_size(display_, style_), style_);
    if (box_at.width == box_.desc.width && box_at.height == box_.desc.height &&
        surfaces::homed(style_) == surfaces::homed(made_style_)) {
      if (api_.set_panel_bounds(me_, box_.id, box_at) == GRACEUI_OK) {
        box_.desc = box_at;
      } else {
        ++counts_.refused;
      }
      // Leaving home or coming back shows or hides Reset: drawn again at the next show.
      if (surfaces::at_home(style_) != surfaces::at_home(made_style_)) last_box_.reset();
      made_style_ = style_;
      return true;
    }
  }
  if (page_.id != 0 && bounds_cap_) {
    // One set for the session (D350): each moved in place, the box even while it holds input; the lower third straight
    // to its place above the box while the box shows (proposal 0012 §3.1), so it is not moved twice.
    const GraceUiPanelDesc box_at = surfaces::box_panel(surfaces::at_size(display_, style_), style_);
    const GraceUiPanelDesc page_base = surfaces::page_panel(display_);
    const GraceUiPanelDesc page_at = box_.shown ? surfaces::page_clear_of(display_, page_base, box_at) : page_base;
    bool moved = resize(page_, page_at);
    moved = resize(box_, box_at) && moved;
    moved = resize(hint_, surfaces::hint_panel(display_)) && moved;
    page_asked_y_ = page_at.y;
    if (moved) {
      made_for_ = display_;
      made_style_ = style_;
      last_box_.reset();
      last_hint_.reset();
      return true;
    }
    // Refused: a new set as below, as a GraceUI before 0.2.126 would need.
  }
  if (page_.id != 0 && holding_) return true;  // a new display waits until the box gives input back
  // Before ABI 1.15 GraceUI's panels cannot move or grow: a new set for a new display, while the mod's room lasts (16
  // panels).
  Panel page;
  Panel box;
  Panel hint;
  page.desc = surfaces::page_panel(display_);
  box.desc = surfaces::box_panel(surfaces::at_size(display_, style_), style_);
  hint.desc = surfaces::hint_panel(display_);
  if (api_.create_panel(me_, page.desc, page.id) != GRACEUI_OK ||
      api_.create_panel(me_, box.desc, box.id) != GRACEUI_OK ||
      api_.create_panel(me_, hint.desc, hint.id) != GRACEUI_OK) {
    ++counts_.refused;
    return page_.id != 0;  // the old set, if there is one
  }
  hide(page_);
  hide(box_);
  hide(hint_);
  page_ = std::move(page);
  page_asked_y_ = -1.0f;
  box_ = std::move(box);
  hint_ = std::move(hint);
  made_for_ = display_;
  made_style_ = style_;
  last_box_.reset();
  last_hint_.reset();
  return true;
}

bool Surfaces::faces() {
  const auto read = [&](std::uint32_t id, surfaces::Face& out) {
    GraceUiGlyphTable t{};
    if (id != 0 && api_.glyph_table(me_, id, t) == GRACEUI_OK && t.glyph_count != 0) {
      out = surfaces::Face::of(t);
      return true;
    }
    if (api_.glyph_table(me_, 1, t) == GRACEUI_OK && t.glyph_count != 0) {  // GraceUI's notices' face
      out = surfaces::Face::of(t);
      return true;
    }
    return false;
  };
  // Read each show: a table is GraceUI's, valid while its generation is current, and a list names the generation.
  const bool text = read(text_face_, faces_.text);
  const bool ui = read(ui_face_, faces_.ui);
  // The italic and the name line's have no stand-in: without its own table each takes the text's (Faces::tarnished,
  // Faces::name_line).
  const auto own = [&](std::uint32_t id) {
    GraceUiGlyphTable t{};
    return id != 0 && api_.glyph_table(me_, id, t) == GRACEUI_OK && t.glyph_count != 0 ? surfaces::Face::of(t)
                                                                                       : surfaces::Face{};
  };
  // The soft edges of what stands over people's heads: refused where GraceUI's atlas had no room for a face's.
  const auto with_edges = [&](std::uint32_t id, surfaces::Face& face) {
    GraceUiGlyphTable t{};
    if (edges_ && id != 0 && face.id == id && api_.glyph_table(me_, GRACEUI_FACE_EDGES_OF(id), t) == GRACEUI_OK) {
      face = face.edged(t);
    }
  };
  faces_.italic = own(italic_face_);
  faces_.name = own(name_face_);
  faces_.label = own(label_face_);
  faces_.large = own(large_face_);
  faces_.bold = own(bold_face_);
  faces_.bold_large = own(bold_large_face_);
  // Each face's smaller cuts: refused where the atlas had no room for them, and the face itself is drawn smaller then.
  const auto with_sizes = [&](std::uint32_t id, surfaces::Face& face) {
    static_assert(surfaces::Face::kCuts == 3, "GraceUI bakes three smaller sizes of a face (D548)");
    if (!sizes_ || id == 0 || face.id != id) return;
    for (std::uint32_t i = 0; i < surfaces::Face::kCuts; ++i) {
      GraceUiGlyphTable t{};
      if (api_.glyph_table(me_, GRACEUI_FACE_SMALLER_OF(id, i + 1), t) == GRACEUI_OK) face = face.with_smaller(i, t);
    }
  };
  with_sizes(text_face_, faces_.text);
  with_sizes(ui_face_, faces_.ui);
  with_sizes(italic_face_, faces_.italic);
  with_sizes(label_face_, faces_.label);
  with_edges(text_face_, faces_.text);
  with_edges(name_face_, faces_.name);
  with_edges(large_face_, faces_.large);
  with_edges(bold_face_, faces_.bold);
  with_edges(bold_large_face_, faces_.bold_large);
  return text && ui && faces_.usable();
}

void Surfaces::caret(const surfaces::Caret& c) {
  const GraceUiApi1* t = api_.table();
  if (!holding_ || !GRACEUI_API1_COVERS(t, set_caret)) return;
  GraceUiCaret in{};
  in.size = sizeof in;
  in.panel = box_.id;
  in.x = c.x;
  in.y = c.y;
  in.height = c.height;
  (void)t->set_caret(me_, &in);
}

bool Surfaces::bark_panel() {
  if (barks_.id != 0 && barks_for_ == display_) return true;
  if (barks_.id != 0 && bounds_cap_ && resize(barks_, barks::barks_panel(display_))) {
    barks_for_ = display_;  // the same panel, moved in place (D350)
    return true;
  }
  // Before ABI 1.15 GraceUI's panels cannot move or grow: one for the display the lines are drawn on, while the mod's
  // room lasts.
  Panel made;
  made.desc = barks::barks_panel(display_);
  if (api_.create_panel(me_, made.desc, made.id) != GRACEUI_OK) {
    ++counts_.refused;
    return barks_.id != 0;  // the old one, if there is one
  }
  hide(barks_);
  barks_ = std::move(made);
  barks_for_ = display_;
  return true;
}

void Surfaces::show_barks(const proto::UiModel& model, const barks::Camera& camera, std::uint64_t now,
                          std::vector<proto::UiEvent>& out) {
  // A page at the foot of the screen outranks the labels; one over its speaker's head stands among them.
  const bool page_up = model.page && model.page->surface == proto::Surface::LowerThird && place_.head(now) < 1.0f;
  stage_.update(model.barks, camera, page_up, display_, faces_, now);
  stage_.take_dropped(out);
  if (stage_.empty()) {
    hide(barks_);
    return;
  }
  if (!bark_panel()) return;
  if ((stage_.moving(now) || !barks_.shown || barks_.resized) && due(barks_, now)) {
    barks_.painter.reset(barks_.desc.width, barks_.desc.height, white_, 0.5f, 0.5f);
    stage_.paint(barks_.painter, faces_, display_, now, !(follower_ && !over_stopped_));
    if (submit(barks_, now, false)) stage_.submitted(now, out, &bark_notes_);
  }
}

// ---- Floating Text (floating.hpp) ----

void Surfaces::tall(std::vector<floating::Tall> tall) noexcept {
  if (tall == tall_) return;
  tall_ = std::move(tall);
  stage_.tall(tall_);
}

void Surfaces::floating(const floating::Style& s) noexcept {
  floating_ = floating::clamped(s);
  stage_.style(floating_);
}

const char* Surfaces::floating_state() const noexcept {
  if (!on_present_cap_ || !bounds_cap_) return "off";
  return over_stopped_ ? "stopped" : "on";
}

std::optional<floating::Drawn> Surfaces::take_floating_run() noexcept {
  if (!over_ran_ || !follower_) return std::nullopt;
  over_ran_ = false;
  return follower_->take_counts();
}

bool Surfaces::over_panel() {
  if (!on_present_cap_ || !bounds_cap_ || heads_ == nullptr) return false;
  const GraceUiPanelDesc want = barks::barks_panel(display_);  // the whole display, on the hud layer
  if (over_.id != 0) {
    if (want.width != over_.desc.width || want.height != over_.desc.height) (void)resize(over_, want);
    return true;
  }
  const GraceUiApi1* t = api_.table();
  if (!GRACEUI_API1_COVERS(t, set_on_present)) {
    on_present_cap_ = false;
    return false;
  }
  Panel made;
  made.desc = want;
  if (api_.create_panel(me_, made.desc, made.id) != GRACEUI_OK) {
    ++counts_.refused;
    on_present_cap_ = false;  // not asked again: pages at the foot, labels at T6's pace
    return false;
  }
  auto follower = std::make_unique<floating::Follower>();
  follower->heads(heads_);
  GraceUiPresentHook hook{};
  hook.size = sizeof hook;
  hook.vertex_capacity = floating::kVerticesMax;
  hook.index_capacity = floating::kIndicesMax;
  hook.command_capacity = 1;
  hook.callback = &floating::Follower::on_present;
  hook.user = follower.get();
  if (t->set_on_present(me_, made.id, &hook) != GRACEUI_OK) {
    ++counts_.refused;
    on_present_cap_ = false;
    return false;
  }
  follower_ = std::move(follower);
  over_ = std::move(made);
  return true;
}

void Surfaces::show_steps(proto::steps::Share& share, std::uint64_t now, std::uint64_t mono) {
  namespace st = proto::steps;
  if (const std::optional<std::string> text = st::take(share, steps_turn_)) {
    steps_view_ = st::from_text(*text);
    steps_due_ = true;
  }
  const GraceUiApi1* t = api_.table();
  if (steps_refused_ || !bounds_cap_ || !api_.has_cap(GRACEUI_CAP_ON_PRESENT) ||
      !GRACEUI_API1_COVERS(t, set_on_present) || !display_.known()) {
    return;
  }
  if (steps_view_.empty() || mono > share.beat_ms.load(std::memory_order_relaxed) + st::kQuietMs) {
    if (steps_.shown) steps_due_ = true;  // back again, it is drawn anew
    hide(steps_);
    share.box.store(0, std::memory_order_release);
    return;
  }
  if (!faces()) return;
  const GraceUiPanelDesc want = steps::steps_panel(display_);
  if (steps_.id == 0) {
    Panel made;
    made.desc = want;
    if (api_.create_panel(me_, made.desc, made.id) != GRACEUI_OK) {
      ++counts_.refused;
      steps_refused_ = true;
      return;
    }
    auto teller = std::make_unique<steps::Teller>(share, white_);
    GraceUiPresentHook hook{};
    hook.size = sizeof hook;
    hook.vertex_capacity = 3;
    hook.index_capacity = 3;
    hook.command_capacity = 1;
    hook.callback = &steps::Teller::on_present;
    hook.user = teller.get();
    if (t->set_on_present(me_, made.id, &hook) != GRACEUI_OK) {
      ++counts_.refused;
      steps_refused_ = true;
      return;
    }
    teller_ = std::move(teller);
    steps_ = std::move(made);
    steps_due_ = true;
  } else if (want.width != steps_.desc.width || want.height != steps_.desc.height || want.y != steps_.desc.y) {
    if (!resize(steps_, want)) return;
    steps_due_ = true;
  }
  const bool menu = steps_look_.strip(teller_->menu(), share.elsewhere.load(std::memory_order_acquire) == 0, now);
  const std::uint32_t glyphs = faces_.ui.generation;
  if (menu != steps_menu_ || glyphs != steps_glyphs_) steps_due_ = true;
  // A note's letters are to come as they are typed: three times as often as the rest.
  const bool typed = steps_view_.typing && now >= steps_.last_submit + surfaces::kSubmitEveryMs / 3;
  if (!steps_due_ || (!typed && !due(steps_, now))) return;
  steps_.painter.reset(steps_.desc.width, steps_.desc.height, white_, 0.5f, 0.5f);
  (void)steps::paint_steps(steps_.painter, faces_, display_, steps_view_, menu);
  if (!submit(steps_, now, typed)) return;
  share.box.store(steps_view_.typing ? 1 : 0, std::memory_order_release);
  steps_menu_ = menu;
  steps_glyphs_ = glyphs;
  steps_due_ = false;
}

bool Surfaces::over_works(std::uint64_t now) {
  if (!over_panel()) return false;
  if (over_wait_ != 0 && follower_->drawn() >= over_wait_) {
    over_wait_ = 0;
    over_stopped_ = false;  // its frames come (again)
  }
  // The game behind another window, GraceUI's menu over everything, or the callback suspended: the page goes to the
  // foot of the screen, where it is acknowledged as before, and what stands here waits for the frames to come back.
  if (over_wait_ != 0 && now >= over_since_ + floating::kDrawnWaitMs) over_stopped_ = true;
  return !over_stopped_;
}

void Surfaces::show_over(std::uint64_t now) {
  if (!follower_) return;
  const float head = place_.head(now);
  const bool page = said_ && !place_.waiting() && (head > 0.0f || place_.moving(now)) && !over_stopped_;
  if (!page && stage_.empty() && over_wait_ == 0) {
    over_ran_ = over_ran_ || over_.shown;
    hide(over_);
    return;
  }
  if (due(over_, now)) {
    // Again at every turn while anything stands there: a sheet two seconds old is not drawn (floating.hpp).
    floating::Sheet& sheet = follower_->next();
    writer_.begin(sheet, display_, now);
    if (page) {
      const float px = floating::text_px(display_, floating_, 1.0f);
      const std::uint64_t later = now + surfaces::kSubmitEveryMs;
      const float head_later = place_.head(later);
      const std::vector<surfaces::LowerThird::Drawn> next = lower_.frame(later);
      for (const surfaces::LowerThird::Drawn& d : lower_.frame(now)) {
        floating::Item item;
        // Never a label's id: the top bit, the page and its kind (a card and its reply's first page are two).
        item.id = (std::uint64_t{1} << 63) | (std::uint64_t{static_cast<std::uint8_t>(d.page.kind)} << 56) |
                  (std::uint64_t{d.page.id.conv & 0xFFFFu} << 40) | (std::uint64_t{d.page.id.reply} << 8) |
                  d.page.id.index;
        item.body = d.page.body;
        item.lift_m = floating::lift(floating_, floating::tall_of(tall_, d.page.body));
        item.lift_joint_m = floating::lift_over_crown(floating_);
        item.alpha = d.alpha * head;
        for (const surfaces::LowerThird::Drawn& n : next) {
          if (n.page.id == d.page.id && n.page.kind == d.page.kind) item.alpha_next = n.alpha * head_later;
        }
        const std::vector<std::u32string> rows =
            d.page.kind == proto::PageKind::Speech
                ? floating::even_lines(surfaces::decode(d.page.text), floating::kChars, floating::kPageLines)
                : std::vector<std::u32string>{std::u32string(1, U'…')};
        (void)writer_.add(sheet, faces_, item, rows,
                          floating_.name ? surfaces::decode(surfaces::upper(d.page.speaker)) : std::u32string(), px,
                          floating_.bold);
      }
    }
    if (!over_stopped_) stage_.over_heads(writer_, sheet, faces_, display_, now);
    over_seq_ = follower_->publish();
    if (page && lower_.current() &&
        (page_seen_ != lower_.current()->id || page_seen_kind_ != lower_.current()->kind)) {
      page_seen_ = lower_.current()->id;  // PageShown once a frame has drawn this sheet, its first with the page
      page_seen_kind_ = lower_.current()->kind;
      page_seq_ = over_seq_;
    }
    over_.submitted = true;
    over_.last_submit = now;
    if (over_wait_ == 0) {
      over_wait_ = over_seq_;
      over_since_ = now;
    }
    if (!over_.shown) {
      if (api_.show_panel(me_, over_.id) == GRACEUI_OK) {
        over_.shown = true;
      } else {
        ++counts_.refused;
      }
    }
  }
}

std::vector<barks::ShownNote> Surfaces::take_bark_notes() {
  std::vector<barks::ShownNote> out;
  out.swap(bark_notes_);
  return out;
}

std::vector<proto::UiEvent> Surfaces::show(const proto::UiModel& model, std::uint64_t now,
                                           const barks::Camera& camera) {
  std::vector<proto::UiEvent> out;
  if (faulted_) {
    faulted_ = false;
    out.push_back(close_event(proto::CloseReason::Fault, editor_.text()));
  }
  // The toasts: each id posted once, let go when no longer listed (NPC §10.5's policy is the core's). A toast that
  // GraceUI answered full was not taken: it is posted again on the next show while it is listed (WHY§900).
  for (const surfaces::ToastBook::Call& c : toasts_.update(model.toasts)) {
    const GraceUiStatus st = api_.notice(me_, c.text, c.tone, c.key, 0);
    if (!c.text.empty() && st == GRACEUI_OK) ++counts_.toasts;
    if (!c.text.empty() && st == GRACEUI_FULL) toasts_.not_taken(c.key);
  }
  const proto::ChatBox& box = model.chat;
  if (!panels(now) || !faces()) {
    // Nothing can be drawn yet (GraceUI's warm-up, or no display): a box the model opens cannot take input.
    if (box.view == proto::BoxView::Open && !asked_) {
      asked_ = true;
      out.push_back(close_event(proto::CloseReason::NotNow, std::string(), "not_ready"));
    }
    if (box.view != proto::BoxView::Open) asked_ = false;
    if (model.choice && choice_asked_ != model.choice->id) {
      choice_asked_ = model.choice->id;
      out.emplace_back(proto::UiEvent::ChoiceClosed{model.choice->id, proto::CloseReason::NotNow, "not_ready"});
    }
    return out;
  }

  // ---- The rollback choice (MEM §9.1): its panel on the modal layer while the model holds it.
  show_choice(model, now, out);

  // ---- The lower third: 16 px above the box while the box is up (proposal 0012 §3.1), moved in place (D350).
  if (bounds_cap_ && page_.id != 0) {
    const GraceUiPanelDesc base = surfaces::page_panel(display_);
    // Clear of the portrait too, where that stands higher than a low box.
    GraceUiPanelDesc under = box_.desc;
    if (portrait_.shown) under.height = std::max(under.height, portrait_.desc.height);
    const GraceUiPanelDesc want =
        box.view != proto::BoxView::Closed && !box.unseen ? surfaces::page_clear_of(display_, base, under) : base;
    // Asked once for each place: a refusal (a defect, counted) is not asked again every frame.
    if (want.y != page_.desc.y && want.y != page_asked_y_) {
      page_asked_y_ = want.y;
      (void)resize(page_, want);
    }
  }
  std::optional<proto::PageView> lower;
  if (model.page && model.page->surface == proto::Surface::LowerThird) lower = model.page;
  lower_.update(lower, now);
  const auto acknowledged = [&] {
    if (const auto shown = lower_.submitted(now)) {
      out.emplace_back(*shown);
      ++counts_.shown;
    }
  };
  // Floating Text (O257): the page over its speaker's head where it can be read there, else here.
  const bool page_gone = lower_.empty(now);
  if (lower) {
    said_ = lower;
  } else if (page_gone) {
    said_.reset();
  }
  const bool over = ((said_ && said_->body.raw != 0) || !model.barks.empty() || over_wait_ != 0) && over_works(now);
  // With their goods up the words are at the foot: over the head they would lie across the pictures' names and tabs.
  place_.update(said_ ? &*said_ : nullptr, camera, display_, floating_, over && !goods_shown(), now,
                said_ ? floating::tall_of(tall_, said_->body) : floating::Stature{});
  if (page_seq_ != 0 && follower_ && follower_->drawn() >= page_seq_) {
    page_seq_ = 0;
    acknowledged();  // a frame of the game has shown it
  }
  const float foot = 1.0f - place_.head(now);
  if (page_gone) {
    hide(page_);
    (void)lower_.submitted(now);  // the page that left is let go
  } else if (place_.waiting() || foot <= 0.0f) {
    hide(page_);
  } else if ((lower_.moving(now) || place_.moving(now) || !page_.shown || page_.resized) && due(page_, now)) {
    page_.painter.reset(page_.desc.width, page_.desc.height, white_, 0.5f, 0.5f);
    for (const surfaces::LowerThird::Drawn& d : lower_.frame(now)) {
      surfaces::paint_page(page_.painter, faces_, display_, d.page, d.alpha * foot);
    }
    if (submit(page_, now, false)) acknowledged();
  }

  // ---- The box.
  const proto::PageView* strip_page =
      model.page && model.page->surface == proto::Surface::HistoryStrip ? &*model.page : nullptr;
  strip_.update(strip_page != nullptr ? std::optional<proto::PageView>(*strip_page) : std::nullopt, now);
  if (box.view == proto::BoxView::Closed) {
    release(&out, proto::CloseReason::Shut);  // the model closed it (danger, an ending): its draft goes back
    asked_ = false;
    hide(box_);
    show_portrait(model, now);  // gone with the box, at once
    show_beside(model, camera, now);
    last_box_.reset();
  } else {
    bool opening = false;
    // A question's box (O286) has the mouse, and any other that opened by itself leaves it to the game: where one comes
    // right after the other, input is let go and asked for anew.
    if ((holding_ || away_) && (box.question != for_question_ || box.unseen != for_unseen_)) {
      release(nullptr, std::nullopt);
      asked_ = false;
    }
    // §3.5: who hears, by name and id, and every name the box has shown; read again only when the model changed, not
    // on every frame.
    if (!last_box_ || *last_box_ != box) {
      heard_names_ = box.callout ? std::vector<std::string>() : box.heard_by;  // a call-out has one it goes to
      heard_keys_ = box.heard_keys;
      heard_keys_.resize(heard_names_.size());
      const auto know = [&](const std::string& n) {
        if (!n.empty() && std::find(known_names_.begin(), known_names_.end(), n) == known_names_.end()) {
          known_names_.push_back(n);
        }
      };
      for (const std::string& n : heard_names_) know(n);
      if (!box.callout) know(box.partner);  // a call-out's label is no one's name
      for (const proto::HistoryLine& l : box.history) {
        know(l.speaker);
        know(l.listener);
      }
    }
    max_chars_ = box.max_chars;
    max_bytes_ = box.max_bytes;
    if (box.view == proto::BoxView::Open) {
      opening = !holding_ && !asked_;
      if (opening) hands_ = surfaces::BoxHands{pressed_ != 0 && now <= pressed_ + 1000 && !pressed_by_key_};
      if ((holding_ || away_) && box.conv != box_conv_) {
        // Another conversation in the same box: a line sent moved it to another who hears. What was being typed stays,
        // after the line that waited behind that one, if any did.
        std::string line = box.draft;
        if (const std::string typed = box.callout ? std::string() : editor_.text(); !typed.empty()) {
          if (!line.empty()) line += ' ';
          line += typed;
        }
        editor_.set(line, box.max_chars, box.max_bytes);
        box_conv_ = box.conv;
      }
      if ((holding_ || away_) && box.returned != returned_) {
        // A line the core gave back, its addressee gone (§3.5): in the input again, with its note.
        returned_ = box.returned;
        editor_.set(box.returned_text, box.max_chars, box.max_bytes);
        note_ = box.returned_note;
        note_at_ = editor_.edits();
        ++address_moves_;
      }
    } else {
      release(&out, proto::CloseReason::Shut);  // the strip alone holds no input
      asked_ = false;
    }
    if (opening) {
      for_question_ = box.question;
      for_unseen_ = box.unseen;
      editor_.set(box.draft, box.max_chars, box.max_bytes);
      box_conv_ = box.conv;
      returned_ = box.returned;  // what was given back before this opening is not taken again
      note_.clear();
      dismissed_at_.reset();
      scroll_ = 0;
      history_.latest();
      // The talk key's own character is swallowed if it follows the open (NPC §5.1); the chord types nothing.
      input_.open(now, pressed_ != 0 && now <= pressed_ + 1000 && pressed_by_key_ ? talk_vk_ : 0u);
    }
    // §3.3: the tooltip after kTipMs over the same name or Reset, where the pointer is then.
    if (mouse_ && hover_.over && !hover_.tip && surfaces::has_tip(hover_.kind) && hover_since_ != kNever &&
        now >= hover_since_ + surfaces::kTipMs) {
      hover_.tip = true;
      hover_.tip_x = pointer_x_;
      hover_.tip_y = pointer_y_;
      ++hover_moves_;
    }
    // NPC §5.1, O218 (g): a line whose listener is being picked fills its dots from when the box first showed it.
    const auto picking_line = std::find_if(box.history.begin(), box.history.end(),
                                           [](const proto::HistoryLine& l) { return l.picking; });
    const bool picking = picking_line != box.history.end();
    // The Tarnished's lines sent with the pick's words, the newest last: the pick's own comes back as one more.
    const auto said_so = [&](std::size_t& newest) {
      std::size_t n = 0;
      for (std::size_t i = 0; i < box.history.size(); ++i) {
        const proto::HistoryLine& l = box.history[i];
        if (l.who == proto::HistoryLine::Who::Tarnished && !l.picking && !l.waiting && l.text == picked_text_) {
          ++n;
          newest = i;
        }
      }
      return n;
    };
    if (picking) {
      if (picking_since_ == kNever) picking_since_ = now;
      if (picked_text_ != picking_line->text) picked_text_ = picking_line->text;  // once a pick, not each frame
      std::size_t newest = SIZE_MAX;
      picked_before_ = said_so(newest);
      picked_at_ = kNever;
      picked_wait_ = kNever;
    } else if (picking_since_ != kNever) {
      // The pick ended. Once its dots showed, the name the line comes back with fades into their place; one known
      // before them shows at once. A pick that moves the box brings the line back in the new conversation, after a
      // page still up.
      picked_wait_ = now >= picking_since_ + 150 ? now + kPickedWaitMs : kNever;
      picking_since_ = kNever;
    }
    if (const std::uint8_t dots = picking ? surfaces::picking_dots(now - picking_since_) : surfaces::kPickingDots;
        dots != history_.dots) {
      history_.dots = dots;
      ++history_moves_;
    }
    std::size_t fade_line = SIZE_MAX;
    float fade = 1.0f;
    if (!picking && (picked_wait_ != kNever || picked_at_ != kNever)) {
      std::size_t found = SIZE_MAX;
      if (said_so(found) <= picked_before_) found = SIZE_MAX;  // not back yet: an older line with the same words
      if (found != SIZE_MAX && box.history[found].to == proto::HistoryLine::Who::Npc) {
        if (picked_at_ == kNever) picked_at_ = now;
        picked_wait_ = kNever;
        // A step ahead, as every fade of the box's is (NPC §10.1, T6's pace): a list is drawn until the next, at
        // most 100 ms on, so the first after the pick already shows the name most of the way in and the words most of
        // the way over, never the dots gone with nothing in their place (GraceUI's GR57).
        if (now + surfaces::kSubmitEveryMs < picked_at_ + surfaces::kPickFadeMs) {
          fade_line = found;
          fade = static_cast<float>(now - picked_at_ + surfaces::kSubmitEveryMs) /
                 static_cast<float>(surfaces::kPickFadeMs);
        } else {
          picked_at_ = kNever;  // whole: done
        }
      } else if (found != SIZE_MAX || picked_at_ != kNever || now >= picked_wait_) {
        picked_wait_ = kNever;  // back with no one ("You" alone), gone while it faded, or never back: nothing fades
        picked_at_ = kNever;
      }
    }
    if (fade_line != history_.fade_line || fade != history_.fade) {
      history_.fade_line = fade_line;
      history_.fade = fade;
      ++history_moves_;
    }
    const auto strip_frame = strip_.frame(now);
    const bool looks = look_flag() != 0 && holding_ && mouse_ && !hands_.pad;
    const bool changed = opening || !last_box_ || *last_box_ != box || editor_.edits() != box_edits_ ||
                         strip_.moving(now) || !box_.shown || history_moves_ != history_drawn_ ||
                         address_moves_ != address_drawn_ || hover_moves_ != hover_drawn_ || looks != hands_.looks;
    if (changed && (opening || due(box_, now))) {
      box_.painter.reset(box_.desc.width, box_.desc.height, white_, 0.5f, 0.5f);
      const surfaces::EditView edit = box.view == proto::BoxView::Open ? editor_.view() : surfaces::EditView{};
      surfaces::BoxHands hands = hands_;
      hands.looks = looks;
      const float strip_alpha = strip_frame.empty() ? 0.0f : strip_frame.back().alpha;
      if (box.unseen) {  // a panel shows, and holds the keys, only with something in it: one pixel, as good as clear
        painted_ = surfaces::HitMap{};
        caret_ = surfaces::Caret{};
        box_.painter.rect(0.0f, 0.0f, 1.0f, 1.0f, 0x01000000u);
      } else {
        caret_ = surfaces::paint_box(
            box_.painter, faces_, surfaces::at_size(display_, made_style_), made_style_, box, edit, strip_page,
            strip_alpha, scroll_, history_, box.view == proto::BoxView::Open ? addressing() : surfaces::Addressing{},
            &painted_, box.view == proto::BoxView::Open && mouse_ ? hover_ : surfaces::BoxHover{}, hands);
      }
      history_drawn_ = history_moves_;
      hover_drawn_ = hover_moves_;
      address_drawn_ = address_moves_;
      if (submit(box_, now, opening)) {
        last_box_ = box;
        hands_.looks = looks;
        hits_ = painted_;  // what the pointer can click is what the player sees
        box_edits_ = editor_.edits();
        if (strip_page != nullptr) {
          if (const auto shown = strip_.submitted(now)) {
            out.emplace_back(*shown);
            ++counts_.shown;
          }
        }
        caret(caret_);
      }
    }
    show_sheet(now);  // §3.6: the gear's sheet beside the box, while it is open
    show_portrait(model, now);  // O243: the picture of one without a body, beside the box
    show_beside(model, camera, now);
    if (opening) {
      asked_ = true;
      if (!box_.shown) {
        out.push_back(close_event(proto::CloseReason::NotNow, std::string(), "not_ready"));
      } else {
        // The box's own panel, shown, takes the keyboard and the pad, with the holder's events (D176), and the mouse
        // too when its talk key opened it and GraceUI has the pointer (proposal 0012 §3.7, O218 (a), amending O113):
        // GraceUI's pointer then starts at the input row's right end, never at the screen's centre. Opened by the pad
        // chord, or with a GraceUI before 0.2.139, no pointer shows and the mouse stays the game's, as before; and for a
        // call-out (NPC §9.7), whose box has nothing to click, while the world does not wait: the camera is the player's.
        // A question's box (O286) has it however it opened, its pointer on the input row: a stray click does nothing.
        const bool key = pressed_ != 0 && now <= pressed_ + 1000 && pressed_by_key_ && !box.callout;
        const bool mouse = pointer_cap_ && !box.unseen && (key || box.question);
        on_line_ = !key;
        GraceUiInputAnswer a{};
        const GraceUiStatus st = take_input(mouse, a);
        if (holding_) {
          typed_edits_ = editor_.edits();
          typed_at_ = now;
          if (!box.unseen) opened_ = Opened{pressed_, box_.last_submit};
          if (hands_.pad) ask_keyboard();  // NPC §5.6: opened by the pad's chord
        } else {
          hide(box_);
          last_box_.reset();
          if (st == GRACEUI_OK && a.answer == GRACEUI_INPUT_REFUSED) {
            a.holder[sizeof a.holder - 1] = '\0';
            out.push_back(close_event(proto::CloseReason::Refused, std::string(), std::string(a.holder)));
          } else {
            out.push_back(close_event(proto::CloseReason::NotNow, std::string(),
                                      st == GRACEUI_OK ? not_now_word(a.why) : "not_now"));
          }
        }
      }
    } else if (away_ && now >= away_ask_) {
      // The game may be in front again. While it is not, GraceUI is not ready for the box; anything else that keeps
      // input from it (its menu open, danger, a loading screen) closes the box as a lost focus did before.
      GraceUiInputAnswer a{};
      const GraceUiStatus st = take_input(away_mouse_, a);
      if (holding_) {
        away_ = false;
        if (hands_.keyboard == surfaces::BoxHands::Keyboard::Shown) {  // shut with the focus: A brings it back
          hands_.keyboard = surfaces::BoxHands::Keyboard::Unasked;
          ++address_moves_;
        }
      } else if (st == GRACEUI_OK && a.answer == GRACEUI_INPUT_NOT_NOW && a.why == GRACEUI_NOT_NOW_NOT_READY) {
        away_ask_ = now + kAwayAskMs;
      } else {
        away_ = false;
        out.push_back(close_event(proto::CloseReason::FocusLost, editor_.text()));
      }
    }
  }

  // A line being written keeps its box open: told at most every 10 s, the last change with it.
  if (holding_ && editor_.edits() != typed_edits_ && now >= typed_at_ + kTypedMs) {
    typed_edits_ = editor_.edits();
    typed_at_ = now;
    out.emplace_back(proto::UiEvent::Typing{});
  }

  // ---- The hint and its marker (not while the box is open), and while the screen beside somebody has the mouse, that
  // the right button turns the camera (the owner, 2027-01-02); an open box says that in its own row of keys.
  surfaces::HintLine line;
  if (model.hint && box.view != proto::BoxView::Open) {
    line.talk = model.hint;
    line.key = key_words_;
    // Beside the talk key the one that shows their menu, for somebody who has one and nobody else (the owner).
    if (stand_ != nullptr && beside_when_ != beside::When::Never && model.person && !model.person->covered &&
        model.person->body == model.hint->target) {
      line.menu = surfaces::MenuKey{menu_words_, menu_up_};
    }
  }
  line.looks = look_flag() != 0 && !holding_ && box.view != proto::BoxView::Open &&
               (beside_wants_ & GRACEUI_WANT_MOUSE) != 0;
  if (line.talk || line.looks) {
    if ((last_hint_ != line || !hint_.shown) && due(hint_, now)) {
      hint_.painter.reset(hint_.desc.width, hint_.desc.height, white_, 0.5f, 0.5f);
      surfaces::paint_hint(hint_.painter, faces_, display_, line);
      if (submit(hint_, now, false)) last_hint_ = std::move(line);
    }
  } else {
    hide(hint_);
    last_hint_.reset();
  }

  // ---- The own-initiative lines: the feed and the labels (barks.hpp).
  show_barks(model, camera, now, out);
  show_over(now);
  return out;
}

}  // namespace en::overlay
