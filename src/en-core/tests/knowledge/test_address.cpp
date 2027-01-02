// What is only said to somebody finds nothing (without_address in unit_select.cpp): "Friend, ...", "..., my lord?",
// "Thank you. ..." and the speaker's own name leave a question what it was. Nor does a question need its mark.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/speech_lint.hpp"
#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

// The shipped content, as a player has it: the fixtures' world has no road traders.
UnitsWorld shipped() {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  return UnitsWorld{std::move(*pack), std::move(*k)};
}

struct Asked {
  UnitsWorld w = shipped();
  FlagState flags = units_state(w, "midway");
  WorldView view;

  Asked() {
    flags.region = "limgrave";
    view = w.knowledge.derive(flags);
  }

  // The ids of what the last of the lines finds, in order, without what stands in every turn.
  [[nodiscard]] std::string finds(std::string_view who, std::vector<std::string> player,
                                  std::string_view reply = {}) const {
    TurnSituation at;
    at.region = "limgrave";
    TurnTalk talk;
    talk.player = player;
    talk.npc_last = reply;
    talk.situation = &at;
    std::string out;
    for (const KnowledgeLine& l : w.knowledge.knowledge_lines(units_subject(w, who), flags, view, talk)) {
      if (l.topic) out += l.id + " ";
    }
    return out;
  }
};

bool holds(const std::string& found, std::string_view id) { return found.find(id) != std::string::npos; }

}  // namespace

TEST_CASE("an address or a courtesy beside a question changes nothing of what it finds") {
  const Asked a;
  for (const char* who : {"kale", "gideon_ofnir", "boc", "yura"}) {
    for (const std::string q : {"Who rules Limgrave", "Where is the smith", "Why is that big vase trying to punch me",
                                "What do you know of dragons"}) {
      const std::string base = a.finds(who, {q + "?"});
      REQUIRE_FALSE(base.empty());
      for (const std::string& said :
           {"Friend, " + q + "?", "Old friend, " + q + "?", "My lord, " + q + "?", "Thank you. " + q + "?",
            "Thank you, friend. " + q + "?", "Well... " + q + "?", "Well, " + q + "?", "Look, " + q + "?",
            "Fair enough. " + q + "?", "Greetings! " + q + "?", "Oh, good sir, " + q + "?", q + ", friend?",
            q + ", my lord?", q + ", do you know?", q + "? Thank you.", "Hey there, friend! " + q + "?",
            q + " these days?", q + " right now?"}) {
        CAPTURE(who);
        CHECK_MESSAGE(a.finds(who, {said}) == base, said);
      }
    }
  }
}

TEST_CASE("the speaker's own name beside a question changes nothing of what it finds") {
  const Asked a;
  struct Called {
    const char *who, *name, *typed;
  };
  for (const Called c :
       {Called{"kale", "Kalé", "kale"}, Called{"yura", "Yura", "yura"}, Called{"boc", "Boc", "boc"},
        Called{"gideon_ofnir", "Gideon", "gideon ofnir"}, Called{"dung_eater", "Dung Eater", "dung eater"}}) {
    const std::string name = c.name, typed = c.typed;
    for (const std::string q : {"Is there anywhere safe", "Who rules Limgrave", "What do you think of the king"}) {
      const std::string base = a.finds(c.who, {q + "?"});
      for (const std::string& said : {name + ", " + q + "?", q + ", " + name + "?", "Hey " + name + ", " + q + "?",
                                      "Thank you, " + name + ". " + q + "?", name + ", my friend, " + q + "?",
                                      typed + " " + q + "?", q + " " + typed + "?"}) {
        CHECK_MESSAGE(a.finds(c.who, {said}) == base, said);
      }
    }
    CHECK(a.finds(c.who, {"Hello, " + name + "."}) == a.finds(c.who, {"Hello."}));
  }
  // The name that is the matter itself counts: these find what is told of the traders, or of the land he is from.
  for (const char* said : {"Are you Kalé?", "Is there anyone like Kalé?", "Who is Kalé?", "I am looking for Kalé.",
                           "Kalé?", "Kalé, is there anyone like Kalé?"}) {
    const std::string found = a.finds("kale", {said});
    CHECK_MESSAGE(holds(found, "lore.peoples.merchants.road_traders"), std::string(said), ": ", found);
  }
  CHECK(a.finds("yura", {"Yura, who is Yura to you?"}) == a.finds("yura", {"Who is Yura to you?"}));
  const std::string of_yura = a.finds("yura", {"Who is Yura to you?"});
  CHECK_MESSAGE(holds(of_yura, "lore.peoples.homelands.land_of_reeds"), of_yura);
  // Somebody else's name is a name: whoever calls Kalé "Yura" asks him about Yura.
  CHECK(a.finds("kale", {"Yura, who rules Limgrave?"}) != a.finds("kale", {"Who rules Limgrave?"}));
}

TEST_CASE("what is left once a courtesy is out still hangs on what was said before") {
  const Asked a;
  for (const char* who : {"kale", "gideon_ofnir"}) {
    const std::vector<std::string> first = {"Who rules Limgrave?"};
    for (const std::string on : {"And the castle?", "Why?", "And who was he?", "Is he still there?"}) {
      const std::string base = a.finds(who, {first[0], on}, "Godrick rules it from Stormveil.");
      for (const std::string courtesy : {"Thank you. ", "Fair enough. ", "I see, friend. "}) {
        CHECK_MESSAGE(a.finds(who, {first[0], courtesy + on}, "Godrick rules it from Stormveil.") == base, courtesy,
                      on);
      }
    }
  }
  // A line that is nothing but an address stays one.
  CHECK(a.finds("gideon_ofnir", {"Friend?"}) == a.finds("gideon_ofnir", {"Friend"}));
  // And a wish stays a wish: the courtesy takes nothing with it.
  CHECK(a.finds("kale", {"Good sir, I need help with a dragon."}) == a.finds("kale", {"I need help with a dragon."}));
  // Somebody who is spoken of is no address.
  CHECK(a.finds("kale", {"My lord is dead, who rules now?"}) != a.finds("kale", {"Who rules now?"}));
}

TEST_CASE("a question without its mark finds what it finds with it") {
  const Asked a;
  for (const char* who : {"kale", "gideon_ofnir", "thops"}) {
    for (const std::string q :
         {"Why is that big vase trying to punch me", "The hooded sellers with donkeys, what's their deal",
          "The shiny glass-like guys that barely take damage, what are they", "I'm hurt, could you tend to my wounds",
          "Tell me again, what do you do here", "You said there is a man down here. Who is he",
          "Who painted the pictures in these old halls"}) {
      CHECK_MESSAGE(a.finds(who, {q}) == a.finds(who, {q + "?"}), who, ": ", q);
    }
  }
  // What only tells of somebody asks nothing: described in a question, they are found; in passing, they aren't.
  const std::string asked = "The shiny glass-like guys, who barely take damage, where are they?";
  const std::string told = "The shiny glass-like guys, who barely take damage, have gone.";
  CHECK(holds(a.finds("thops", {asked}), "lore.peoples.sorcerers.crystal_folk"));
  CHECK_FALSE(holds(a.finds("thops", {told}), "lore.peoples.sorcerers.crystal_folk"));
}

TEST_CASE("without_address leaves out what is only said to somebody, and nothing else") {
  const Asked a;
  const std::size_t kale = units_subject(a.w, "kale"), boc = units_subject(a.w, "boc");
  struct Line {
    const char *said, *left;
  };
  const auto words = [](std::string_view s) {
    std::string out;
    for (const std::string& w : lint_words(s)) out += w + " ";
    return out;
  };
  for (const Line l : {Line{"Kal\xC3\xA9, sell", "sell"}, Line{"kale sell", "sell"}, Line{"hey kale, sell", "sell"},
                       Line{"my friend what do you sell", "what do you sell"}, Line{"hey friend can you help", "can you help"},
                       Line{"Let's trade kale", "let's trade"}, Line{"How much is it kale?", "how much is it"},
                       Line{"kale is there a smith here", "is there a smith here"},
                       Line{"Good evening, Kal\xC3\xA9.", "good evening"}, Line{"Who rules here, do you know?", "who rules here"},
                       Line{"What do you sell friend", "what do you sell"}, Line{"Hello there. Who are you?", "who are you"},
                       Line{"show me your wares, would you?", "show me your wares"},
                       Line{"Good to see you again. Who rules here?", "who rules here"},
                       Line{"Nice to meet you, Kal\xC3\xA9. Who rules here?", "who rules here"},
                       Line{"Tell me, who rules here, please?", "who rules here"}, Line{"So, who rules here?", "who rules here"},
                       // and what stays
                       Line{"Is he a friend?", "is he a friend"}, Line{"Who killed my friend?", "who killed my friend"},
                       Line{"That night, who came by?", "that night who came by"},
                       Line{"Good to see you again.", "good to see you again"}, Line{"Tell me.", "tell me"}, Line{"No, he died", "no he died"},
                       Line{"Hello there", "hello there"}, Line{"I lost an old friend", "i lost an old friend"},
                       Line{"Kal\xC3\xA9", "kal\xC3\xA9"}, Line{"Friend?", "friend"}, Line{"", ""}, Line{"...", ""},
                       Line{"Is it Kal\xC3\xA9?", "is it kal\xC3\xA9"}, Line{"Are you Kal\xC3\xA9?", "are you kal\xC3\xA9"},
                       Line{"Kal\xC3\xA9 is dead", "kal\xC3\xA9 is dead"},
                       Line{"Kale doesn't know me any more.", "kale doesn't know me any more."},
                       Line{"Kal\xC3\xA9's goods are old", "kal\xC3\xA9's goods are old"},
                       Line{"my friend died here", "my friend died here"},
                       Line{"friend of mine, a knight", "friend of mine a knight"},
                       Line{"Do you know who rules here?", "do you know who rules here"},
                       Line{"Well water is clean", "well water is clean"}, Line{"Are you a merchant?", "are you a merchant"},
                       Line{"Boc, sell", "boc sell"}}) {
    CHECK_MESSAGE(words(a.w.knowledge.said_to(kale, l.said)) == words(l.left), std::string(l.said));
  }
  CHECK(words(a.w.knowledge.said_to(boc, "Boc, sell")) == "sell ");
  // A stop takes the place of the comma before what is left out, so a question stays one.
  CHECK(without_address("Who rules here, friend?") == "Who rules here?");
  CHECK(without_address("Who rules here? Thank you.") == "Who rules here?");
  CHECK(without_address("Thank you. Who rules Limgrave?") == "Who rules Limgrave?");
}

TEST_CASE("what is asked after by name is the same with an address beside it") {
  const Asked a;
  const auto asked = [&](const char* who, std::string_view line) {
    const std::vector<std::string> leave = {std::string(a.w.pack.personas.at(units_subject(a.w, who)).names().front())};
    const TurnAsked t = a.w.knowledge.turn_asked(units_subject(a.w, who), a.flags, a.view, line, {}, {}, leave);
    return std::pair(t.unknown, t.told);
  };
  using Names = std::vector<std::string>;
  // A name that nothing holds: the speaker is told that they know nothing of it, and it is as it was typed.
  for (const char* line : {"Have you ever been to Halverne?", "Have you ever been to Halverne, friend?",
                           "Have you ever been to Halverne, Kal\xC3\xA9?", "kale have you ever been to Halverne?",
                           "My lord, have you ever been to Halverne?"}) {
    CHECK_MESSAGE(asked("kale", line).first == Names{"Halverne"}, line);
  }
  CHECK(asked("kale", "what is harrow keep kale").first == asked("kale", "what is harrow keep").first);
  CHECK(asked("kale", "Kale where is Harrow Keep").first == Names{"Harrow Keep"});
  // And what the book has and the speaker holds.
  const Names shaded = asked("kale", "who holds the shaded castle now").second;
  CHECK_FALSE(shaded.empty());
  CHECK(asked("kale", "kale who holds the shaded castle now").second == shaded);
  CHECK(asked("kale", "who holds the shaded castle now friend").second == shaded);
}
