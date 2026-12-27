#include "gguf.hpp"

#include <bit>
#include <cmath>
#include <cstring>

namespace en::recall {
namespace {

static_assert(std::endian::native == std::endian::little, "the file is read as it lies");

enum : std::uint32_t { kU8, kI8, kU16, kI16, kU32, kI32, kF32, kBool, kText, kList, kU64, kI64, kF64 };

// The bytes of one thing of a kind; 0 for a text, a list and what is no kind.
std::size_t size_of(std::uint32_t kind) {
  switch (kind) {
    case kU8:
    case kI8:
    case kBool: return 1;
    case kU16:
    case kI16: return 2;
    case kU32:
    case kI32:
    case kF32: return 4;
    case kU64:
    case kI64:
    case kF64: return 8;
    default: return 0;
  }
}

// Takes one thing after the other off the front; once something is missing, nothing more is given.
class Reader {
 public:
  explicit Reader(std::string_view bytes) : all_(bytes) {}
  template <class T>
  T number() {
    T out{};
    const std::string_view from = take(sizeof(T));
    if (!from.empty()) std::memcpy(&out, from.data(), sizeof(T));
    return out;
  }
  std::string_view take(std::uint64_t n) {
    if (!whole_ || n > all_.size() - at_) {
      whole_ = false;
      return {};
    }
    const std::string_view out = all_.substr(at_, static_cast<std::size_t>(n));
    at_ += static_cast<std::size_t>(n);
    return out;
  }
  std::string_view text() { return take(number<std::uint64_t>()); }
  [[nodiscard]] bool whole() const { return whole_; }
  [[nodiscard]] std::size_t at() const { return at_; }

 private:
  std::string_view all_;
  std::size_t at_ = 0;
  bool whole_ = true;
};

constexpr std::uint64_t kSideMax = 1u << 20;  // no side of a net is longer, so nothing below overflows

}  // namespace

std::optional<std::string> Gguf::read(std::string_view bytes) {
  Reader in(bytes);
  if (in.take(4) != "GGUF") return "no search model";
  if (in.number<std::uint32_t>() != 3) return "a form this version doesn't read";
  const auto tensors = in.number<std::uint64_t>();
  const auto things = in.number<std::uint64_t>();
  for (std::uint64_t n = 0; n < things && in.whole(); ++n) {
    const std::string_view key = in.text();
    Said s;
    s.kind = in.number<std::uint32_t>();
    if (s.kind == kList) {
      s.each = in.number<std::uint32_t>();
      s.count = in.number<std::uint64_t>();
    }
    const std::uint32_t each = s.kind == kList ? s.each : s.kind;
    const std::size_t from = in.at();
    if (each == kText) {
      for (std::uint64_t i = 0; i < s.count && in.whole(); ++i) (void)in.text();
    } else if (const std::size_t size = size_of(each); size != 0 && s.count <= bytes.size() / size) {
      (void)in.take(s.count * size);
    } else {
      return "its head can't be read";
    }
    if (in.whole()) s.body = bytes.substr(from, in.at() - from);
    said_[key] = s;
  }
  struct Place {
    std::string_view name;
    std::uint64_t at;
    Tensor t;
  };
  std::vector<Place> places;
  for (std::uint64_t n = 0; n < tensors && in.whole(); ++n) {
    Place p{in.text(), 0, {}};
    const auto sides = in.number<std::uint32_t>();
    if (in.whole() && (sides == 0 || sides > 2)) return "a tensor of a shape this version doesn't read";
    std::uint64_t side[2] = {1, 1};
    for (std::uint32_t d = 0; d < sides; ++d) side[d] = in.number<std::uint64_t>();
    const auto kind = in.number<std::uint32_t>();
    p.at = in.number<std::uint64_t>();
    if (!in.whole()) break;
    if (side[0] == 0 || side[0] > kSideMax || side[1] == 0 || side[1] > kSideMax) return "its sizes don't fit";
    p.t.cols = static_cast<std::size_t>(side[0]);
    p.t.rows = static_cast<std::size_t>(side[1]);
    p.t.kind = static_cast<Kind>(kind);
    if ((p.t.kind != Kind::Float && p.t.kind != Kind::Bytes) ||
        (p.t.kind == Kind::Bytes && p.t.cols % kBlock != 0)) {
      return "numbers of a kind this version doesn't read";
    }
    places.push_back(p);
  }
  if (!in.whole()) return "cut short in its head";
  const std::uint64_t line = whole("general.alignment").value_or(32);
  if (line == 0 || line > 4096) return "its head can't be read";
  const std::uint64_t base = (in.at() + line - 1) / line * line;
  for (Place& p : places) {
    const std::size_t row = p.t.kind == Kind::Bytes ? p.t.cols / kBlock * kBlockSize : p.t.cols * sizeof(float);
    const std::uint64_t size = static_cast<std::uint64_t>(row) * p.t.rows;
    if (base > bytes.size() || p.at > bytes.size() - base || size > bytes.size() - base - p.at) return "cut short";
    p.t.at = static_cast<std::size_t>(base + p.at);
    p.t.body = bytes.substr(p.t.at, static_cast<std::size_t>(size));
    tensors_[p.name] = p.t;
  }
  return std::nullopt;
}

std::string_view Gguf::text(std::string_view key) const {
  const auto it = said_.find(key);
  return it != said_.end() && it->second.kind == kText ? it->second.body.substr(sizeof(std::uint64_t))
                                                       : std::string_view();
}

std::optional<std::uint64_t> Gguf::whole(std::string_view key) const {
  const auto it = said_.find(key);
  if (it == said_.end()) return std::nullopt;
  Reader in(it->second.body);
  switch (it->second.kind) {
    case kBool:
    case kU8: return in.number<std::uint8_t>();
    case kU16: return in.number<std::uint16_t>();
    case kU32: return in.number<std::uint32_t>();
    case kU64: return in.number<std::uint64_t>();
    default: return std::nullopt;
  }
}

std::optional<float> Gguf::number(std::string_view key) const {
  const auto it = said_.find(key);
  if (it == said_.end() || it->second.kind != kF32) return std::nullopt;
  return Reader(it->second.body).number<float>();
}

std::vector<std::string_view> Gguf::texts(std::string_view key) const {
  std::vector<std::string_view> out;
  const auto it = said_.find(key);
  if (it == said_.end() || it->second.kind != kList || it->second.each != kText) return out;
  Reader in(it->second.body);
  out.reserve(static_cast<std::size_t>(it->second.count));  // each took eight bytes of the file or more
  for (std::uint64_t n = 0; n < it->second.count; ++n) out.push_back(in.text());
  return out;
}

std::vector<float> Gguf::numbers(std::string_view key) const {
  const auto it = said_.find(key);
  if (it == said_.end() || it->second.kind != kList || it->second.each != kF32) return {};
  std::vector<float> out(static_cast<std::size_t>(it->second.count));
  if (!out.empty()) std::memcpy(out.data(), it->second.body.data(), it->second.body.size());
  return out;
}

std::vector<std::int32_t> Gguf::wholes(std::string_view key) const {
  const auto it = said_.find(key);
  if (it == said_.end() || it->second.kind != kList || (it->second.each != kI32 && it->second.each != kU32)) return {};
  std::vector<std::int32_t> out(static_cast<std::size_t>(it->second.count));
  if (!out.empty()) std::memcpy(out.data(), it->second.body.data(), it->second.body.size());
  return out;
}

const Gguf::Tensor* Gguf::tensor(std::string_view name) const {
  const auto it = tensors_.find(name);
  return it != tensors_.end() ? &it->second : nullptr;
}

float from_half(std::uint16_t h) noexcept {
  const int power = (h >> 10) & 0x1F;
  const auto part = static_cast<float>(h & 0x3FF);
  const float size = power == 0    ? std::ldexp(part, -24)
                     : power == 31 ? 0.0F  // no number: a scale that says nothing
                                   : std::ldexp(part + 1024.0F, power - 25);
  return (h & 0x8000) != 0 ? -size : size;
}

}  // namespace en::recall
