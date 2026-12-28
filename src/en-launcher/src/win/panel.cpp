// The tester's panel (the owner's request, 2026-11-22): a window of the launcher's own that lists a round's tasks in
// order, each with its timer, the done ones greyed. It stays on top of the game's window (windowed or borderless; an
// exclusive full-screen game covers it) and never takes the keyboard: the tester confirms a task with the Pause key
// (the launcher's system hotkey) or by clicking the panel's button. It is the launcher's own process and plain
// Windows drawing: nothing of it is in the game.
#include "win.hpp"

#include <shellapi.h>

#include <algorithm>

#include "en/proto/ffi_guard.hpp"

namespace en::launcher::win {

namespace {

constexpr wchar_t kClass[] = L"EldenNetTaskPanel";
constexpr int kWidth = 430;   // at 96 dots an inch
constexpr int kMargin = 12;
constexpr int kGap = 6;
constexpr int kHeader = 30;
// The panel's top below GraceUI's notices at the game's top right (its D134: a 12 px margin, one-line cards of about
// 38 px with a 6 px gap), so that two notices, GraceUI's and EldenNet's banner, stay readable (the owner, 2026-11-23:
// the panel covered GraceUI's notice in run A5; WHY§517). At 96 dots an inch, from the work area's top.
constexpr int kTop = 72;
constexpr int kRight = 16;

constexpr COLORREF kBack = RGB(24, 24, 28);
constexpr COLORREF kNowBack = RGB(44, 56, 84);
constexpr COLORREF kText = RGB(236, 236, 236);
constexpr COLORREF kDim = RGB(168, 168, 172);
constexpr COLORREF kDone = RGB(110, 110, 114);
constexpr COLORREF kAccent = RGB(255, 204, 102);
constexpr COLORREF kButton = RGB(70, 96, 150);

LRESULT on_panel(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  // SAFETY: the panel itself, as open() put it there; the window goes before it does.
  auto* self = reinterpret_cast<TaskPanel*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;  // a click never takes the keyboard from the game
    case WM_NCHITTEST: {
      // The header drags the window; the rest is the panel's own (its button).
      POINT p{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
      ScreenToClient(hwnd, &p);
      return self != nullptr && p.y < self->header_height() ? HTCAPTION : HTCLIENT;
    }
    case WM_LBUTTONUP:
      if (self != nullptr) {
        const POINT p{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
        if (self->in_button(p.x, p.y)) PostThreadMessageW(GetCurrentThreadId(), kPanelConfirm, 0, 0);
        if (self->in_note(p.x, p.y)) PostThreadMessageW(GetCurrentThreadId(), kPanelNote, 0, 0);
        if (const auto more = self->in_more(p.x, p.y)) {
          PostThreadMessageW(GetCurrentThreadId(), kPanelMore, static_cast<WPARAM>(*more), 0);
        }
      }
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

LRESULT CALLBACK panel_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept {
  return proto::ffi_guard(proto::Component::Launcher, LRESULT{0}, [&] { return on_panel(hwnd, msg, wp, lp); });
}

int text_height(HDC dc, HFONT font, const std::wstring& text, int width) {
  if (text.empty()) return 0;
  const HGDIOBJ old = SelectObject(dc, font);
  RECT r{0, 0, width, 0};
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
  SelectObject(dc, old);
  return r.bottom;
}

void draw_text(HDC dc, HFONT font, COLORREF colour, const std::wstring& text, RECT r, UINT format) {
  if (text.empty()) return;
  const HGDIOBJ old = SelectObject(dc, font);
  SetTextColor(dc, colour);
  // Text of several lines may reach a few pixels past the width it was measured for: drawn whole into the margin, and not
  // cut within a letter.
  const UINT whole = (format & DT_WORDBREAK) != 0 ? DT_NOCLIP : 0;
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r, format | whole | DT_NOPREFIX);
  SelectObject(dc, old);
}

void fill(HDC dc, const RECT& r, COLORREF colour) {
  const HBRUSH brush = CreateSolidBrush(colour);
  FillRect(dc, &r, brush);
  DeleteObject(brush);
}

// The row's sign once done: a tick, drawn (a font may lack the sign). `box` is a square.
void draw_tick(HDC dc, const RECT& box, COLORREF colour) {
  const int w = box.right - box.left;
  const HPEN pen = CreatePen(PS_SOLID, std::max(2, w / 6), colour);
  const HGDIOBJ old = SelectObject(dc, pen);
  MoveToEx(dc, box.left + w / 8, box.top + w / 2, nullptr);
  LineTo(dc, box.left + (w * 3) / 8, box.top + (w * 6) / 8);
  LineTo(dc, box.left + (w * 7) / 8, box.top + w / 5);
  SelectObject(dc, old);
  DeleteObject(pen);
}

// The row's sign where the tester said that it went wrong: a cross, drawn.
void draw_cross(HDC dc, const RECT& box, COLORREF colour) {
  const int w = box.right - box.left;
  const HPEN pen = CreatePen(PS_SOLID, std::max(2, w / 6), colour);
  const HGDIOBJ old = SelectObject(dc, pen);
  MoveToEx(dc, box.left + w / 6, box.top + w / 6, nullptr);
  LineTo(dc, box.left + (w * 5) / 6, box.top + (w * 5) / 6);
  MoveToEx(dc, box.left + (w * 5) / 6, box.top + w / 6, nullptr);
  LineTo(dc, box.left + w / 6, box.top + (w * 5) / 6);
  SelectObject(dc, old);
  DeleteObject(pen);
}

// The row's sign while under way: an arrow to the right, drawn.
void draw_arrow(HDC dc, const RECT& box, COLORREF colour) {
  const int w = box.right - box.left;
  const POINT points[3] = {{box.left + w / 5, box.top + w / 8},
                           {box.left + (w * 4) / 5, box.top + w / 2},
                           {box.left + w / 5, box.top + (w * 7) / 8}};
  const HBRUSH brush = CreateSolidBrush(colour);
  const HPEN pen = CreatePen(PS_SOLID, 1, colour);
  const HGDIOBJ old_brush = SelectObject(dc, brush);
  const HGDIOBJ old_pen = SelectObject(dc, pen);
  Polygon(dc, points, 3);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
  DeleteObject(pen);
  DeleteObject(brush);
}

}  // namespace

HFONT panel_font(int points, int dpi, bool bold) {
  return CreateFontW(-MulDiv(points, dpi, 72), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                     DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

TaskPanel::~TaskPanel() { close(); }

bool TaskPanel::open(HWND beside) {
  if (open_) return true;
  WNDCLASSW wc{};
  wc.lpfnWndProc = panel_proc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = kClass;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  RegisterClassW(&wc);  // a second registration fails harmlessly
  const HDC screen = GetDC(nullptr);
  dpi_ = screen != nullptr ? GetDeviceCaps(screen, LOGPIXELSY) : 96;
  if (screen != nullptr) ReleaseDC(nullptr, screen);
  if (dpi_ <= 0) dpi_ = 96;
  title_font_ = panel_font(10, dpi_, true);
  text_font_ = panel_font(9, dpi_, false);
  // The top right corner of the work area of the monitor the game's window is on (the primary one before it shows).
  RECT area{0, 0, 1280, 720};
  MONITORINFO mi{};
  mi.cbSize = sizeof mi;
  const HMONITOR monitor = beside != nullptr ? MonitorFromWindow(beside, MONITOR_DEFAULTTOPRIMARY)
                                             : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  if (monitor != nullptr && GetMonitorInfoW(monitor, &mi)) area = mi.rcWork;
  const int right = area.right - MulDiv(kRight, dpi_, 96), top = area.top + MulDiv(kTop, dpi_, 96);
  open_ = make(RECT{right - MulDiv(kWidth, dpi_, 96), top, right, top + MulDiv(200, dpi_, 96)});
  return open_;
}

bool TaskPanel::make(const RECT& at) {
  place_ = at;
  hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kClass, L"EldenNet: the round's tasks",
                          WS_POPUP | WS_BORDER, at.left, at.top, at.right - at.left, at.bottom - at.top, nullptr, nullptr,
                          GetModuleHandleW(nullptr), nullptr);
  if (hwnd_ == nullptr) return false;
  SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));  // SAFETY: on_panel's own
  ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
  return true;
}

RECT TaskPanel::place() const noexcept {
  RECT now = place_;
  if (hwnd_ != nullptr) GetWindowRect(hwnd_, &now);
  return now;
}

void TaskPanel::close() {
  if (hwnd_ != nullptr) DestroyWindow(hwnd_);
  hwnd_ = nullptr;
  open_ = false;
  resting_ = false;
  if (title_font_ != nullptr) DeleteObject(title_font_);
  if (text_font_ != nullptr) DeleteObject(text_font_);
  title_font_ = nullptr;
  text_font_ = nullptr;
}

void TaskPanel::rest(bool on) {
  if (!open_ || on == resting_) return;
  if (on) {
    place_ = place();  // where the tester dragged it, if they did
    if (hwnd_ != nullptr) DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    button_ = note_at_ = RECT{0, 0, 0, 0};
    more_at_.clear();
  } else {
    if (!make(place_)) return;  // tried again at the next turn
    fit();
    // Painted at once: left to the loop's next turn, it stood there blank for a moment.
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
  }
  resting_ = on;
}

int TaskPanel::count() noexcept {
  int n = 0;
  for (HWND w = nullptr; n < 64 && (w = FindWindowExW(nullptr, w, kClass, nullptr)) != nullptr;) ++n;
  return n;
}

void TaskPanel::raise() noexcept {
  if (hwnd_ == nullptr || resting_) return;
  SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

TaskPanel::Stands TaskPanel::stands(DWORD game_pid) const noexcept {
  Stands out;
  if (hwnd_ == nullptr) return out;
  out.there = IsWindowVisible(hwnd_) != FALSE;
  out.on_top = (GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
  QUERY_USER_NOTIFICATION_STATE state{};
  out.full_screen = SUCCEEDED(SHQueryUserNotificationState(&state)) && state == QUNS_RUNNING_D3D_FULL_SCREEN;
  RECT mine{};
  if (GetWindowRect(hwnd_, &mine) == FALSE) return out;
  const POINT middle{(mine.left + mine.right) / 2, (mine.top + mine.bottom) / 2};
  int steps = 0;  // windows come and go while they are walked: never for ever
  for (HWND w = GetWindow(hwnd_, GW_HWNDPREV); w != nullptr && steps < 512; w = GetWindow(w, GW_HWNDPREV), ++steps) {
    RECT r{};
    if (IsWindowVisible(w) == FALSE || GetWindowRect(w, &r) == FALSE || PtInRect(&r, middle) == FALSE) continue;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == game_pid) {
      out.over = 'g';
      break;
    }
    out.over = 'o';  // often another program's invisible layer: told, and looked past for the game's own
  }
  return out;
}

int TaskPanel::header_height() const noexcept { return MulDiv(kHeader, dpi_, 96); }

bool TaskPanel::in_button(int x, int y) const noexcept {
  return button_.right > button_.left && x >= button_.left && x < button_.right && y >= button_.top &&
         y < button_.bottom;
}

bool TaskPanel::in_note(int x, int y) const noexcept {
  return note_at_.right > note_at_.left && x >= note_at_.left && x < note_at_.right && y >= note_at_.top &&
         y < note_at_.bottom;
}

std::optional<More> TaskPanel::in_more(int x, int y) const noexcept {
  for (std::size_t i = 0; i < more_at_.size() && i < more_.size(); ++i) {
    const RECT& r = more_at_[i];
    if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return more_[i].what;
  }
  return std::nullopt;
}

void TaskPanel::show(const std::vector<TaskRow>& rows, std::string_view footer, bool key_works, std::string_view note,
                     bool asks, const std::vector<MoreButton>& more) {
  if (!open_) return;
  // What the panel says, as one text: it is painted again only when that changes (once a second while a timer runs).
  std::string said(footer);
  said += key_works ? "|k" : "|c";
  said += asks ? "|?" : "|";
  said += note;
  for (const TaskRow& r : rows) {
    said += '|';
    said += r.title;
    said += static_cast<char>('0' + static_cast<int>(r.state));
    said += timer_text(r);
    said += button_text(r, key_works);
    said += row_text(r);
  }
  for (const MoreButton& m : more) said += '|' + m.text;
  if (said == said_) return;
  said_ = std::move(said);
  rows_ = rows;
  footer_ = widen(footer);
  key_works_ = key_works;
  note_ = widen(note);
  asks_ = asks;
  more_ = more;
  fit();
}

void TaskPanel::fit() {
  if (hwnd_ == nullptr) return;
  const HDC dc = GetDC(hwnd_);
  const int height = layout(dc, nullptr);
  ReleaseDC(hwnd_, dc);
  RECT now{};
  GetWindowRect(hwnd_, &now);
  if (now.bottom - now.top != height + 2) {
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, now.right - now.left, height + 2,
                 SWP_NOMOVE | SWP_NOACTIVATE);
  } else {
    raise();  // still on top: another window may have taken the place
  }
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void TaskPanel::paint(HDC dc) { (void)layout(dc, dc); }

// Lays the panel out and, with `draw`, paints it; answers its height. One routine for both, so that they agree.
int TaskPanel::layout(HDC measure, HDC draw) {
  RECT client{};
  GetClientRect(hwnd_, &client);
  const int margin = MulDiv(kMargin, dpi_, 96);
  const int gap = MulDiv(kGap, dpi_, 96);
  const int timer_width = MulDiv(86, dpi_, 96);
  const int left = margin + MulDiv(18, dpi_, 96);
  const int right = client.right - margin;
  if (draw != nullptr) {
    fill(draw, client, kBack);
    SetBkMode(draw, TRANSPARENT);
  }
  int y = 0;
  {
    const RECT header{margin, 0, right, header_height()};
    if (draw != nullptr) {
      draw_text(draw, title_font_, kAccent, widen(panel_title(rows_)), header,
                DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    }
    y = header_height();
  }
  std::size_t number = 0;
  for (const TaskRow& row : rows_) {
    ++number;
    const bool now = row.state == TaskState::Now;
    const bool done = row.state == TaskState::Done;
    const std::wstring title = widen(row.title);
    const std::wstring detail = widen(row_text(row));  // one step at a time: a later one has its title alone
    const bool bad = done && (row.answer == Answer::Wrong ||
                              (row.gathered == proto::watch::kNotGathered && row.answer != Answer::Skipped));
    const std::wstring timer = widen(timer_text(row));
    const int title_height = std::max(text_height(measure, title_font_, title, right - left - timer_width),
                                      MulDiv(18, dpi_, 96));
    const int detail_height = text_height(measure, text_font_, detail, right - left);
    const int height = gap + title_height + (detail_height != 0 ? detail_height + gap / 2 : 0) + gap;
    if (draw != nullptr) {
      const RECT band{0, y, client.right, y + height};
      if (now) fill(draw, band, kNowBack);
      const COLORREF colour = done ? kDone : now ? kText : kDim;
      // The row's sign: a number while it is to come, an arrow while it is under way, a tick once done.
      const int side = MulDiv(12, dpi_, 96);
      const int sign_top = y + gap + std::max(0, (MulDiv(18, dpi_, 96) - side) / 2);
      const RECT sign{margin, sign_top, margin + side, sign_top + side};
      if (done && row.answer == Answer::Skipped) {
        fill(draw, RECT{sign.left, sign.top + side / 2 - 1, sign.right, sign.top + side / 2 + 1}, kDone);
      } else if (done && row.answer == Answer::Wrong) {
        draw_cross(draw, sign, kAccent);
      } else if (done) {
        draw_tick(draw, sign, kDone);
      } else if (now) {
        draw_arrow(draw, sign, kAccent);
      } else {
        draw_text(draw, title_font_, colour, std::to_wstring(number),
                  RECT{margin, y + gap, left, y + gap + title_height}, DT_SINGLELINE | DT_LEFT);
      }
      draw_text(draw, title_font_, colour, title, RECT{left, y + gap, right - timer_width, y + gap + title_height},
                DT_WORDBREAK | DT_LEFT);
      draw_text(draw, title_font_, now ? kAccent : colour, timer,
                RECT{right - timer_width, y + gap, right, y + gap + title_height}, DT_SINGLELINE | DT_RIGHT);
      draw_text(draw, text_font_, bad ? kText : colour, detail,
                RECT{left, y + gap + title_height + gap / 2, right, y + height}, DT_WORDBREAK | DT_LEFT);
    }
    y += height;
  }
  // The button, where the task under way is the tester's to confirm, in that task's own words; and the footer.
  std::wstring button;
  for (const TaskRow& r : rows_) {
    if (r.state == TaskState::Now) button = widen(button_text(r, key_works_));
  }
  button_ = RECT{0, 0, 0, 0};
  if (!button.empty()) {
    y += gap;
    const int height = MulDiv(28, dpi_, 96);
    button_ = RECT{margin, y, right, y + height};
    if (draw != nullptr) {
      fill(draw, button_, kButton);
      draw_text(draw, title_font_, kText, button, button_, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    }
    y += height;
  }
  // The small buttons, side by side: what else the tester can say of the step, and a picture.
  more_at_.clear();
  if (!more_.empty()) {
    y += gap;
    const int height = MulDiv(24, dpi_, 96);
    const int n = static_cast<int>(more_.size());
    const int width = (static_cast<int>(right) - margin - gap * (n - 1)) / n;
    for (int i = 0; i < n; ++i) {
      const int x = margin + i * (width + gap);
      const RECT at{x, y, x + width, y + height};
      more_at_.push_back(at);
      if (draw == nullptr) continue;
      fill(draw, at, kNowBack);
      draw_text(draw, text_font_, kText, widen(more_[static_cast<std::size_t>(i)].text), at,
                DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    }
    y += height;
  }
  if (!footer_.empty()) {
    y += gap;
    const int height = text_height(measure, text_font_, footer_, right - margin);
    if (draw != nullptr) {
      draw_text(draw, text_font_, kDim, footer_, RECT{margin, y, right, y + height}, DT_WORDBREAK | DT_LEFT);
    }
    y += height;
  }
  // The line about notes: plain while it only tells the key, on the button's colour while it is a question.
  note_at_ = RECT{0, 0, 0, 0};
  if (!note_.empty()) {
    y += gap;
    const int pad = asks_ ? gap : 0;
    const int height = text_height(measure, text_font_, note_, right - margin - 2 * pad) + 2 * pad;
    note_at_ = RECT{margin, y, right, y + height};
    if (draw != nullptr) {
      if (asks_) fill(draw, note_at_, kButton);
      draw_text(draw, text_font_, asks_ ? kText : kDim, note_,
                RECT{margin + pad, y + pad, right - pad, y + height - pad}, DT_WORDBREAK | DT_LEFT);
    }
    y += height;
  }
  return y + margin;
}

}  // namespace en::launcher::win
