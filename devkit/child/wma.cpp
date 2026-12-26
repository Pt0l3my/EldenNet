#include "wma.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmreg.h>
#include <mediaobj.h>
#include <objbase.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

namespace en::dk::child {
namespace {

constexpr std::size_t kRoom = std::size_t{256} << 10;  // of sound, for one call: more than any packet makes

// {2EEB4ADF-4578-4D10-BCA7-BB955F56320A}, CLSID_CWMADecMediaObject: "the Windows Media Audio decoder", in wmadmod.dll.
constexpr GUID kDecoder{0x2eeb4adf, 0x4578, 0x4d10, {0xbc, 0xa7, 0xbb, 0x95, 0x5f, 0x56, 0x32, 0x0a}};
constexpr GUID kMediaObject{0xd8ad0f58, 0x5494, 0x4102, {0x97, 0xc5, 0xec, 0x79, 0x8e, 0x59, 0xbc, 0xf4}};
constexpr GUID kMediaBuffer{0x59eff8b9, 0x938c, 0x4a26, {0x82, 0xf2, 0x95, 0xcb, 0x84, 0xcd, 0xc8, 0x37}};
constexpr GUID kUnknown{0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
constexpr GUID kSound{0x73647561, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
constexpr GUID kWaveFormat{0x05589f81, 0xc356, 0x11ce, {0xbf, 0x01, 0, 0xaa, 0, 0x55, 0x59, 0x5a}};
constexpr GUID packed_as(std::uint16_t format) noexcept {
  return {format, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
}

// MF_E_TRANSFORM_NEED_MORE_INPUT, as this decoder says in its newer way; Wine's says it here too.
constexpr auto kMoreFirst = static_cast<HRESULT>(0xc00d6d72);

Fault fault_of(FaultKind kind, HRESULT why) { return Fault{kind, 0, static_cast<std::uint32_t>(why), 0}; }

struct Release {
  void operator()(IUnknown* p) const noexcept { p->Release(); }
};
template <class T>
using Held = std::unique_ptr<T, Release>;

// Bytes for the decoder, or room for its sound. The decoder may keep it for a while, so it counts who holds it.
class Buffer final : public IMediaBuffer {
 public:
  explicit Buffer(std::size_t room) : bytes_(room) {}
  explicit Buffer(std::span<const std::byte> held)
      : bytes_(held.begin(), held.end()), used_(static_cast<DWORD>(held.size())) {}
  virtual ~Buffer() = default;

  [[nodiscard]] std::span<const std::byte> used() const noexcept { return std::span(bytes_).first(used_); }

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void** out) override {
    if (out == nullptr) return E_POINTER;
    *out = nullptr;
    if (!IsEqualGUID(wanted, kUnknown) && !IsEqualGUID(wanted, kMediaBuffer)) return E_NOINTERFACE;
    *out = static_cast<IMediaBuffer*>(this);
    AddRef();
    return S_OK;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++held_; }
  ULONG STDMETHODCALLTYPE Release() override {
    const ULONG left = --held_;
    if (left == 0) delete this;
    return left;
  }
  HRESULT STDMETHODCALLTYPE SetLength(DWORD length) override {
    if (length > bytes_.size()) return E_INVALIDARG;
    used_ = length;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetMaxLength(DWORD* most) override {
    if (most == nullptr) return E_POINTER;
    *most = static_cast<DWORD>(bytes_.size());
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetBufferAndLength(BYTE** bytes, DWORD* length) override {
    if (bytes == nullptr && length == nullptr) return E_POINTER;
    // SAFETY: the interface's own type for the same bytes.
    if (bytes != nullptr) *bytes = reinterpret_cast<BYTE*>(bytes_.data());
    if (length != nullptr) *length = used_;
    return S_OK;
  }

 private:
  std::vector<std::byte> bytes_;
  DWORD used_ = 0;
  std::atomic<ULONG> held_{1};
};

// COM, for as long as a decoder is held. Its library is loaded here, for the program has no other use for it.
class Com {
 public:
  Com() : library_(LoadLibraryExW(L"ole32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
    const auto begin = function<decltype(&CoInitializeEx)>("CoInitializeEx");
    begun_ = begin != nullptr && SUCCEEDED(begin(nullptr, COINIT_MULTITHREADED));
  }
  Com(const Com&) = delete;
  Com& operator=(const Com&) = delete;
  ~Com() {
    if (!begun_) return;
    if (const auto finish = function<decltype(&CoUninitialize)>("CoUninitialize"); finish != nullptr) finish();
  }
  [[nodiscard]] HRESULT make(const GUID& what, const GUID& as, void** out) const {
    const auto create = function<decltype(&CoCreateInstance)>("CoCreateInstance");
    return begun_ && create != nullptr ? create(what, nullptr, CLSCTX_INPROC_SERVER, as, out) : E_NOTIMPL;
  }

 private:
  template <class F>
  [[nodiscard]] F function(const char* name) const noexcept {
    if (library_ == nullptr) return nullptr;
    // SAFETY: the function's own type, from the system's header, for the library's function of that name.
    return reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(library_, name)));
  }
  HMODULE library_ = nullptr;  // stays loaded: the decoder's own library needs it too
  bool begun_ = false;
};

// WAVEFORMATEX with what follows it.
std::vector<std::byte> format_of(const WAVEFORMATEX& head, std::span<const std::byte> more) {
  std::vector<std::byte> out(sizeof head + more.size());
  std::memcpy(out.data(), &head, sizeof head);
  std::copy(more.begin(), more.end(), out.begin() + sizeof head);
  return out;
}
DMO_MEDIA_TYPE type_of(std::uint16_t format, std::vector<std::byte>& head, std::uint32_t at_once, bool same) {
  DMO_MEDIA_TYPE type{};
  type.majortype = kSound, type.subtype = packed_as(format), type.formattype = kWaveFormat;
  type.bFixedSizeSamples = same ? TRUE : FALSE;
  type.lSampleSize = at_once;
  type.cbFormat = static_cast<ULONG>(head.size());
  // SAFETY: the structure's own type for the bytes of the format, which outlive the call it is handed to.
  type.pbFormat = reinterpret_cast<BYTE*>(head.data());
  return type;
}

// All the sound the decoder has for now. `enough` once no more of it is wanted.
std::optional<Fault> take_out(IMediaObject& decoder, const TakeSamples& take, bool& enough) {
  for (bool more = true; more && !enough;) {
    const Held<Buffer> room(new Buffer(kRoom));
    DMO_OUTPUT_DATA_BUFFER out{};
    out.pBuffer = room.get();
    DWORD status = 0;
    const HRESULT made = decoder.ProcessOutput(0, 1, &out, &status);
    if (made == S_FALSE || made == kMoreFirst) break;
    if (FAILED(made)) return fault_of(FaultKind::Malformed, made);
    const auto bytes = room->used();
    std::vector<std::int16_t> samples(bytes.size() / 2);
    std::memcpy(samples.data(), bytes.data(), samples.size() * 2);
    if (!samples.empty()) enough = !take(samples);
    more = (out.dwStatus & DMO_OUTPUT_DATA_BUFFERF_INCOMPLETE) != 0 && !samples.empty();
  }
  return std::nullopt;
}

}  // namespace

std::optional<Fault> decode_wma(const WmaPackets& sound, const TakeSamples& take) {
  if (sound.more.size() > 1024 || sound.each == 0) return fault_of(FaultKind::Malformed, 0);
  const Com com;
  void* made = nullptr;
  if (const HRESULT failed = com.make(kDecoder, kMediaObject, &made); FAILED(failed) || made == nullptr) {
    return fault_of(FaultKind::Unsupported, failed);
  }
  // SAFETY: what it was asked for as.
  const Held<IMediaObject> decoder(static_cast<IMediaObject*>(made));

  WAVEFORMATEX in{sound.format, sound.channels, sound.rate, sound.a_second, sound.each, 16,
                  static_cast<WORD>(sound.more.size())};
  auto in_head = format_of(in, sound.more);
  const auto in_type = type_of(sound.format, in_head, sound.each, true);
  if (const HRESULT failed = decoder->SetInputType(0, &in_type, 0); failed != S_OK) {
    return fault_of(FaultKind::Unsupported, failed);
  }
  const auto frame = static_cast<WORD>(sound.channels * 2);
  const WAVEFORMATEX out{WAVE_FORMAT_PCM, sound.channels, sound.rate, sound.rate * frame, frame, 16, 0};
  auto out_head = format_of(out, {});
  const auto out_type = type_of(WAVE_FORMAT_PCM, out_head, frame, true);
  if (const HRESULT failed = decoder->SetOutputType(0, &out_type, 0); failed != S_OK) {
    return fault_of(FaultKind::Unsupported, failed);
  }

  bool enough = false;
  for (std::size_t at = 0; at + sound.each <= sound.packets.size() && !enough; at += sound.each) {
    const Held<Buffer> packet(new Buffer(sound.packets.subspan(at, sound.each)));
    const HRESULT taken = decoder->ProcessInput(0, packet.get(), DMO_INPUT_DATA_BUFFERF_SYNCPOINT, 0, 0);
    if (FAILED(taken)) return fault_of(FaultKind::Malformed, taken);
    if (auto fault = take_out(*decoder, take, enough)) return fault;
  }
  if (enough) return std::nullopt;
  if (FAILED(decoder->Discontinuity(0))) return std::nullopt;  // its last bit of sound is all that is lost
  return take_out(*decoder, take, enough);
}

}  // namespace en::dk::child

#else

namespace en::dk::child {
std::optional<Fault> decode_wma(const WmaPackets&, const TakeSamples&) {
  return Fault{FaultKind::Unsupported, 0, 0, 0};
}
}  // namespace en::dk::child

#endif
