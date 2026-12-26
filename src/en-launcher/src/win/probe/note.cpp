// The note box (the owner's request, 2026-12-23; notes.hpp): a window of the launcher's own in which the tester types
// a line while a job runs. Compiled only where the probe option is on, as the pictures are.
//
// It comes to the front and takes the keyboard, as any window a person changes to does, and gives the front back to
// the game's window when it closes, but only while it still has it. No key or click is made for the game, and the
// game's window is sent no message of ours: the system tells it that it lost and regained the front, as always.
#include <algorithm>
#include <vector>

#include "../win.hpp"
#include "en/proto/ffi_guard.hpp"

namespace en::launcher::win {

namespace {

constexpr wchar_t kClass[] = L"EldenNetNoteBox";
constexpr int kWidth = 430;  // at 96 dots an inch, as the panel's
constexpr int kMargin = 12;
constexpr int kEdit = 76;    // about four lines
constexpr int kGap = 8;

constexpr COLORREF kBack = RGB(44, 56, 84);
constexpr COLORREF kText = RGB(236, 236, 236);

LRESULT on_note(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  // SAFETY: the note itself, as open() put it there; the window goes before it does.
  auto* self = reinterpret_cast<NoteBox*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_CLOSE:
      // Alt and F4 drop the note; the launcher's loop closes the window.
      PostMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
      return 0;
    case WM_SETFOCUS:
      if (self != nullptr) self->take_keys();
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      const HDC dc = BeginPaint(hwnd, &ps);
      if (self != nullptr) self->paint(dc);
      EndPaint(hwnd, &ps);
      return 0;
    }
    default:
      return DefWindowProcW(hwnd, msg, wp, lp);
  }
}

LRESULT CALLBACK note_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept {
  return proto::ffi_guard(proto::Component::Launcher, LRESULT{0}, [&] { return on_note(hwnd, msg, wp, lp); });
}

}  // namespace

NoteBox::~NoteBox() { close(nullptr); }

bool NoteBox::open(const RECT* panel, HWND game, std::string_view heading) {
  if (hwnd_ != nullptr) return true;
  WNDCLASSW wc{};
  wc.lpfnWndProc = note_proc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = kClass;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  RegisterClassW(&wc);  // a second registration fails harmlessly
  int dpi = 96;
  if (const HDC screen = GetDC(nullptr)) {
    dpi = std::max(96, GetDeviceCaps(screen, LOGPIXELSY));
    ReleaseDC(nullptr, screen);
  }
  const auto at = [dpi](int v) { return MulDiv(v, dpi, 96); };
  heading_ = widen(heading);
  title_font_ = panel_font(10, dpi, true);
  text_font_ = panel_font(10, dpi, false);
  const int width = at(kWidth), inner = width - 2 * at(kMargin);
  // The heading's height, by its own words.
  RECT words{0, 0, inner, 0};
  if (const HDC dc = GetDC(nullptr)) {
    const HGDIOBJ old = SelectObject(dc, title_font_);
    DrawTextW(dc, heading_.c_str(), static_cast<int>(heading_.size()), &words, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(nullptr, dc);
  }
  heading_at_ = RECT{at(kMargin), at(kMargin), at(kMargin) + inner, at(kMargin) + words.bottom};
  const int height = heading_at_.bottom + at(kGap) + at(kEdit) + at(kMargin) + 2;
  // Under the panel, or as low as the monitor lets it be; with no panel, at the monitor's top right.
  RECT area{0, 0, 1280, 720};
  MONITORINFO mi{};
  mi.cbSize = sizeof mi;
  const HMONITOR monitor = panel != nullptr  ? MonitorFromRect(panel, MONITOR_DEFAULTTOPRIMARY)
                           : game != nullptr ? MonitorFromWindow(game, MONITOR_DEFAULTTOPRIMARY)
                                             : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  if (monitor != nullptr && GetMonitorInfoW(monitor, &mi)) area = mi.rcWork;
  RECT over{area.right - width - at(16), area.top, area.right - at(16), area.top + at(72)};
  if (panel != nullptr) over = *panel;
  const int x = std::clamp<int>(over.right - width, area.left, std::max<int>(area.left, area.right - width));
  const int y = std::clamp<int>(over.bottom + at(kGap), area.top, std::max<int>(area.top, area.bottom - height));
  hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kClass, L"EldenNet: a note", WS_POPUP | WS_BORDER, x, y,
                          width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (hwnd_ == nullptr) {
    close(nullptr);
    return false;
  }
  SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));  // SAFETY: on_note's own
  edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                          WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL, at(kMargin),
                          heading_at_.bottom + at(kGap), inner, at(kEdit), hwnd_, nullptr, GetModuleHandleW(nullptr),
                          nullptr);
  if (edit_ == nullptr) {
    close(nullptr);
    return false;
  }
  // SAFETY: WM_SETFONT takes the font's handle in this number, by its documentation.
  SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(text_font_), FALSE);
  SendMessageW(edit_, EM_SETLIMITTEXT, kNoteLetters, 0);
  ShowWindow(hwnd_, SW_SHOW);
  return true;
}

bool NoteBox::to_front() {
  if (hwnd_ == nullptr) return false;
  // The system lets a program do this when the tester's last key or click was its own: the key or the panel's line.
  const bool front = SetForegroundWindow(hwnd_) != 0;
  SetFocus(edit_);
  return front;
}

void NoteBox::take_keys() {
  if (edit_ != nullptr) SetFocus(edit_);
}

NoteBox::Said NoteBox::handle(const MSG& msg) {
  if (hwnd_ == nullptr || (msg.hwnd != hwnd_ && msg.hwnd != edit_)) return Said::NotMine;
  if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) return Said::Keep;
  if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) return Said::Drop;
  TranslateMessage(&msg);
  DispatchMessageW(&msg);
  return Said::Nothing;
}

std::string NoteBox::words() const {
  if (edit_ == nullptr) return {};
  std::vector<wchar_t> text(kNoteLetters + 2);
  const int n = GetWindowTextW(edit_, text.data(), static_cast<int>(text.size()));
  return n > 0 ? narrow(std::wstring_view(text.data(), static_cast<std::size_t>(n))) : std::string();
}

void NoteBox::put(std::string_view words, bool keep) {
  if (edit_ == nullptr) return;
  SetWindowTextW(edit_, widen(words).c_str());
  PostMessageW(edit_, WM_KEYDOWN, keep ? VK_RETURN : VK_ESCAPE, 0);
}

void NoteBox::close(HWND game) {
  // Only while the box still has the front: a tester who went elsewhere stays there.
  const bool front = hwnd_ != nullptr && GetForegroundWindow() == hwnd_;
  if (front && game != nullptr) SetForegroundWindow(game);
  if (hwnd_ != nullptr) DestroyWindow(hwnd_);  // its edit goes with it
  hwnd_ = edit_ = nullptr;
  for (HFONT* font : {&title_font_, &text_font_}) {
    if (*font != nullptr) DeleteObject(*font);
    *font = nullptr;
  }
}

void NoteBox::paint(HDC dc) {
  RECT client{};
  GetClientRect(hwnd_, &client);
  const HBRUSH brush = CreateSolidBrush(kBack);
  FillRect(dc, &client, brush);
  DeleteObject(brush);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, kText);
  const HGDIOBJ old = SelectObject(dc, title_font_);
  RECT r = heading_at_;
  DrawTextW(dc, heading_.c_str(), static_cast<int>(heading_.size()), &r, DT_WORDBREAK | DT_LEFT | DT_NOPREFIX);
  SelectObject(dc, old);
}

}  // namespace en::launcher::win
