// A name in a question of the Tarnished's that nothing of the content holds (Lore's B182, V95). Asked where a mill
// stood that we had made up, the smaller model told the way there in nearly every reply, though the standing rule says
// that a name not written there is unknown (V94). With one plain fact beside what the speaker knows, "You know nothing
// of this yourself: the Gallows Mill.", all 128 replies of two models said that they had never heard of it. For the
// encyclopedia's subjects turn_asked had that fact already; a name that stands nowhere was not among them.
//
// The signs are English, and take too few lines rather than too many: a name that is missed is answered as before, but
// a fact beside a question that named nobody costs more. So a name has to show itself: by a capital within the
// question, or by its place in "who is ...", "where is ...", "do you know ..." and their like. And one word of it at
// least has to be new: in no text of the content and no everyday word, one or two letters away from no name that the
// content holds, and told by nobody before.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

// Every word the content holds, whatever text it stands in, the everyday ones of words.toml's `everyday`, and the
// names among them: what is written with a capital within a sentence, and what add_name gives.
class WordsHeld {
 public:
  void add_text(std::string_view text);
  void add_name(std::string_view name);  // a title too, or a search word of several: known as a whole as well
  void add_listed(std::string_view word);  // a name by itself: aliases.toml's `names`
  void settle();  // once, after the last word and before the first question

  [[nodiscard]] bool holds(std::string_view word) const;      // as topic_words gives it; a plural's ending aside
  // Two letters off a name at the most, one off a name of four, or two off any word of seven letters or more.
  [[nodiscard]] bool near_name(std::string_view word) const;
  [[nodiscard]] bool near_word(std::string_view word) const;  // one letter off any word of five letters or more
  // A word that is only ever written with a capital ("Stormveil", and not "castle"), or one that is no word of the
  // content's and as near to such a name as above; `closely`, a single letter off.
  [[nodiscard]] bool near_proper(std::string_view word, bool closely = false) const;
  // One of the names that add_listed gave, and nowhere in the content an everyday word, written just so ("nokstella").
  [[nodiscard]] bool listed(std::string_view word) const;
  // Whether the words together are a name that is held, or some of it, each as near to its own as above: in any order,
  // or written as one ("Round Table").
  [[nodiscard]] bool near_whole(std::span<const std::string> words) const;
  [[nodiscard]] bool empty() const noexcept { return words_.empty(); }

 private:
  std::vector<std::string> words_;  // sorted
  std::vector<std::string> names_;  // sorted, their accents aside
  std::vector<std::string> small_;  // what is written small somewhere; emptied by settle
  std::vector<std::string> proper_;
  std::vector<std::string> listed_;
  std::vector<std::vector<std::string>> wholes_;  // the names of two words or more
  std::vector<std::string> joined_;               // the same written as one, sorted
};

// A line that stands before the question: of this talk or of an earlier one that is shown, or a memory that is.
struct SaidBefore {
  std::string_view text;
  bool tarnished = false;  // the Tarnished's own line of a talk: a name it asks for is not told by it
};

inline constexpr std::size_t kNameAskedMax = 32;  // characters; what is longer is no name

// The name as it was typed, its article in small letters ("the Gallows Mill"). `leave`: the words of the names of
// everybody near and of the player, as topic_words gives them. `before`, oldest first: who has told of somebody (a
// friend, a horse, the name of a sword) speaks of what the other has heard of.
[[nodiscard]] std::optional<std::string> name_asked(std::string_view line, const WordsHeld& held,
                                                    std::span<const std::string> leave = {},
                                                    std::span<const SaidBefore> before = {});

// The same for a name made of everyday words alone, which only its capitals tell ("Who is the Ashen Widow"; Lore's
// B266). It may be a thing of the land under another name, so it is for a line that has brought nothing of the library.
[[nodiscard]] std::optional<std::string> title_asked(std::string_view line, const WordsHeld& held,
                                                     std::span<const std::string> leave = {},
                                                     std::span<const SaidBefore> before = {});

// A place that a question tells by where it stands ("the castle in the marsh"), as it was typed (Lore's B247, V133).
// Asked who lived there, a speaker with no word on it gave the one castle's lord the news had told of, in all 60
// replies of two models. Left out is a place that may well be one the speaker knows: `found` is what the line has
// brought of the library, and one that names such a place, or what it stands by, may tell of it; `own` is where the
// speaker is and what its road tells, and a building there may be the one that is meant. So is what somebody has told
// of before, and what is in sight ("that tower over there").
[[nodiscard]] std::optional<std::string> place_asked(std::string_view line, std::span<const std::string> found = {},
                                                     std::span<const std::string> own = {},
                                                     std::span<const SaidBefore> before = {});

}  // namespace en::core
