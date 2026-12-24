#pragma once
// Which of the flags that a script asks a caller hears of: at most so many, and besides them those it named itself.
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <vector>

#include "en/dk/flag_ask.hpp"
#include "ways.hpp"

namespace en::dk {

using Asked = std::vector<std::uint32_t>;  // the lowest flag first, each once

class Hearing {
 public:
  // The flags in `named`, if any, don't count towards `most`.
  explicit Hearing(std::size_t most, const std::set<std::uint32_t>* named = nullptr) : most_(most), named_(named) {}

  [[nodiscard]] bool counts(std::uint32_t flag) const { return named_ == nullptr || !named_->contains(flag); }
  [[nodiscard]] std::size_t most() const noexcept { return most_; }
  // One more than is told is as good as all of them, so no more are taken.
  void take_in(Asked& into, std::span<const std::uint32_t> more) const;

  struct Told {
    bool too_many = false;  // then nothing else is
    std::uint32_t ways = 0;
    std::vector<FlagAsk> asks;
  };
  // What is told of a step that these ways lead to. `whole`: with the flags that no way needs, too. More ways than are
  // followed are 0, and the first bit then speaks for all of them.
  [[nodiscard]] Told tell(const Ways& ways, const Asked& asked, bool whole) const;

 private:
  std::size_t most_;
  const std::set<std::uint32_t>* named_;
};

}  // namespace en::dk
