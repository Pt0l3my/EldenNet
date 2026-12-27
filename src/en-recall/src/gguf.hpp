#pragma once
// The head of a GGUF file (version 3, little-endian), the form in which the bigger search model is published: what it
// says by name, and where each tensor's numbers lie. Nothing is copied: it all points into the file's bytes.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace en::recall {

class Gguf {
 public:
  // The kinds of numbers that are read here: a float, and one byte a number with a scale for every 32 of them.
  enum class Kind : std::uint32_t { Float = 0, Bytes = 8 };
  static constexpr std::size_t kBlock = 32;          // numbers in a block of Kind::Bytes
  static constexpr std::size_t kBlockSize = 2 + 32;  // its scale, a float of 16 bits, and the numbers

  struct Tensor {
    Kind kind = Kind::Float;
    std::size_t rows = 1, cols = 0;
    std::size_t at = 0;     // into the file
    std::string_view body;  // its bytes
  };

  // What is wrong with the bytes, which must outlive this; nothing when they were read.
  [[nodiscard]] std::optional<std::string> read(std::string_view bytes);

  // What the head says under a name; empty or nothing when it says nothing, or something of another kind.
  [[nodiscard]] std::string_view text(std::string_view key) const;
  [[nodiscard]] std::optional<std::uint64_t> whole(std::string_view key) const;  // a whole number, or yes (1) and no (0)
  [[nodiscard]] std::optional<float> number(std::string_view key) const;
  [[nodiscard]] std::vector<std::string_view> texts(std::string_view key) const;
  [[nodiscard]] std::vector<float> numbers(std::string_view key) const;
  [[nodiscard]] std::vector<std::int32_t> wholes(std::string_view key) const;
  // Null when there is none of that name.
  [[nodiscard]] const Tensor* tensor(std::string_view name) const;

 private:
  struct Said {
    std::uint32_t kind = 0, each = 0;  // `each`: what a list holds
    std::uint64_t count = 1;
    std::string_view body;
  };
  std::unordered_map<std::string_view, Said> said_;
  std::unordered_map<std::string_view, Tensor> tensors_;
};

// A float of 16 bits.
[[nodiscard]] float from_half(std::uint16_t h) noexcept;

}  // namespace en::recall
