// The sanitizer (NPC §8.2 steps 0 to 7; speech_sanitizer.hpp): each step alone, the splitter's boundaries, the
// removals' reasons and bytes, the flow and the intent, withdraw(), and seeded property tests on random streams split
// at every byte and at random. Every line is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "en/core/speech_sanitizer.hpp"

using namespace en::core;

namespace doctest {
template <>
struct StringMaker<Sentence> {
  static String convert(const Sentence& s) {
    std::string out = "#" + std::to_string(s.index) + " \"" + s.text + "\"";
    for (const Removal& r : s.removed) {
      out += " " + std::to_string(static_cast<int>(r.what)) + ":" + std::to_string(r.bytes);
    }
    return String(out.c_str());
  }
};
}  // namespace doctest

namespace {

struct Run {
  std::vector<Sentence> sentences;
  Flow flow = Flow::More;
  std::optional<std::string> intent;
  std::optional<RecallLine> recall;
};

std::vector<std::string> names_none;

Run whole(std::string_view text, const std::vector<std::string>& names = names_none) {
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{names});
  Run r;
  r.flow = stream->feed(text, r.sentences);
  stream->finish(r.sentences);
  r.intent = stream->intent();
  r.recall = stream->recall_line();
  return r;
}

Run pieces(std::string_view text, const std::vector<std::size_t>& cuts,
           const std::vector<std::string>& names = names_none) {
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{names});
  Run r;
  std::size_t at = 0;
  for (const std::size_t cut : cuts) {
    if (cut <= at || cut > text.size()) continue;
    const Flow f = stream->feed(text.substr(at, cut - at), r.sentences);
    if (f != Flow::More) r.flow = f;
    at = cut;
  }
  const Flow f = stream->feed(text.substr(at), r.sentences);
  if (f != Flow::More) r.flow = f;
  stream->finish(r.sentences);
  r.intent = stream->intent();
  r.recall = stream->recall_line();
  return r;
}

Run bytewise(std::string_view text, const std::vector<std::string>& names = names_none) {
  std::vector<std::size_t> cuts;
  for (std::size_t i = 1; i < text.size(); ++i) cuts.push_back(i);
  return pieces(text, cuts, names);
}

std::vector<std::string> texts(const Run& r) {
  std::vector<std::string> out;
  for (const Sentence& s : r.sentences) out.push_back(s.text);
  return out;
}

using V = std::vector<std::string>;

std::uint32_t removed(const Sentence& s, Removed what) {
  for (const Removal& r : s.removed) {
    if (r.what == what) return r.bytes;
  }
  return 0;
}

std::uint32_t removed(const Run& r, Removed what) {
  std::uint32_t n = 0;
  for (const Sentence& s : r.sentences) n += removed(s, what);
  return n;
}

}  // namespace

TEST_CASE("step 6: a direction written as a sentence of its own is no speech, and goes from the subtitle too") {
  const Run r = whole("Growl. Leave this hall.");
  CHECK(texts(r) == V{"Leave this hall."});
  CHECK(removed(r, Removed::Narration) == 6);
  for (const char* gone : {"A sigh.", "A long sigh...", "Chuckles softly.", "SIGHS.", "A deep bow.", "A slight bow.", "A pause.",
                           "Hiss!"}) {
    CAPTURE(gone);
    CHECK(whole(gone).sentences.empty());
    CHECK(bytewise(gone).sentences.empty());
  }
  for (const char* kept : {"Bow!", "Pause!", "Sigh all you like.", "A bow and three arrows.", "Laughs are cheap.",
                           "A soldier's sigh.", "Gasps, and then nothing.", "Growl, dog!", "A low, long sigh.", "A bow.",
                           "A short bow.", "A great bow."}) {
    CAPTURE(kept);
    CHECK(texts(whole(kept)) == V{kept});
  }
}

TEST_CASE("step 7: sentences end at a terminator run and closing quotes before white space or the stream's end") {
  CHECK(texts(whole("The ford is low. Cross at dawn! Will you? Good.")) ==
        V{"The ford is low.", "Cross at dawn!", "Will you?", "Good."});
  CHECK(texts(whole("Truly?! Then go.")) == V{"Truly?!", "Then go."});
  CHECK(texts(whole("He said it was 3.5 leagues. Far.")) == V{"He said it was 3.5 leagues.", "Far."});
  CHECK(texts(whole("Well... perhaps. Or not.")) == V{"Well... perhaps.", "Or not."});
  CHECK(texts(whole("Well... Perhaps.")) == V{"Well...", "Perhaps."});
  CHECK(texts(whole("Wait\xE2\x80\xA6 no. Go.")) == V{"Wait... no.", "Go."});  // "…" is "...", and the same rule
  CHECK(texts(whole("A last fragment with no end")) == V{"A last fragment with no end"});
  CHECK(texts(whole("   ")) == V{});
  CHECK(whole("Ends here.").sentences.front().index == 0);
  const Run r = whole("One. Two. Three.");
  REQUIRE(r.sentences.size() == 3);
  CHECK(r.sentences[2].index == 2);
}

TEST_CASE("step 7: the open fragment is held until a boundary is known, and a sentence until the next has begun") {
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{});
  std::vector<Sentence> out;
  stream->feed("The reeds are tall.", out);
  CHECK(out.empty());  // "." may be the start of "..."
  stream->feed(" ", out);
  CHECK(out.empty());  // the next sentence has not begun: what lies between is not known yet
  stream->feed("Mind", out);
  REQUIRE(out.size() == 1);
  CHECK(out[0].text == "The reeds are tall.");
  stream->feed(" them...", out);
  stream->feed(" ", out);
  CHECK(out.size() == 1);  // "..." before a word not yet seen
  stream->feed("they cut.", out);
  CHECK(out.size() == 1);
  stream->finish(out);
  REQUIRE(out.size() == 2);
  CHECK(out[1].text == "Mind them... they cut.");
}

TEST_CASE("step 0: lossy UTF-8, NFC within Latin, a character split across deltas, and the 4 KB cap") {
  // A broken sequence is one replacement, which the whitelist takes.
  const Run broken = whole("Bad \xC3 byte. Fine.");
  CHECK(texts(broken) == V{"Bad byte.", "Fine."});
  CHECK(removed(broken.sentences[0], Removed::Character) == 1);
  // e and a combining acute are é; two bytes of the raw stream become one letter.
  const Run nfc = whole(
      "Caf"
      "e\xCC\x81"
      " by the weir.");
  CHECK(texts(nfc) == V{"Caf\xC3\xA9 by the weir."});
  CHECK(nfc.sentences[0].removed.empty());
  // Split inside a character, and between a letter and its mark.
  CHECK(texts(pieces("Caf"
                     "e\xCC\x81"
                     " by the weir.",
                     {4, 5})) == V{"Caf\xC3\xA9 by the weir."});
  CHECK(texts(pieces("Na\xC3\xAFve.", {3})) == V{"Na\xC3\xAFve."});
  // The cap: what is past 4 KB is OverLimit, and the stream stops.
  std::string big;
  while (big.size() < 4090) big += "Low tide. ";
  big += "Over the edge.";
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{});
  std::vector<Sentence> out;
  CHECK(stream->feed(big, out) == Flow::Stop);
  REQUIRE(!out.empty());
  CHECK(removed(out.back(), Removed::OverLimit) == big.size() - kRawStreamMax);
  CHECK(stream->feed("More.", out) == Flow::Stop);
}

TEST_CASE("step 1: reasoning tags, any case, to their own close; an unclosed one swallows the rest") {
  const Run r = whole("<think>The user wants a reply.</think>The water is cold.");
  CHECK(texts(r) == V{"The water is cold."});
  CHECK(removed(r.sentences[0], Removed::Reasoning) == 38);
  CHECK(texts(whole("<THINKING>plan</thinking> Yes. <Reasoning>no</REASONING>No.")) == V{"Yes.", "No."});
  CHECK(texts(whole("Before. <think>after, unclosed")) == V{"Before."});
  CHECK(texts(whole("A <thinker> stays a tag.")) == V{"A stays a tag."});  // not a reasoning tag: markup
  // Split inside the tags.
  CHECK(texts(pieces("<think>x</think>Cold.", {2, 9, 12})) == V{"Cold."});
}

TEST_CASE("step 1: a first line beginning Recall: is dropped to its line break, its text kept for the trace (O181)") {
  const std::string line = "Recall: they take the ford for safe; nothing above holds it.\n";
  const Run r = whole(line + "The ford is high tonight. Wait.");
  CHECK(texts(r) == V{"The ford is high tonight.", "Wait."});
  CHECK(r.sentences[0].index == 0);
  CHECK(removed(r.sentences[0], Removed::RecallLine) == line.size());  // with the first sentence, its break included
  REQUIRE(r.recall);
  CHECK(*r.recall == RecallLine{"they take the ford for safe; nothing above holds it.", true});
  // Any case, after white space or emphasis, emphasis before the colon, and each kind of break.
  CHECK(texts(whole("**Recall:** none of it.\nAye.")) == V{"Aye."});
  CHECK(whole("**Recall:** none of it.\nAye.").recall->text == "none of it.");
  CHECK(texts(whole("*recall*: a tide\r\nAye.")) == V{"Aye."});
  CHECK(whole("*recall*: a tide\r\nAye.").recall->text == "a tide");
  CHECK(texts(whole("\n  _RECALL_: x\rAye.")) == V{"Aye."});
  CHECK(texts(whole("<think>a plan</think>\nRecall: x\nAye.")) == V{"Aye."});  // after reasoning
  CHECK(texts(whole("Recall: x\n\"Low water,\" she says.")) == V{"Low water."});  // then quoted speech
  CHECK(texts(whole("Recall: x\nAye.\nACT: nods")) == V{"Aye."});  // then a trailer
  // A stream that ends inside it is all Recall line: no sentence, and the line not closed.
  const Run open = whole("Recall: the ford, and nothing above.");
  CHECK(open.sentences.empty());
  CHECK(*open.recall == RecallLine{"the ford, and nothing above.", false});
  // A line with nothing after it: closed, and no sentence.
  const Run alone = whole("Recall: the ford.\n");
  CHECK(alone.sentences.empty());
  CHECK(alone.recall->closed);
  // The label once more, before the answer: it alone goes, and the line above it stays the trace's (Lore's e590).
  const Run twice = whole("Recall: nothing\n\nRecall: nothing, unless you pay. Low water today.");
  CHECK(texts(twice) == V{"Nothing, unless you pay.", "Low water today."});
  CHECK(*twice.recall == RecallLine{"nothing", true});
  CHECK(texts(whole("Recall: x\n**Recall:** Aye.")) == V{"Aye."});
  CHECK(texts(whole("Recall: x\nRecalled it all. Aye.")) == V{"Recalled it all.", "Aye."});
  CHECK(texts(whole("Recall: x\nAye.\nRecall: the ford.")) == V{"Aye.", "Recall: the ford."});
  CHECK(whole("Recall: x\nRecall:").sentences.empty());
  // Where it says no more than that there was nothing, that goes with it (e592); a sentence that begins so is speech.
  CHECK(texts(whole("Recall: the ford.\n\nRecall: nothing.\n\nAye. No.")) == V{"Aye.", "No."});
  CHECK(texts(whole("Recall: x\nRecall: **nothing**\nAye.")) == V{"Aye."});
  CHECK(texts(whole("Recall: x\nRecall: nothing. I've no more to say.")) == V{"I've no more to say."});
  CHECK(texts(whole("Recall: x\nRecall: nothing here is yours. Go.")) == V{"Nothing here is yours.", "Go."});
  CHECK(whole("Recall: x\nRecall: nothing.\n").sentences.empty());
  // A labelled line with another after it is a note once more, however many there are; the last one is the answer.
  CHECK(texts(whole("Recall: x\nRecall: the ford, and who holds it.\nAye. No.")) == V{"Aye.", "No."});
  CHECK(texts(whole("Recall: x\nRecall: nothing. The ford is far.\n\n**Aye.**")) == V{"Aye."});
  CHECK(texts(whole("Recall: x\nRecall: the ford.\n**Recall:** the weir.\nAye.")) == V{"Aye."});
  CHECK(texts(whole("Recall: x\nRecall: the ford.\nRecall: aye, the weir.")) == V{"Aye, the weir."});
  CHECK(texts(whole("Recall: x\nRecall: nothing\nRecall: Aye.\n")) == V{"Aye."});
  // Two gone so, and the last is a note too: a reply of nothing but notes has no answer (e687), whole or cut short.
  CHECK(whole("Recall: x\nRecall: the ford.\nRecall: the weir.\nRecall: the tide, and who").sentences.empty());
  CHECK(whole("Recall: x\nRecall: a.\nRecall: b.\nRecall: c.\nRecall: d.\nRecall: e.\n").sentences.empty());
  CHECK(texts(whole("Recall: x\nRecall: the ford.\nRecall: the weir.\nAye.")) == V{"Aye."});
  CHECK(texts(whole("Recall: x\nRecall:\nAye.\nNo.")) == V{"Aye.", "No."});  // the label alone, then the answer
  // Not a Recall line: another word, no colon, or later in the reply.
  CHECK(texts(whole("Recalled it all. Aye.")) == V{"Recalled it all.", "Aye."});
  CHECK(texts(whole("Recall the ford? Aye.")) == V{"Recall the ford?", "Aye."});
  CHECK(texts(whole("Aye. Recall: the ford.\nNo.")) == V{"Aye.", "Recall: the ford.", "No."});
  CHECK(!whole("Aye. Recall: the ford.\nNo.").recall);
  // Its text: controls and runs of spaces collapsed, cut within its cap at a character's end.
  std::string longer = "Recall: ";
  while (longer.size() < 700) longer += "caf\xC3\xA9 ";
  CHECK(whole(longer + "\nAye.").recall->text.size() <= kRecallLineMaxBytes);
  CHECK(whole(longer + "\nAye.").recall->text.back() != '\xC3');
}

TEST_CASE("step 1: nothing after a Recall line is given out until its break; withdraw() forgets it") {
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{});
  std::vector<Sentence> out;
  stream->feed("Recall: the ford. It holds. ", out);
  CHECK(out.empty());
  CHECK(!stream->recall_line());
  stream->feed("Nothing more.\r", out);
  CHECK(!stream->recall_line());  // a "\n" may yet follow its "\r"
  stream->feed("\nThe weir holds. ", out);
  CHECK(out.empty());  // the next sentence has not begun
  REQUIRE(stream->recall_line());
  CHECK(stream->recall_line()->text == "the ford. It holds. Nothing more.");
  stream->feed("Go", out);
  REQUIRE(out.size() == 1);
  CHECK(out[0].text == "The weir holds.");
  CHECK(out[0].index == 0);
  stream->withdraw();
  CHECK(!stream->recall_line());
}

TEST_CASE("step 2: the trailer, at a line's start, ends the speech and keeps the intent") {
  const Run r = whole("Take the left path.\nACT: points west");
  CHECK(texts(r) == V{"Take the left path."});
  CHECK(r.flow == Flow::IntentOnly);
  REQUIRE(r.intent);
  CHECK(*r.intent == "points west");
  CHECK(removed(r.sentences[0], Removed::Trailer) == 4);  // the line's start through its colon
  CHECK(*whole("Fine.\n> **action:** nods\nslowly").intent == "** nods slowly");
  CHECK(whole("Fine.\n> **action:** nods").flow == Flow::IntentOnly);
  CHECK(!whole("They act: badly.").intent);  // not at a line's start
  CHECK(texts(whole("An open fragment\nACT: waits")) == V{"An open fragment"});
  CHECK(!whole("No trailer here.").intent);
  // IntentOnly comes as soon as ACT: is seen, and the intent grows with the stream.
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{});
  std::vector<Sentence> out;
  CHECK(stream->feed("Go.\nAC", out) == Flow::More);
  CHECK(stream->feed("T: wav", out) == Flow::IntentOnly);
  CHECK(out.size() == 1);
  stream->feed("es", out);
  stream->finish(out);
  CHECK(*stream->intent() == "waves");
}

TEST_CASE("step 3: a run-on into the Tarnished's turn ends the reply") {
  const Run r = whole("Rest here.\nThe Tarnished: I will.\nRest here.");
  CHECK(texts(r) == V{"Rest here."});
  CHECK(r.flow == Flow::Stop);
  CHECK(removed(r.sentences[0], Removed::RunOn) == 14);
  CHECK(whole("Rest.\ntarnished: yes").flow == Flow::Stop);
  CHECK(whole("Rest.\n**Tarnished:** yes").flow == Flow::Stop);
  CHECK(texts(whole("Tarnished: nothing")).empty());
  CHECK(whole("I know the Tarnished: well.").flow == Flow::More);  // not at a line's start
}

TEST_CASE("step 4: markup, emoji and controls, each with its reason and bytes") {
  const Run tags = whole("<b>Bold</b> words <?pi?> here.");
  CHECK(texts(tags) == V{"Bold words here."});
  CHECK(removed(tags, Removed::Markup) == 3 + 4 + 6);
  CHECK(texts(whole("[softly] Come closer. [Then](somewhere) leave.")) == V{"Come closer.", "Then leave."});
  CHECK(texts(whole("Go (he points) now.")) == V{"Go now."});
  CHECK(texts(whole("Go (this aside runs on far too long to be a stage direction at all, so it stays) now.")) ==
        V{"Go this aside runs on far too long to be a stage direction at all, so it stays now."});
  CHECK(texts(whole("*nods slowly* Yes. _sighs_ No.")) == V{"Yes.", "No."});
  CHECK(texts(whole("It is **very** cold.")) == V{"It is very cold."});
  CHECK(texts(whole("A lone * star.")) == V{"A lone star."});
  CHECK(texts(whole("snake_case stays one word.")) == V{"snakecase stays one word."});
  CHECK(texts(whole("# Heading\n- first\n* second\n> quoted\nend.")) == V{"Heading first second quoted end."});
  CHECK(texts(whole("Use `this` word.")) == V{"Use this word."});
  const Run emoji = whole("Warm \xF0\x9F\x94\xA5 fire\xEF\xB8\x8F.");
  CHECK(texts(emoji) == V{"Warm fire."});
  CHECK(removed(emoji, Removed::Emoji) == 7);
  const Run controls = whole("Line one\nline two\x07.");
  CHECK(texts(controls) == V{"Line one line two."});
  CHECK(removed(controls, Removed::Control) == 1);
  CHECK(removed(whole("A\x01"
                      "b.\xC2\x85"),
                Removed::Control) == 3);  // C0 and C1
}

TEST_CASE("step 5: a leading Name:, and quotation marks at a sentence's edges") {
  const std::vector<std::string> names = {"Brannoch", "Reed-Cutter"};
  const Run named = whole("Brannoch: The weir holds.", names);
  CHECK(texts(named) == V{"The weir holds."});
  CHECK(removed(named.sentences[0], Removed::NamePrefix) == 9);
  CHECK(texts(whole("reed-cutter: Low water.", names)) == V{"Low water."});
  CHECK(texts(whole("Old Ferry-Hand: Low water.")) == V{"Low water."});  // the general pattern
  CHECK(texts(whole("Low water. Brannoch: again.", names)) == V{"Low water.", "Brannoch: again."});  // first only
  // The character's own words before a colon are no name (the known set, 2026-12-26: a reply began in the middle).
  for (const std::string own : {"So it is said: thou art come from afar.", "Know this: Brannoch holds the weir.",
                                "Listen: the wind has turned.", "Hear me: Go no further."}) {
    CAPTURE(own);
    CHECK(texts(whole(own, names)) == V{own});
    CHECK(whole(own, names).sentences == bytewise(own, names).sentences);
  }
  CHECK(texts(whole("Keeper of the Weir: Low water.")) == V{"Low water."});
  CHECK(texts(whole("Brannoch: low water.", names)) == V{"low water."});  // their own name, whatever follows
  const Run quoted = whole("\"The weir holds. Mostly.\"");
  CHECK(texts(quoted) == V{"The weir holds.", "Mostly."});
  CHECK(removed(quoted, Removed::Quotes) == 2);
  CHECK(texts(whole("'Hold fast.' Then go.")) == V{"Hold fast.", "Then go."});
  CHECK(texts(whole("\xE2\x80\x9C"
                    "Curly.\xE2\x80\x9D")) == V{"Curly."});
  CHECK(texts(whole("'Tis late, lads.")) == V{"'Tis late, lads."});  // an elision stays
  CHECK(texts(whole("The lads' boat.")) == V{"The lads' boat."});
  CHECK(texts(whole("He said \"go\" twice.")) == V{"He said go twice."});
  CHECK(removed(whole("He said \"go\" twice."), Removed::Character) == 2);
}

TEST_CASE("step 5: a reply that opens with quoted speech keeps its spans alone, the narration dropped") {
  const std::vector<std::string> names = {"Brannoch"};
  // A pause between two spans, on lines of their own.
  const std::string pause = "\"The weir holds. Mostly.\"\n\nA silence.\n\n\"The tide turns soon...\"";
  const Run paused = whole(pause);
  CHECK(texts(paused) == V{"The weir holds.", "Mostly.", "The tide turns soon..."});
  CHECK(removed(paused, Removed::Narration) == 9);  // "A" and "silence."
  CHECK(removed(paused, Removed::Quotes) == 4);
  // A line on the Tarnished, and one on the speaker, between spans; narration after the last span.
  CHECK(texts(whole("\"The weir is low.\" The Tarnished frowns. \"It was lower at the thaw.\"")) ==
        V{"The weir is low.", "It was lower at the thaw."});
  CHECK(texts(whole("\"Wait here, then.\" I mend the net. \"Mind the reeds...\" He looks to the water.")) ==
        V{"Wait here, then.", "Mind the reeds..."});
  // The joins: a comma before a capital, or at the end, is a full stop; before lower case it stays; a span with no
  // mark at its end takes one.
  CHECK(texts(whole("\"Low water,\" she says. \"The weir holds.\"")) == V{"Low water.", "The weir holds."});
  CHECK(texts(whole("\"Low water,\" she says, \"but the weir holds.\"")) == V{"Low water, but the weir holds."});
  CHECK(texts(whole("\"Low water,\" she says.")) == V{"Low water."});
  CHECK(texts(whole("\"Low water\" she says.")) == V{"Low water."});
  CHECK(texts(whole("\"Low water.\"He nods.\"The weir holds.\"")) == V{"Low water.", "The weir holds."});
  // Curly marks and the guillemets, and a "Name:" before the first mark.
  CHECK(texts(whole("\xE2\x80\x9CLow water.\xE2\x80\x9D A pause. \xE2\x80\x9CThe weir holds.\xE2\x80\x9D")) ==
        V{"Low water.", "The weir holds."});
  CHECK(texts(whole("\xC2\xABLow water.\xC2\xBB A pause.")) == V{"Low water."});
  const Run named = whole("Brannoch: \"Low water.\" He nods.", names);
  CHECK(texts(named) == V{"Low water."});
  CHECK(removed(named, Removed::NamePrefix) == 9);
  CHECK(removed(named, Removed::Narration) == 7);  // "He" and "nods.", the spaces kept
  // Unpaired: a span left open runs to the end; a close mark alone at the end of a reply that opens with a word is
  // step 5's edge, as before.
  CHECK(texts(whole("\"Low water. The weir holds.")) == V{"Low water.", "The weir holds."});
  CHECK(texts(whole("Low water tonight, friend.\"")) == V{"Low water tonight, friend."});
  // A quote within a quote is speech, double or single; an apostrophe is never a mark.
  CHECK(texts(whole("\"They call it \"the weir\" here. Odd.\" He shrugs.")) ==
        V{"They call it the weir here.", "Odd."});
  CHECK(texts(whole("\"They call it \xE2\x80\x9Cthe weir\xE2\x80\x9D here.\" He shrugs.")) ==
        V{"They call it the weir here."});
  CHECK(texts(whole("\"He said 'hold fast' and left.\" A shrug.")) == V{"He said 'hold fast' and left."});
  CHECK(texts(whole("\"Don't mind 'em. Row on.\" He nods.")) == V{"Don't mind 'em.", "Row on."});
  // A reply that opens with a word, or with a single mark, is speech from its first word: its marks and what follows
  // them stay as steps 5 and 6 take them, and a reply with no mark is untouched.
  CHECK(texts(whole("Low water. \"Hm,\" he says.")) == V{"Low water.", "Hm, he says."});
  CHECK(texts(whole("'Tis cold. \"Hm.\" He nods.")) == V{"'Tis cold.", "Hm.", "He nods."});
  CHECK(removed(whole("Low water. \"Hm,\" he says."), Removed::Narration) == 0);
  CHECK(texts(whole("He said \"go\" twice.")) == V{"He said go twice."});
  // Split anywhere, each gives what it gives whole.
  for (const std::string& t : {pause, std::string("\"Low water,\" she says, \"but the weir holds.\""),
                               std::string("\"Low water\" she says. \"The weir holds.\""),
                               std::string("Brannoch: \"Low water.\" He nods. \"Go.\""),
                               std::string("\"They call it \"the weir\" here.\" He shrugs.")}) {
    CAPTURE(t);
    CHECK(whole(t, names).sentences == bytewise(t, names).sentences);
  }
}

TEST_CASE("step 6: the whitelist, apostrophes, the ellipsis, collapsed spaces and long tokens") {
  CHECK(texts(whole("Don\xE2\x80\x99t\xC2\xA0 go \xE2\x80\x94 not yet.")) == V{"Don't go \xE2\x80\x94 not yet."});
  const Run greek = whole("\xCE\xA9mega here.");
  CHECK(texts(greek) == V{"mega here."});
  CHECK(removed(greek.sentences[0], Removed::Character) == 2);
  CHECK(texts(whole("Wait\xE2\x80\xA6")) == V{"Wait..."});
  CHECK(texts(whole("So   many    spaces.")) == V{"So many spaces."});
  const Run long_token = whole("A antidisestablishmentarianisms word.");
  CHECK(texts(long_token) == V{"A word."});
  CHECK(removed(long_token.sentences[0], Removed::LongToken) == 29);
  CHECK(texts(whole("Fine. \xE2\x98\x85\xE2\x98\x85. Next.")) ==
        V{"Fine.", "Next."});  // a sentence with no word is none
}

TEST_CASE("removals between sentences go with the earlier, and leading ones with the first") {
  const Run r = whole("*waves* Hello. *bows* Farewell. *leaves*");
  CHECK(texts(r) == V{"Hello.", "Farewell."});
  CHECK(removed(r.sentences[0], Removed::Markup) == 7 + 6);
  CHECK(removed(r.sentences[1], Removed::Markup) == 8);
}

TEST_CASE("withdraw drops what is held and keeps counting sentences") {
  const SpeechSanitizer s;
  auto stream = s.open(SanitizeContext{});
  std::vector<Sentence> out;
  stream->feed("Reasoning, it seems. Still", out);
  REQUIRE(out.size() == 1);
  stream->withdraw();
  stream->feed("The real reply.", out);
  stream->finish(out);
  REQUIRE(out.size() == 2);
  CHECK(out[1].text == "The real reply.");
  CHECK(out[1].index == 1);
  CHECK(!stream->intent());
}

namespace {

// A random reply of invented pieces: words, punctuation, markup, reasoning, emoji, controls, broken bytes, newlines,
// trailers and run-ons.
std::string random_stream(std::mt19937& rng) {
  static const std::vector<std::string> kPieces = {"the",
                                                   "weir",
                                                   "Holds",
                                                   "cold",
                                                   "Water",
                                                   "reed",
                                                   "tide",
                                                   " ",
                                                   " ",
                                                   " ",
                                                   " ",
                                                   ".",
                                                   ". ",
                                                   "! ",
                                                   "? ",
                                                   "...",
                                                   "... ",
                                                   "\xE2\x80\xA6 ",
                                                   ",",
                                                   ";",
                                                   "'",
                                                   "\"",
                                                   "\xE2\x80\x99",
                                                   "\xE2\x80\x9C",
                                                   "*",
                                                   "**",
                                                   "_",
                                                   "(",
                                                   ")",
                                                   "[",
                                                   "]",
                                                   "<",
                                                   ">",
                                                   "<b>",
                                                   "</b>",
                                                   "<think>",
                                                   "</think>",
                                                   "<THINKING>",
                                                   "#",
                                                   "- ",
                                                   "> ",
                                                   "`",
                                                   "\n",
                                                   "\r\n",
                                                   "\t",
                                                   "\x01",
                                                   "\xC2\x85",
                                                   "\xC3\xA9",
                                                   "e\xCC\x81",
                                                   "\xF0\x9F\x94\xA5",
                                                   "\xEF\xB8\x8F",
                                                   "\xC3",
                                                   "\xFF",
                                                   "\xE2\x82",
                                                   "\nACT: nods",
                                                   "\nThe Tarnished: so",
                                                   "\ntarnished:",
                                                   "Brannoch: ",
                                                   "aaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                                                   "3.5",
                                                   "[a](b)",
                                                   "'tis",
                                                   "\xCE\xA9",
                                                   "\xE2\x80\x94"};
  std::uniform_int_distribution<std::size_t> count(0, 60);
  std::uniform_int_distribution<std::size_t> pick(0, kPieces.size() - 1);
  std::string s;
  const std::size_t n = count(rng);
  for (std::size_t i = 0; i < n; ++i) s += kPieces[pick(rng)];
  return s;
}

void same(const Run& a, const Run& b) {
  REQUIRE(a.sentences.size() == b.sentences.size());
  for (std::size_t i = 0; i < a.sentences.size(); ++i) CHECK(a.sentences[i] == b.sentences[i]);
  CHECK(a.flow == b.flow);
  CHECK(a.intent == b.intent);
  CHECK(a.recall == b.recall);
}

}  // namespace

TEST_CASE("property: a stream split at every byte, or at random, gives what the whole stream gives") {
  std::mt19937 rng(20261122);
  const std::vector<std::string> names = {"Brannoch"};
  for (int round = 0; round < 400; ++round) {
    // Every other reply opens with a double mark, so that quoted speech's step meets random streams too, and every
    // fourth with a Recall line (O181), its break each of the three kinds, and once the label again before the answer.
    static const std::array<std::string, 4> kRecall = {"Recall: the weir; nothing above.\n", "**RECALL:** tide\r\n",
                                                       " _recall_: none\r", "Recall: tide\r\n\r\n*Recall*: "};
    const std::string lead = round % 4 == 2 ? kRecall[static_cast<std::size_t>(round / 4) % kRecall.size()] : "";
    const std::string text =
        lead + (round % 2 == 1 ? std::string(round % 4 == 1 ? "\"" : "Brannoch: \xE2\x80\x9C") : "") +
        random_stream(rng);
    CAPTURE(round);
    CAPTURE(text);
    const Run all = whole(text, names);
    same(all, bytewise(text, names));
    std::vector<std::size_t> cuts;
    std::uniform_int_distribution<std::size_t> at(0, text.size());
    for (int k = 0; k < 6; ++k) cuts.push_back(at(rng));
    std::sort(cuts.begin(), cuts.end());
    same(all, pieces(text, cuts, names));
  }
}

TEST_CASE("property: every sentence holds only the whitelist, trimmed and collapsed, with no long token") {
  std::mt19937 rng(7);
  for (int round = 0; round < 400; ++round) {
    const std::string text = (round % 2 == 1 ? "\"" : "") + random_stream(rng);
    for (const Sentence& s : whole(text).sentences) {
      CAPTURE(round);
      CHECK(!s.text.empty());
      CHECK(s.text.front() != ' ');
      CHECK(s.text.back() != ' ');
      CHECK(s.text.find("  ") == std::string::npos);
      for (const char c : s.text) {
        const auto u = static_cast<unsigned char>(c);
        const bool ok = u >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        std::string_view(" .,;:!?'-").find(c) != std::string_view::npos;
        CHECK(ok);
      }
      for (const Removal& r : s.removed) CHECK(r.bytes > 0);
    }
  }
}
