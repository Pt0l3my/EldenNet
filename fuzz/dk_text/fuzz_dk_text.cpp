// The devkit's text reader (en/dk/text.hpp) over arbitrary bytes: the counts agree with what the table answers for its
// numbers, and no text is longer than the limit allows.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>

#include "en/dk/text.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr en::dk::TextLimits kLimits{.max_numbers = 2048, .max_letters = 64};
  const auto table = en::dk::TextTable::open(std::as_bytes(std::span(data, size)), kLimits);
  if (!table) return 0;
  if (table->numbers() > kLimits.max_numbers || table->without_text() > table->numbers()) std::abort();
  const auto ask = [&](std::int32_t number) {
    const auto text = table->text(number);
    if (text.has_value() != (table->has(number) == en::dk::TextTable::Has::Text)) std::abort();
    if (text && text->size() > 3 * std::size_t{kLimits.max_letters}) std::abort();
    return table->has(number) != en::dk::TextTable::Has::NoNumber;
  };
  std::uint32_t found = 0;
  for (std::int32_t n = -64; n < 1024; ++n) found += ask(n) ? 1 : 0;
  if (found > table->numbers()) std::abort();
  (void)ask(std::numeric_limits<std::int32_t>::min());
  (void)ask(std::numeric_limits<std::int32_t>::max());
  return 0;
}
