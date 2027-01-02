// What the Tarnished types to see somebody's goods (goods_asked.hpp; proposal 0024 §5).
#include <doctest.h>

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/goods_asked.hpp"
#include "goods_lines.hpp"

using namespace en::core;

namespace {

using Leads = TalkRow::Leads;

}  // namespace

TEST_CASE("goods asked: a wish to see or buy what somebody has") {
  for (const std::string_view line : {
           "What do you sell?",
           "what are you selling",
           "What have you got for sale?",
           "What do you have for sale today?",
           "Show me your wares.",
           "show me the goods",
           "Let me see your goods, friend.",
           "Let me have a look at your wares.",
           "Can I see what you have for sale?",
           "May I browse your stock?",
           "Can I take a look at your goods?",
           "I'd like to buy something.",
           "I would like to see your wares",
           "I want to buy arrows",
           "I'm looking to buy.",
           "I came here to trade.",
           "Let's trade.",
           "Hello, what do you sell?",
           "Well met! What are you selling?",
           "Do you sell torches?",
           "Do you have anything for sale?",
           "Will you trade with me?",
           "Sell me a torch.",
           "How much for the torch?",
           "How much does the lantern cost?",
           "What are your prices?",
           "wares",
           "Trade?",
           "Your wares, please.",
           "What can I buy from you?",
           "Anything for sale?",
           "got any arrows?",
           "Do you have any arrows?",
           "I need some supplies.",
           "What do you have for me today?",
           "What else do you have?",
           "Show me what you\xE2\x80\x99ve got",
           "show me everything you sell",
           "Don't you sell arrows?",
           "Why don't you show me your wares?",
           "No. Show me your goods.",
           "I'm just browsing.",
           "What do you have to offer?",
           "Could I buy a map?",
           "What does it cost?",
           "Have you got anything new in stock?",
           "I'll take a look at your wares",
           "Is there anything I can buy?",
           "Got any arrows that don't break?",
           "Show me your stock again.",
           "Let us do business.",
           "Open your shop.",
       }) {
    CAPTURE(std::string(line));
    CHECK(goods_asked(line) == GoodsAsked::Goods);
  }
}

TEST_CASE("goods asked: a wish to be taught") {
  for (const std::string_view line : {
           "Teach me.",
           "Teach me a sorcery.",
           "Will you teach me?",
           "Can you teach me your incantations?",
           "I want to learn sorcery.",
           "What can you teach me?",
           "I came to learn some new spells.",
           "Show me your sorceries.",
           "Is there anything you could teach me?",
           "sorceries",
           "Can you teach me anything with ice?",
           "Do you teach any prayers?",
           "Would you teach me to pray?",
           "Have you got something for me to learn?",
           "What do I learn first?",
           "Which incantations do you teach?",
       }) {
    CAPTURE(std::string(line));
    CHECK(goods_asked(line) == GoodsAsked::Lessons);
  }
}

TEST_CASE("goods asked: talk of the trade, of oneself and of anything else is none") {
  for (const std::string_view line : {
           "Hello.",
           "Who are you?",
           "Where do you find your goods?",
           "Why do you sell to the likes of us?",
           "How long have you been selling wares?",
           "Who buys from you out here?",
           "How is business?",
           "Do you ever sell anything?",
           "I don't want to buy anything.",
           "No, I'm not buying.",
           "Nothing for sale, then?",
           "Did you sell him the map?",
           "I sold my sword.",
           "I used to be a baker, I sold bread.",
           "Would you sell your soul?",
           "Do you trade in secrets?",
           "You sell lies.",
           "I'd trade places with you.",
           "Let me sell you a story.",
           "Do you have a family?",
           "Do you have any news?",
           "Do you have any advice?",
           "What do you think of the castle?",
           "Show me the way.",
           "Teach me about the stars.",
           "I learned to fight as a child.",
           "What did you learn there?",
           "How much do you know?",
           "What is the cost of all this?",
           "I need help.",
           "I need your help with a lord.",
           "What do you want?",
           "What do you do here all day?",
           "Can you see the castle from here?",
           "I look after a shop at home.",
           "Your donkey looks tired.",
           "What was my trade?",
           "Is that your horse?",
           "Do you remember me?",
           "I am a fisher by trade.",
           "My father kept a shop.",
           "Have you seen a knight pass by?",
           "What happened between us in your shop?",
           "I really do not want to buy a thing.",
           "Is it hard to learn?",
           "What do children learn here?",
           "",
           "?",
           "...",
       }) {
    CAPTURE(std::string(line));
    CHECK(goods_asked(line) == GoodsAsked::None);
  }
}

TEST_CASE("goods asked: what the player has is for sale, in many ways of saying it") {
  for (const std::string_view line : {
           "Can I sell you something?",
           "I want to sell.",
           "I'd like to sell some things.",
           "I would like to sell you this sword",
           "I have something to sell.",
           "I've got a few things to sell",
           "Let me sell you my old shield.",
           "I came to sell my things",
           "sell",
           "Sell my stuff, please.",
           "Will you buy this from me?",
           "would you buy my sword?",
           "Do you want to buy my sword?",
           "Do you buy anything from me?",
           "Won't you buy these?",
           "What would you give me for this?",
           "How much would you pay for my armour?",
           "Could you take these off my hands?",
           "I'm selling.",
           "Hello there, I need to sell some of these.",
           "I'd like you to buy my sword.",
           "Buy my sword, please.",
           "Will you take this off me?",
           "What would you give me?",
           "How much can you offer me for a sword?",
           "What can you offer me for these?",
           "What price would you give me for it?",
           // Engine Support's, written before the rule was run on them.
           "I have no runes, can I sell you something?",
           "I have no runes so I want to sell something",
           "I have no need of these, will you buy them?",
           "There's no use for this sword, will you buy it?",
           "No, I'd rather sell something.",
           "got some stuff to sell",
           "are you buying?",
           "Are you buying this sword?",
           "what are you buying?",
           "what do you buy?",
           "Do you buy weapons?",
           "show me what I can sell",
           "I want to get rid of some things",
           "are you interested in buying my things?",
           "sell menu",
           "open the sell menu",
           "how much for my sword?",
           "Can I trade in my old armour?",
           "show me my goods",
           "No one will buy my sword, will you buy it?",
           "Let me get rid of this old armour.",
           "Sell menu, please",
       }) {
    CAPTURE(std::string(line));
    CHECK(goods_asked(line) == GoodsAsked::Selling);
  }
  for (const std::string_view line : {
           "I don't want to sell anything.",
           "I would never sell my sword.",
           "I sold my horse.",
           "Where can I sell these?",
           "Why would you buy my sword?",
           "Who would buy this?",
           "Would you sell your soul?",
           "I want to sell my soul.",
           "Do you buy your goods from the soldiers?",
           "I need to buy back my honour.",
           "I want to buy my freedom.",
           "I have no time to sell things.",
           "I have no swords to sell.",
           "Take your hands off me.",
           "Can you take this curse off me?",
           "What advice would you give me?",
           "What advice would you give me for my journey?",
           "I came to sell you out.",
           "What can you give me?",
           "There is no one to sell this to.",
           "I have no more swords to sell.",
           "Got some arrows to sell?",
           "How much for this?",
           "I'm interested in buying a sword.",
           "What do you trade in?",
           "Do you trade in these parts?",
           "How do I get rid of this curse?",
           "I need to get rid of those things in the cave.",
           "Can you buy some arrows for me?",
           "Show me your selling list.",
           "Show me where my things are.",
           "Are you buying or selling?",
           "Do you buy your arrows from the smith?",
           "did you sell him the key?",
       }) {
    CAPTURE(std::string(line));
    CHECK(goods_asked(line) != GoodsAsked::Selling);
  }
}

TEST_CASE("goods asked: the entry that is meant") {
  const std::vector<TalkRow> both = {{1, "See the lamps", Leads::Shop},
                                     {2, "Ask after the ford", Leads::Talk},
                                     {3, "Learn the lampwright's craft", Leads::Shop}};
  REQUIRE(goods_row("What do you sell?", both) != nullptr);
  CHECK(goods_row("What do you sell?", both)->entry == 1);
  REQUIRE(goods_row("Will you teach me?", both) != nullptr);
  CHECK(goods_row("Will you teach me?", both)->entry == 3);
  CHECK(goods_row("Tell me of the ford.", both) == nullptr);
  // Who only teaches shows that; who only sells has no lesson; and one with nothing on offer shows nothing.
  const std::vector<TalkRow> teacher = {both[1], both[2]};
  REQUIRE(goods_row("What do you sell?", teacher) != nullptr);
  CHECK(goods_row("What do you sell?", teacher)->entry == 3);
  const std::vector<TalkRow> seller = {both[0], both[1]};
  CHECK(goods_row("Teach me.", seller) == nullptr);
  const std::vector<TalkRow> talker = {both[1], {4, "Show the wares", Leads::Unknown}, {5, "Sell", Leads::Other}};
  CHECK(goods_row("What do you sell?", talker) == nullptr);
  CHECK(goods_row("What do you sell?", {}) == nullptr);
  // Who buys from the player too: their own goods for that, by the entry's words or in others, and the wares as ever.
  CHECK(goods_row("Can I sell you something?", both) == nullptr);
  const std::vector<TalkRow> trader = {{7, "Trade in your things", Leads::Sell}, both[0], both[2]};
  for (const char* line : {"Can I sell you something?", "Trade in your things"}) {
    CAPTURE(line);
    REQUIRE(goods_row(line, trader) != nullptr);
    CHECK(goods_row(line, trader)->entry == 7);
  }
  for (const char* line : {"What do you sell?", "What can you offer me?", "What do you offer me?",
                           "What do you have to offer me?", "What have you got for me?", "How much for this?",
                           "Got some arrows to sell?", "What do you trade in?", "I'm interested in buying a sword.",
                           "Are you buying or selling?"}) {
    CAPTURE(line);
    REQUIRE(goods_row(line, trader) != nullptr);
    CHECK(goods_row(line, trader)->entry == 1);
  }
  CHECK(goods_row("Show me your wares.", std::span(trader).first(1)) == nullptr);
}

TEST_CASE("goods asked: what is only said to somebody changes nothing") {
  struct Meant {
    const char* line;
    GoodsAsked asked;
  };
  for (const Meant m : {Meant{"sell", GoodsAsked::Selling}, Meant{"What do you buy?", GoodsAsked::Selling},
                        Meant{"Buy my sword", GoodsAsked::Selling}, Meant{"Your wares, please.", GoodsAsked::Goods},
                        Meant{"Trade?", GoodsAsked::Goods}, Meant{"Don't you sell arrows?", GoodsAsked::Goods},
                        Meant{"Are you a merchant?", GoodsAsked::Goods}, Meant{"Teach me.", GoodsAsked::Lessons},
                        Meant{"Where can I sell these?", GoodsAsked::None}, Meant{"Who rules here?", GoodsAsked::None}}) {
    const std::string line = m.line;
    REQUIRE(goods_asked(line) == m.asked);
    const std::string mark = line.ends_with('?') || line.ends_with('.') ? std::string(1, line.back()) : std::string();
    const std::string body = line.substr(0, line.size() - mark.size());
    for (const char* before : {"Friend, ", "My lord, ", "Yes, ", "Look, ", "Good sir, ", "All right, ", "Tell me, ",
                               "Say, ", "By the way, ", "Thank you, friend. ", "Hey there, friend! "}) {
      CHECK_MESSAGE(goods_asked(before + line) == m.asked, std::string(before), line);
    }
    for (const char* after : {", friend", " friend", ", my lord", " then", " as well", ", would you", " please", " now"}) {
      CHECK_MESSAGE(goods_asked(body + after + mark) == m.asked, body, std::string(after));
    }
  }
}

TEST_CASE("goods asked: a row is found by the line without the name of the one it is said to") {
  const std::vector<TalkRow> rows = {{4, "Look at the goods", Leads::Shop},
                                     {7, "Kal\xC3\xA9, the scales", Leads::Sell}};
  const auto entry = [&](std::string_view line, std::string_view plain) {
    const TalkRow* row = goods_row(line, rows, plain);
    return row != nullptr ? static_cast<int>(row->entry) : -1;
  };
  CHECK(entry("Kal\xC3\xA9, sell", "sell") == 7);
  CHECK(entry("Kal\xC3\xA9, your wares", "your wares") == 4);
  CHECK(entry("Kal\xC3\xA9, where can I sell these?", "where can I sell these?") == -1);
  CHECK(entry("Kal\xC3\xA9, the scales", "the scales") == 7);  // an entry's own words, whatever they name
}

TEST_CASE("goods asked: lines written by somebody else, before the rule was run on them") {
  for (const auto& [lines, asked] :
       {std::pair{std::span<const std::string_view>(goods_lines::kGoods), GoodsAsked::Goods},
        std::pair{std::span<const std::string_view>(goods_lines::kLessons), GoodsAsked::Lessons},
        std::pair{std::span<const std::string_view>(goods_lines::kNeither), GoodsAsked::None}}) {
    for (const std::string_view line : lines) {
      CAPTURE(std::string(line));
      CHECK(goods_asked(line) == asked);
    }
  }
}
