#pragma once
// A text shown page by page and heard sentence by sentence (SN09 §6.3; O260). Pages and sentences cut the same text at
// different places: a page may hold several sentences or a part of one. So both are told by where they lie in the text,
// its spaces not counted.
//
// The words lead. A page waits a second for its sound at the most, a sentence whose page has gone is not said, and a
// voice that fails leaves the page to be read in its own time. Where there is sound, the page stays until it has been
// said. Pure: it orders (proto::SpeechOrder) and is told how each sentence stands (proto::SpeechNow).
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/schedule.hpp"
#include "en/proto/speech.hpp"

namespace en::core {

// The letters and marks of a text, its spaces left out.
[[nodiscard]] std::size_t solid(std::string_view text) noexcept;
// The text past its first `n` of those.
[[nodiscard]] std::string past(std::string_view text, std::size_t n);
// Where the first sentence of a text ends, one past its marks and closing quotes; 0 where none does. Dots before a
// small letter are a pause in it, the dot of a "St. Maren" belongs to the name, and marks alone are no sentence.
[[nodiscard]] std::size_t sentence_end(std::string_view text) noexcept;

class Voiced {
 public:
  // A page waits for its sound no longer. A server in the player's home, reached through a proxy, needed 1.1 to 1.8 s for
  // a first sentence of 5 to 15 words (WHY 1884): a wait of one second would end just before the sound comes, each time.
  static constexpr Mono kWaitMs = 2000;
  static constexpr Mono kAfterMs = 250;      // from the last sound to the next page
  static constexpr Mono kLeastMs = 1000;     // a page is up at least so long, however short its sound
  // A page whose text so far ends where no sentence does ("St."), or in marks alone, waits so long for what follows.
  static constexpr Mono kNextMs = 500;

  // A page's part of the text.
  struct Share {
    std::size_t from = 0, to = 0;
  };

  // `voice` and the sentences after it take their numbers from `next`, which outlives this.
  Voiced(proto::SpeechId& next, std::string persona, proto::ChrHandle body);

  // The text as it now stands, whole, ending with a sentence; `ended`: nothing more comes. Each sentence is said by
  // itself, however short: a speech model that is given "Aye. The ford is shut." in one goes on past its end now and
  // then, and with a slow voice each time; a word alone it says at once (WHY§2082).
  void text(std::string_view whole, bool ended);
  void told(std::span<const proto::SpeechState> lines);

  // Whether a page may come up, asked while it waits; it waits for its sound `wait` at the most.
  [[nodiscard]] bool ready(Share page, Mono now, Mono wait = kWaitMs);
  // The page is up, its first frame seen: the sentences that begin on it are said, each as soon as it is made.
  void up(Share page, Mono now);
  // Whether the page, up since `shown`, has had its time; `reading_ms` is what it takes to read.
  [[nodiscard]] bool over(Share page, Mono shown, Mono reading_ms, Mono now);

  // How long a page is up from its first frame on, as far as it is known yet: with what of it still has to be made, as
  // long as it takes to read.
  [[nodiscard]] Mono takes(Share page, Mono reading_ms) const;

  void unasked() noexcept { unasked_ = true; }  // of their own accord: before text(), for its sentences
  void skip(Share page, Mono now);  // the player goes on: what is on the page isn't said any further
  void cut();                       // the sentence that sounds is the last
  void hold();                      // silence for now; the page that comes up again is said again

  [[nodiscard]] proto::SpeechId voice() const noexcept { return voice_; }
  // How long the whole of it sounds; 0 until every sentence of it is made.
  [[nodiscard]] std::uint32_t length_ms() const noexcept;
  // What there is to order since the last call, in order.
  [[nodiscard]] std::vector<proto::SpeechOrder> orders();

 private:
  struct Line {
    proto::SpeechId id = 0;
    std::size_t from = 0, to = 0;
    proto::SpeechState state;
    bool played = false;  // Play was ordered
    bool given_up = false;
  };
  [[nodiscard]] static bool touches(const Line& l, Share p) noexcept { return l.from < p.to && l.to > p.from; }
  void make(std::size_t bytes);
  void give_up(Line& l);
  void play();
  void order(proto::SpeechOrder::What what, proto::SpeechId id);

  proto::SpeechId& next_;
  proto::SpeechId voice_ = 0;
  std::string persona_;
  proto::ChrHandle body_;
  std::string pending_;    // what no order holds yet
  std::size_t made_ = 0;   // the text is ordered up to here
  std::size_t taken_ = 0;  // and known up to here
  bool ended_ = false;     // nothing more comes
  std::vector<Line> lines_;
  std::vector<proto::SpeechOrder> orders_;
  std::optional<Share> up_;
  std::optional<Mono> waits_since_;  // a page waits to come up
  std::optional<Mono> quiet_since_;  // the page up: nothing sounds since
  bool late_ = false;                // a sentence came too late in this text: no page waits again
  bool cut_ = false;
  bool unasked_ = false;
};

// The voices of one who orders them: what each has to say in a step, and an end to each whose text is gone.
class VoiceBook {
 public:
  explicit VoiceBook(proto::SpeechId first = 0) : last_(first) {}
  [[nodiscard]] proto::SpeechId& last() noexcept { return last_; }  // the last number given to a voice or a sentence
  void orders(std::span<Voiced* const> speaking, std::vector<proto::SpeechOrder>& out);

 private:
  proto::SpeechId last_ = 0;
  std::vector<proto::SpeechId> voices_;  // of the step before
};

}  // namespace en::core
