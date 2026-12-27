#pragma once
// Cuts a text into the pieces of a published word list, as BERT's uncased nets have it (WordPiece): small letters
// without marks, words apart at spaces and at every sign, and each word the longest pieces from its front.
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace en::recall {

class Pieces {
 public:
  // The list's bytes, a piece a line, which must outlive this. False: one of the four pieces every list has is missing.
  [[nodiscard]] bool read(std::string_view list);
  // The text's pieces, with the opening and the closing one, `most` in all.
  [[nodiscard]] std::vector<std::int32_t> cut(std::string_view text, std::size_t most) const;

 private:
  void word(std::string_view w, std::size_t letters, std::vector<std::int32_t>& out) const;

  std::unordered_map<std::string_view, std::int32_t> first_;   // a word's first piece
  std::unordered_map<std::string_view, std::int32_t> inside_;  // the ones that go on, without their "##"
  std::int32_t open_ = 0, close_ = 0, unknown_ = 0;
};

}  // namespace en::recall
