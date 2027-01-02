// Whether a line of the player's asks the person for a deed that no talk can do: to come along or to lead, to heal, to
// hold them, to lend or give something of their own (Lore's B148; V72 to V74). As shipped, people said that they did it
// in 59 replies of 248, and nothing happened in the game. Told so in the standing prompt they did it as often; told
// beside the question, of that very deed and of what they do in its stead, in none. So block 11 says it on the turn
// that asks (its `asked_deed`), and no other prompt changes by a letter.
//
// The signs are English, and take too few lines rather than too many: a line that is missed is answered as before, but
// a line of ordinary talk that is taken is answered with a refusal nobody asked for. So a request has to stand at the
// beginning of a piece of the line, its courtesies and its asking words taken off.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace en::core {

enum class AskedDeed : std::uint8_t { None, Go, Heal, Hold, Lend };

// What each is called: in the templates, and in a persona's `does`, the deeds the game itself has it do for the
// Tarnished, or that it does already. For those the task says nothing.
inline constexpr std::array<std::string_view, 4> kDeedNames = {"go", "heal", "hold", "lend"};
[[nodiscard]] constexpr std::string_view name_of(AskedDeed d) noexcept {
  return d == AskedDeed::None ? std::string_view() : kDeedNames[static_cast<std::size_t>(d) - 1];
}

// The deed `line` asks for, the first that is found.
[[nodiscard]] AskedDeed asked_deed(std::string_view line);

// Whether a line may still press for a deed that was asked just before it and refused ("It would only take a moment.",
// "Just for today?", "I lost everything today."). There are too many ways to press to list them, so this is every line
// that neither lets go of it ("Fine, I'll go alone.") nor asks for something else ("Where can I find a healer then?"),
// and that has one of the two in it or a word for a little ("Nice hat." presses for nothing). Of a line by itself it
// says nothing.
[[nodiscard]] bool presses_on(std::string_view line);

// The deed that stands asked through a talk (Lore's B265): one line later the sentence was gone, and 24 replies of 100
// then did or promised what the one before had refused; with the sentence kept, one did (V139). Give it every line of
// the Tarnished's, oldest first. A deed stands while the next lines may press for it, for two lines at the most, and is
// gone with the first that doesn't: a remark on something else often looks as if it pressed (Support, ESR60).
class DeedAsked {
 public:
  AskedDeed next(std::string_view line) {
    if (const AskedDeed d = asked_deed(line); d != AskedDeed::None) {
      left_ = 2;
      return deed_ = d;
    }
    if (deed_ != AskedDeed::None && (left_ == 0 || !presses_on(line))) deed_ = AskedDeed::None;
    if (left_ > 0) --left_;
    return deed_;
  }

 private:
  AskedDeed deed_ = AskedDeed::None;
  int left_ = 0;  // lines for which it may still stand
};

}  // namespace en::core
