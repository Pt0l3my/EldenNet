#pragma once
// Cuts a text into the pieces of a published word list as SentencePiece's lists have it: every letter begins as a
// piece of its own, the space before a word (the first too) as the sign U+2581, and again and again the two neighbours
// whose piece together stands highest in the list become one. Large and small letters differ, and every language is in
// one list.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gguf.hpp"

namespace en::recall {

class Merges {
 public:
  // The list out of the file's head, copied. False: it isn't there whole, or has no such list.
  [[nodiscard]] bool read(const Gguf& file);
  // The text's pieces, with the opening and the closing one, `most` in all.
  [[nodiscard]] std::vector<std::int32_t> cut(std::string_view text, std::size_t most) const;
  [[nodiscard]] std::size_t size() const noexcept { return score_.size(); }

 private:
  [[nodiscard]] std::string_view piece(std::uint32_t n) const {
    return std::string_view(text_).substr(at_[n], at_[n + 1] - at_[n]);
  }
  // Its number, or -1.
  [[nodiscard]] std::int32_t find(std::string_view p) const;

  std::string text_;               // all pieces, one behind the other
  std::vector<std::uint32_t> at_;  // where each begins, and the end of the last
  std::vector<float> score_;
  std::vector<std::uint32_t> order_;         // those that a text can hold, by their letters
  std::vector<std::int32_t> byte_;           // the piece for a byte that no other piece has, or -1
  std::int32_t open_ = -1, close_ = -1, unknown_ = -1;  // -1: no such piece is put
};

}  // namespace en::recall
