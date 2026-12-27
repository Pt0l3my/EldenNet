#include <doctest.h>

#include "en/voice/recordings.hpp"
#include "stand_in.hpp"

using namespace en::voice;
using namespace en::voice::test;
using Is = Recording::Is;

TEST_CASE("recordings: a file is a voice or says why it isn't one") {
  const Recording good = judge_recording("wren", write_wav(tone(6)), "The words of it.\r\n");
  CHECK(good.is == Is::Good);
  CHECK(good.words);
  CHECK(good.seconds == doctest::Approx(6.0));
  REQUIRE(good.sample);
  CHECK_FALSE(judge_recording("wren", write_wav(tone(6)), "").words);
  CHECK(judge_recording("wren", write_wav(tone(1)), "").is == Is::TooShort);
  CHECK(judge_recording("wren", write_wav(tone(40, 8000)), "").is == Is::TooLong);
  CHECK(judge_recording("wren", "ID3 something else", "").is == Is::NotSound);
  CHECK(judge_recording("wren", std::string(kSampleMaxBytes + 1, 'x'), "").is == Is::TooLarge);
  CHECK_FALSE(judge_recording("wren", "", "").sample);
}

TEST_CASE("recordings: names are compared without capitals, accents and marks") {
  CHECK(plain_name("Old  Miller-Wren ") == "old_miller_wren");
  CHECK(plain_name("Andr\xC3\xA9") == "andre");
  CHECK(plain_name("\xC3\x89lise") == "elise");
  CHECK(plain_name("Andre\xCC\x81") == "andre");
  CHECK(plain_name("D") == "d");
  CHECK(plain_name("Miller's") == "millers");
  CHECK(plain_name(" (1)") == "1");
  CHECK(plain_name("...").empty());
}

TEST_CASE("recordings: a character's name as a speech server is told it") {
  CHECK(voice_name("Wren") == "Wren");
  CHECK(voice_name("Old Miller Andr\xC3\xA9") == "Old Miller Andre");
  CHECK(voice_name("\xC3\x89lise of the Ford") == "Elise of the Ford");
  CHECK(voice_name("Der Gro\xC3\x9F" "bauer") == "Der Grossbauer");
  CHECK(voice_name("Miller's Wife, the \"Elder\"") == "Millers Wife the Elder");
  CHECK(voice_name("Jar-Wright \xE2\x80\x93 the first") == "Jar-Wright the first");
  CHECK(voice_name("../wren.wav\r\n") == "wren wav");
  CHECK(voice_name(std::string(200, 'w')).size() == 60);
  // In letters a file's name may not keep: a number, the same each time, and another for another name.
  const std::string one = voice_name("\xD0\x9C\xD0\xB8\xD1\x80"), two = voice_name("\xD0\x9C\xD0\xB0\xD0\xBA");
  CHECK(one.starts_with("Voice "));
  CHECK(one != two);
  CHECK(one == voice_name("\xD0\x9C\xD0\xB8\xD1\x80"));
  CHECK(voice_name("").starts_with("Voice "));
}

TEST_CASE("recordings: each is given to its person by id or name, once; one for everyone; nobody's is told") {
  const std::vector<Person> people = {{"wren", "Wren of the Ford"}, {"old_miller", "Miller"}};
  std::vector<Recording> files;
  files.push_back(judge_recording("Old Miller", write_wav(tone(5)), ""));
  files.push_back(judge_recording("Wren of the Ford", write_wav(tone(6)), ""));
  files.push_back(judge_recording("wren", write_wav(tone(7)), ""));
  files.push_back(judge_recording("Everyone", write_wav(tone(8)), ""));
  files.push_back(judge_recording("the ferryman", write_wav(tone(9)), ""));
  files.push_back(judge_recording("miller", write_wav(tone(1)), ""));
  const Given g = give(files, people);
  CHECK(g.whose == std::vector<std::string>{"old_miller", "wren", "wren", "everyone", "", "old_miller"});
  REQUIRE(g.samples.size() == 2);
  CHECK(g.samples.at("wren") == files[1].sample);
  CHECK(g.samples.at("old_miller") == files[0].sample);
  CHECK(g.everyone == files[3].sample);
}

TEST_CASE("names: names.txt is read line by line; what isn't a line of it, or comes twice, is left out") {
  const std::vector<Said> names = read_names(
      "\xEF\xBB\xBF# how they are said\r\n"
      "Wrenn = Renn\r\n"
      "  Old Ossa=OH-sah   # the ferry's\r\n"
      "wrenn = Vrenn\n"
      "no sign\n"
      "= nobody\n"
      "Nothing =\n"
      "Kal\xC3\xA8n = kah-LEN");
  CHECK(names == std::vector<Said>{{"Wrenn", "Renn"}, {"Old Ossa", "OH-sah"}, {"Kal\xC3\xA8n", "kah-LEN"}});
  CHECK(read_names("").empty());
  CHECK(read_names(std::string(kNameMaxBytes + 1, 'a') + " = b").empty());
  std::string many;
  for (int i = 0; i < 400; ++i) many += "n" + std::to_string(i) + " = m\n";
  CHECK(read_names(many).size() == kNamesMost);
}

TEST_CASE("names: whole words alone, whatever their capitals and accents, and the longest name first") {
  const std::vector<Said> names = {{"Wrenn", "Renn"}, {"Wrenn Ossa", "Renn OH-sah"}, {"Kal\xC3\xA8n", "kah-LEN"}};
  CHECK(as_said("Ask Wrenn, or WRENN's brother.", names) == "Ask Renn, or Renn's brother.");
  CHECK(as_said("Wrenn Ossa went; Wrenn stayed.", names) == "Renn OH-sah went; Renn stayed.");
  CHECK(as_said("Wrennish, unwrenn, \xC3\xA9wrenn, wrenn\xC3\xA9 and wrenn2 are others.", names) ==
        "Wrennish, unwrenn, \xC3\xA9wrenn, wrenn\xC3\xA9 and wrenn2 are others.");
  CHECK(as_said("Kalen and Kal\xC3\xA8n\xE2\x80\x94" "both.", names) == "kah-LEN and kah-LEN\xE2\x80\x94" "both.");
  CHECK(as_said("Nobody of these.", names) == "Nobody of these.");
  CHECK(as_said("", names).empty());
  CHECK(as_said("Wren", names) == "Wren");
  CHECK(as_said("Wrenn", {}) == "Wrenn");
}
