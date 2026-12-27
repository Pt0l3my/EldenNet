#pragma once
// The search model (O283, O284; proposal 0023 §5.3): a small published net that turns a text into a list of numbers,
// so that texts of like meaning lie near each other, run by our own code on the processor. It sends nothing anywhere and
// knows nothing of the game: a text goes in, `dims()` numbers of length one come out.
//
// Its file is made by tools/recall/make_model.py from the published weights, all numbers little-endian:
//   "ENRECALL", the form (u32, 1), the head's length (u32), the head (JSON, spaces at its end), then the body.
//   The head names each tensor's place in the body. A matrix is one byte a number, a row at a time, then one f32 scale
//   a row; biases, norms and places are f32; "pieces" is the word list, a line each, its line the piece's number.
// A Model never changes once it is open, so any number of threads may ask one at a time or together.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/expected.hpp"

namespace en::recall {

// Which side of a search a text is on: a line that is asked with has the net's own words put before it.
enum class Side : std::uint8_t { Kept, Asked };

// The way the multiplying is done; the numbers differ in their last digits alone.
enum class Way : std::uint8_t { Best, Plain };

class Model {
 public:
  // The file's bytes, which the model keeps. The error says what is wrong with them.
  [[nodiscard]] static proto::Expected<std::shared_ptr<const Model>, std::string> open(std::string bytes,
                                                                                       Way way = Way::Best);
  // The model in a file: one of ours as above, or the bigger one that a player may pick, in the form its author
  // publishes (src/modern.hpp). Of that one's bytes a fifth is kept: the rest, a row for each piece of every language,
  // is read from the file as texts need it, so the file stays open; when it can't be read any more, a text's numbers
  // are all 0, and it is like nothing. Its name is its file's, without the ending.
  [[nodiscard]] static proto::Expected<std::shared_ptr<const Model>, std::string> open_file(
      const std::filesystem::path& path, Way way = Way::Best);
  virtual ~Model() = default;
  Model(const Model&) = delete;
  Model& operator=(const Model&) = delete;

  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
  [[nodiscard]] virtual std::size_t dims() const noexcept = 0;
  // Two likenesses as this net gives them, measured and kept in its file, since each net has a scale of its own: from
  // `least` on a memory may be what a line is about, and from `twin` on two memories may tell the same thing,
  // or its opposite: nothing is ever dropped by it.
  [[nodiscard]] virtual float least() const noexcept = 0;
  [[nodiscard]] virtual float twin() const noexcept = 0;
  // Whether it knows Chinese, Japanese and Korean. To a net that doesn't, a line in them is like everything.
  [[nodiscard]] virtual bool cjk() const noexcept = 0;
  // The text's numbers, their length one. What is longer than the net's places is cut at its end; a text with no word
  // in it gets numbers too (the net's own for nothing).
  [[nodiscard]] virtual std::vector<float> embed(std::string_view text, Side side) const = 0;
  // The numbers of the pieces a text is cut into, its opening and closing ones among them.
  [[nodiscard]] virtual std::vector<std::int32_t> cut(std::string_view text, Side side) const = 0;

  // The likeness from which on a memory may be what this very text is about, by its numbers as `Side::Asked`: `least`,
  // or more for one that lies near to what people say to anybody ("How much is that?"), which else brings back whatever
  // lies nearest. It is `least` for a net without a measure for it, and until `learn_everyday` is done.
  [[nodiscard]] float bound(std::span<const float> asked) const noexcept;
  // Makes the numbers `bound` goes by, a hundred texts' worth of work (a few seconds of one processor at the slowest
  // that the game runs on), once: whoever opens the model calls it, and others may ask all the while.
  void learn_everyday() const;

 protected:
  Model() = default;
  // How far a text's bound lies under its likeness to the nearest everyday lines, on this net's scale; 0: no measure.
  [[nodiscard]] virtual float everyday() const noexcept = 0;

 private:
  mutable std::once_flag learning_;
  mutable std::atomic<bool> learned_{false};
  mutable std::vector<float> everyday_lines_;  // the numbers of each line, one after the other, once `learned_`
};

// ---- What is kept of a text: one byte a number ----

// `v` as bytes, its largest number 127.
[[nodiscard]] std::string pack(std::span<const float> v);
// How alike a line's numbers and kept ones are: 1 the same, 0 nothing in common. 0 when their counts differ.
[[nodiscard]] float likeness(std::span<const float> asked, std::string_view kept) noexcept;
// Two kept ones.
[[nodiscard]] float likeness(std::string_view a, std::string_view b) noexcept;

}  // namespace en::recall
