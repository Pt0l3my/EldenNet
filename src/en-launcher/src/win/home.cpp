// The launcher's window (O271; proposal 0020 §6): it draws what home.hpp lays out, with Windows' own Direct2D and
// DirectWrite, and hands keys and clicks back to it. It lives on a thread of its own, so that it answers while the
// launcher copies saves or waits for the game: that thread touches the window alone, and everything else stays where it
// was, on the launcher's own thread. The fonts are the package's own, read from GraceUI's folder; where they are
// missing, or Windows can't take them, its own serve.
#include "win.hpp"  // windows.h first

#include <commdlg.h>
#include <d2d1.h>
#include <dwmapi.h>
#include <dwrite_3.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlguid.h>
#include <shlobj.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "en/proto/ffi_guard.hpp"
#include "home_window.hpp"

namespace en::launcher::win {

namespace {

using namespace home;

constexpr wchar_t kClass[] = L"EldenNetHome";
constexpr UINT kChanged = WM_APP + 0x51;  // the look changed: laid out and drawn again
constexpr UINT kEnd = WM_APP + 0x52;

template <class T>
class Com {
 public:
  Com() = default;
  ~Com() { reset(); }
  Com(const Com&) = delete;
  Com& operator=(const Com&) = delete;
  Com(Com&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
  T** put() {
    reset();
    return &p_;
  }
  void** put_void() { return reinterpret_cast<void**>(put()); }  // SAFETY: COM's own way of handing an interface out
  void reset() {
    if (p_ != nullptr) p_->Release();
    p_ = nullptr;
  }
  T* get() const { return p_; }
  T* operator->() const { return p_; }
  explicit operator bool() const { return p_ != nullptr; }

 private:
  T* p_ = nullptr;
};

struct FaceSpec {
  const wchar_t* family;   // the package's
  const wchar_t* instead;  // Windows' own
  DWRITE_FONT_WEIGHT weight;
  float size;
  float spacing;
};
constexpr std::size_t kFaces = static_cast<std::size_t>(Face::Caption) + 1;

FaceSpec spec(Face f) {
  constexpr auto kPlain = DWRITE_FONT_WEIGHT_NORMAL;
  constexpr auto kStrong = DWRITE_FONT_WEIGHT_SEMI_BOLD;
  switch (f) {
    case Face::Title:
      return {L"Cinzel", L"Palatino Linotype", kPlain, 34, 1.7f};
    case Face::Launch:
      return {L"Cinzel", L"Palatino Linotype", DWRITE_FONT_WEIGHT_BOLD, 21, 1.9f};
    case Face::Name:
      return {L"EB Garamond", L"Georgia", kStrong, 20, 0};
    case Face::Path:
      return {L"Noto Sans Mono", L"Consolas", kPlain, 13, 0};
    case Face::Nav:
      return {L"Noto Sans", L"Segoe UI", kStrong, 12.5f, 1.1f};
    case Face::Eyebrow:
      return {L"Noto Sans", L"Segoe UI", kStrong, 12, 1.7f};
    case Face::Strong:
      return {L"Noto Sans", L"Segoe UI", kStrong, 14.5f, 0};
    case Face::Body:
      return {L"Noto Sans", L"Segoe UI", kPlain, 14.5f, 0};
    case Face::Caption:
      return {L"Noto Sans", L"Segoe UI", kPlain, 12.5f, 0};
    case Face::Version:
      return {L"Noto Sans", L"Segoe UI", kPlain, 13, 0};
    default:
      return {L"Noto Sans", L"Segoe UI", kPlain, 13.5f, 0};
  }
}

D2D1_COLOR_F colour(std::uint32_t ink) {
  return D2D1::ColorF(ink & 0x00FFFFFFu, static_cast<float>(ink >> 24) / 255.0f);
}
D2D1_RECT_F rect(const Box& b) { return D2D1::RectF(b.x, b.y, b.right(), b.bottom()); }

// The package's fonts as a collection, read from their files.
bool read_fonts(IDWriteFactory* factory, const fs::path& folder, Com<IDWriteFontCollection1>& out) {
  Com<IDWriteFactory3> f3;
  Com<IDWriteFontSetBuilder> builder;
  if (FAILED(factory->QueryInterface(__uuidof(IDWriteFactory3), f3.put_void())) ||
      FAILED(f3->CreateFontSetBuilder(builder.put()))) {
    return false;
  }
  constexpr const wchar_t* kFiles[] = {L"Cinzel-Regular.ttf",   L"Cinzel-Bold.ttf",       L"EBGaramond-SemiBold.ttf",
                                       L"NotoSans-Regular.ttf", L"NotoSans-SemiBold.ttf", L"NotoSansMono-Regular.ttf"};
  for (const wchar_t* name : kFiles) {
    Com<IDWriteFontFaceReference> ref;
    if (FAILED(f3->CreateFontFaceReference((folder / name).c_str(), nullptr, 0, DWRITE_FONT_SIMULATIONS_NONE,
                                           ref.put())) ||
        FAILED(builder->AddFontFaceReference(ref.get()))) {
      return false;
    }
  }
  Com<IDWriteFontSet> set;
  return SUCCEEDED(builder->CreateFontSet(set.put())) &&
         SUCCEEDED(f3->CreateFontCollectionFromFontSet(set.get(), out.put()));
}

bool in_collection(IDWriteFontCollection* c, const wchar_t* family) {
  UINT32 at = 0;
  BOOL there = FALSE;
  return c != nullptr && SUCCEEDED(c->FindFamilyName(family, &at, &there)) && there != FALSE;
}

// Windows' sharpness at every scale, for this thread's windows alone: the panel and the dialogs stay as they are.
void sharp_windows() {
  using Set = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
  const HMODULE user = GetModuleHandleW(L"user32.dll");
  // SAFETY: the export's documented signature; missing before Windows 10's 1607.
  const auto set = reinterpret_cast<Set>(
      reinterpret_cast<void*>(user != nullptr ? GetProcAddress(user, "SetThreadDpiAwarenessContext") : nullptr));
  if (set != nullptr) set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}
UINT dpi_of(HWND hwnd) {
  using Get = UINT(WINAPI*)(HWND);
  const HMODULE user = GetModuleHandleW(L"user32.dll");
  // SAFETY: as above.
  const auto get = reinterpret_cast<Get>(
      reinterpret_cast<void*>(user != nullptr ? GetProcAddress(user, "GetDpiForWindow") : nullptr));
  const UINT dpi = get != nullptr && hwnd != nullptr ? get(hwnd) : 0;
  return dpi == 0 ? 96 : dpi;
}

}  // namespace

// ---- Drawing: the window's own thread alone ----

struct HomeWindow::Canvas {
  Com<ID2D1Factory> d2d;
  Com<IDWriteFactory> write;
  Com<IDWriteFontCollection1> fonts;
  Com<ID2D1HwndRenderTarget> target;
  std::array<Com<IDWriteTextFormat>, kFaces> formats;
  bool own_fonts = false;

  bool open(const fs::path& font_folder) {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, d2d.put_void())) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(write.put())))) {  // SAFETY: the documented form
      return false;
    }
    own_fonts = read_fonts(write.get(), font_folder, fonts) && in_collection(fonts.get(), L"Cinzel");
    for (std::size_t i = 0; i < kFaces; ++i) {
      const FaceSpec s = spec(static_cast<Face>(i));
      const bool ours = own_fonts && in_collection(fonts.get(), s.family);
      if (FAILED(write->CreateTextFormat(ours ? s.family : s.instead, ours ? fonts.get() : nullptr, s.weight,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, s.size, L"en-GB",
                                         formats[i].put()))) {
        return false;
      }
    }
    return true;
  }

  // `lines` of `text` within `w` by `h`, cut with an ellipsis.
  bool layout(Face f, const std::wstring& text, float w, float h, int lines, Com<IDWriteTextLayout>& out) {
    IDWriteTextFormat* const format = formats[static_cast<std::size_t>(f)].get();
    if (FAILED(write->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format, w, h, out.put()))) {
      return false;
    }
    out->SetWordWrapping(lines > 1 ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    out->SetParagraphAlignment(lines > 1 ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    Com<IDWriteInlineObject> sign;
    const DWRITE_TRIMMING cut{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    if (SUCCEEDED(write->CreateEllipsisTrimmingSign(format, sign.put()))) out->SetTrimming(&cut, sign.get());
    if (const float spacing = spec(f).spacing; spacing > 0) {
      Com<IDWriteTextLayout1> l1;
      if (SUCCEEDED(out->QueryInterface(__uuidof(IDWriteTextLayout1), l1.put_void()))) {
        l1->SetCharacterSpacing(0, spacing, 0, DWRITE_TEXT_RANGE{0, static_cast<UINT32>(text.size())});
      }
    }
    return true;
  }

  float wide(Face f, std::string_view text) {
    Com<IDWriteTextLayout> l;
    DWRITE_TEXT_METRICS m{};
    if (!layout(f, widen(text), 4000, 100, 1, l) || FAILED(l->GetMetrics(&m)))
      return 7.0f * static_cast<float>(text.size());
    return std::ceil(m.widthIncludingTrailingWhitespace);
  }

  void draw(HWND hwnd, const View& v) {
    RECT r{};
    GetClientRect(hwnd, &r);
    const D2D1_SIZE_U size = D2D1::SizeU(static_cast<UINT32>(r.right), static_cast<UINT32>(r.bottom));
    const auto dpi = static_cast<float>(dpi_of(hwnd));
    if (!target) {
      const auto props = D2D1::RenderTargetProperties(
          D2D1_RENDER_TARGET_TYPE_DEFAULT,
          // Its own alpha, which is whole everywhere: Windows' glass, one line of which brings the shadow, never shows.
          D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi, dpi);
      if (FAILED(d2d->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(hwnd, size), target.put())))
        return;
    }
    target->Resize(size);
    target->SetDpi(dpi, dpi);
    target->BeginDraw();
    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    target->Clear(colour(0xFF161410));
    Com<ID2D1SolidColorBrush> brush;
    if (SUCCEEDED(target->CreateSolidColorBrush(colour(0xFFFFFFFF), brush.put()))) {
      bool cut = false;
      for (const Paint& p : v.paints) {
        if (p.in_list != cut) {
          if (p.in_list) {
            const Box l{v.list.x, v.list.y, v.list.w + 30, v.list.h};
            target->PushAxisAlignedClip(rect(l), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
          } else {
            target->PopAxisAlignedClip();
          }
          cut = p.in_list;
        }
        paint(p, brush.get());
      }
      if (cut) target->PopAxisAlignedClip();
    }
    // The card behind the screen may have gone (a driver's update, a remote session): made again at the next drawing.
    if (target->EndDraw() == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
      target.reset();
      InvalidateRect(hwnd, nullptr, FALSE);
    }
  }

  // The program's own icon, in the size nearest to `px` pixels: its picture as the program holds it, a 32-bit bitmap up
  // to 64 pixels (icon/make.py).
  bool sign(int px, Com<ID2D1Bitmap>& out) {
    px = std::min(px, 64);
    const HINSTANCE self = GetModuleHandleW(nullptr);
    const auto held = [&](LPCWSTR name, LPCWSTR type) -> std::pair<BYTE*, DWORD> {
      const HRSRC at = FindResourceW(self, name, type);
      const HGLOBAL all = at != nullptr ? LoadResource(self, at) : nullptr;
      return {all != nullptr ? static_cast<BYTE*>(LockResource(all)) : nullptr, SizeofResource(self, at)};
    };
    const auto [sizes, sizes_len] = held(MAKEINTRESOURCEW(1), RT_GROUP_ICON);
    const int which = sizes != nullptr ? LookupIconIdFromDirectoryEx(sizes, TRUE, px, px, LR_DEFAULTCOLOR) : 0;
    if (which == 0) return false;
    const auto [data, len] = held(MAKEINTRESOURCEW(which), RT_ICON);
    BITMAPINFOHEADER head{};
    if (data == nullptr || len < sizeof head) return false;
    std::memcpy(&head, data, sizeof head);
    const auto wide = static_cast<UINT32>(head.biWidth);
    if (head.biSize != sizeof head || head.biBitCount != 32 || wide == 0 || wide > 64 ||
        len < sizeof head + std::size_t{wide} * wide * 4) {
      return false;
    }
    // From the bottom line up, and its colours not yet weighed by how much of them is there.
    std::vector<BYTE> bits(std::size_t{wide} * wide * 4);
    for (std::size_t y = 0; y < wide; ++y) {
      const BYTE* const from = data + sizeof head + (wide - 1 - y) * wide * 4;
      for (std::size_t x = 0; x < std::size_t{wide} * 4; x += 4) {
        const unsigned there = from[x + 3];
        for (std::size_t c = 0; c < 3; ++c) bits[y * wide * 4 + x + c] = static_cast<BYTE>(from[x + c] * there / 255);
        bits[y * wide * 4 + x + 3] = static_cast<BYTE>(there);
      }
    }
    const auto how =
        D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    return SUCCEEDED(target->CreateBitmap(D2D1::SizeU(wide, wide), bits.data(), wide * 4, how, out.put()));
  }

  void paint(const Paint& p, ID2D1SolidColorBrush* brush) {
    brush->SetColor(colour(p.ink));
    const Box& b = p.box;
    const auto line = [&](float x1, float y1, float x2, float y2, float width) {
      target->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), brush, width);
    };
    switch (p.shape) {
      case Shape::Fill:
        if (p.round > 0) {
          target->FillRoundedRectangle(D2D1::RoundedRect(rect(b), p.round, p.round), brush);
        } else {
          target->FillRectangle(rect(b), brush);
        }
        break;
      case Shape::Frame: {
        const float in = p.width / 2;
        target->DrawRoundedRectangle(
            D2D1::RoundedRect(rect({b.x + in, b.y + in, b.w - p.width, b.h - p.width}), p.round, p.round), brush,
            p.width);
        break;
      }
      case Shape::Dashes: {
        const float in = p.width / 2;
        Com<ID2D1StrokeStyle> broken;
        const float steps[] = {7 / p.width, 5 / p.width};
        const auto how = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                     D2D1_LINE_JOIN_ROUND, 10, D2D1_DASH_STYLE_CUSTOM, 0);
        d2d->CreateStrokeStyle(how, steps, 2, broken.put());  // failing, the line is a whole one
        target->DrawRoundedRectangle(
            D2D1::RoundedRect(rect({b.x + in, b.y + in, b.w - p.width, b.h - p.width}), p.round, p.round), brush,
            p.width, broken.get());
        break;
      }
      case Shape::Down:
      case Shape::Along: {
        const D2D1_GRADIENT_STOP stops[] = {{0, colour(p.ink)}, {1, colour(p.ink2)}};
        Com<ID2D1GradientStopCollection> all;
        Com<ID2D1LinearGradientBrush> shade;
        const auto ends = D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(b.x, b.y),
            p.shape == Shape::Down ? D2D1::Point2F(b.x, b.bottom()) : D2D1::Point2F(b.right(), b.y));
        if (FAILED(target->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, all.put())) ||
            FAILED(target->CreateLinearGradientBrush(ends, all.get(), shade.put()))) {
          break;
        }
        target->FillRoundedRectangle(D2D1::RoundedRect(rect(b), p.round, p.round), shade.get());
        break;
      }
      case Shape::Ring:
        target->DrawEllipse(
            D2D1::Ellipse(D2D1::Point2F(b.x + b.w / 2, b.y + b.h / 2), b.w / 2 - p.width / 2, b.h / 2 - p.width / 2),
            brush, p.width);
        break;
      case Shape::Disc:
        target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.x + b.w / 2, b.y + b.h / 2), b.w / 2, b.h / 2), brush);
        break;
      case Shape::Tick:
        line(b.x + b.w * 0.08f, b.y + b.h * 0.55f, b.x + b.w * 0.38f, b.y + b.h * 0.85f, p.width);
        line(b.x + b.w * 0.38f, b.y + b.h * 0.85f, b.x + b.w * 0.95f, b.y + b.h * 0.15f, p.width);
        break;
      case Shape::Cross:
        line(b.x, b.y, b.right(), b.bottom(), p.width);
        line(b.right(), b.y, b.x, b.bottom(), p.width);
        break;
      case Shape::Dash:
        line(b.x, b.y + b.h / 2, b.right(), b.y + b.h / 2, p.width);
        break;
      case Shape::Sign: {
        Com<ID2D1Bitmap> picture;
        float dots = 96, across = 96;
        target->GetDpi(&across, &dots);
        if (sign(static_cast<int>(std::lround(b.w * dots / 96)), picture)) target->DrawBitmap(picture.get(), rect(b));
        break;
      }
      case Shape::Text: {
        Com<IDWriteTextLayout> l;
        if (!layout(p.face, widen(p.text), b.w, b.h, p.lines, l)) break;
        l->SetTextAlignment(p.align == Align::Left    ? DWRITE_TEXT_ALIGNMENT_LEADING
                            : p.align == Align::Right ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                                      : DWRITE_TEXT_ALIGNMENT_CENTER);
        target->DrawTextLayout(D2D1::Point2F(b.x, b.y), l.get(), brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        break;
      }
    }
  }
};

// ---- A file dragged over the window ----

namespace {

// The first file's name in what a program hands over; nothing where it holds none.
std::wstring name_of(HDROP drop) {
  std::wstring name(DragQueryFileW(drop, 0, nullptr, 0), L'\0');
  if (!name.empty()) DragQueryFileW(drop, 0, name.data(), static_cast<UINT>(name.size() + 1));
  return name;
}

std::wstring name_of(IDataObject* data) {
  FORMATETC files{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
  STGMEDIUM got{};
  if (data == nullptr || FAILED(data->GetData(&files, &got))) return {};
  // SAFETY: CF_HDROP's memory is an HDROP, as documented for it; given back below.
  std::wstring name = name_of(reinterpret_cast<HDROP>(got.hGlobal));
  ReleaseStgMedium(&got);
  return name;
}

bool is_zip(const std::wstring& name) {
  constexpr std::wstring_view kZip = L".zip";
  return name.size() > kZip.size() && _wcsicmp(name.c_str() + (name.size() - kZip.size()), kZip.data()) == 0;
}

}  // namespace

// Windows tells a window what is held over it, before it is let go, through OLE alone. Every call comes on the window's
// own thread. The picture that the mouse carries is drawn on by Windows' own helper, where it is there.
class HomeWindow::Taker final : public IDropTarget {
 public:
  explicit Taker(HomeWindow& window) : window_(&window) {
    CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, IID_IDropTargetHelper, helper_.put_void());
  }
  void gone() { window_ = nullptr; }  // the window closes; whoever still holds this finds nothing to give a file to

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) noexcept override {
    if (out == nullptr) return E_POINTER;
    const bool ours = IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, IID_IDropTarget);
    *out = ours ? static_cast<IDropTarget*>(this) : nullptr;
    if (ours) AddRef();
    return ours ? S_OK : E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++held_by_; }
  ULONG STDMETHODCALLTYPE Release() noexcept override {
    const ULONG left = --held_by_;
    if (left == 0) delete this;
    return left;
  }

  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL at, DWORD* effect) noexcept override {
    return guarded(effect, [&] {
      zip_ = is_zip(name_of(data));
      tell(at, effect);
      POINT p{at.x, at.y};
      if (helper_ && window_ != nullptr) helper_->DragEnter(window_->window(), data, &p, *effect);
    });
  }
  HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL at, DWORD* effect) noexcept override {
    return guarded(effect, [&] {
      tell(at, effect);
      POINT p{at.x, at.y};
      if (helper_) helper_->DragOver(&p, *effect);
    });
  }
  HRESULT STDMETHODCALLTYPE DragLeave() noexcept override {
    DWORD none = 0;
    return guarded(&none, [&] {
      if (helper_) helper_->DragLeave();
      if (window_ != nullptr) window_->held_no_more();
    });
  }
  HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL at, DWORD* effect) noexcept override {
    return guarded(effect, [&] {
      const std::wstring name = name_of(data);
      POINT p{at.x, at.y};
      if (helper_) helper_->Drop(data, &p, DROPEFFECT_COPY);
      if (window_ == nullptr) return;
      window_->held_no_more();
      if (is_zip(name) && window_->take(fs::path(name))) *effect = DROPEFFECT_COPY;
    });
  }

 private:
  void tell(POINTL at, DWORD* effect) {
    if (window_ != nullptr && window_->held(at, zip_)) *effect = DROPEFFECT_COPY;
  }
  // Nothing thrown goes back into Windows; what isn't said to be taken is not.
  template <class F>
  HRESULT guarded(DWORD* effect, F&& what) noexcept {
    if (effect == nullptr) return E_POINTER;
    *effect = DROPEFFECT_NONE;
    return proto::ffi_guard(proto::Component::Launcher, HRESULT{E_FAIL}, [&]() -> HRESULT {
      what();
      return S_OK;
    });
  }

  HomeWindow* window_;
  Com<IDropTargetHelper> helper_;
  std::atomic<ULONG> held_by_{1};
  bool zip_ = false;
};

bool HomeWindow::held(POINTL at, bool zip) {
  const HWND hwnd = hwnd_.load();
  POINT p{at.x, at.y};
  ScreenToClient(hwnd, &p);
  const float scale = static_cast<float>(dpi_of(hwnd)) / 96.0f;
  bool changed = false, taken = false;
  {
    const std::lock_guard lock(mutex_);
    changed = home_.hold(static_cast<float>(p.x) / scale, static_cast<float>(p.y) / scale, zip, view_);
    taken = home_.held() == Held::Zone || home_.held() == Held::Window;
  }
  if (changed) lay_out(false);
  return taken;
}

void HomeWindow::held_no_more() {
  bool changed = false;
  {
    const std::lock_guard lock(mutex_);
    changed = home_.let_go();
  }
  if (changed) lay_out(false);
}

// A file let go anywhere on the window: the Updates page opens with it.
bool HomeWindow::take(const fs::path& file) {
  {
    const std::lock_guard lock(mutex_);
    if (!home_.takes_file()) return false;
    home_.look.page = Page::Updates;
    dropped_ = file;
  }
  lay_out(false);
  ask({Kind::Dropped, 0});
  return true;
}

// ---- The window ----

HomeWindow::HomeWindow() = default;
HomeWindow::~HomeWindow() { close(); }

bool HomeWindow::open(const Look& look, const fs::path& fonts) {
  if (thread_ != nullptr) return true;
  {
    const std::lock_guard lock(mutex_);
    home_.look = look;
    fonts_ = fonts;
  }
  asked_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (asked_ != nullptr && ready_ != nullptr) thread_ = CreateThread(nullptr, 0, &HomeWindow::thread, this, 0, nullptr);
  if (thread_ == nullptr) {
    close();
    return false;
  }
  const HANDLE either[] = {ready_, thread_};
  WaitForMultipleObjects(2, either, FALSE, INFINITE);
  if (hwnd_.load() != nullptr) return true;
  close();
  return false;
}

void HomeWindow::close() {
  if (const HWND hwnd = hwnd_.load()) PostMessageW(hwnd, kEnd, 0, 0);
  if (thread_ != nullptr) {
    WaitForSingleObject(thread_, INFINITE);
    CloseHandle(thread_);
  }
  if (asked_ != nullptr) CloseHandle(asked_);
  if (ready_ != nullptr) CloseHandle(ready_);
  thread_ = asked_ = ready_ = nullptr;
}

Look HomeWindow::look() {
  const std::lock_guard lock(mutex_);
  return home_.look;
}

void HomeWindow::change(const std::function<void(Look&)>& how) {
  {
    const std::lock_guard lock(mutex_);
    how(home_.look);
  }
  if (const HWND hwnd = hwnd_.load()) PostMessageW(hwnd, kChanged, 0, 0);
}

std::optional<Control> HomeWindow::next(DWORD wait_ms) {
  for (;;) {
    {
      const std::lock_guard lock(mutex_);
      if (!asks_.empty()) {
        const Control c = asks_.front();
        asks_.pop_front();
        return c;
      }
    }
    if (asked_ == nullptr || WaitForSingleObject(asked_, wait_ms) != WAIT_OBJECT_0) return std::nullopt;
  }
}

bool HomeWindow::asked_for(Kind k) {
  const std::lock_guard lock(mutex_);
  const auto it = std::find_if(asks_.begin(), asks_.end(), [&](const Control& c) { return c.kind == k; });
  if (it == asks_.end()) return false;
  asks_.erase(it);
  return true;
}

std::optional<fs::path> HomeWindow::dropped() {
  const std::lock_guard lock(mutex_);
  return std::exchange(dropped_, std::nullopt);
}

void HomeWindow::forget() {
  const std::lock_guard lock(mutex_);
  asks_.clear();
}

void HomeWindow::ask(const Control& c) {
  if (c.kind == Kind::Minimise) {
    ShowWindow(hwnd_.load(), SW_MINIMIZE);
    return;
  }
  {
    const std::lock_guard lock(mutex_);
    if (asks_.size() < 16) asks_.push_back(c);
  }
  SetEvent(asked_);
}

DWORD WINAPI HomeWindow::thread(void* self) noexcept {
  return proto::ffi_guard(proto::Component::Launcher, DWORD{1}, [&]() -> DWORD {
    static_cast<HomeWindow*>(self)->run();
    return 0;
  });
}

LRESULT CALLBACK HomeWindow::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept {
  return proto::ffi_guard(proto::Component::Launcher, LRESULT{0}, [&]() -> LRESULT {
    // SAFETY: the window itself, as run() put it there; it goes before the object does.
    auto* const self = reinterpret_cast<HomeWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self == nullptr ? DefWindowProcW(hwnd, msg, wp, lp) : self->on(hwnd, msg, wp, lp);
  });
}

void HomeWindow::run() {
  sharp_windows();
  Canvas canvas;
  fs::path fonts;
  {
    const std::lock_guard lock(mutex_);
    fonts = fonts_;
  }
  if (!canvas.open(fonts)) {
    say("window ok=0 step=draw");
    return;
  }
  canvas_ = &canvas;
  const HINSTANCE self = GetModuleHandleW(nullptr);
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof wc;
  wc.lpfnWndProc = &HomeWindow::proc;
  wc.hInstance = self;
  wc.lpszClassName = kClass;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  // The taskbar's and the task switcher's, each at the size Windows wants there.
  const auto icon = [&](int width, int height) {
    return static_cast<HICON>(LoadImageW(self, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(width),
                                         GetSystemMetrics(height), LR_SHARED));
  };
  wc.hIcon = icon(SM_CXICON, SM_CYICON);
  wc.hIconSm = icon(SM_CXSMICON, SM_CYSMICON);
  RegisterClassExW(&wc);  // a second registration fails harmlessly
  // Its frame is its own (WM_NCCALCSIZE): Windows keeps the shadow, the minimising and the taskbar's button.
  const HWND hwnd =
      CreateWindowExW(WS_EX_APPWINDOW, kClass, L"EldenNet", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                      CW_USEDEFAULT, 0, 980, 640, nullptr, nullptr, self, nullptr);
  if (hwnd == nullptr) {
    say("window ok=0 step=window error=%lu", GetLastError());
    canvas_ = nullptr;
    return;
  }
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));  // SAFETY: proc's own
  const MARGINS shadow{0, 0, 1, 0};
  DwmExtendFrameIntoClientArea(hwnd, &shadow);
  constexpr DWORD kCorners = 33;  // DWMWA_WINDOW_CORNER_PREFERENCE, Windows 11: an older one refuses it, harmlessly
  const DWORD round = 2;
  DwmSetWindowAttribute(hwnd, kCorners, &round, sizeof round);
  hwnd_.store(hwnd);
  // A file can be let go anywhere on it, and is seen while it is held over it. Started as administrator the window gets
  // nothing that way from a desktop that isn't one: then the older way is left, which tells of a file only as it is let
  // go, by these messages.
  const bool ole = !above_desktop() && SUCCEEDED(OleInitialize(nullptr));
  Taker* taker = ole ? new Taker(*this) : nullptr;
  if (taker != nullptr && FAILED(RegisterDragDrop(hwnd, taker))) {
    taker->Release();
    taker = nullptr;
  }
  if (taker == nullptr) {
    constexpr UINT kCopyGlobalData = 0x0049;
    ChangeWindowMessageFilterEx(hwnd, WM_DROPFILES, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(hwnd, kCopyGlobalData, MSGFLT_ALLOW, nullptr);
    DragAcceptFiles(hwnd, TRUE);
  }
  lay_out(true);
  ShowWindow(hwnd, SW_SHOWNORMAL);
  SetForegroundWindow(hwnd);
  say("window ok=1 fonts=%d dpi=%u held_files=%d", canvas.own_fonts ? 1 : 0, dpi_of(hwnd), taker != nullptr ? 1 : 0);
  SetEvent(ready_);
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (taker != nullptr) {
    taker->gone();
    taker->Release();
  }
  if (ole) OleUninitialize();
  hwnd_.store(nullptr);
  canvas_ = nullptr;
}

// Lays the window out again, at the size it wants within the screen it is on, and has it drawn.
void HomeWindow::lay_out(bool place) {
  const HWND hwnd = hwnd_.load();
  const float scale = static_cast<float>(dpi_of(hwnd)) / 96.0f;
  POINT mouse{};
  GetCursorPos(&mouse);
  const HMONITOR on =
      place ? MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY) : MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{};
  mi.cbSize = sizeof mi;
  RECT area{0, 0, 1280, 720};
  if (GetMonitorInfoW(on, &mi)) area = mi.rcWork;
  float height = 0;
  {
    const std::lock_guard lock(mutex_);
    height = std::min(home_.wants(), static_cast<float>(area.bottom - area.top) / scale);
    view_ = home_.view(height, [&](Face f, std::string_view s) { return canvas_->wide(f, s); });
  }
  const int w = static_cast<int>(std::lround(kWidth * scale));
  const int h = static_cast<int>(std::lround(height * scale));
  RECT now{};
  GetWindowRect(hwnd, &now);
  if (place) {
    SetWindowPos(hwnd, nullptr, area.left + (area.right - area.left - w) / 2,
                 area.top + (area.bottom - area.top - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  } else if (now.right - now.left != w || now.bottom - now.top != h) {
    const int top = std::max<int>(area.top, std::min<int>(now.top, area.bottom - h));
    SetWindowPos(hwnd, nullptr, now.left, top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT HomeWindow::on(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  const float scale = static_cast<float>(dpi_of(hwnd)) / 96.0f;
  const float x = static_cast<float>(GET_X_LPARAM(lp)) / scale, y = static_cast<float>(GET_Y_LPARAM(lp)) / scale;
  // What the player did, by home.hpp; what it asks for is told to the launcher's thread outside the lock.
  const auto told = [&](const std::optional<Control>& c) {
    lay_out(false);
    if (c) ask(*c);
  };
  switch (msg) {
    case WM_NCCALCSIZE:
      if (wp != 0) return 0;  // the whole window is ours to draw
      break;
    case WM_NCACTIVATE:
      return DefWindowProcW(hwnd, msg, wp, -1);  // no frame drawn over ours
    case WM_NCHITTEST: {
      POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(hwnd, &p);
      const bool caption =
          static_cast<float>(p.y) < kCaption * scale && static_cast<float>(p.x) < (kWidth - 92) * scale;
      return caption ? HTCAPTION : HTCLIENT;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(hwnd, &ps);
      if (canvas_ != nullptr) canvas_->draw(hwnd, view_);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_DPICHANGED: {
      // SAFETY: the rectangle Windows proposes, as documented for this message.
      const auto* const to = reinterpret_cast<const RECT*>(lp);
      SetWindowPos(hwnd, nullptr, to->left, to->top, to->right - to->left, to->bottom - to->top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      lay_out(false);
      return 0;
    }
    case kChanged:
      lay_out(false);
      return 0;
    case WM_MOUSEMOVE: {
      TRACKMOUSEEVENT leave{sizeof leave, TME_LEAVE, hwnd, 0};
      TrackMouseEvent(&leave);
      bool changed = false;
      {
        const std::lock_guard lock(mutex_);
        changed = home_.hover(x, y, view_);
      }
      if (changed) lay_out(false);
      return 0;
    }
    case WM_MOUSELEAVE: {
      {
        const std::lock_guard lock(mutex_);
        home_.hover(-1, -1, view_);
      }
      lay_out(false);
      return 0;
    }
    case WM_MOUSEWHEEL: {
      bool changed = false;
      {
        const std::lock_guard lock(mutex_);
        changed = home_.scroll(-60.0f * static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA, view_);
      }
      if (changed) lay_out(false);
      return 0;
    }
    case WM_LBUTTONDOWN: {
      const std::lock_guard lock(mutex_);
      home_.down(x, y, view_);
      return 0;
    }
    case WM_LBUTTONUP: {
      std::optional<Control> c;
      {
        const std::lock_guard lock(mutex_);
        c = home_.click(x, y, view_);
      }
      told(c);
      return 0;
    }
    case WM_KEYDOWN: {
      std::optional<Key> k;
      switch (wp) {
        case VK_UP:
          k = Key::Up;
          break;
        case VK_DOWN:
          k = Key::Down;
          break;
        case VK_LEFT:
          k = Key::Left;
          break;
        case VK_RIGHT:
          k = Key::Right;
          break;
        case VK_TAB:
          k = GetKeyState(VK_SHIFT) < 0 ? Key::Back : Key::Next;
          break;
        case VK_SPACE:
          k = Key::Press;
          break;
        case VK_RETURN:
          k = Key::Enter;
          break;
        case VK_ESCAPE:
          k = Key::Escape;
          break;
        case VK_PRIOR:
          k = Key::PageUp;
          break;
        case VK_NEXT:
          k = Key::PageDown;
          break;
        case VK_HOME:
          k = Key::First;
          break;
        case VK_END:
          k = Key::Last;
          break;
        default:
          break;
      }
      // A key held down goes on through the list, and presses nothing twice.
      const bool again = (lp & (LPARAM{1} << 30)) != 0;
      if (!k || (again && (*k == Key::Press || *k == Key::Enter || *k == Key::Escape))) break;
      std::optional<Control> c;
      {
        const std::lock_guard lock(mutex_);
        c = home_.key(*k, view_);
      }
      told(c);
      return 0;
    }
    case WM_DROPFILES: {
      // SAFETY: the drop's own handle, as documented for this message; finished with below.
      const HDROP drop = reinterpret_cast<HDROP>(wp);
      const std::wstring name = name_of(drop);
      DragFinish(drop);
      if (!name.empty()) take(fs::path(name));
      return 0;
    }
    case WM_CLOSE: {
      bool busy = false;
      {
        const std::lock_guard lock(mutex_);
        busy = home_.look.starting;
      }
      ask({busy ? Kind::Cancel : Kind::Close, 0});
      return 0;
    }
    case kEnd:
      RevokeDragDrop(hwnd);
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- What the player picks by hand ----

std::optional<fs::path> pick_folder(HWND owner) {
  Com<IFileOpenDialog> dialog;
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  std::optional<fs::path> out;
  if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog,
                                 dialog.put_void()))) {
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"The folder that Elden Ring is in");
    Com<IShellItem> item;
    PWSTR path = nullptr;
    if (SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(item.put())) &&
        SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != nullptr) {
      out = fs::path(path);
      CoTaskMemFree(path);
    }
  }
  dialog.reset();
  if (SUCCEEDED(com)) CoUninitialize();
  return out;
}

std::optional<fs::path> pick_starter(HWND owner, const fs::path& near_by) {
  wchar_t file[1024] = {};
  const std::wstring from = near_by.wstring();
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.hwndOwner = owner;
  o.lpstrFilter = L"Start files and programs\0*.bat;*.cmd;*.exe\0";
  o.lpstrFile = file;
  o.nMaxFile = 1024;
  o.lpstrInitialDir = from.c_str();
  o.lpstrTitle = L"What you start this copy with";
  o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
  if (!GetOpenFileNameW(&o)) return std::nullopt;
  return fs::path(file);
}

std::optional<fs::path> pick_zip(HWND owner) {
  wchar_t file[1024] = {};
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.hwndOwner = owner;
  o.lpstrFilter = L"EldenNet's zip file\0*.zip\0";
  o.lpstrFile = file;
  o.nMaxFile = 1024;
  o.lpstrTitle = L"The EldenNet you downloaded";
  o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
  if (!GetOpenFileNameW(&o)) return std::nullopt;
  return fs::path(file);
}

bool show_in_folder(const fs::path& file) {
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  bool shown = false;
  if (const PIDLIST_ABSOLUTE id = ILCreateFromPathW(file.c_str()); id != nullptr) {
    shown = SUCCEEDED(SHOpenFolderAndSelectItems(id, 0, nullptr, 0));
    ILFree(id);
  }
  if (SUCCEEDED(com)) CoUninitialize();
  return shown;
}

}  // namespace en::launcher::win
