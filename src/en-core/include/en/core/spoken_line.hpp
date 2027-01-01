// A line of a person's, shown page by page in the lower third and heard with it, that belongs to no conversation: what
// one says while a question of the game's waits for its answer (game_question.hpp). The pages wait for their sound and
// stay as long as it takes (voiced.hpp). Pure.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/own_lines.hpp"
#include "en/core/taken_lines.hpp"  // TakenPerson
#include "en/core/voiced.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

// A text's sentences, sanitized as the person's.
[[nodiscard]] std::vector<Sentence> spoken_sentences(std::string_view text, const TakenPerson& p,
                                                     const SpeechParts& parts);
// Its pages, every sentence of it: its prompt held it to its length, so only what a page can be binds it.
[[nodiscard]] std::vector<Page> spoken_pages(std::string_view text, const TakenPerson& p, const SpeechParts& parts,
                                             Mono now);
[[nodiscard]] std::string spoken_text(const std::vector<Page>& pages);

class SpokenLine {
 public:
  // `view` is the line's own number among the pages of no conversation. `voices`: whose the voice's number is; null for
  // one that is read alone.
  SpokenLine(TakenPerson who, proto::ChrHandle body, std::uint32_t view, std::vector<Page> pages,
             const SpeechParts& parts, VoiceBook* voices);

  enum class State : std::uint8_t { Up, Said, Undrawn };
  // One step: the page that is up, or none while it waits for its sound or for the place on the screen.
  std::optional<proto::PageView> step(Mono now, bool page_free, const proto::UiEvent* ui, const proto::SpeechNow* voice);
  [[nodiscard]] State state() const noexcept { return state_; }
  [[nodiscard]] const std::string& said() const noexcept { return said_; }  // of the pages seen
  [[nodiscard]] const TakenPerson& who() const noexcept { return who_; }
  [[nodiscard]] proto::ChrHandle body() const noexcept { return body_; }
  [[nodiscard]] Voiced* voiced() const noexcept { return voiced_.get(); }

 private:
  [[nodiscard]] Voiced::Share share() const;

  TakenPerson who_;
  proto::ChrHandle body_;
  std::uint32_t view_ = 0;
  std::vector<Page> pages_;
  std::unique_ptr<Voiced> voiced_;
  std::size_t at_ = 0;
  std::optional<Mono> up_, shown_;
  std::string said_;
  State state_ = State::Up;
};

}  // namespace en::core
