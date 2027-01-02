// en-overlay's connection to GraceUI (overlay.hpp), Windows only.
#include "en/overlay/overlay.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "en/proto/graceui_pin.hpp"
#include "imgui.h"

namespace en::overlay {

namespace {

namespace pin = en::proto::graceui_pin;

ImVec4 colour(const std::array<std::uint8_t, 3>& c) {
  return ImVec4(static_cast<float>(c[0]) / 255.0f, static_cast<float>(c[1]) / 255.0f,
                static_cast<float>(c[2]) / 255.0f, 1.0f);
}

// After the first line about GraceUI's refusals, at most one a minute: well within the log's 8 a second.
constexpr std::uint64_t kRefusedLogEveryMs = 60000;

// A status as GraceUI's log line names it: graceui.h's names, lower case.
const char* status_word(GraceUiStatus s) noexcept {
  switch (s) {
    case GRACEUI_OK: return "ok";
    case GRACEUI_TOO_OLD: return "too_old";
    case GRACEUI_DUPLICATE_ID: return "duplicate_id";
    case GRACEUI_INACTIVE: return "inactive";
    case GRACEUI_REFUSED: return "refused";
    case GRACEUI_NOT_CONNECTED: return "not_connected";
    case GRACEUI_NOT_YET: return "not_yet";
    case GRACEUI_FULL: return "full";
    case GRACEUI_FAULT: return "fault";
    case GRACEUI_TOO_LATE: return "too_late";
    case GRACEUI_UNBOUND: return "unbound";
    default: return "other";
  }
}

std::uint32_t packed(const std::array<std::uint16_t, 3>& v) noexcept {
  return GRACEUI_VERSION_PACK(v[0], v[1], v[2]);
}

}  // namespace

Found find(std::uint32_t timeout_ms) noexcept {
  Found f;
  GraceUiSysFound sys{};
  sys.size = sizeof sys;
  const ULONGLONG start = GetTickCount64();
  // GraceUI's own rule for "not installed" (D164): the look ends at the first that finds nothing answering, no module
  // named graceui.dll and no GraceUI\graceui.dll in the game's folder.
  const GraceUiApi1* table = graceui_sys_find(GRACEUI_SYS_LOAD | GRACEUI_SYS_STOP_IF_ABSENT, timeout_ms, &sys);
  if (table != nullptr) f.api = graceui::Api(table);
  f.how = f.api ? sys.how : 0;
  f.attempts = sys.attempts;
  f.version = f.api ? sys.version : 0;
  f.installed = sys.installed != 0;  // graceui-sys's own word, set on its by-name look too since GraceUI c781a85 (D170)
  f.ms = GetTickCount64() - start;
  return f;
}

const char* to_string(Outcome o) noexcept {
  switch (o) {
    case Outcome::Connected: return "connected";
    case Outcome::NoticesOnly: return "notices_only";
    case Outcome::Absent: return "absent";
    case Outcome::TooOld: return "too_old";
    case Outcome::DuplicateId: return "duplicate_id";
    case Outcome::Inactive: return "inactive";
    case Outcome::Refused: return "refused";
    case Outcome::NotYet: return "not_yet";
  }
  return "absent";
}

Overlay::Overlay(const graceui::Api& api, GraceUiConsumer me, bool notices_only, std::uint32_t version)
    : api_(api), me_(me), notices_only_(notices_only), graceui_version_(version) {}

Overlay::~Overlay() {
  if (imgui_ != nullptr) ImGui::DestroyContext(imgui_);
}

Overlay* Overlay::connect(const graceui::Api& api, const Options& options, Report& report) {
  report = Report{};
  if (!api) return nullptr;
  report.graceui_version = api.version();
  // The caps EldenNet uses (D138): notices for the banner and the badge, world-state as a provider, hotkeys for F11 and
  // the Mark with their bindings read again when the player changes them (D210), for the view panels and textures (its
  // atlas), pages for its space (D169), and for the conversation's surfaces their faces, the input with its holder's
  // events, the display, the pad chord, the wait handle, what pressed a hotkey, Plain text, panels moved in place, the
  // box's pointer, its sheet's link to its settings' page, the two keys paused where nobody can be talked with and the
  // text over people's heads drawn in every frame (D176, D180, D204, D212, D243, D268, D350, D374, D375, D280, D259);
  // the game's own list answered for the player, and its talk opened, in a build that does it (D530): these two names
  // have the player find EldenNet on GraceUI's page that allows it, and say which keys; a good bought or sold for them
  // on the game's page likewise (D556); GraceUI's log for a few lines of its own (D323). GraceUI refuses a list longer
  // than GRACEUI_CAPS_MAX, so each name stands once, and four small additions to what is named already go unsaid:
  // panel-bounds, hotkey-pause, hotkey-release and list-pictures.
  std::string caps;
  if (options.steps_only) {  // a read round's list of steps: what it is drawn with, and nothing more
    caps = "log panels textures faces display wake plain-text panel-bounds on-present";
  } else {
    caps = "notices world-state hotkeys hotkey-bindings log";
    if (options.view || options.surfaces) caps += " panels textures";
    if (options.space_views != 0) caps += " pages browser-view";
    if (options.closed) caps += " tiles";
    if (options.closed || options.surfaces) caps += " wake";
    if (options.surfaces) {
      caps += " faces input holder-events display pad-chords hotkey-by plain-text pointer open-page on-present world-panels "
              "list-panels";
      if (options.does.answers) caps += " list-taps tap-talk";
      if (options.does.answers && options.does.buys) caps += " tap-goods";
    }
  }
  graceui::Mod mod;
  mod.id = kId;
  mod.name = kName;
  mod.version = packed(options.version);
  mod.floor = packed(pin::kFloor);
  mod.caps = caps;
  GraceUiConnectAnswer answer{};
  report.status = api.connect(mod, answer);
  report.reason = answer.reason;
  if (answer.graceui_version != 0) report.graceui_version = answer.graceui_version;
  report.floor = answer.floor;
  switch (report.status) {
    case GRACEUI_OK: report.outcome = Outcome::Connected; break;
    case GRACEUI_INACTIVE:
      report.outcome = answer.reason == GRACEUI_INACTIVE_ANTI_CHEAT && answer.consumer != 0 ? Outcome::NoticesOnly
                                                                                            : Outcome::Inactive;
      break;
    case GRACEUI_TOO_OLD: report.outcome = Outcome::TooOld; break;
    case GRACEUI_DUPLICATE_ID: report.outcome = Outcome::DuplicateId; break;
    case GRACEUI_NOT_YET: report.outcome = Outcome::NotYet; break;
    default: report.outcome = Outcome::Refused; break;
  }
  if (!usable(report.outcome)) return nullptr;
  auto* o = new Overlay(api, answer.consumer, report.outcome == Outcome::NoticesOnly, report.graceui_version);
  o->caps_menu_key_ = api.has_cap(GRACEUI_CAP_NOTICE_KEYS);  // D393, ABI 1.21: a notice's, the notice-only mode's too
  if (o->notices_only_) {
    report.view = options.view ? "no_caps" : "off";
    return o;  // in the notice-only mode nothing but notices works (D88)
  }
  if (options.steps_only) {
    o->caps_log_ = api.has_cap(GRACEUI_CAP_LOG) && GRACEUI_API1_COVERS(api.table(), log);
    o->steps_only_ = true;
    o->surfaces_ = Surfaces::make_steps(api, o->me_, options.fonts, answer, report.surfaces);
    o->log_connect(options, report);
    return o;
  }
  o->caps_world_ = api.has_cap(GRACEUI_CAP_WORLD_STATE);
  o->caps_hotkeys_ = api.has_cap(GRACEUI_CAP_HOTKEYS);
  report.world = o->caps_world_;
  report.hotkeys = o->caps_hotkeys_;
  if (options.view) {
    const char* why = "ready";
    (void)o->make_view(why);
    report.view = why;
  }
  o->taps_ = options.surfaces && options.does.answers;
  if (options.surfaces) o->surfaces_ = Surfaces::make(api, o->me_, options.fonts, answer, report.surfaces);
  if (options.mark) {
    const GraceUiStatus mark = o->register_mark();  // GRACEUI_UNBOUND: registered, Pause taken first (D164)
    report.mark = o->mark_registered();
    report.mark_bound = mark == GRACEUI_OK;
  }
  // EldenNet's space, once, after connect (§23 item 1): its page data and settings description as the protocol's JSON,
  // at its release's increment (D173). A refusal leaves the rest of the connection as it is.
  if (options.space_views != 0 && api.has_cap(GRACEUI_CAP_PAGES)) {
    const Described ours = described(options.closed, options.does);
    report.pages = api.register_pages(o->me_, options.space_views, packed(options.version), ours.pages, ours.settings,
                                      kIncrement);
    o->pages_ = report.pages == GRACEUI_OK;
  }
  o->caps_served_ = api.has_cap(GRACEUI_CAP_BROWSER_VIEW) && GRACEUI_API1_COVERS(api.table(), browser_view) &&
                    GRACEUI_API1_COVERS(api.table(), stop_serving);  // D408, ABI 1.22
  // With the game closed there are no surfaces to hold GraceUI's wait handle (D212).
  if (options.closed && api.has_cap(GRACEUI_CAP_WAKE) && GRACEUI_API1_COVERS(api.table(), wake_event)) {
    void* event = nullptr;
    if (api.table()->wake_event(o->me_, &event) == GRACEUI_OK) o->wake_ = event;
  }
  o->caps_files_ = api.has_cap(GRACEUI_CAP_FILES) && GRACEUI_API1_COVERS(api.table(), answer_file);  // D464, ABI 1.24
  o->caps_log_ = api.has_cap(GRACEUI_CAP_LOG) && GRACEUI_API1_COVERS(api.table(), log);  // D323, ABI 1.14
  // The journey's pictures (D369, ABI 1.17): only where step polls, which alone takes a capture's end.
  o->caps_pictures_ = !o->notices_only_ && o->caps_hotkeys_ && api.has_cap(GRACEUI_CAP_PICTURES) &&
                      GRACEUI_API1_COVERS(api.table(), capture) && GRACEUI_API1_COVERS(api.table(), forget_pictures);
  o->caps_portraits_ = o->caps_pictures_ && o->surfaces_ && api.has_cap(GRACEUI_CAP_PANEL_PICTURE) &&
                       GRACEUI_API1_COVERS(api.table(), show_picture);  // the portrait beside the box (O243)
  o->log_connect(options, report);
  return o;
}

// The lines that belong beside GraceUI's own about EldenNet (S13.2.l), in fixed words: what connect made of each part
// asked for, a hotkey another mod took first, and the faces, after EldenNet's own version, which GraceUI's line about
// the connection can only give as three numbers (O263). Five lines at most, well within GraceUI's 32 at once.
void Overlay::log_connect(const Options& options, const Report& report) {
  if (!caps_log_) return;
  if (!options.label.empty()) (void)grace_log(GRACEUI_LOG_INFO, "EldenNet " + std::string(options.label));
  std::string line = "connected";
  const char* sep = ": ";
  bool warn = false;
  const auto part = [&](std::string_view p, bool fine) {
    line += sep;
    line += p;
    sep = ", ";
    warn = warn || !fine;
  };
  if (options.space_views != 0) {
    part(report.pages == GRACEUI_OK ? std::string("pages registered")
                                    : std::string("pages not registered (") + status_word(report.pages) + ")",
         report.pages == GRACEUI_OK);
  }
  const SurfacesReport& sr = report.surfaces;
  const bool surfaces_ready = std::string_view(sr.state) == "ready";
  if (options.steps_only) {
    part(surfaces_ready ? std::string("the list of steps alone") : std::string("no list of steps (") + sr.state + ")",
         surfaces_ready);
    (void)grace_log(warn ? GRACEUI_LOG_WARNING : GRACEUI_LOG_INFO, line);
    return;
  }
  if (options.surfaces) {
    part(surfaces_ready ? std::string("conversation ready") : std::string("conversation not made (") + sr.state + ")",
         surfaces_ready);
  }
  const std::string_view view = report.view;
  if (options.view) {
    part(view == "ready"     ? std::string("debug view ready")
         : view == "unbound" ? std::string("debug view made")
                             : std::string("debug view not made (") + report.view + ")",
         view == "ready" || view == "unbound");
  }
  (void)grace_log(warn ? GRACEUI_LOG_WARNING : GRACEUI_LOG_INFO, line);
  if (options.view && view == "unbound") {
    (void)grace_log(GRACEUI_LOG_WARNING,
                    "the debug view's hotkey (F11) is unbound: another mod or the menu took it first, so nothing opens "
                    "the view until it is bound");
  }
  if (!options.surfaces || !surfaces_ready) return;
  if (std::string_view(sr.talk) == "unbound") {
    (void)grace_log(GRACEUI_LOG_WARNING, std::string_view(sr.chord) == "asked"
                                             ? "the talk hotkey is unbound: another mod took its key first; the pad "
                                               "chord still opens the conversation"
                                             : "the talk hotkey is unbound: another mod took its key first, so nothing "
                                               "opens the conversation until it is bound");
  }
  std::string faces = "faces: " + std::to_string(sr.faces) + " of EldenNet's registered (" +
                      surfaces::to_string(sr.type) + (sr.italic ? ", with the italic)" : ")");
  if (sr.faces == 0) {
    faces = std::string("faces: none of EldenNet's registered (") + status_word(sr.face_status) +
            "), so GraceUI's own face draws the conversation";
  } else if (sr.face_status != GRACEUI_OK) {
    faces += std::string(", the last refused (") + status_word(sr.face_status) + "): GraceUI's own face stands in";
  }
  (void)grace_log(sr.faces != 0 && sr.face_status == GRACEUI_OK ? GRACEUI_LOG_INFO : GRACEUI_LOG_WARNING, faces);
}

void Overlay::log_refused(std::uint64_t now_ms) {
  if (!caps_log_) return;
  const std::uint64_t n = view_refused_ + (surfaces_ ? surfaces_->counts().refused : 0);
  if (n == refused_logged_) return;
  if (refused_logged_once_ && now_ms < refused_logged_at_ + kRefusedLogEveryMs) return;
  const std::string line = "GraceUI refused " + std::to_string(n) +
                           (n == 1 ? " of EldenNet's draw lists or panel calls this session"
                                   : " of EldenNet's draw lists and panel calls this session");
  if (grace_log(GRACEUI_LOG_WARNING, line) == GRACEUI_FULL) return;  // dropped: tried again at the next step
  refused_logged_ = n;
  refused_logged_at_ = now_ms;
  refused_logged_once_ = true;
}

GraceUiStatus Overlay::grace_log(std::uint32_t level, std::string_view text) noexcept {
  if (lost_) return GRACEUI_NOT_CONNECTED;
  if (!caps_log_ || notices_only_) return GRACEUI_NOT_YET;
  const GraceUiStatus status = api_.table()->log(me_, level, text.data(), text.size());
  if (status == GRACEUI_NOT_CONNECTED) lost_ = true;
  return status;
}

// The view (D156): its own Dear ImGui, headless, its atlas registered as a texture before any submit, a hidden panel,
// then F11. A step that fails leaves the view off and the connection as it is.
bool Overlay::make_view(const char*& why) {
  if (!caps_hotkeys_ || !api_.has_cap(GRACEUI_CAP_PANELS) || !api_.has_cap(GRACEUI_CAP_TEXTURES)) {
    why = "no_caps";
    return false;
  }
  imgui_ = ImGui::CreateContext();
  ImGui::SetCurrentContext(imgui_);
  ImGuiIO& io = ImGui::GetIO();
  graceui::imgui::prepare(io);
  io.Fonts->AddFontDefaultBitmap();
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 0.0f;
  style.WindowBorderSize = 0.0f;
  style.WindowPadding = ImVec2(10.0f, 8.0f);
  style.ItemSpacing = ImVec2(6.0f, 3.0f);
  if (graceui::imgui::register_atlas(api_, me_, io) == 0) {
    why = "atlas";
    return false;
  }
  GraceUiPanelDesc desc{};
  desc.size = sizeof desc;
  desc.layer = GRACEUI_LAYER_PANEL;
  desc.anchor = GRACEUI_ANCHOR_TOP_LEFT;
  desc.x = kViewX;
  desc.y = kViewY;
  desc.width = kViewWidth;
  desc.height = kViewHeight;
  std::uint64_t panel = 0;
  if (api_.create_panel(me_, desc, panel) != GRACEUI_OK) {
    why = "panel";
    return false;
  }
  std::uint32_t hotkey = 0;
  const GraceUiStatus status =
      api_.register_hotkey(me_, kActionView, "Open EldenNet's debug view", kKeyF11, 0, hotkey);
  if ((status != GRACEUI_OK && status != GRACEUI_UNBOUND) || hotkey == 0) {
    why = "hotkey";
    return false;
  }
  // Unbound (D164): F11 was taken first, by another mod's hotkey or the menu key. The view is made all the same and
  // keeps its hotkey's id, so a binding the player makes later opens it; until then nothing does.
  panel_ = panel;
  view_hotkey_ = hotkey;
  view_bound_ = status == GRACEUI_OK;
  why = view_bound_ ? "ready" : "unbound";
  return true;
}

void Overlay::rebound(std::uint32_t hotkey) noexcept {
  if (hotkey == 0 || (hotkey != view_hotkey_ && hotkey != mark_hotkey_)) return;
  const GraceUiApi1* t = api_.table();
  if (!api_.has_cap(GRACEUI_CAP_HOTKEY_BINDINGS) || !GRACEUI_API1_COVERS(t, describe_hotkey)) return;
  GraceUiHotkeyBinding b{};
  b.size = sizeof b;
  if (t->describe_hotkey(me_, hotkey, &b) != GRACEUI_OK) return;
  const bool bound = b.bound != 0;  // its key, its chord or both
  if (hotkey == view_hotkey_) view_bound_ = bound;
  if (hotkey == mark_hotkey_) mark_bound_ = bound;
}

GraceUiStatus Overlay::register_mark() noexcept {
  if (mark_hotkey_ != 0) return mark_bound_ ? GRACEUI_OK : GRACEUI_UNBOUND;
  if (notices_only_ || !caps_hotkeys_) return GRACEUI_NOT_YET;
  std::uint32_t id = 0;
  const GraceUiStatus status = api_.register_hotkey(me_, kActionMark, "Mark (development)", kKeyPause, 0, id);
  if ((status == GRACEUI_OK || status == GRACEUI_UNBOUND) && id != 0) {
    mark_hotkey_ = id;
    mark_bound_ = status == GRACEUI_OK;
  }
  return status;
}

GraceUiStatus Overlay::notice(std::uint32_t key, std::string_view text, std::uint32_t tone,
                              std::array<char, GRACEUI_NOTICE_TEXT_MAX>& shown, std::uint32_t& shown_length) noexcept {
  if (lost_) return GRACEUI_NOT_CONNECTED;
  const std::size_t n = surfaces::utf8_fit(text, GRACEUI_NOTICE_TEXT_MAX);  // cut on a character's start
  if (n == shown_length && (n == 0 || std::memcmp(text.data(), shown.data(), n) == 0)) return GRACEUI_OK;
  const GraceUiStatus status = api_.notice(me_, text.substr(0, n), tone, key, 0);
  if (status == GRACEUI_OK) {
    std::memcpy(shown.data(), text.data(), n);
    shown_length = static_cast<std::uint32_t>(n);
  } else if (status == GRACEUI_NOT_CONNECTED) {
    lost_ = true;
  }
  return status;
}

GraceUiStatus Overlay::banner(std::string_view text, std::uint32_t tone) noexcept {
  return notice(kBannerKey, text, tone, banner_, banner_length_);
}

GraceUiStatus Overlay::badge(std::string_view text) noexcept {
  return notice(kBadgeKey, text, GRACEUI_TONE_NORMAL, badge_, badge_length_);
}

GraceUiStatus Overlay::note(std::uint32_t key, std::string_view text, std::uint32_t duration_ms) noexcept {
  if (lost_) return GRACEUI_NOT_CONNECTED;
  const std::size_t n = surfaces::utf8_fit(text, GRACEUI_NOTICE_TEXT_MAX);
  const GraceUiStatus status = api_.notice(me_, text.substr(0, n), GRACEUI_TONE_WARNING, key, duration_ms);
  if (status == GRACEUI_NOT_CONNECTED) lost_ = true;
  return status;
}

GraceUiStatus Overlay::world(std::uint32_t flags) noexcept {
  if (lost_ || notices_only_ || !caps_world_) return GRACEUI_NOT_YET;
  if (world_sent_ && flags == world_) return GRACEUI_OK;
  const GraceUiStatus status = api_.set_world_state(me_, flags);
  if (status == GRACEUI_OK) {
    world_ = flags;
    world_sent_ = true;
  } else if (status == GRACEUI_NOT_CONNECTED || status == GRACEUI_INACTIVE) {
    lost_ = true;
  }
  return status;
}

// One frame of the view, in the panel's own pixels (D137, D156): a window filling the panel, the ribbon on its first
// line (PAGES SP8), headings in gold and the rest in ink, each event's line after a square of its source's colour.
bool Overlay::build(const ViewStatus& status) {
  ImGui::SetCurrentContext(imgui_);
  view_lines(status, lines_);
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = ImVec2(kViewWidth, kViewHeight);
  io.DeltaTime = 0.1f;  // T6's frames, about ten a second
  ImGui::NewFrame();
  ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
  ImGui::SetNextWindowSize(ImVec2(kViewWidth, kViewHeight));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, colour(kViewGround));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, kViewLineGap));
  ImGui::Begin("eldennet-debug-view", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
  const ImVec4 gold(0.86f, 0.74f, 0.45f, 1.0f);
  const ImVec4 ink(0.93f, 0.92f, 0.89f, 1.0f);
  for (std::size_t i = 0; i < lines_.size(); ++i) {
    const ViewLine& l = lines_[i];
    if (i == 0) {
      // The ribbon: a band across the panel behind the first line.
      const ImVec2 at = ImGui::GetCursorScreenPos();
      const float h = ImGui::GetTextLineHeight();
      ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0.0f, at.y - 2.0f), ImVec2(kViewWidth, at.y + h + 2.0f),
                                                ImGui::GetColorU32(colour(kViewRibbon)));
    }
    if (l.marked) {
      const ImVec2 at = ImGui::GetCursorScreenPos();
      ImGui::GetWindowDrawList()->AddRectFilled(
          ImVec2(kViewMarkX, at.y + kViewMarkY), ImVec2(kViewMarkX + kViewMarkSize, at.y + kViewMarkY + kViewMarkSize),
          ImGui::GetColorU32(colour(kViewMarks[static_cast<std::size_t>(l.from) % kViewMarks.size()])));
    }
    ImGui::PushStyleColor(ImGuiCol_Text, l.heading ? gold : ink);
    ImGui::TextUnformatted(l.text.data());
    ImGui::PopStyleColor();
  }
  ImGui::End();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  ImGui::Render();
  return list_.build(*ImGui::GetDrawData(), kViewWidth, kViewHeight);
}

GraceUiStatus Overlay::poll_file(GraceUiEvent& event, std::vector<std::uint8_t>& file) noexcept {
  const std::uint64_t length = event.file_length;
  if (length == 0 || length > GRACEUI_UPLOAD_MAX) return GRACEUI_FULL;
  try {
    file.resize(static_cast<std::size_t>(length));
  } catch (...) {
    return GRACEUI_FULL;  // no room: GraceUI answers the command once its time is up
  }
  event = GraceUiEvent{};
  event.size = sizeof event;
  event.frame = frame_.data();
  event.frame_capacity = frame_.size();
  event.file = file.data();
  event.file_capacity = file.size();
  return api_.table()->poll(me_, &event);
}

Overlay::Step Overlay::step(const ViewStatus& status, Space* space, const SpaceFacts* facts, std::uint64_t now_ms) {
  Step out;
  if (lost_) {
    // Gone since the last step (a notice, the log or the world state answered so): the holders' close, once.
    if (surfaces_) surfaces_->lost(out.ui);
    out.lost = true;
    return out;
  }
  log_refused(now_ms);  // the last step's and show's refusals, in GraceUI's log
  // Nothing to poll: no hotkey and no space, and no list of steps, which waits for the display.
  if (notices_only_ || (!caps_hotkeys_ && !pages_ && !steps_only_)) return out;
  GraceUiEvent event{};
  GraceUiStatus polled = GRACEUI_OK;
  if (surfaces_) surfaces_->begin_events();
  bool toggle = false;
  const bool serving = pages_ && space != nullptr && facts != nullptr;
  // With a buffer for a space's event's frame (§23 item 2): GRACEUI_FRAME_FROM_PAGE_MAX bytes always suffice.
  std::vector<std::uint8_t> file;  // the player's, with a command that has one
  while (true) {
    file.clear();
    polled = api_.poll(me_, event, frame_.data(), frame_.size());
    if (polled == GRACEUI_FULL && event.file_length > 0) polled = poll_file(event, file);
    if (polled != GRACEUI_OK || event.kind == GRACEUI_EVENT_NONE) break;
    // The surfaces' first: their hotkeys (talk, skip), the box's holder events, the display, a hotkey changed.
    if (surfaces_ && surfaces_->take(event, now_ms, out.ui)) continue;
    const std::string_view frame(frame_.data(), event.frame_length <= frame_.size() ? event.frame_length : 0);
    if (event.kind == GRACEUI_EVENT_WATCHED || event.kind == GRACEUI_EVENT_UNWATCHED) {
      if (!serving) continue;
      if (event.kind == GRACEUI_EVENT_WATCHED) {
        space->watched(frame);
      } else {
        space->unwatched(frame);
      }
      continue;
    }
    if (event.kind == GRACEUI_EVENT_COMMAND) {
      // Every command answered exactly once (§23 item 4): through the space's one command path, at once, or later for
      // the profile editor's, which the space hands to the DLL (an empty result: answer_later sends it); with no space
      // to answer it (a defect), `internal`.
      const std::string result =
          serving ? space->command(frame, *facts, event.reply, event.file_length > 0 ? &file : nullptr)
                  : std::string(R"({"v":1,"t":"result","space":"eldennet","id":0,"error":"internal"})");
      // The frame's bytes overwritten: a row's key (providers.key, D194) is in no buffer of ours after its command.
      std::fill(frame_.begin(), frame_.begin() + static_cast<std::ptrdiff_t>(frame.size()), '\0');
      std::fill(file.begin(), file.end(), std::uint8_t{0});  // and a file nobody took
      ++out.commands;
      if (result.empty()) continue;
      const GraceUiStatus answered = api_.answer(me_, event.reply, result);
      if (answered != GRACEUI_OK) out.page_refused = answered;
      continue;
    }
    if (event.kind == GRACEUI_EVENT_TILE) {  // a map's (D298): answered now, or by answer_tile once the DLL has it
      const Space::TileGiven given = serving ? space->tile(frame, *facts, event.reply) : Space::TileGiven::None;
      if (given == Space::TileGiven::Later) continue;
      const GraceUiStatus answered = api_.answer_tile(
          me_, event.reply, given == Space::TileGiven::Stale ? GRACEUI_TILE_STALE : GRACEUI_TILE_NONE);
      if (answered != GRACEUI_OK && answered != GRACEUI_TOO_LATE) out.page_refused = answered;
      continue;
    }
    if (event.kind == GRACEUI_EVENT_HOTKEY_CHANGED) {
      rebound(event.hotkey_id);  // the view's or the Mark's, bound or unbound on GraceUI's Hotkeys page (D210)
      continue;
    }
    if (event.kind == GRACEUI_EVENT_CAPTURED) {  // a capture's end (D369): the DLL's pictures.hpp takes it
      out.captured.push_back(Step::Captured{event.ticket, event.capture_status, event.picture_width,
                                            event.picture_height});
      continue;
    }
    if (event.kind == GRACEUI_EVENT_TAP) {  // one of the taps in the game's list (D530): line_taps.hpp takes it
      out.tapped.push_back(Step::Tapped{event.ticket, event.tap_end});
      continue;
    }
    if (event.kind == GRACEUI_EVENT_PICTURE) {  // the portrait's (D434): drawn once ready, and not without it
      if (surfaces_ && !portrait_key_.empty()) {
        surfaces_->portrait(event.picture_status == GRACEUI_PICTURE_READY ? portrait_id_ : 0);
      }
      out.portrait = event.picture_status;
      continue;
    }
    // Every other kind but a hotkey's is passed over, whatever it is: the display's (GRACEUI_EVENT_DISPLAY, after
    // warm-up and each change, D180), a holder's and any later kind alike. Polling goes on until nothing waits.
    if (event.kind != GRACEUI_EVENT_HOTKEY) continue;
    if (event.hotkey_id != 0 && event.hotkey_id == view_hotkey_) {
      out.view_presses += event.count;
      if ((event.count & 1u) != 0) toggle = !toggle;
    } else if (event.hotkey_id != 0 && event.hotkey_id == mark_hotkey_) {
      out.marks += event.count;
    }
  }
  if (polled == GRACEUI_NOT_CONNECTED || polled == GRACEUI_INACTIVE) {
    // GraceUI went away or inactive (its render lost mid-session, D88): it ended any holder of ours, but that end can
    // never be polled now, so the core is told here that the box or the choice closed (Grace's ABI review, point 5).
    lost_ = true;
    if (surfaces_) surfaces_->lost(out.ui);
    out.lost = true;
    return out;
  }
  // What the space has for its watched topics (§23 item 3): nothing for a topic no view watches. The answers made since
  // the last step go first, so that a save's answer comes before its member's new state.
  if (serving) {
    if (const std::optional<FileAnswer> file = space->take_file_answer()) {
      if (const GraceUiStatus answered = answer_file(*file); answered != GRACEUI_OK) out.page_refused = answered;
    }
    for (auto& [reply, frame] : space->take_answers()) {
      const GraceUiStatus answered = api_.answer(me_, reply, frame);
      if (answered != GRACEUI_OK) out.page_refused = answered;
    }
    frames_.clear();
    space->collect(*facts, now_ms, frames_);
    for (const std::string& f : frames_) {
      const GraceUiStatus published = api_.publish(me_, f);
      if (published == GRACEUI_OK) {
        ++out.published;
      } else {
        out.page_refused = published;
        out.refused_topic = topic_of(f);
        out.refused_bytes = f.size();
      }
    }
  }
  if (toggle && view_ready()) {
    if (!open_) {
      // To open: one list submitted first, then the panel shown, so it never shows empty (§18 item 3).
      if (build(status)) {
        const GraceUiStatus s = api_.submit(me_, panel_, list_.view());
        if (s != GRACEUI_OK) refused(out, s);
      }
      const GraceUiStatus shown = api_.show_panel(me_, panel_);
      if (shown == GRACEUI_OK) {
        open_ = true;
      } else {
        refused(out, shown);
      }
    } else {
      const GraceUiStatus hidden = api_.hide_panel(me_, panel_);
      if (hidden != GRACEUI_OK) refused(out, hidden);
      open_ = false;
    }
    return out;
  }
  if (open_ && build(status) && !list_.empty()) {
    const GraceUiStatus s = api_.submit(me_, panel_, list_.view());
    if (s != GRACEUI_OK) refused(out, s);
  }
  return out;
}

std::vector<proto::UiEvent> Overlay::show(const proto::UiModel& model, std::uint64_t now_ms,
                                          const barks::Camera& camera) {
  if (lost_ || notices_only_ || !surfaces_) return {};
  std::vector<proto::UiEvent> out = surfaces_->show(model, now_ms, camera);
  follow_portrait(model.chat);
  return out;
}

void Overlay::follow_portrait(const proto::ChatBox& box) {
  if (!portraits()) return;
  const std::uint32_t side = box.portrait.empty() ? 0 : surfaces_->portrait_px();  // 0: no place for one now
  const std::string key = side == 0 ? std::string() : Portraits::key(box.portrait_journey, box.portrait);
  if (key == portrait_key_ && side == portrait_side_) return;
  portrait_key_ = key;
  portrait_side_ = side;
  surfaces_->portrait(0);  // the one before goes at once (D434); the new one is drawn once its event says so
  GraceUiPictureRequest request{};
  request.size = sizeof request;
  request.longest_side = side;
  request.key = key.data();
  request.key_length = key.size();
  std::uint64_t id = 0;
  // Refused, or as many mods as GraceUI serves at once show one: the talk goes on without it, and it is asked again
  // with the next box.
  if (api_.table()->show_picture(me_, &request, &id) == GRACEUI_OK && id != 0) portrait_id_ = id;
}

GraceUiStatus Overlay::answer_file(const FileAnswer& a) noexcept {
  if (caps_files_) {
    GraceUiFile file{};
    file.size = sizeof file;
    file.name = a.name.data();
    file.name_length = a.name.size();
    file.bytes = a.bytes.data();
    file.length = a.bytes.size();
    const GraceUiStatus given =
        api_.table()->answer_file(me_, a.reply, a.frame.data(), a.frame.size(), &file);  // it copies the bytes
    // Refused, the command still waits for a word (D464); any other end means that nobody waits any more.
    if (given != GRACEUI_REFUSED) return given;
  }
  return api_.answer(me_, a.reply, a.refused);
}

std::uint32_t Overlay::answer_later(Space& space) {
  std::uint32_t n = 0;
  if (const std::optional<FileAnswer> file = space.take_file_answer(); file && !lost_ && pages_) {
    if (answer_file(*file) == GRACEUI_OK) ++n;
  }
  for (auto& [reply, frame] : space.take_answers()) {
    if (lost_ || !pages_) continue;  // GraceUI has gone, or the space was never registered: nobody waits for these
    if (api_.answer(me_, reply, frame) == GRACEUI_OK) ++n;
  }
  return n;
}

bool Overlay::answer_tile(std::uint64_t reply, std::span<const std::uint8_t> pixels) noexcept {
  if (lost_ || !pages_) return false;
  if (pixels.size() != GRACEUI_TILE_IMAGE_LENGTH) return api_.answer_tile(me_, reply, GRACEUI_TILE_NONE) == GRACEUI_OK;
  return api_.answer_tile(me_, reply, GRACEUI_TILE_BYTES, pixels.data(), pixels.size()) == GRACEUI_OK;
}

void Overlay::fault() noexcept {
  if (surfaces_) surfaces_->fault();
}

bool Overlay::pictures() const noexcept { return caps_pictures_ && !lost_; }

GraceUiStatus Overlay::capture(std::string_view key, const std::optional<Crop>& crop, std::uint64_t& ticket,
                               bool panel) noexcept {
  ticket = 0;
  if (!pictures()) return GRACEUI_NOT_YET;
  GraceUiCaptureRequest request{};
  request.size = sizeof request;
  request.flags = 0;  // the whole frame, unless a crop frames the moment's character (WHY§1164)
  if (crop) {
    request.flags = GRACEUI_CAPTURE_CROP;
    request.crop_x = crop->x;
    request.crop_y = crop->y;
    request.crop_w = crop->w;
    request.crop_h = crop->h;
  }
  if (panel && portraits()) request.flags |= GRACEUI_CAPTURE_PANEL;
  request.key = key.data();
  request.key_length = key.size();
  return api_.table()->capture(me_, &request, &ticket);
}

GraceUiStatus Overlay::tap_list(std::uint32_t action, std::uint32_t key, GraceUiTapAnswer& answer,
                                bool on_goods) noexcept {
  answer = GraceUiTapAnswer{};
  if (!taps_ || lost_) return GRACEUI_NOT_YET;
  if (!on_goods) return api_.tap_list(me_, action, key, answer);
#ifdef GRACEUI_TAP_ON_GOODS
  return api_.tap_goods(me_, action, key, answer);
#else
  return GRACEUI_NOT_YET;  // (a header before 0.2.206 has no word for it)
#endif
}

GraceUiStatus Overlay::hold_back_player(GraceUiTapAnswer& answer) noexcept {
  answer = GraceUiTapAnswer{};
  return taps_ && !lost_ ? api_.hold_back_player(me_, answer) : GraceUiStatus{GRACEUI_NOT_YET};
}

Overlay::Served Overlay::served() noexcept {
  if (!caps_served_ || lost_) return {};
  GraceUiBrowserView view{};
  view.size = sizeof view;
  if (api_.table()->browser_view(me_, &view) != GRACEUI_OK) return {};
  return Served{view.port, view.tabs};
}

GraceUiStatus Overlay::stop_serving() noexcept {
  if (!caps_served_) return GRACEUI_NOT_YET;
  if (lost_) return GRACEUI_NOT_CONNECTED;
  const GraceUiStatus status = api_.table()->stop_serving(me_);
  if (status == GRACEUI_OK || status == GRACEUI_FAULT) lost_ = true;  // it has stopped, or may yet: asked nothing more
  return status;
}

GraceUiStatus Overlay::forget_pictures(std::string_view prefix) noexcept {
  if (!pictures()) return GRACEUI_NOT_YET;
  return api_.table()->forget_pictures(me_, prefix.data(), prefix.size());
}

}  // namespace en::overlay
