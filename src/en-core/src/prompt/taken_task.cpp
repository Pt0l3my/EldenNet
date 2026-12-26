#include "en/core/taken_task.hpp"

namespace en::core {
namespace {

std::string_view last_of(std::string_view said) {
  if (said.size() <= kTakenAfterBytes) return said;
  const std::size_t from = said.size() - kTakenAfterBytes;
  for (std::size_t i = from; i + 1 < said.size(); ++i) {
    const char c = said[i];
    if ((c == '.' || c == '!' || c == '?') && said[i + 1] == ' ' && i + 2 < said.size()) return said.substr(i + 2);
  }
  // One long sentence: from the next word on, which is where a letter of more bytes than one can't be cut.
  const std::size_t space = said.find(' ', from);
  return space == std::string_view::npos ? std::string_view() : said.substr(space + 1);
}

}  // namespace

TakenTask taken_task(const Passage& passage, bool again, std::string_view after, std::string_view answered,
                     std::uint16_t usual) {
  return TakenTask{passage.text(), again, std::string(last_of(after)), std::string(answered),
                   words_for(passage, usual)};
}

}  // namespace en::core
