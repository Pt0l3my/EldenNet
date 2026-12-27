// Names typed in a hurry (spelling.hpp; Lore's B87): what is read as a name and what never is, and that a line with a
// name misspelled chooses what the line with the name spelled right does, at every state, and no more.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/spelling.hpp"
#include "units_rig.hpp"

using namespace en::core;
using namespace en::core::test;

namespace {

NameSpelling invented() {
  NameSpelling s;
  for (const char* n : {"marrowmere", "ossiel", "ossian", "tolk", "quennick", "brayle", "ashgate", "corvan", "corvin"}) s.add_name(n);
  for (const char* w : {"who", "is", "the", "lord", "of", "where", "tell", "me", "about", "folk", "talk", "ash", "gate", "a"}) {
    s.add_known(w);
  }
  s.settle();
  return s;
}

std::string read(const NameSpelling& s, std::string_view line, const std::vector<std::string>& leave = {}) {
  std::string out;
  for (const std::string& w : s.read(topic_words(line), leave).words) out += (out.empty() ? "" : " ") + w;
  return out;
}

struct Asked {
  std::vector<std::string> ids, unknown;
  friend bool operator==(const Asked&, const Asked&) = default;
};

Asked ask(const UnitsWorld& w, const FlagState& fs, const std::string& line, const std::vector<std::string>& leave = {}) {
  const std::size_t who = units_subject(w, "test_tollwarden");
  const WorldView view = w.knowledge.derive(fs);
  const std::vector<std::string> player = {line};
  TurnTalk talk;
  talk.player = player;
  talk.leave = leave;
  Asked out;
  for (const KnowledgeLine& l : w.knowledge.knowledge_lines(who, fs, view, talk)) {
    out.ids.push_back(l.id + "=" + std::to_string(l.score));
  }
  out.unknown = w.knowledge.turn_asked(who, fs, view, line, {}, {}, leave).unknown;
  return out;
}

}  // namespace

TEST_CASE("B182: how many letters turn one word into another") {
  CHECK(plain_letters("varr\u00e9") == "varre");
  CHECK(letters_off("varre", "varre", 1));
  CHECK(letters_off("stormveil", "stormvil", 1));   // lost
  CHECK(letters_off("stormveil", "stormveeil", 1)); // added
  CHECK(letters_off("marica", "marika", 1));        // changed
  CHECK(letters_off("rogeir", "rogier", 1));        // swapped with the next
  CHECK_FALSE(letters_off("stromvail", "stormveil", 1));
  CHECK(letters_off("stromvail", "stormveil", 2));
  CHECK_FALSE(letters_off("marrowdale", "morne", 2));
  CHECK_FALSE(letters_off("edgar", "gedra", 1));    // the same letters in another order
}

TEST_CASE("B87: a word one slip from a name is read as it") {
  const NameSpelling s = invented();
  CHECK(read(s, "Who is Osiel?") == "who is ossiel");            // a letter lost, and the same by sound
  CHECK(read(s, "who is quenik") == "who is quennick");          // ck and k, a letter doubled
  CHECK(read(s, "where is marowmeer") == "where is marrowmere");  // two letters, both words long
  CHECK(read(s, "where is brayel") == "where is brayle");        // two neighbours swapped
  CHECK(read(s, "the lord of brayles") == "the lord of brayles");  // a plural's ending is no slip
  CHECK(read(s, "tell me about ash gate") == "tell me about ashgate");
  CHECK(read(s, "osiel?") == "ossiel");                          // alone in the line
  const NameSpelling::Line line = s.read(topic_words("where is ash gate and quenik"));
  REQUIRE(line.read.size() == 2);
  CHECK(line.read[0] == NameReading{"ash gate", "ashgate"});
  CHECK(line.read[1] == NameReading{"quenik", "quennick"});
}

TEST_CASE("B87: what is no misspelled name stays as it was typed") {
  const NameSpelling s = invented();
  CHECK(read(s, "the folk talk") == "the folk talk");  // known words, near a name of four letters
  CHECK(read(s, "who is tork") == "who is tork");      // four letters: another letter is another word
  CHECK(read(s, "who is tlok") == "who is tolk");      // two of them swapped
  CHECK(read(s, "who is corven") == "who is corven");  // as near to one name as to the other
  CHECK(read(s, "where is grayle") == "where is brayle");
  CHECK(read(s, "who is osiel", {"osiel"}) == "who is osiel");  // the Tarnished's own name, or one near
  CHECK(read(s, "") == "");
  CHECK(NameSpelling().read(topic_words("who is osiel")).read.empty());  // content with no names
  // Half of the other words unknown: another language, where a word near a name may be any word.
  CHECK(read(s, "wo wohnt osiel") == "wo wohnt osiel");
  CHECK(read(s, "wer is osiel") == "wer is osiel");
  CHECK(read(s, "who is wer osiel") == "who is wer ossiel");
}

TEST_CASE("B87: the shipped names, as players type them") {
  const UnitsWorld w = units_world();
  const NameSpelling& s = w.knowledge.spelling();
  REQUIRE_FALSE(s.empty());
  struct Case {
    const char *typed, *read;
  };
  for (const Case& c : {Case{"who is malania", "who is malenia"}, Case{"where is general radan", "where is general radahn"},
                        Case{"what happened to godric", "what happened to godrick"},
                        Case{"where is leyndel", "where is leyndell"}, Case{"who is renalla", "who is rennala"},
                        Case{"whats in caleid", "whats in caelid"}, Case{"who is mikela", "who is miquella"},
                        Case{"what is raya lucarea", "what is raya lucaria"}, Case{"whats the erd tree", "whats the erdtree"},
                        Case{"where is the round table", "where is the roundtable"}, Case{"who is godwin", "who is godwyn"},
                        Case{"what is sellea", "what is sellia"}, Case{"what is the acadamy", "what is the academy"}}) {
    CHECK(read(s, c.typed) == c.read);
  }
  for (const char* line : {"I bought an album at the forum in our community.", "The performers were furnished with a tinsel star.",
                           "My flattering friend Roger is Irish.", "He was banished for lust and vice.",
                           "Wo finde ich den nächsten Händler in dieser Gegend?", "Je cherche une bonne épée dans les marais.",
                           "¿Me puedes mostrar el camino al castillo?", "Czy możesz mi pokazać drogę do zamku?"}) {
    CHECK_MESSAGE(s.read(topic_words(line)).read.empty(), line);
  }
}

TEST_CASE("B87: a name misspelled chooses what the name spelled right does, at every state, and no more") {
  const UnitsWorld w = units_world();
  for (const char* state : {"fresh", "ashen"}) {
    const FlagState fs = units_state(w, state);
    for (const auto& [typed, right] : {std::pair{"who is malania", "who is malenia"}, std::pair{"who was radhan", "who was radahn"},
                                       std::pair{"what became of godric", "what became of godrick"},
                                       std::pair{"who is morgot", "who is morgott"}, std::pair{"what is the erd tree", "what is the erdtree"},
                                       std::pair{"what burns in leyndel", "what burns in leyndell"}}) {
      CHECK_MESSAGE(ask(w, fs, typed) == ask(w, fs, right), state, ": ", typed);
    }
    // The Tarnished's own name is nobody else's.
    CHECK(ask(w, fs, "I am Goderic", {"Goderic"}) == ask(w, fs, "I am Tomas"));
    CHECK(ask(w, fs, "I am Goderic") == ask(w, fs, "I am Godrick"));
  }
}
