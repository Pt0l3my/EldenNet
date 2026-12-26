#pragma once
// A sound file of the player's own, as it is handed in with the questions `file` and `file_sound` (proposal 0022 §4):
// put together from its pieces, read once it is whole (en/dk/voice_file.hpp), and its sound kept until the next one
// begins. It needs nothing of the game. Used by one thread.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/dk/messages.hpp"

namespace en::dk::child {

class HandedFile {
 public:
  // None for a question about something else. Nothing a file holds makes it throw.
  [[nodiscard]] std::optional<messages::Answer> answer(const messages::Question& question);

 private:
  [[nodiscard]] messages::Answer reply(const messages::File& question);
  [[nodiscard]] messages::Answer reply(const messages::FileSound& question) const;

  std::string file_;                 // as far as it has come
  std::uint32_t total_ = 0;          // 0: none is on its way
  std::vector<std::int16_t> sound_;  // of the last one that was whole
};

}  // namespace en::dk::child
