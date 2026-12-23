// The messages of the dashboard and the devkit's reader (0013 §13.3), read from arbitrary bytes, both ways: the first
// byte says which, and the message follows as it would come through the pipe. Whatever is taken has to be written again
// byte for byte, since a head can be written in one way only.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "en/dk/messages.hpp"

using namespace en::dk::messages;

namespace {

template <class ReadLengths, class ReadMessage>
void look(std::string_view all, const ReadLengths& read_lengths, const ReadMessage& read_message) {
  if (all.size() < kLengthsBytes) return;
  std::array<char, kLengthsBytes> begin{};
  std::copy_n(all.begin(), begin.size(), begin.begin());
  const auto lengths = read_lengths(begin);
  if (!lengths) {
    if (to_string(lengths.error()).empty()) std::abort();
    return;
  }
  const std::string_view rest = all.substr(kLengthsBytes);
  if (lengths->head > rest.size() || lengths->body > rest.size() - lengths->head) return;
  const auto message = read_message(rest.substr(0, lengths->head), rest.substr(lengths->head, lengths->body));
  if (!message) return;
  if (bytes_of(*message) != all.substr(0, kLengthsBytes + lengths->head + lengths->body)) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::string_view all(reinterpret_cast<const char*>(data + 1), size - 1);
  if ((data[0] & 1) == 0) look(all, question_lengths, read_question);
  else look(all, answer_lengths, read_answer);
  return 0;
}
