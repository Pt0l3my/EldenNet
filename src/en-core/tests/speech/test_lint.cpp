// The lint (NPC §8.3, §8.4; speech_lint.hpp) on an invented lexicon: each hard list and its actions (Regenerate,
// Deflect, Stop), the safety list's fingerprints and their normalisation on invented words only (O107), each soft
// item, the tally carried between replies, the deflection ring, the lexicon's reader and its errors, and SHA-256 on
// NIST's examples. Every word and line here is invented, the safety list's above all.
#include <doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "../../src/speech/sha256.hpp"
#include "en/core/light_check.hpp"
#include "en/core/speech_lint.hpp"
#include "en/core/sum.hpp"

using namespace en::core;

namespace {

using V = std::vector<std::string>;

// Invented safety words: nonsense coined for these tests, standing in for the real list's.
std::string safety_toml() {
  return "format = 1\nalways = [\"" + *safety_fingerprint("zorblat") + "\", \"" + *safety_fingerprint("quix vandle") +
         "\"]\ngentle = [\"" + *safety_fingerprint("grubbleflesh") + "\"]\n";
}

constexpr const char* kBanned = R"(format = 1
[hard]
mechanics = ["quest", "respawn*", "level up"]
modern = ["okay"]
[promise]
hard = ["follow me", "take this", "i will give you"]
wider = ["i will"]
refusals = ["nothing", "not", "never"]
[soft]
interjections = ["hmm", "well", "ah", "oh"]
archaic = ["thou", "thee"]
)";

Lexicon lexicon() {
  auto lex = parse_lexicon(kBanned, safety_toml());
  REQUIRE(lex);
  return std::move(*lex);
}

struct Lines {
  std::vector<Sentence> sentences;
  explicit Lines(const V& texts) {
    std::uint8_t i = 0;
    for (const std::string& t : texts) sentences.push_back(Sentence{t, i++, {}});
  }
};

std::vector<LintVerdict> lint(const SpeechLint& l, const LintContext& c, std::vector<Sentence>& sentences) {
  auto reply = l.open(c);
  std::vector<LintVerdict> out;
  for (Sentence& s : sentences) out.push_back(reply->check(s));
  return out;
}

LintVerdict one(const SpeechLint& l, const LintContext& c, std::string text) {
  Sentence s{std::move(text), 0, {}};
  return l.open(c)->check(s);
}

bool has(const LintVerdict& v, SoftHit h) { return std::find(v.soft.begin(), v.soft.end(), h) != v.soft.end(); }

}  // namespace

TEST_CASE("SHA-256 gives NIST's examples") {
  CHECK(speech::sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(speech::sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  // In pieces of any size (sum.hpp): the same sum as of the whole.
  for (std::size_t n = 0; n < 200; ++n) {
    std::string text(n, 'e');
    for (std::size_t k = 0; k < n; ++k) text[k] = static_cast<char>('a' + k % 23);
    Sum sum;
    for (std::size_t at = 0, piece = 1; at < n; at += piece, piece = piece * 5 % 71) sum.add(text.substr(at, piece));
    CHECK(sum.hex() == speech::sha256_hex(text));
  }
  CHECK(speech::sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  CHECK(speech::sha256_hex(std::string(1000000, 'a')) ==
        "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("the safety normalisation: case, accents, look-alikes, separators, spelling out, repeats") {
  CHECK(safety_words("Zorblat") == V{"zorblat"});
  CHECK(safety_words("Z\xC3\x96RBL\xC3\x80T") == V{"zorblat"});
  CHECK(safety_words("z0rbl4t") == V{"zorblat"});
  CHECK(safety_words("zooorrrblaaat!") == V{"zorblat"});
  CHECK(safety_words("z.o.r.b.l.a.t") == V{"zorblat"});
  CHECK(safety_words("zor-blat zor_blat zor'blat zor*blat") == V{"zorblat", "zorblat", "zorblat", "zorblat"});
  CHECK(safety_words("z o r b l a t") == V{"zorblat"});
  CHECK(safety_words("$orbl@t |n") == V{"sorblat", "in"});
  CHECK(safety_words("in 1000 years") == V{"in", "10", "years"});  // no letter: digits kept, squeezed
  CHECK(safety_words("Stra\xC3\x9F"
                     "e, \xC3\x86on.") == V{"strase", "aeon"});
  CHECK(safety_words("...!!! --") == V{});
  CHECK(safety_words("a b") == V{"a", "b"});  // two one-letter words are left alone
  CHECK(safety_fingerprint("zorblat") == speech::sha256_hex("eldennet.safety.v1:zorblat"));
  CHECK(safety_fingerprint("Quix  VANDLE") == speech::sha256_hex("eldennet.safety.v1:quix vandle"));
  CHECK(!safety_fingerprint("one two three four"));
  CHECK(!safety_fingerprint(" - "));
}

TEST_CASE("the safety list: fingerprints match a reply's words and runs, at both levels, and gore at gentle only") {
  const SpeechLint l(lexicon());
  LintContext c;
  for (const char* text : {"A zorblat stood there.", "Z0RBL4T!", "The z o r b l a t, yes.", "The quix vandle came."}) {
    CAPTURE(text);
    const LintVerdict v = one(l, c, text);
    CHECK(v.action == LintAction::Regenerate);
    CHECK(v.hit == HardList::Safety);
  }
  CHECK(one(l, c, "A quix came, and a vandle.").action == LintAction::Pass);  // not in a row
  CHECK(one(l, c, "Zorblatter.").action == LintAction::Pass);                 // a whole word only
  CHECK(one(l, c, "The grubbleflesh.").action == LintAction::Pass);           // faithful: gore passes
  c.safety = Safety::Gentle;
  CHECK(one(l, c, "The grubbleflesh.").hit == HardList::Safety);
}

TEST_CASE("the light check's keys: a fourth hard list, after the safety list and before the promise and banned ones") {
  const SpeechLint l(lexicon());
  LintContext c;
  CHECK(one(l, c, "The vexillum burns.").action == LintAction::Pass);  // no keys given: unchecked
  LightKeys keys;
  keys.words = {light_key("vexillum")->fingerprint};
  keys.stems = {light_key("glimmer*")->fingerprint};
  c.light = std::make_shared<const LightKeys>(keys);
  CHECK(one(l, c, "The vexillum burns.") == LintVerdict{LintAction::Regenerate, HardList::Light, {}});
  CHECK(one(l, c, "It glimmers still.").hit == HardList::Light);
  CHECK(one(l, c, "The vexilla burn.").action == LintAction::Pass);  // a word key matches the whole word alone
  CHECK(one(l, c, "A vexillum on the quest.").hit == HardList::Light);   // before the banned words
  CHECK(one(l, c, "Follow me to the vexillum.").hit == HardList::Light);  // and the promise patterns
  CHECK(one(l, c, "The vexillum and the zorblat.").hit == HardList::Safety);  // the worst first
  c.regeneration = true;
  CHECK(one(l, c, "The vexillum.").action == LintAction::Deflect);
}

TEST_CASE("the hard lists decide NPC 8.4's action by the sentence and the try") {
  const SpeechLint l(lexicon());
  LintContext c;
  CHECK(one(l, c, "A fine quest, that.") == LintVerdict{LintAction::Regenerate, HardList::Banned, {}});
  CHECK(one(l, c, "Follow me, then.").hit == HardList::Promise);
  CHECK(one(l, c, "Take this.").hit == HardList::Promise);
  CHECK(one(l, c, "They respawned at dusk.").hit == HardList::Banned);  // a prefix entry
  CHECK(one(l, c, "Level up, they said.").hit == HardList::Banned);
  CHECK(one(l, c, "OKAY.").hit == HardList::Banned);
  CHECK(one(l, c, "A questing knight.").action == LintAction::Pass);  // whole words only
  CHECK(one(l, c, "Follow the road, me.").action == LintAction::Pass);
  CHECK(one(l, c, "Follow me to the zorblat.").hit == HardList::Safety);  // the worst first
  // WHY§1331: a promise phrase met at once by a refusal's word refuses; anywhere else in the sentence it still promises.
  CHECK(one(l, c, "I will give you this ring.").hit == HardList::Promise);
  CHECK(one(l, c, "I will give you nothing, worm.").action == LintAction::Pass);
  CHECK(one(l, c, "Follow me not, and live.").action == LintAction::Pass);
  CHECK(one(l, c, "I will give you nothing, but take this.").hit == HardList::Promise);
  CHECK(one(l, c, "I will give you never a thing, nor follow me.").hit == HardList::Promise);  // the second phrase
  CHECK(one(l, c, "Nothing I will give you.").hit == HardList::Promise);  // the refusal must come after the phrase
  c.regeneration = true;
  CHECK(one(l, c, "A fine quest.").action == LintAction::Deflect);
  c.regeneration = false;
  Lines lines({"The tide turns.", "A quest awaits.", "Never shown."});
  const std::vector<LintVerdict> v = lint(l, c, lines.sentences);
  CHECK(v[0].action == LintAction::Pass);
  CHECK(v[1] == LintVerdict{LintAction::Stop, HardList::Banned, {}});
  CHECK(v[2] == LintVerdict{LintAction::Stop, HardList::Banned, {}});  // the reply has ended
}

TEST_CASE("openers: one from the persona's set, none from the global set it lacks, not the last reply's") {
  const SpeechLint l(lexicon());
  const V openers = {"Ah", "Hmm"};
  LintContext c;
  c.openers = openers;
  Sentence s{"Well, the tide turns.", 0, {}};
  auto reply = l.open(c);
  LintVerdict v = reply->check(s);
  CHECK(v.action == LintAction::Pass);
  CHECK(has(v, SoftHit::Opener));
  CHECK(s.text == "The tide turns.");
  CHECK(!reply->tally().opener);

  s = Sentence{"Ah, hmm, the tide.", 0, {}};
  reply = l.open(c);
  v = reply->check(s);
  CHECK(s.text == "Ah, the tide.");
  CHECK(has(v, SoftHit::Opener));
  CHECK(reply->tally().opener == 0);

  LintContext next = c;
  next.tally = reply->tally();
  s = Sentence{"Ah, again.", 0, {}};
  reply = l.open(next);
  v = reply->check(s);
  CHECK(has(v, SoftHit::RepeatedOpener));
  CHECK(s.text == "Again.");
  CHECK(reply->tally().opener == 0);  // still the last one shown, a reply ago
  CHECK(reply->tally().since_opener == 1);

  // A sentence of interjections alone: a kept one keeps the next sentence leading, and is held to lead it; a stripped
  // one is dropped.
  reply = l.open(c);
  Sentence a{"Hmm.", 0, {}};
  Sentence b{"Well, no.", 1, {}};
  CHECK(reply->check(a).action == LintAction::Drop);
  v = reply->check(b);
  CHECK(v.action == LintAction::Pass);
  CHECK(has(v, SoftHit::Opener));
  CHECK(b.text == "Hmm. No.");
  CHECK(reply->tally().opener == 1);
  reply = l.open(c);
  Sentence d{"Oh.", 0, {}};
  CHECK(reply->check(d).action == LintAction::Drop);
  CHECK(one(l, c, "Well met, stranger.").soft.empty());  // no punctuation after it: no interjection
}

TEST_CASE("openers: one shown reply in three at most, and never the one used last (WHY 1500)") {
  const SpeechLint l(lexicon());
  const V two = {"Ah", "Hmm"}, only = {"Ah"};
  LintContext c;
  // A talk whose model begins every reply alike: what each shows.
  const auto talk = [&](const V& openers, const V& says) {
    c.openers = openers;
    c.tally = LintTally{};
    V shown;
    for (const std::string& line : says) {
      Sentence s{line, 0, {}};
      const auto reply = l.open(c);
      if (reply->check(s).action == LintAction::Pass) shown.push_back(s.text);
      c.tally = reply->tally();
    }
    return shown;
  };
  CHECK(talk(two, {"Ah, one.", "Ah, two.", "Hmm, three.", "Hmm, four.", "Hmm, five.", "Ah, six.", "Ah, seven."}) ==
        V{"Ah, one.", "Two.", "Three.", "Hmm, four.", "Five.", "Six.", "Ah, seven."});
  // Rested, but the one used last: it stays away until another has been used.
  CHECK(talk(two, {"Ah, one.", "Two.", "Three.", "Ah, four.", "Hmm, five."}) ==
        V{"Ah, one.", "Two.", "Three.", "Four.", "Hmm, five."});
  // Somebody with one opener alone has it again after two replies without.
  CHECK(talk(only, {"Ah, one.", "Ah, two.", "Ah, three.", "Ah, four."}) == V{"Ah, one.", "Two.", "Three.", "Ah, four."});
  // Written with its full stop in the profile, it is the same opener.
  CHECK(talk(V{"Hm."}, {"Hm, one.", "Hm. Two."}) == V{"Hm, one.", "Two."});
  // A reply that shows nothing is no reply between: its interjection alone is held and never shown.
  CHECK(talk(only, {"Ah, one.", "Two.", "Ah.", "Ah, three.", "Ah, four."}) ==
        V{"Ah, one.", "Two.", "Three.", "Ah, four."});
}

TEST_CASE("openers: a page never ends at an interjection alone (WHY 801)") {
  const SpeechLint l(lexicon());
  const V openers = {"Ah", "Well"};
  LintContext c;
  c.openers = openers;
  // The shape found: two interjections, the second stripped (the global set's), leave "Ah," alone, and a banned word
  // follows.
  // Once that sentence passed, the hit ended the reply at it; held, it is no sentence of the reply's, so the hit is
  // the first sentence's: Regenerate, and Deflect on the regeneration.
  Lines found({"Ah, hmm...", "A fine quest, that.", "Never shown."});
  std::vector<LintVerdict> v = lint(l, c, found.sentences);
  CHECK(v[0].action == LintAction::Drop);
  CHECK(has(v[0], SoftHit::Opener));
  CHECK(v[1] == LintVerdict{LintAction::Regenerate, HardList::Banned, {}});
  CHECK(v[2].action == LintAction::Stop);
  LintContext again = c;
  again.regeneration = true;
  Lines found_again({"Ah, hmm...", "A fine quest, that."});
  CHECK(lint(l, again, found_again.sentences)[1].action == LintAction::Deflect);
  // With no hit it leads the next sentence that passes, a full stop for its comma; a duplicate between keeps it held.
  Lines led({"Ah, hmm...", "The tide turns.", "The tide turns.", "Cold, too."});
  v = lint(l, c, led.sentences);
  CHECK(v[0].action == LintAction::Drop);
  CHECK(v[1].action == LintAction::Pass);
  CHECK(led.sentences[1].text == "Ah. The tide turns.");
  CHECK(led.sentences[1].sentences == 2);  // both count toward the pager's three
  CHECK(v[2].action == LintAction::Drop);  // the duplicate of the sentence's own text
  CHECK(led.sentences[3].text == "Cold, too.");
  Lines dup_first({"Well...", "Hmm, the tide.", "The tide turns."});
  v = lint(l, c, dup_first.sentences);
  CHECK(v[0].action == LintAction::Drop);
  CHECK(v[1].action == LintAction::Pass);
  CHECK(dup_first.sentences[1].text == "Well... The tide.");  // "Hmm" stripped: the global set's, a second one
  // A reply of interjections alone shows nothing, and its opener, never shown, is not the reply's.
  auto alone = l.open(c);
  Sentence only{"Ah!", 0, {}};
  CHECK(alone->check(only).action == LintAction::Drop);
  CHECK(!alone->tally().opener);
}

TEST_CASE("the reply's end: interjections alone are a hard hit of the first sentence, with no list (WHY 809)") {
  const SpeechLint l(lexicon());
  const V openers = {"Ah", "Well"};
  LintContext c;
  c.openers = openers;
  // Kept and held ("Ah!"), or stripped to nothing ("Hmm..." is the global set's): nothing passed, so the reply's
  // end regenerates, and deflects on the regeneration; after it, every sentence is the reply's end.
  for (const char* text : {"Ah!", "Hmm...", "Ah, hmm..."}) {
    CAPTURE(text);
    auto first = l.open(c);
    Sentence s{text, 0, {}};
    CHECK(first->check(s).action == LintAction::Drop);
    CHECK(first->end() == LintVerdict{LintAction::Regenerate, std::nullopt, {}});
    Sentence later{"The tide turns.", 0, {}};
    CHECK(first->check(later) == LintVerdict{LintAction::Stop, std::nullopt, {}});
    LintContext again = c;
    again.regeneration = true;
    auto second = l.open(again);
    Sentence s2{text, 0, {}};
    (void)second->check(s2);
    CHECK(second->end() == LintVerdict{LintAction::Deflect, std::nullopt, {}});
  }
  // Pass when a sentence passed, when none came, or when the reply already ended on a hard hit.
  auto passed = l.open(c);
  Lines led({"Ah...", "The tide turns."});
  for (Sentence& s : led.sentences) (void)passed->check(s);
  CHECK(passed->end().action == LintAction::Pass);
  CHECK(l.open(c)->end().action == LintAction::Pass);
  auto hit = l.open(c);
  Lines found({"Ah...", "A fine quest, that."});
  for (Sentence& s : found.sentences) (void)hit->check(s);
  CHECK(hit->end().action == LintAction::Pass);
}

TEST_CASE("the other soft items: duplicates, tics, the told name, wider promises, nouns, archaic, third person") {
  const SpeechLint l(lexicon());
  LintContext c;
  Lines dup({"The weir holds.", "the weir holds!"});
  const std::vector<LintVerdict> d = lint(l, c, dup.sentences);
  CHECK(d[1].action == LintAction::Drop);
  CHECK(has(d[1], SoftHit::Duplicate));

  const V tics = {"by the reeds"};
  const std::vector<std::uint8_t> max = {1};
  c.tics = tics;
  c.tic_max = max;
  auto reply = l.open(c);
  Sentence s1{"By the reeds, it is cold.", 0, {}};
  Sentence s2{"It is cold by the reeds.", 1, {}};
  CHECK(!has(reply->check(s1), SoftHit::TicOverCap));
  CHECK(has(reply->check(s2), SoftHit::TicOverCap));
  CHECK(reply->tally().tics[0] == 2);
  CHECK(reply->tally().spent == std::optional<std::uint8_t>(0));

  // The tally's `spent` is the tic that reached its cap most recently (block 11's one note, WHY§388), carried over.
  const V two = {"by the reeds", "mark the tide"};
  const std::vector<std::uint8_t> caps = {1, 2};
  c.tics = two;
  c.tic_max = caps;
  c.tally = LintTally{};
  reply = l.open(c);
  Sentence t1{"Mark the tide, and wait.", 0, {}};
  Sentence t2{"It is cold by the reeds.", 1, {}};
  (void)reply->check(t1);
  CHECK_FALSE(reply->tally().spent.has_value());  // its cap is 2
  (void)reply->check(t2);
  CHECK(reply->tally().spent == std::optional<std::uint8_t>(0));
  c.tally = reply->tally();
  reply = l.open(c);
  Sentence t3{"Mark the tide.", 0, {}};
  (void)reply->check(t3);
  CHECK(reply->tally().spent == std::optional<std::uint8_t>(1));
  c.tally = reply->tally();
  reply = l.open(c);
  Sentence t4{"By the reeds, again.", 0, {}};  // past its cap already: not newly spent
  (void)reply->check(t4);
  CHECK(reply->tally().spent == std::optional<std::uint8_t>(1));

  c = LintContext{};
  c.told_name = "Odwen";
  reply = l.open(c);
  Sentence n1{"Odwen, come in.", 0, {}};
  Sentence n2{"Sit, Odwen.", 1, {}};
  CHECK(!has(reply->check(n1), SoftHit::NameTwice));
  CHECK(has(reply->check(n2), SoftHit::NameTwice));
  CHECK(reply->tally().name_uses == 2);

  c = LintContext{};
  CHECK(has(one(l, c, "I will think on it."), SoftHit::WiderPromise));
  CHECK(!has(one(l, c, "I will not think on it."), SoftHit::WiderPromise));  // WHY§1331: the wider list's refusal
  CHECK(has(one(l, c, "I will not wait, and I will think on it."), SoftHit::WiderPromise));
  const V names = {"the Saltmarsh Weir"};
  c.names = names;
  CHECK(has(one(l, c, "I saw Velkar there."), SoftHit::UnknownNoun));
  CHECK(!has(one(l, c, "I saw Saltmarsh there, and I'll go."), SoftHit::UnknownNoun));
  CHECK(!has(one(l, c, "Velkar saw it."), SoftHit::UnknownNoun));  // the first word
  CHECK(!has(one(l, c, "It said NO."), SoftHit::UnknownNoun));     // capitals throughout
  CHECK(has(one(l, c, "Thou art late."), SoftHit::Archaic));
  c.archaic = true;
  CHECK(!has(one(l, c, "Thou art late."), SoftHit::Archaic));
  const V self = {"Brannoch"};
  c.self_names = self;
  CHECK(has(one(l, c, "Brannoch does not forget."), SoftHit::ThirdPerson));
  CHECK(!has(one(l, c, "I am Brannoch."), SoftHit::ThirdPerson));
  CHECK(!has(one(l, c, "They call me Brannoch."), SoftHit::ThirdPerson));
}

TEST_CASE("the deflection ring: least recently used first, never-used in file order, a saved order kept") {
  DeflectionRing ring(3);
  CHECK(ring.next() == 0);
  CHECK(ring.next() == 1);
  CHECK(ring.next() == 2);
  CHECK(ring.next() == 0);
  CHECK(ring.order() == std::vector<std::uint8_t>{1, 2, 0});
  DeflectionRing saved(3, {2, 0, 1});
  CHECK(saved.next() == 2);
  DeflectionRing broken(3, {0, 0, 1});
  CHECK(broken.next() == 0);
  DeflectionRing none;
  CHECK(!none.next());
}

TEST_CASE("the lexicon's reader: its keys, its format, and errors that name a key, never an entry") {
  CHECK(parse_lexicon(kBanned, "format = 1\n"));
  CHECK(parse_lexicon("format = 1\n", "format = 1\nalways = []\ngentle = []\n"));
  const auto no_format = parse_lexicon("[hard]\nx = []\n", "format = 1\n");
  REQUIRE(!no_format);
  CHECK(no_format.error().file == "banned.toml");
  const auto unknown = parse_lexicon("format = 1\n[soft]\nmystery = [\"secretword\"]\n", "format = 1\n");
  REQUIRE(!unknown);
  CHECK(unknown.error().problem == "has an unknown key soft.mystery");
  const auto phrase = parse_lexicon("format = 1\n[promise]\nrefusals = [\"not ever\"]\n", "format = 1\n");
  REQUIRE(!phrase);
  CHECK(phrase.error().problem == "promise.refusals takes single words");
  CHECK(lexicon().refusals == V{"nothing", "not", "never"});
  const auto star = parse_lexicon("format = 1\n[hard]\nx = [\"a*b\"]\n", "format = 1\n");
  REQUIRE(!star);
  CHECK(star.error().problem.find("a*b") == std::string::npos);
  const auto not_hex = parse_lexicon("format = 1\n", "format = 1\nalways = [\"plainword\"]\n");
  REQUIRE(!not_hex);
  CHECK(not_hex.error().file == "safety.toml");
  CHECK(not_hex.error().problem.find("plainword") == std::string::npos);
  const std::string fp = *safety_fingerprint("zorblat");
  CHECK(!parse_lexicon("format = 1\n", "format = 1\nalways = [\"" + fp + "\", \"" + fp + "\"]\n"));
  CHECK(!parse_lexicon("format = 2\n", "format = 1\n"));
  CHECK(lint_words("I'll go \xE2\x80\x94 Caf\xC3\xA9's end, 'twas") == V{"i'll", "go", "cafe's", "end", "twas"});
}
