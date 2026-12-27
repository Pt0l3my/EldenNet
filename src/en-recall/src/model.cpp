#include "en/recall/model.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <utility>

#include "curve.hpp"
#include "everyday.hpp"
#include "kernels.hpp"
#include "modern.hpp"
#include "pieces.hpp"

namespace en::recall {
namespace {

static_assert(std::endian::native == std::endian::little, "the model's file is read as it lies");

constexpr std::string_view kMagic = "ENRECALL";
constexpr std::uint32_t kForm = 1;
constexpr std::size_t kFront = 16;  // the magic, the form and the head's length
constexpr std::size_t kHeadMax = 1u << 20;
constexpr std::size_t kSideMax = 1u << 20;  // no side of a net is longer: what is read is multiplied without overflow

using Floats = std::vector<float>;

struct Matrix {
  const std::int8_t* w = nullptr;  // into the file's bytes
  Floats scale, bias;
};

struct Norm {
  Floats stretch, shift;
};

struct Layer {
  Matrix q, k, v, o, up, down;
  Norm norm1, norm2;
};

void normalise(float* x, std::size_t n, std::size_t dims, const Norm& by) {
  constexpr float kLeast = 1e-12F;
  for (std::size_t t = 0; t < n; ++t, x += dims) {
    float mean = 0;
    for (std::size_t d = 0; d < dims; ++d) mean += x[d];
    mean /= static_cast<float>(dims);
    float spread = 0;
    for (std::size_t d = 0; d < dims; ++d) spread += (x[d] - mean) * (x[d] - mean);
    const float by_one = 1.0F / std::sqrt(spread / static_cast<float>(dims) + kLeast);
    for (std::size_t d = 0; d < dims; ++d) x[d] = (x[d] - mean) * by_one * by.stretch[d] + by.shift[d];
  }
}

class Net final : public Model {
 public:
  // What is wrong with the file; nothing when it was taken.
  std::optional<std::string> read(std::string bytes, Way way) {
    bytes_ = std::move(bytes);
    kernels_ = way == Way::Plain ? &plain_kernels() : &best_kernels();
    if (bytes_.size() < kFront || std::string_view(bytes_).substr(0, kMagic.size()) != kMagic) return "no search model";
    std::uint32_t form = 0, head_size = 0;
    std::memcpy(&form, bytes_.data() + 8, 4);
    std::memcpy(&head_size, bytes_.data() + 12, 4);
    if (form != kForm) return "a form this version doesn't read";
    if (head_size > kHeadMax || head_size > bytes_.size() - kFront) return "cut short in its head";
    head_ = nlohmann::json::parse(bytes_.begin() + static_cast<std::ptrdiff_t>(kFront),
                                  bytes_.begin() + static_cast<std::ptrdiff_t>(kFront + head_size), nullptr, false);
    if (!head_.is_object()) return "its head can't be read";
    body_ = std::string_view(bytes_).substr(kFront + head_size);
    if (text("net") != "bert" || text("cut") != "wordpiece") return "a net this version doesn't know";
    name_ = text("name");
    ask_ = text("ask");
    least_ = share("least");
    twin_ = share("twin");
    everyday_ = share("everyday");
    words_ = side("words");
    dims_ = side("dims");
    places_ = side("places");
    inner_ = side("inner");
    heads_ = side("heads");
    const std::size_t layers = side("layers");
    if (words_ == 0 || dims_ == 0 || places_ < 4 || inner_ == 0 || heads_ == 0 || layers == 0 || layers > 64 ||
        dims_ % heads_ != 0 || least_ <= 0 || twin_ <= least_ || twin_ >= 1) {
      return "its sizes don't fit";
    }
    word_.w = matrix("words", words_, dims_, word_.scale);
    place_ = floats("places", places_ * dims_);
    first_ = norm("norm");
    layers_.resize(layers);
    for (std::size_t n = 0; n < layers; ++n) {
      const std::string at = std::to_string(n) + ".";
      Layer& l = layers_[n];
      const auto one = [&](const char* what, std::size_t rows, std::size_t cols) {
        Matrix m;
        m.w = matrix(at + what, rows, cols, m.scale);
        m.bias = floats(at + what + "+", rows);
        return m;
      };
      l.q = one("q", dims_, dims_);
      l.k = one("k", dims_, dims_);
      l.v = one("v", dims_, dims_);
      l.o = one("o", dims_, dims_);
      l.up = one("up", inner_, dims_);
      l.down = one("down", dims_, inner_);
      l.norm1 = norm(at + "norm1");
      l.norm2 = norm(at + "norm2");
    }
    const std::string_view list = part("pieces", side("pieces", kHeadMax * 16), 1);
    if (!whole_ || read_ != body_.size()) return "cut short, or its parts don't fit its sizes";
    if (static_cast<std::size_t>(std::count(list.begin(), list.end(), '\n')) + 1 != words_ || !pieces_.read(list)) {
      return "its word list doesn't fit";
    }
    head_ = nullptr;
    return std::nullopt;
  }

  std::string_view name() const noexcept override { return name_; }
  std::size_t dims() const noexcept override { return dims_; }
  float least() const noexcept override { return least_; }
  float twin() const noexcept override { return twin_; }
  bool cjk() const noexcept override { return false; }  // its word list has some of their signs, and no sense of them

  float everyday() const noexcept override { return everyday_; }
  std::vector<std::int32_t> cut(std::string_view text, Side side) const override {
    return side == Side::Asked && !ask_.empty() ? pieces_.cut(ask_ + std::string(text), places_)
                                                : pieces_.cut(text, places_);
  }

  std::vector<float> embed(std::string_view text, Side side) const override {
    const std::vector<std::int32_t> ids = cut(text, side);
    const std::size_t n = ids.size();
    Floats x(n * dims_);
    for (std::size_t t = 0; t < n; ++t) {
      const auto id = static_cast<std::size_t>(ids[t]);
      const std::int8_t* row = word_.w + id * dims_;
      for (std::size_t d = 0; d < dims_; ++d) {
        x[t * dims_ + d] = static_cast<float>(row[d]) * word_.scale[id] + place_[t * dims_ + d];
      }
    }
    normalise(x.data(), n, dims_, first_);
    Floats q(n * dims_), k(n * dims_), v(n * dims_), y(n * dims_), up(n * inner_), share(n);
    for (const Layer& l : layers_) {
      multiply(l.q, x, n, dims_, dims_, q);
      multiply(l.k, x, n, dims_, dims_, k);
      multiply(l.v, x, n, dims_, dims_, v);
      look(q, k, v, n, share, y);
      multiply(l.o, y, n, dims_, dims_, q);
      for (std::size_t i = 0; i < x.size(); ++i) x[i] += q[i];
      normalise(x.data(), n, dims_, l.norm1);
      multiply(l.up, x, n, dims_, inner_, up);
      for (float& u : up) u = curve_(u);
      multiply(l.down, up, n, inner_, dims_, y);
      for (std::size_t i = 0; i < x.size(); ++i) x[i] += y[i];
      normalise(x.data(), n, dims_, l.norm2);
    }
    // The opening piece's numbers stand for the whole text.
    std::vector<float> out(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(dims_));
    const float length = std::sqrt(kernels_->dot(out.data(), out.data(), dims_));
    if (length > 0) {
      for (float& f : out) f /= length;
    }
    return out;
  }

 private:
  void multiply(const Matrix& m, const Floats& x, std::size_t n, std::size_t in, std::size_t out, Floats& y) const {
    kernels_->multiply(x.data(), n, in, m.w, m.scale.data(), m.bias.data(), out, y.data());
  }

  // Each piece looks at all of them, `heads_` times over, and takes of each by how well it answers.
  void look(const Floats& q, const Floats& k, const Floats& v, std::size_t n, Floats& share, Floats& y) const {
    const std::size_t part = dims_ / heads_;
    const float by = 1.0F / std::sqrt(static_cast<float>(part));
    std::fill(y.begin(), y.end(), 0.0F);
    for (std::size_t h = 0; h < heads_; ++h) {
      for (std::size_t t = 0; t < n; ++t) {
        const float* asks = q.data() + t * dims_ + h * part;
        float most = -1e30F;
        for (std::size_t s = 0; s < n; ++s) {
          share[s] = kernels_->dot(asks, k.data() + s * dims_ + h * part, part) * by;
          most = std::max(most, share[s]);
        }
        float all = 0;
        for (float& f : share) all += f = std::exp(f - most);
        float* to = y.data() + t * dims_ + h * part;
        for (std::size_t s = 0; s < n; ++s) {
          const float take = share[s] / all;
          const float* from = v.data() + s * dims_ + h * part;
          for (std::size_t d = 0; d < part; ++d) to[d] += take * from[d];
        }
      }
    }
  }

  // ---- The file ----
  std::string text(const char* key) const {
    const auto it = head_.find(key);
    return it != head_.end() && it->is_string() ? it->get<std::string>() : std::string();
  }
  float share(const char* key) const {  // a number between 0 and 1; 0 when it is none
    const auto it = head_.find(key);
    const double v = it != head_.end() && it->is_number() ? it->get<double>() : 0.0;
    return v > 0 && v < 1 ? static_cast<float>(v) : 0.0F;
  }
  std::size_t side(const char* key, std::size_t most = kSideMax) const {
    const auto it = head_.find(key);
    if (it == head_.end() || !it->is_number_unsigned()) return 0;
    const auto n = it->get<std::uint64_t>();
    return n <= most ? static_cast<std::size_t>(n) : 0;
  }
  // `count` things of `size` bytes, the next part of the file: each begins where the one before it ends, on a line
  // of 64. Empty, and `whole_` false, when the head has it elsewhere or the file hasn't got it.
  std::string_view part(const std::string& key, std::size_t count, std::size_t size) {
    const auto at = head_.find("at");
    if (at != head_.end() && at->is_object()) {
      if (const auto it = at->find(key); it != at->end() && it->is_number_unsigned()) {
        const auto from = it->get<std::uint64_t>();
        if (from == (read_ + 63) / 64 * 64 && from <= body_.size() && count > 0 &&
            count <= (body_.size() - from) / size) {
          read_ = static_cast<std::size_t>(from) + count * size;
          return body_.substr(static_cast<std::size_t>(from), count * size);
        }
      }
    }
    whole_ = false;
    return {};
  }
  Floats floats(const std::string& key, std::size_t count) {
    const std::string_view from = part(key, count, sizeof(float));
    if (from.empty()) return {};  // no room is made for what the file hasn't got
    Floats out(count);
    std::memcpy(out.data(), from.data(), from.size());
    return out;
  }
  Norm norm(const std::string& key) {
    Norm n;
    n.stretch = floats(key, dims_);
    n.shift = floats(key + "+", dims_);
    return n;
  }
  // The matrix's bytes, where they lie, and its scales, which stand behind them.
  const std::int8_t* matrix(const std::string& key, std::size_t rows, std::size_t cols, Floats& scale) {
    const std::size_t body = (rows * cols + 3) / 4 * 4;
    const std::string_view from = part(key, body + rows * sizeof(float), 1);
    if (from.empty()) return nullptr;
    scale.resize(rows);
    std::memcpy(scale.data(), from.data() + body, rows * sizeof(float));
    // SAFETY: char and int8_t are both one byte, and the bytes live as long as this net does.
    return reinterpret_cast<const std::int8_t*>(from.data());
  }

  std::string bytes_;
  std::string_view body_;
  nlohmann::json head_;
  bool whole_ = true;
  std::size_t read_ = 0;  // how far into the body the parts read reach
  std::string name_, ask_;
  float least_ = 0, twin_ = 0, everyday_ = 0;
  std::size_t words_ = 0, dims_ = 0, places_ = 0, inner_ = 0, heads_ = 0;
  Matrix word_;
  Floats place_;
  Norm first_;
  std::vector<Layer> layers_;
  Pieces pieces_;
  Curve curve_;
  const Kernels* kernels_ = nullptr;
};

}  // namespace

proto::Expected<std::shared_ptr<const Model>, std::string> Model::open(std::string bytes, Way way) {
  auto net = std::make_shared<Net>();
  if (auto wrong = net->read(std::move(bytes), way)) return proto::Unexpected{std::move(*wrong)};
  return std::shared_ptr<const Model>(std::move(net));
}

float Model::bound(std::span<const float> asked) const noexcept {
  const std::size_t dims = asked.size();
  if (dims == 0 || dims != this->dims() || !learned_.load(std::memory_order_acquire)) return least();
  const Kernels& kernels = best_kernels();
  std::array<float, 3> near{-1.0F, -1.0F, -1.0F};  // the three nearest, the farthest of them first
  for (std::size_t at = 0; at + dims <= everyday_lines_.size(); at += dims) {
    const float like = kernels.dot(asked.data(), everyday_lines_.data() + at, dims);
    if (like <= near[0]) continue;
    near[0] = like;
    if (near[0] > near[1]) std::swap(near[0], near[1]);
    if (near[1] > near[2]) std::swap(near[1], near[2]);
  }
  return std::max(least(), (near[0] + near[1] + near[2]) / 3.0F - everyday());
}

void Model::learn_everyday() const {
  if (everyday() <= 0) return;
  std::call_once(learning_, [&] {
    std::vector<float> all;
    all.reserve(kEveryday.size() * dims());
    for (const std::string_view line : kEveryday) {
      const std::vector<float> of = embed(line, Side::Asked);
      all.insert(all.end(), of.begin(), of.end());
    }
    everyday_lines_ = std::move(all);
    learned_.store(true, std::memory_order_release);
  });
}

proto::Expected<std::shared_ptr<const Model>, std::string> Model::open_file(const std::filesystem::path& path,
                                                                           Way way) {
  struct File {
    std::ifstream in;
    std::mutex one;
  };
  const auto file = std::make_shared<File>();
  file->in.open(path, std::ios::binary | std::ios::ate);
  const std::streamoff size = file->in ? static_cast<std::streamoff>(file->in.tellg()) : -1;
  constexpr std::streamoff kMost = std::streamoff{1} << 30;
  if (size <= 0 || size > kMost) return proto::Unexpected{std::string("the file can't be read")};
  const auto read = [file](std::uint64_t from, std::span<char> to) {
    const std::scoped_lock lock(file->one);
    file->in.clear();
    file->in.seekg(static_cast<std::streamoff>(from));
    return static_cast<bool>(file->in.read(to.data(), static_cast<std::streamsize>(to.size())));
  };
  std::string bytes(static_cast<std::size_t>(size), '\0');
  if (!read(0, bytes)) return proto::Unexpected{std::string("the file can't be read")};
  if (!bytes.starts_with("GGUF")) return open(std::move(bytes), way);
  return open_modern(bytes, read, way == Way::Plain ? plain_kernels() : best_kernels(), path.stem().string());
}

std::string pack(std::span<const float> v) {
  float most = 0;
  for (const float f : v) most = std::max(most, std::fabs(f));
  std::string out(v.size(), '\0');
  if (!(most > 0)) return out;
  for (std::size_t i = 0; i < v.size(); ++i) {
    out[i] = static_cast<char>(static_cast<std::int8_t>(std::lround(v[i] / most * 127.0F)));
  }
  return out;
}

float likeness(std::span<const float> asked, std::string_view kept) noexcept {
  if (asked.size() != kept.size() || asked.empty()) return 0;
  float dot = 0, a = 0, b = 0;
  for (std::size_t i = 0; i < asked.size(); ++i) {
    const auto k = static_cast<float>(static_cast<std::int8_t>(kept[i]));
    dot += asked[i] * k;
    a += asked[i] * asked[i];
    b += k * k;
  }
  return a > 0 && b > 0 ? dot / std::sqrt(a * b) : 0;
}

float likeness(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size() || a.empty()) return 0;
  std::int32_t dot = 0, x = 0, y = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const auto p = static_cast<std::int32_t>(static_cast<std::int8_t>(a[i]));
    const auto q = static_cast<std::int32_t>(static_cast<std::int8_t>(b[i]));
    dot += p * q;
    x += p * p;
    y += q * q;
  }
  return x > 0 && y > 0 ? static_cast<float>(dot) / std::sqrt(static_cast<float>(x) * static_cast<float>(y)) : 0;
}

}  // namespace en::recall
