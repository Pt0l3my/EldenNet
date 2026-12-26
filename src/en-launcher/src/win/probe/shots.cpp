// The foes watch's pictures (plan 19; the owner's O221 and O222, Engine's K264 and K279): a picture of the game's
// own drawn image in its window, taken from outside the game, written as a JPEG by the system's own encoder. Compiled only where the probe
// option is on (EN_LAUNCHER_SHOTS): a release launcher holds none of this, and CTest's launcher_capture_check holds
// it to that by its imports.
//
// One way (K264, K268). It sends the game's window nothing: it copies the composed desktop, limited to the window's
// own client rectangle, and only while that window is the one in front and not minimised and no plain window of
// another program lies over that rectangle (shot_cover: the caller's rule, on what windows_above tells), so that
// what it copies is the game's own. A layered window over it (an overlay) does not stop the picture, since most draw
// nothing there; what one does draw may be in the picture, which the tester is told at the test picture and in the
// README. Of that rectangle only the game's drawn image is copied (shot_image, K279): what the game leaves empty in
// a window wider than its image is not read, so that nothing drawn there (the system's own notifications, which no
// walk of the windows meets) is in a picture. The print call on the window's handle, which would send the window a
// message, is not here at all. Each picture's copy and encode are timed, for the round's report.
#include <dwmapi.h>
#include <wincodec.h>

#include <algorithm>
#include <system_error>
#include <vector>

#include "en/launcher/shots.hpp"
#include "../win.hpp"

namespace en::launcher::win {

namespace {

// The system's own identifiers (wincodec.h), written out so that no library is linked for them.
constexpr GUID kWicFactory = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
constexpr GUID kWicJpeg = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
constexpr GUID kWicBgr24 = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};
constexpr GUID kWicFactoryIid = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
constexpr float kQuality = 0.75f;

// Microseconds since `from` (a performance counter's reading), capped to what the block's word holds.
[[nodiscard]] std::uint64_t ticks() {
  LARGE_INTEGER c{};
  QueryPerformanceCounter(&c);
  return static_cast<std::uint64_t>(c.QuadPart);
}
[[nodiscard]] std::uint32_t us_since(std::uint64_t from) {
  LARGE_INTEGER f{};
  QueryPerformanceFrequency(&f);
  if (f.QuadPart <= 0) return 0;
  const std::uint64_t d = ticks() - from, hz = static_cast<std::uint64_t>(f.QuadPart);
  const std::uint64_t us = (d / hz) * 1'000'000 + (d % hz) * 1'000'000 / hz;
  return static_cast<std::uint32_t>(std::min<std::uint64_t>(us, 0xFFFF'FFFFu));
}

template <class T>
struct Held {  // a COM pointer released at the scope's end
  T* p = nullptr;
  Held() = default;
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;
  ~Held() {
    if (p != nullptr) p->Release();
  }
};

// A picture in memory: three bytes a pixel, top row first, rows padded to four bytes.
struct Picture {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ before = nullptr;
  std::uint8_t* bits = nullptr;
  std::uint32_t width = 0, height = 0;
  std::size_t stride = 0;

  Picture() = default;
  Picture(const Picture&) = delete;
  Picture& operator=(const Picture&) = delete;
  ~Picture() {
    if (dc != nullptr && before != nullptr) SelectObject(dc, before);
    if (bitmap != nullptr) DeleteObject(bitmap);
    if (dc != nullptr) DeleteDC(dc);
  }
  [[nodiscard]] bool make(ShotSize size) {
    width = size.width;
    height = size.height;
    stride = (std::size_t{width} * 3 + 3) & ~std::size_t{3};
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = static_cast<LONG>(width);
    info.bmiHeader.biHeight = -static_cast<LONG>(height);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) return false;
    void* at = nullptr;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &at, nullptr, 0);
    if (bitmap == nullptr || at == nullptr) return false;
    bits = static_cast<std::uint8_t*>(at);
    before = SelectObject(dc, bitmap);
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    return before != nullptr;
  }
  [[nodiscard]] std::span<const std::uint8_t> pixels() const { return {bits, stride * height}; }
};

// The window's client rectangle, in the desktop's own coordinates. False for a window of no size.
[[nodiscard]] bool client_on_desktop(HWND game, RECT& out) {
  RECT client{};
  POINT corner{0, 0};
  if (GetClientRect(game, &client) == 0 || ClientToScreen(game, &corner) == 0) return false;
  out.left = corner.x;
  out.top = corner.y;
  out.right = corner.x + (client.right - client.left);
  out.bottom = corner.y + (client.bottom - client.top);
  return out.right > out.left && out.bottom > out.top;
}

// The composed desktop within `from`, scaled into the picture. The game's window is sent nothing.
[[nodiscard]] bool copy_desktop(const RECT& from, Picture& into) {
  const HDC desktop = GetDC(nullptr);
  if (desktop == nullptr) return false;
  const BOOL ok = StretchBlt(into.dc, 0, 0, static_cast<int>(into.width), static_cast<int>(into.height), desktop,
                             from.left, from.top, from.right - from.left, from.bottom - from.top, SRCCOPY);
  ReleaseDC(nullptr, desktop);
  GdiFlush();
  return ok != 0;
}

// The picture as a JPEG file, by the system's encoder. False where any step refuses; the file is then removed.
[[nodiscard]] bool write_jpeg(const Picture& picture, const fs::path& file) {
  static const bool com = [] {
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    return SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE;
  }();
  if (!com) return false;
  bool ok = false;
  {
    Held<IWICImagingFactory> factory;
    Held<IWICStream> stream;
    Held<IWICBitmapEncoder> encoder;
    Held<IWICBitmapFrameEncode> frame;
    Held<IPropertyBag2> options;
    GUID format = kWicBgr24;
    wchar_t quality[] = L"ImageQuality";
    PROPBAG2 option{};
    option.pstrName = quality;
    VARIANT value{};
    value.vt = VT_R4;
    value.fltVal = kQuality;
    ok = SUCCEEDED(CoCreateInstance(kWicFactory, nullptr, CLSCTX_INPROC_SERVER, kWicFactoryIid,
                                    reinterpret_cast<void**>(&factory.p))) &&  // SAFETY: COM's own out-pointer form
         SUCCEEDED(factory.p->CreateStream(&stream.p)) &&
         SUCCEEDED(stream.p->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
         SUCCEEDED(factory.p->CreateEncoder(kWicJpeg, nullptr, &encoder.p)) &&
         SUCCEEDED(encoder.p->Initialize(stream.p, WICBitmapEncoderNoCache)) &&
         SUCCEEDED(encoder.p->CreateNewFrame(&frame.p, &options.p));
    // The quality is asked for and not insisted on: an encoder that does not know the option uses its own.
    if (ok && options.p != nullptr) (void)options.p->Write(1, &option, &value);
    ok = ok && SUCCEEDED(frame.p->Initialize(options.p)) && SUCCEEDED(frame.p->SetSize(picture.width, picture.height)) &&
         SUCCEEDED(frame.p->SetPixelFormat(&format)) && IsEqualGUID(format, kWicBgr24) &&
         SUCCEEDED(frame.p->WritePixels(picture.height, static_cast<UINT>(picture.stride),
                                        static_cast<UINT>(picture.stride * picture.height), picture.bits)) &&
         SUCCEEDED(frame.p->Commit()) && SUCCEEDED(encoder.p->Commit());
  }  // the stream lets the file go here
  if (!ok) {
    std::error_code ec;
    fs::remove(file, ec);
  }
  return ok;
}

}  // namespace

bool window_in_front(HWND game) { return game != nullptr && IsIconic(game) == 0 && GetForegroundWindow() == game; }

DWORD process_in_front() {
  DWORD pid = 0;
  if (const HWND w = GetForegroundWindow(); w != nullptr) GetWindowThreadProcessId(w, &pid);
  return pid;
}

ShotCover window_cover(HWND game, HWND left_out) {
  RECT from{};
  if (game == nullptr || !client_on_desktop(game, from)) return ShotCover::Covered;
  DWORD games = 0;
  GetWindowThreadProcessId(game, &games);
  // The top-level windows from the front to the game's own: those are the ones above it. A walk that never comes
  // to the game's window (the order changed under it, or it is no top-level window) pictures nothing.
  std::vector<ShotAbove> above;
  bool reached = false;
  for (HWND h = GetTopWindow(nullptr); h != nullptr && above.size() < 4096; h = GetWindow(h, GW_HWNDNEXT)) {
    if (h == game) {
      reached = true;
      break;
    }
    ShotAbove a;
    RECT r{};
    if (GetWindowRect(h, &r) == 0) continue;
    a.rect = {r.left, r.top, r.right, r.bottom};
    a.shown = IsWindowVisible(h) != 0;
    a.minimised = IsIconic(h) != 0;
    a.layered = (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_LAYERED) != 0;
    DWORD cloak = 0;
    a.cloaked = SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloak, sizeof(cloak))) && cloak != 0;
    DWORD owner = 0;
    GetWindowThreadProcessId(h, &owner);
    a.games_own = games != 0 && owner == games;
    a.left_out = left_out != nullptr && h == left_out;
    above.push_back(a);
  }
  if (!reached) return ShotCover::Covered;
  return shot_cover({from.left, from.top, from.right, from.bottom}, above);
}

ShotTaken take_shot(HWND game, const fs::path& file, std::uint32_t side, bool refuse_blank) {
  ShotTaken taken;
  RECT from{};
  if (game == nullptr || !client_on_desktop(game, from)) return taken;
  // The game's drawn image within its window, and nothing beside it.
  const ShotRect image = shot_image(static_cast<std::uint32_t>(from.right - from.left),
                                    static_cast<std::uint32_t>(from.bottom - from.top));
  taken.cut = image.left != 0 || image.top != 0 || image.right != from.right - from.left ||
              image.bottom != from.bottom - from.top;
  from = {from.left + image.left, from.top + image.top, from.left + image.right, from.top + image.bottom};
  const ShotSize size = shot_size(static_cast<std::uint32_t>(from.right - from.left),
                                  static_cast<std::uint32_t>(from.bottom - from.top), side);
  Picture picture;
  if (size.width == 0 || !picture.make(size)) return taken;
  const std::uint64_t copy_from = ticks();
  if (!copy_desktop(from, picture)) return taken;
  taken.copy_us = us_since(copy_from);
  taken.blank = shot_blank(picture.pixels(), picture.width, picture.height, picture.stride);
  if (taken.blank && refuse_blank) return taken;
  const std::uint64_t encode_from = ticks();
  if (!write_jpeg(picture, file)) return taken;
  taken.encode_us = us_since(encode_from);
  std::error_code ec;
  const auto bytes = fs::file_size(file, ec);
  if (ec || bytes == 0) return taken;
  taken.ok = true;
  taken.bytes = bytes;
  return taken;
}

OutOfPictures::OutOfPictures(HWND own) {
  constexpr DWORD kExcludeFromCapture = 0x11;  // WDA_EXCLUDEFROMCAPTURE
  if (own == nullptr || SetWindowDisplayAffinity(own, kExcludeFromCapture) == 0) return;
  own_ = own;
  // The desktop is composed anew before the window is out of it: once for the change, and once more for a pass that
  // was under way when it came.
  (void)DwmFlush();
  (void)DwmFlush();
}

OutOfPictures::~OutOfPictures() {
  if (own_ != nullptr) (void)SetWindowDisplayAffinity(own_, 0);  // WDA_NONE
}

bool remove_shot(const fs::path& file) {
  std::error_code ec;
  return fs::remove(file, ec) && !ec;
}

std::uint32_t clear_shots(const fs::path& folder) {
  std::error_code ec;
  fs::create_directories(folder, ec);
  std::uint32_t removed = 0;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code each;
    if (!it->is_regular_file(each) || each) continue;
    if (!is_shot_name(narrow(it->path().filename().wstring()))) continue;
    if (fs::remove(it->path(), each) && !each) ++removed;
  }
  return removed;
}

}  // namespace en::launcher::win
