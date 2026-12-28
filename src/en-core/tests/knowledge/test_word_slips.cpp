// The library's search words as a hurried player types them (Lore's B200).
#include <doctest.h>

#include <ostream>
#include <string>
#include <vector>

#include "en/core/knowledge.hpp"
#include "en/core/word_slips.hpp"

using namespace en::core;

namespace {

std::string meant(const std::string& typed) {
  static const WordSlips slips = [] {
    WordSlips s;
    for (const char* w : {"merchant", "castles", "castle", "soldier", "scholar", "armour", "boots", "flower", "plants",
                          "stones", "stores", "wolf", "ghost", "ghosts", "varré"}) {
      s.add_word(w);
    }
    s.add_as_typed("merchand");
    s.add_as_typed("fewer");
    s.settle();
    return s;
  }();
  return std::string(slips.meant(typed));
}

using Words = std::vector<std::string>;

}  // namespace

TEST_CASE("B200: one slip of the fingers is read, and nothing further off") {
  CHECK(meant("mercant") == "merchant");    // lost
  CHECK(meant("mercants") == "merchant");   // and with a plural's ending
  CHECK(meant("casles") == "castles");
  CHECK(meant("casle") == "castle");
  CHECK(meant("shcolar") == "scholar");     // swapped
  CHECK(meant("soldeir") == "soldier");
  CHECK(meant("merchhant") == "merchant");  // doubled
  CHECK(meant("merchjant") == "merchant");  // hit along with the h
  CHECK(meant("merchsnt") == "merchant");   // the key beside
  CHECK(meant("merchent") == "merchant");   // another vowel
  CHECK(meant("armor") == "armour");

  CHECK(meant("ghots") == "ghosts");  // or ghost: the search takes a plural for the word

  CHECK(meant("lower").empty());      // the first letter stands
  CHECK(meant("boot").empty());       // the last one lost: a word of its own more often than a slip
  CHECK(meant("merchand").empty());   // d lies nowhere near t
  CHECK(meant("mrchnt").empty());     // two slips
  CHECK(meant("stoes").empty());      // stones or stores
  CHECK(meant("wofl") == "wolf");     // of so short a word this is all that is read
  CHECK(meant("wulf").empty());
  CHECK(meant("wlf").empty());
  CHECK(meant("castle").empty());     // no slip at all
  CHECK(meant("floewr") == "flower");
  CHECK(meant("fower") == "flower");
  CHECK(meant("fewer").empty());      // a word of its own
  CHECK(meant("fewers").empty());
  CHECK(meant("").empty());
  CHECK(meant("händler").empty());
}

TEST_CASE("B200: the short forms of talk and chat are written out") {
  CHECK(written_out("Who's the strongest?") == Words{"who", "is", "the", "strongest"});
  CHECK(written_out("whos the strongest") == Words{"who", "is", "the", "strongest"});
  CHECK(written_out("What do u sell?") == Words{"what", "do", "you", "sell"});
  CHECK(written_out("why do ppl hate me") == Words{"why", "do", "people", "hate", "me"});
  CHECK(written_out("Its head, and the smith's hammer") == topic_words("Its head, and the smith's hammer"));
  CHECK(written_out("who is wat") == Words{"who", "is", "wat"});  // a name, for all we know
  CHECK(written_out("").empty());
}
