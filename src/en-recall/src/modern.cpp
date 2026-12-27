#include "modern.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

#include "curve.hpp"
#include "gguf.hpp"
#include "merges.hpp"

namespace en::recall {
namespace {

using Floats = std::vector<float>;

constexpr std::string_view kArch = "modern-bert";
constexpr std::size_t kPlaces = 256;  // the longest text, in pieces; the net itself would take 8,192

struct Matrix {
  std::vector<std::int8_t> w;
  Floats scale;  // one for every kBlock numbers of a row
};

struct Layer {
  Floats norm1, norm2;  // the first layer has no norm1: its text comes with the net's own first norm
  Matrix qkv, o, up, down;
};

// A row out of the file: its numbers, and a scale for every kBlock of them.
void unpack(std::string_view row, std::int8_t* w, float* scale) {
  for (std::size_t at = 0; at + Gguf::kBlockSize <= row.size(); at += Gguf::kBlockSize, w += kBlock) {
    std::uint16_t half = 0;
    std::memcpy(&half, row.data() + at, sizeof half);
    *scale++ = from_half(half);
    std::memcpy(w, row.data() + at + sizeof half, kBlock);
  }
}

void normalise(float* x, std::size_t n, std::size_t dims, const Floats& stretch, float least) {
  for (std::size_t t = 0; t < n; ++t, x += dims) {
    float mean = 0;
    for (std::size_t d = 0; d < dims; ++d) mean += x[d];
    mean /= static_cast<float>(dims);
    float spread = 0;
    for (std::size_t d = 0; d < dims; ++d) spread += (x[d] - mean) * (x[d] - mean);
    const float by = 1.0F / std::sqrt(spread / static_cast<float>(dims) + least);
    for (std::size_t d = 0; d < dims; ++d) x[d] = (x[d] - mean) * by * stretch[d];
  }
}

class Modern final : public Model {
 public:
  Modern(Rows rows, const Kernels& kernels, std::string name)
      : rows_(std::move(rows)), kernels_(kernels), name_(std::move(name)) {}

  std::optional<std::string> read(std::string_view bytes) {
    Gguf file;
    if (auto wrong = file.read(bytes)) return wrong;
    if (file.text("general.architecture") != kArch) return "a net this version doesn't know";
    const auto said = [&](std::string_view key) {
      const auto n = file.whole(std::string(kArch) + std::string(key));
      return n && *n <= (1u << 20) ? static_cast<std::size_t>(*n) : 0;
    };
    const std::string_view curve = file.text(std::string(kArch) + ".hidden_activation");
    if (!curve.empty() && curve != "gelu") return "a net this version doesn't know";
    dims_ = said(".embedding_length");
    inner_ = said(".feed_forward_length");
    heads_ = said(".attention.head_count");
    near_ = said(".attention.sliding_window") / 2;
    every_ = said(".attention.sliding_window_pattern");
    const std::size_t layers = said(".block_count");
    least_ = file.number(std::string(kArch) + ".attention.layer_norm_epsilon").value_or(1e-5F);
    const float turn = file.number(std::string(kArch) + ".rope.freq_base").value_or(0);
    const float turn_near = file.number(std::string(kArch) + ".rope.freq_base_swa").value_or(turn);
    if (dims_ == 0 || inner_ == 0 || heads_ == 0 || dims_ % (heads_ * 2) != 0 || layers == 0 || layers > 64 ||
        near_ == 0 || every_ == 0 || !(turn > 1) || !(turn_near > 1)) {
      return "its sizes don't fit";
    }
    if (!pieces_.read(file)) return "its word list doesn't fit";
    const Gguf::Tensor* word = file.tensor("token_embd.weight");
    if (word == nullptr || word->kind != Gguf::Kind::Bytes || word->cols != dims_ || word->rows != pieces_.size()) {
      return "its word list doesn't fit";
    }
    word_at_ = word->at;
    bool whole = floats(file, "token_embd_norm.weight", first_) && floats(file, "output_norm.weight", last_);
    layers_.resize(layers);
    for (std::size_t n = 0; n < layers && whole; ++n) {
      Layer& l = layers_[n];
      const std::string at = "blk." + std::to_string(n) + ".";
      whole = (n == 0 || floats(file, at + "attn_norm.weight", l.norm1)) &&
              floats(file, at + "ffn_norm.weight", l.norm2) &&
              matrix(file, at + "attn_qkv.weight", dims_ * 3, dims_, l.qkv) &&
              matrix(file, at + "attn_output.weight", dims_, dims_, l.o) &&
              matrix(file, at + "ffn_up.weight", inner_ * 2, dims_, l.up) &&
              matrix(file, at + "ffn_down.weight", dims_, inner_, l.down);
    }
    if (!whole) return "a part is missing, or doesn't fit its sizes";
    wide_ = turns(turn);
    close_ = turns(turn_near);
    return std::nullopt;
  }

  std::string_view name() const noexcept override { return name_; }
  std::size_t dims() const noexcept override { return dims_; }
  // Its author's file names neither. `least` was measured with BGE-small's, on 0023 §4's lines; `twin` on 36 invented
  // memories, each beside a second telling and one close by that says something else (WHY§2096).
  float least() const noexcept override { return 0.27F; }
  float twin() const noexcept override { return 0.88F; }
  bool cjk() const noexcept override { return true; }  // measured (WHY§2099)
  // The most that keeps every right memory of tests/recall, as BGE-small's 0.08 does.
  float everyday() const noexcept override { return 0.16F; }
  // The net makes no difference between the two sides.
  std::vector<std::int32_t> cut(std::string_view text, Side) const override { return pieces_.cut(text, kPlaces); }

  std::vector<float> embed(std::string_view text, Side side) const override {
    const std::vector<std::int32_t> ids = cut(text, side);
    const std::size_t n = ids.size();
    Floats x(n * dims_);
    std::string row(dims_ / kBlock * Gguf::kBlockSize, '\0');
    std::vector<std::int8_t> w(dims_);
    Floats scale(dims_ / kBlock);
    for (std::size_t t = 0; t < n; ++t) {
      if (!rows_(word_at_ + static_cast<std::uint64_t>(ids[t]) * row.size(), row)) return Floats(dims_);
      unpack(row, w.data(), scale.data());
      for (std::size_t d = 0; d < dims_; ++d) x[t * dims_ + d] = static_cast<float>(w[d]) * scale[d / kBlock];
    }
    normalise(x.data(), n, dims_, first_, least_);
    Floats y(n * dims_), all(n * dims_ * 3), up(n * inner_ * 2), half(n * inner_), share(n);
    for (std::size_t i = 0; i < layers_.size(); ++i) {
      const Layer& l = layers_[i];
      y = x;
      if (i > 0) normalise(y.data(), n, dims_, l.norm1, least_);
      multiply(l.qkv, y, n, dims_, dims_ * 3, all);
      // Every so many layers a piece looks at the whole text, in the others at what stands near it.
      const bool far = i % every_ == 0;
      look(all, n, far ? wide_ : close_, far ? n : near_, share, y);
      Floats& back = all;
      multiply(l.o, y, n, dims_, dims_, back);
      for (std::size_t k = 0; k < x.size(); ++k) x[k] += back[k];
      y = x;
      normalise(y.data(), n, dims_, l.norm2, least_);
      multiply(l.up, y, n, dims_, inner_ * 2, up);
      // One half opens and closes the way for the other.
      for (std::size_t t = 0; t < n; ++t) {
        const float* from = up.data() + t * inner_ * 2;
        for (std::size_t d = 0; d < inner_; ++d) half[t * inner_ + d] = curve_(from[d]) * from[inner_ + d];
      }
      multiply(l.down, half, n, inner_, dims_, y);
      for (std::size_t k = 0; k < x.size(); ++k) x[k] += y[k];
    }
    normalise(x.data(), n, dims_, last_, least_);
    // All pieces together, the opening and the closing one among them, stand for the text.
    Floats out(dims_);
    for (std::size_t t = 0; t < n; ++t) {
      for (std::size_t d = 0; d < dims_; ++d) out[d] += x[t * dims_ + d];
    }
    const float length = std::sqrt(kernels_.dot(out.data(), out.data(), dims_));
    if (length > 0) {
      for (float& f : out) f /= length;
    }
    return out;
  }

 private:
  void multiply(const Matrix& m, const Floats& x, std::size_t n, std::size_t in, std::size_t out, Floats& y) const {
    kernels_.multiply_blocks(x.data(), n, in, m.w.data(), m.scale.data(), out, y.data());
  }

  // How far each half pair of a head's numbers is turned at each place: its cosine and its sine.
  Floats turns(float base) const {
    const std::size_t half = dims_ / heads_ / 2;
    const double step = std::pow(static_cast<double>(base), -1.0 / static_cast<double>(half));
    Floats out(kPlaces * half * 2);
    for (std::size_t t = 0; t < kPlaces; ++t) {
      for (std::size_t d = 0; d < half; ++d) {
        const double by = static_cast<double>(t) * std::pow(step, static_cast<double>(d));
        out[(t * half + d) * 2] = static_cast<float>(std::cos(by));
        out[(t * half + d) * 2 + 1] = static_cast<float>(std::sin(by));
      }
    }
    return out;
  }

  // Each piece looks at those within `reach`, `heads_` times over, and takes of each by how well it answers. Where a
  // piece stands is told by turning what it asks and what it answers with, the further on the more.
  void look(Floats& all, std::size_t n, const Floats& turns, std::size_t reach, Floats& share, Floats& y) const {
    const std::size_t part = dims_ / heads_, half = part / 2;
    const float by = 1.0F / std::sqrt(static_cast<float>(part));
    for (std::size_t t = 0; t < n; ++t) {
      const float* turn = turns.data() + t * half * 2;
      for (std::size_t h = 0; h < heads_ * 2; ++h) {  // what is asked and what it answers with stand side by side
        float* at = all.data() + t * dims_ * 3 + h * part;
        for (std::size_t d = 0; d < half; ++d) {
          const float a = at[d], b = at[half + d], c = turn[d * 2], s = turn[d * 2 + 1];
          at[d] = a * c - b * s;
          at[half + d] = b * c + a * s;
        }
      }
    }
    std::fill(y.begin(), y.end(), 0.0F);
    for (std::size_t h = 0; h < heads_; ++h) {
      for (std::size_t t = 0; t < n; ++t) {
        const std::size_t from = t > reach ? t - reach : 0, to = std::min(n, t + reach + 1);
        const float* asks = all.data() + t * dims_ * 3 + h * part;
        float most = -1e30F;
        for (std::size_t s = from; s < to; ++s) {
          share[s] = kernels_.dot(asks, all.data() + (s * 3 + 1) * dims_ + h * part, part) * by;
          most = std::max(most, share[s]);
        }
        float sum = 0;
        for (std::size_t s = from; s < to; ++s) sum += share[s] = std::exp(share[s] - most);
        float* into = y.data() + t * dims_ + h * part;
        for (std::size_t s = from; s < to; ++s) {
          const float take = share[s] / sum;
          const float* of = all.data() + (s * 3 + 2) * dims_ + h * part;
          for (std::size_t d = 0; d < part; ++d) into[d] += take * of[d];
        }
      }
    }
  }

  // ---- The file ----
  bool floats(const Gguf& file, const std::string& name, Floats& to) const {
    const Gguf::Tensor* t = file.tensor(name);
    if (t == nullptr || t->kind != Gguf::Kind::Float || t->rows != 1 || t->cols != dims_) return false;
    to.resize(dims_);
    std::memcpy(to.data(), t->body.data(), t->body.size());
    return true;
  }
  static bool matrix(const Gguf& file, const std::string& name, std::size_t rows, std::size_t cols, Matrix& m) {
    const Gguf::Tensor* t = file.tensor(name);
    if (t == nullptr || t->kind != Gguf::Kind::Bytes || t->rows != rows || t->cols != cols) return false;
    m.w.resize(rows * cols);
    m.scale.resize(rows * cols / kBlock);
    unpack(t->body, m.w.data(), m.scale.data());
    return true;
  }

  Rows rows_;
  const Kernels& kernels_;
  std::string name_;
  std::size_t dims_ = 0, inner_ = 0, heads_ = 0, near_ = 0, every_ = 0;
  float least_ = 0;
  std::uint64_t word_at_ = 0;
  Floats first_, last_, wide_, close_;
  std::vector<Layer> layers_;
  Merges pieces_;
  Curve curve_;
};

}  // namespace

proto::Expected<std::shared_ptr<const Model>, std::string> open_modern(std::string_view bytes, Rows rows,
                                                                      const Kernels& kernels, std::string name) {
  auto net = std::make_shared<Modern>(std::move(rows), kernels, std::move(name));
  if (auto wrong = net->read(bytes)) return proto::Unexpected{std::move(*wrong)};
  return std::shared_ptr<const Model>(std::move(net));
}

}  // namespace en::recall
