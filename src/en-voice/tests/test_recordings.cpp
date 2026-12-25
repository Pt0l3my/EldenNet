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
