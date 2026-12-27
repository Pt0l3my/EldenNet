// The light check's keys (light_check.hpp; DESIGN §10.4, O224): a plain key turned into its fingerprint, the words it
// is matched on, a key held by a text (whole word, phrase, stem), the keys a prompt silences, and lightcheck.toml's
// reader and writer. Every key and line here is invented: nonsense standing in for the shipped list's words.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../../src/speech/sha256.hpp"
#include "en/core/light_check.hpp"

using namespace en::core;

namespace {

using V = std::vector<std::string>;

std::string fp(std::string_view plain) {
  const auto k = light_key(plain);
  REQUIRE(k.has_value());
  return k->fingerprint;
}

// Invented keys: a word, a two-word phrase, a three-word phrase and a stem.
LightKeys invented() {
  LightKeys k;
  k.words = {fp("glimmerstone"), fp("two lanterns"), fp("the pale ferryman")};
  k.stems = {fp("vexil*")};
  std::sort(k.words.begin(), k.words.end());
  return k;
}

// Invented keys with groups (L1 §11): two forms of one word, a word and a stem joined, and a key of one form.
LightKeys grouped() {
  LightKeys k;
  k.words = {fp("lantern"), fp("lanterns"), fp("ferry"), fp("glimmerstone")};
  k.stems = {fp("vexil*")};
  std::sort(k.words.begin(), k.words.end());
  V one{fp("lantern"), fp("lanterns")};
  V two{fp("ferry"), fp("vexil*")};
  std::sort(one.begin(), one.end());
  std::sort(two.begin(), two.end());
  k.groups = {one, two};
  std::sort(k.groups.begin(), k.groups.end());
  return k;
}

}  // namespace

TEST_CASE("light_key: a word, a phrase, a stem, each in its own domain") {
  const auto w = light_key("glimmerstone");
  REQUIRE(w);
  CHECK_FALSE(w->stem);
  CHECK(w->fingerprint == en::core::speech::sha256_hex(std::string(kLightDomain) + "glimmerstone"));
  const auto p = light_key("two lanterns");
  REQUIRE(p);
  CHECK(p->fingerprint == en::core::speech::sha256_hex(std::string(kLightDomain) + "two lanterns"));
  const auto s = light_key("vexil*");
  REQUIRE(s);
  CHECK(s->stem);
  CHECK(s->fingerprint == en::core::speech::sha256_hex(std::string(kLightStemDomain) + "vexil"));
  // The same letters as a word and as a stem are two keys.
  CHECK(fp("vexil") != fp("vexil*"));
}

TEST_CASE("light_key: what is not a key") {
  CHECK_FALSE(light_key(""));
  CHECK_FALSE(light_key("*"));
  CHECK_FALSE(light_key("vex*"));              // a stem under five letters
  CHECK_FALSE(light_key("two vexil*"));        // a stem of two words
  CHECK_FALSE(light_key("one two three four"));  // more than three words
  CHECK_FALSE(light_key("glim*mer"));          // a '*' inside
  CHECK_FALSE(light_key("Glimmerstone"));      // not as light_words gives it back
  CHECK_FALSE(light_key("two  lanterns"));     // two spaces
  CHECK_FALSE(light_key("glimmerstone's"));    // a possessive
  CHECK_FALSE(light_key("glimmer-stone"));     // a hyphen: write the two words
  CHECK(light_key("vexil*"));
  CHECK(light_key("the pale ferryman"));
}

TEST_CASE("light_words: lint_words' form, a possessive dropped") {
  CHECK(light_words("Glimmerstone's edge, two-lanterns!") == V{"glimmerstone", "edge", "two", "lanterns"});
  CHECK(light_words("the ferrymen' oars") == V{"the", "ferrymen", "oars"});
  CHECK(light_words("Vexíllum") == V{"vexillum"});
  CHECK(light_words("it's") == V{"it"});
}

TEST_CASE("light_keys_in: whole words, phrases in order, stems at a word's start") {
  const LightKeys k = invented();
  CHECK(light_keys_in("A glimmerstone, I think.", k) == V{fp("glimmerstone")});
  CHECK(light_keys_in("The GLIMMERSTONE's light.", k) == V{fp("glimmerstone")});
  CHECK(light_keys_in("glimmerstones", k) == V{fp("glimmerstone")});  // its plain plural (L1 §2)
  CHECK(light_keys_in("the glimmerstones' light", k) == V{fp("glimmerstone")});
  CHECK(light_keys_in("Ask the pale ferrymans.", k) == V{fp("the pale ferryman")});
  CHECK(light_keys_in("glimmerstoness", k).empty());
  CHECK(light_keys_in("glimmerstoned", k).empty());
  CHECK(light_keys_in("Two lanterns burned.", k) == V{fp("two lanterns")});
  CHECK(light_keys_in("two-lanterns", k) == V{fp("two lanterns")});
  CHECK(light_keys_in("lanterns two", k).empty());
  CHECK(light_keys_in("two old lanterns", k).empty());
  CHECK(light_keys_in("Ask the pale ferryman.", k) == V{fp("the pale ferryman")});
  CHECK(light_keys_in("The vexillary marched.", k) == V{fp("vexil*")});
  CHECK(light_keys_in("Vexil.", k) == V{fp("vexil*")});
  CHECK(light_keys_in("A vexing day.", k).empty());  // "vexin" is not the stem
  CHECK(light_keys_in("unvexillary", k).empty());    // a stem begins a word
  CHECK(light_keys_in("nothing of the kind", k).empty());
  // Two keys at once, sorted, none twice.
  V both{fp("glimmerstone"), fp("vexil*")};
  std::sort(both.begin(), both.end());
  CHECK(light_keys_in("Vexillum and glimmerstone, glimmerstone again, vexils.", k) == both);
  CHECK(light_keys_in("glimmerstone", LightKeys{}).empty());
}

TEST_CASE("light_catch: each fingerprint's first six hex digits, sorted, none twice, never a word") {
  const std::string a = light_key("vexillum")->fingerprint;
  const std::string b = light_key("killed")->fingerprint;
  REQUIRE(a.size() == 64);
  const std::string caught = light_catch(std::vector<std::string>{a, b, a});
  const std::string sa = a.substr(0, kLightShortId);
  const std::string sb = b.substr(0, kLightShortId);
  CHECK(caught == (sa < sb ? sa + " " + sb : sb + " " + sa));
  CHECK(light_catch(std::vector<std::string>{}).empty());
  CHECK(caught.find("vexillum") == std::string::npos);
}

TEST_CASE("light_without: a prompt that holds a key silences it for the turn") {
  const LightKeys k = invented();
  const std::string prompt = "You keep the vexillum of the old guard. The Tarnished is not in this text.";
  const V silenced = light_keys_in(prompt, k);
  CHECK(silenced == V{fp("vexil*")});
  const LightKeys active = light_without(k, silenced);
  CHECK(active.stems.empty());
  CHECK(active.words == k.words);
  // Any form of a stem key in the prompt silences it: a reply's other form passes.
  CHECK(light_keys_in("The vexillary passed.", active).empty());
  CHECK(light_keys_in("A glimmerstone.", active) == V{fp("glimmerstone")});
  CHECK(light_without(k, {}) == k);
}

TEST_CASE("light_without: a form in the prompt silences every form of its key") {
  const LightKeys k = grouped();
  CHECK(k.size() == 5);
  CHECK(k.keys() == 3);
  const V silenced = light_keys_in("Hang the lantern by the door.", k);
  CHECK(silenced == V{fp("lantern")});
  const LightKeys active = light_without(k, silenced);
  CHECK(light_keys_in("Two lanterns burn low.", active).empty());
  CHECK(active.groups.size() == 1);
  CHECK(active.keys() == 2);
  CHECK(light_keys_in("The ferry waits.", active) == V{fp("ferry")});
  // A stem form silences the word form joined to it, and the other keys stay.
  const LightKeys by_stem = light_without(k, light_keys_in("Raise the vexillum.", k));
  CHECK(light_keys_in("The ferry waits.", by_stem).empty());
  CHECK(light_keys_in("Two lanterns burn low.", by_stem) == V{fp("lanterns")});
  CHECK(light_keys_in("A glimmerstone.", by_stem) == V{fp("glimmerstone")});
  CHECK(light_without(k, {}) == k);
}

TEST_CASE("light_prompt_text: every message's lines but those that quote the Tarnished") {
  const std::vector<en::proto::Message> m = {
      en::proto::Message::system("You keep the lamp.\nThe Tarnished: wounded."),
      en::proto::Message::user("The Tarnished: \"Where is the glimmerstone?\""),
      en::proto::Message::assistant("You: \"The vexillum is mine.\""),
      en::proto::Message::user("Earlier:\nThe Tarnished: \"Two lanterns, then.\"\nYour turn.")};
  const std::string text = light_prompt_text(m);
  CHECK(text == "You keep the lamp.\nThe Tarnished: wounded.\nYou: \"The vexillum is mine.\"\nEarlier:\nYour turn.\n");
  // The keys a reply to it may fire: the Tarnished's words silence nothing, the persona's own earlier words do.
  LightList list;
  list.set("keeper", invented());
  const auto left = light_for(list, "keeper", m);
  REQUIRE(left != nullptr);
  CHECK(light_keys_in("A glimmerstone and two lanterns.", *left) == light_keys_in("A glimmerstone and two lanterns.",
                                                                                 invented()));
  CHECK(light_keys_in("The vexillum.", *left).empty());
  CHECK(light_for(list, "stranger", m) == nullptr);  // a persona with no keys
  LightList one;
  LightKeys only;
  only.stems = {fp("vexil*")};
  one.set("keeper", only);
  CHECK(light_for(one, "keeper", m) == nullptr);  // every key silenced
}

TEST_CASE("light_keys_in: a key of its own that ends as a plural does, and words too short for one") {
  LightKeys k;
  k.words = {fp("vexillas"), fp("hi"), fp("glas")};
  std::sort(k.words.begin(), k.words.end());
  CHECK(light_keys_in("Vexillas came.", k) == V{fp("vexillas")});
  CHECK(light_keys_in("his glass", k).empty());
  CHECK(light_keys_in("hi", k) == V{fp("hi")});
}

TEST_CASE("light_prompt_text: the line on what the character knows nothing of silences no key") {
  const std::vector<en::proto::Message> m = {
      en::proto::Message::system("You know: The vexillum stands.\n"
                                 "You know nothing of this yourself: the glimmerstone."),
      en::proto::Message::user("The Tarnished: \"What of the glimmerstone?\"")};
  CHECK(light_prompt_text(m) == "You know: The vexillum stands.\n");
  LightList list;
  list.set("keeper", invented());
  const auto left = light_for(list, "keeper", m);
  REQUIRE(left != nullptr);
  CHECK(light_keys_in("The glimmerstone is hers.", *left) == V{fp("glimmerstone")});
  CHECK(light_keys_in("The vexillum.", *left).empty());
}

TEST_CASE("light_prompt_text: a memory job's talk lines of the Tarnished are left out, its own and the rest kept") {
  const std::vector<en::proto::Message> m = {en::proto::Message::user(
      "Talk:\nL3 The Tarnished: \"The glimmerstone, then.\"\nL4 Kale: \"The vexillum.\"\nL12 The Tarnished: \"Two.\"\n"
      "L The Tarnished: \"lamp\"\nL3x The Tarnished: \"lantern\"")};
  CHECK(light_prompt_text(m) ==
        "Talk:\nL4 Kale: \"The vexillum.\"\nL The Tarnished: \"lamp\"\nL3x The Tarnished: \"lantern\"\n");
}

TEST_CASE("light_prompt_text: a memory job's checks block is left out, header and lines, and what follows kept") {
  const std::vector<en::proto::Message> m = {
      en::proto::Message::user("Journal:\n- the vexillum stands\nCHECKS YOU MAY ATTACH TO A \"said\" KEEPSAKE\n"
                               "- slew:warden: the Tarnished says they killed the warden\n- gave:lamp: a lamp\nTASK"),
      en::proto::Message::user("CHECKS YOU MAY ATTACH TO A \"said\" KEEPSAKE\n- slew:moth: the moth"),
      en::proto::Message::user("- a line of its own")};
  CHECK(light_prompt_text(m) == "Journal:\n- the vexillum stands\nTASK\n- a line of its own\n");
}

TEST_CASE("parse_light and write_light: a round trip, and the reader's errors") {
  LightList list;
  list.set("iron-warden", invented());
  list.set("moth", LightKeys{{fp("glimmerstone")}, {}, {}});
  list.set("lamplighter", grouped());
  const std::string text = write_light(list);
  CHECK(text.find("glimmerstone") == std::string::npos);  // fingerprints only
  const auto back = parse_light(text);
  REQUIRE(back.has_value());
  CHECK(*back == list);
  REQUIRE(back->of("moth") != nullptr);
  CHECK(back->of("moth")->size() == 1);
  CHECK(back->of("nobody") == nullptr);
  REQUIRE(back->of("lamplighter") != nullptr);
  CHECK(back->of("lamplighter")->keys() == 3);
  CHECK(write_light(*back) == text);

  const std::string hex(64, 'a');
  const auto problem = [](std::string_view t) {
    const auto r = parse_light(t);
    REQUIRE_FALSE(r.has_value());
    return r.error().problem;
  };
  CHECK(problem("[moth]\nwords = [\"" + hex + "\"]\n") == "has no format");
  CHECK(problem("format = 2\n") == "format must be 1");
  CHECK(problem("format = 1\nmoth = 3\n") == "moth must be a table of words and stems");
  CHECK(problem("format = 1\n[moth]\nnames = []\n") == "moth has an unknown key names");
  CHECK(problem("format = 1\n[moth]\nwords = [\"glimmerstone\"]\n") ==
        "moth.words[0] is not a fingerprint (64 lower-case hex digits)");
  CHECK(problem("format = 1\n[moth]\nstems = [\"" + hex + "\", \"" + hex + "\"]\n") ==
        "moth.stems holds a fingerprint twice");
  CHECK(problem("format = 1\n[moth]\nwords = []\n") == "moth has no key");
  const std::string hex2(64, 'b');
  const std::string two = "format = 1\n[moth]\nwords = [\"" + hex + "\", \"" + hex2 + "\"]\n";
  CHECK(problem(two + "groups = 3\n") == "moth.groups must be a list of lists");
  CHECK(problem(two + "groups = [[\"" + hex + "\"]]\n") == "moth.groups[0] must be a list of two fingerprints or more");
  CHECK(problem(two + "groups = [[\"" + hex + "\", \"" + std::string(64, 'c') + "\"]]\n") ==
        "moth.groups[0][1] is in neither moth.words nor moth.stems");
  CHECK(problem(two + "groups = [[\"" + hex + "\", \"" + hex2 + "\"], [\"" + hex2 + "\", \"" + hex + "\"]]\n") ==
        "moth.groups holds a fingerprint twice");
  CHECK(parse_light(two + "groups = [[\"" + hex2 + "\", \"" + hex + "\"]]\n").has_value());
  CHECK(parse_light("format = 1\n").has_value());
}
