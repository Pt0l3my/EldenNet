// The Windows half of output.hpp. COM comes from the system's own ole32.dll, loaded by its full path, so that the DLL
// imports nothing for it; the device's interfaces are COM's.
#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// The headers' own order.
#include <mmreg.h>
#include <objbase.h>
#include <audioclient.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>

#include "en/voice/output.hpp"

namespace en::voice {
namespace {

using Steady = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr milliseconds kRest{10000};  // the device stays open so long after the last word
constexpr milliseconds kLookAgain{1000};  // whether another device became the default
constexpr REFERENCE_TIME kBuffer = 400000;  // 40 ms, in units of 100 ns
constexpr DWORD kWaitMs = 200;

// The interfaces' numbers, written out: the MinGW and the MSVC headers name them in different libraries.
constexpr GUID kEnumerator{0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
constexpr GUID kIEnumerator{0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
constexpr GUID kIClient{0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
constexpr GUID kIRender{0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
constexpr GUID kFloats{0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

struct Com {
  decltype(&CoInitializeEx) begin = nullptr;
  decltype(&CoUninitialize) end = nullptr;
  decltype(&CoCreateInstance) make = nullptr;
  decltype(&CoTaskMemFree) free = nullptr;
};

// GetProcAddress's answer as the function it is, by way of void (*)(), as the WinHTTP transport takes its own.
template <class F>
bool find(HMODULE module, const char* name, F& out) {
  // SAFETY: the address of the export `name` of the system's ole32.dll. `F` is that export's own type, taken from its
  // declaration in the system's headers (decltype); a missing export stays null and leaves the output without a device.
  out = reinterpret_cast<F>(reinterpret_cast<void (*)()>(GetProcAddress(module, name)));
  return out != nullptr;
}

const Com* com() {
  static const Com kCom = [] {
    Com c;
    std::wstring path(MAX_PATH, L'\0');
    const UINT n = GetSystemDirectoryW(path.data(), static_cast<UINT>(path.size()));
    if (n == 0 || n >= path.size()) return c;
    path.resize(n);
    path += L"\\ole32.dll";
    const HMODULE module = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module == nullptr) return c;
    Com all;
    const bool whole = find(module, "CoInitializeEx", all.begin) && find(module, "CoUninitialize", all.end) &&
                       find(module, "CoCreateInstance", all.make) && find(module, "CoTaskMemFree", all.free);
    return whole ? all : c;
  }();
  return kCom.make != nullptr ? &kCom : nullptr;
}

// One reference to a COM object.
template <class T>
class Held {
 public:
  Held() = default;
  explicit Held(void* p) : p_(static_cast<T*>(p)) {}
  ~Held() {
    if (p_ != nullptr) p_->Release();
  }
  Held(Held&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
  Held& operator=(Held&& o) noexcept {
    std::swap(p_, o.p_);
    return *this;
  }
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;
  T* operator->() const { return p_; }
  explicit operator bool() const { return p_ != nullptr; }

 private:
  T* p_ = nullptr;
};

struct Apartment {
  const Com& c;
  const HRESULT got;
  explicit Apartment(const Com& com) : c(com), got(com.begin(nullptr, COINIT_MULTITHREADED)) {}
  ~Apartment() {
    if (SUCCEEDED(got)) c.end();
  }
  Apartment(const Apartment&) = delete;
  Apartment& operator=(const Apartment&) = delete;
};

struct Event {
  HANDLE h = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  Event() = default;
  ~Event() {
    if (h != nullptr) CloseHandle(h);
  }
  Event(const Event&) = delete;
  Event& operator=(const Event&) = delete;
};

// The default device and its name with the system; both empty when there is none.
std::pair<Held<IMMDevice>, std::wstring> device_of(const Com& c, IMMDeviceEnumerator& all, HRESULT& hr) {
  IMMDevice* d = nullptr;
  hr = all.GetDefaultAudioEndpoint(eRender, eConsole, &d);
  if (FAILED(hr) || d == nullptr) return {};
  Held<IMMDevice> held(d);
  LPWSTR id = nullptr;
  std::wstring name;
  if (SUCCEEDED(d->GetId(&id)) && id != nullptr) {
    name = id;
    c.free(id);
  }
  return {std::move(held), std::move(name)};
}

}  // namespace

bool Output::play() {
  const Com* c = com();
  if (c == nullptr) return false;
  const Apartment apartment(*c);
  const auto refused = [this](HRESULT hr) {
    refusal_.store(static_cast<std::uint32_t>(hr), std::memory_order_relaxed);
    return false;
  };
  if (FAILED(apartment.got) && apartment.got != RPC_E_CHANGED_MODE) return refused(apartment.got);
  void* p = nullptr;
  HRESULT hr = c->make(kEnumerator, nullptr, CLSCTX_ALL, kIEnumerator, &p);
  if (FAILED(hr)) return refused(hr);
  const Held<IMMDeviceEnumerator> all(p);
  const auto [device, name] = device_of(*c, *all.operator->(), hr);
  if (!device) return refused(hr);
  p = nullptr;
  hr = device->Activate(kIClient, CLSCTX_ALL, nullptr, &p);
  if (FAILED(hr)) return refused(hr);
  const Held<IAudioClient> client(p);
  WAVEFORMATEXTENSIBLE form{};
  form.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
  form.Format.nChannels = 2;
  form.Format.nSamplesPerSec = kMixRate;
  form.Format.wBitsPerSample = 32;
  form.Format.nBlockAlign = 8;
  form.Format.nAvgBytesPerSec = kMixRate * 8;
  form.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
  form.Samples.wValidBitsPerSample = 32;
  form.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
  form.SubFormat = kFloats;
  // Windows brings our one form to the device's, whatever that is.
  constexpr DWORD kFlags =
      AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
  hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, kFlags, kBuffer, 0, &form.Format, nullptr);
  if (FAILED(hr)) return refused(hr);
  const Event due;
  UINT32 room = 0;
  if (due.h == nullptr) return refused(E_OUTOFMEMORY);
  if (hr = client->SetEventHandle(due.h); FAILED(hr)) return refused(hr);
  if (hr = client->GetBufferSize(&room); FAILED(hr)) return refused(hr);
  p = nullptr;
  if (hr = client->GetService(kIRender, &p); FAILED(hr)) return refused(hr);
  const Held<IAudioRenderClient> render(p);

  const auto fill = [&]() -> HRESULT {
    UINT32 held = 0;
    if (const HRESULT h = client->GetCurrentPadding(&held); FAILED(h)) return h;
    const UINT32 frames = room - std::min(held, room);
    if (frames == 0) return S_OK;
    BYTE* to = nullptr;
    if (const HRESULT h = render->GetBuffer(frames, &to); FAILED(h)) return h;
    mixer_->render(static_cast<float*>(static_cast<void*>(to)), frames);
    return render->ReleaseBuffer(frames, 0);
  };
  if (hr = fill(); FAILED(hr)) return refused(hr);
  if (hr = client->Start(); FAILED(hr)) return refused(hr);
  opened_.fetch_add(1, std::memory_order_relaxed);
  refusal_.store(0, std::memory_order_relaxed);

  Steady::time_point spoke = Steady::now(), looked = spoke;
  int late = 0;
  while (!ending()) {
    const Steady::time_point now = Steady::now();
    if (!mixer_->silent()) {
      spoke = now;
      state_.store(OutputState::Playing, std::memory_order_relaxed);
    } else {
      state_.store(OutputState::Idle, std::memory_order_relaxed);
      if (now - spoke > kRest) break;
    }
    if (now - looked > kLookAgain) {
      looked = now;
      HRESULT found = S_OK;
      if (const auto other = device_of(*c, *all.operator->(), found); other.first && other.second != name) break;
    }
    // A device that asks for nothing for a second is as good as lost.
    if (WaitForSingleObject(due.h, kWaitMs) != WAIT_OBJECT_0) {
      if (++late >= 5) {
        hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        break;
      }
      continue;
    }
    late = 0;
    if (hr = fill(); FAILED(hr)) break;
  }
  client->Stop();
  if (FAILED(hr)) refusal_.store(static_cast<std::uint32_t>(hr), std::memory_order_relaxed);
  return true;  // whoever still speaks is heard again as soon as run() comes round
}

}  // namespace en::voice

#endif  // _WIN32
