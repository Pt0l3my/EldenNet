// A line that is a greeting, a thank-you or a farewell and nothing else (courtesy.hpp).
#include <doctest.h>

#include <string>

#include "en/core/courtesy.hpp"

using en::core::only_courtesy;

TEST_CASE("only a courtesy: with the name of the one it is said to, as it is written or as players type it") {
  const char* kale = "Kal\xC3\xA9";
  for (const char* line : {"hello kale", "Hello, Kal\xC3\xA9.", "thanks kale!", "good to see you again, kale",
                           "hey kale?", "goodbye kale", "KALE, hello", "i must be going kale"}) {
    CHECK_MESSAGE(only_courtesy(line, kale), std::string(line));
  }
  CHECK(only_courtesy("hi varre", "Varr\xC3\xA9"));
  for (const char* line :
       {"hello kale, what do you sell", "kale", "hello boc", "kale is dead", "good morning, where is kale"}) {
    CHECK_MESSAGE(!only_courtesy(line, kale), std::string(line));
  }
}
