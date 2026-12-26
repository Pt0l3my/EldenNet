// Sound files put into the player's voices' folder by hand (O277): which one is taken, and when.
#include <doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "en/voice/put_in.hpp"

namespace {

using en::voice::PutIn;
using File = PutIn::File;

}  // namespace

TEST_CASE("put in: a sound file by its ending") {
  for (const wchar_t* good : {L"a line.wav", L"A LINE.WAV", L"x.mp3", L"x.OGG", L"x.xwm", L"x.Fuz",
                              L"12.mp3", L"1.wav"}) {
    CHECK(PutIn::sound(good));
  }
  for (const wchar_t* bad : {L".wav", L"", L"wav", L"x.txt", L"x.wav.part", L"1.wav.part", L"x.lip",
                             L"x.opus", L"x.oga", L"files.json"}) {
    CHECK_FALSE(PutIn::sound(bad));
  }
}

TEST_CASE("put in: the folder every two seconds while a page of its voices is open") {
  PutIn p;
  CHECK_FALSE(p.look(false, 1'000));
  CHECK(p.look(true, 1'000));
  CHECK_FALSE(p.look(true, 2'900));
  CHECK(p.look(true, 3'000));
  CHECK_FALSE(p.look(false, 3'100));
  CHECK(p.look(true, 3'200));  // opened again: at once
  p.later(3'300);              // nobody there to read them
  CHECK_FALSE(p.look(true, 20'000));
  CHECK(p.look(true, 33'300));
}

TEST_CASE("put in: one at a time, once it has stopped growing, and never the same twice") {
  PutIn p;
  REQUIRE(p.look(true, 0));
  CHECK_FALSE(p.seen({{L"b.wav", 10, 1}, {L"a.mp3", 5, 1}}));  // not known yet whether they still grow
  CHECK(p.seen({{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}) == std::optional(File{L"b.wav", 10, 1}));
  p.tried({L"b.wav", 10, 1});
  CHECK(p.seen({{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}) == std::optional(File{L"a.mp3", 9, 2}));
  p.tried({L"a.mp3", 9, 2});
  CHECK_FALSE(p.seen({{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}));
  // Another file by the same name is another file.
  CHECK_FALSE(p.seen({{L"b.wav", 12, 7}}));
  CHECK(p.seen({{L"b.wav", 12, 7}}) == std::optional(File{L"b.wav", 12, 7}));
  // Empty ones wait.
  CHECK_FALSE(p.seen({{L"c.wav", 0, 1}}));
  CHECK_FALSE(p.seen({{L"c.wav", 0, 1}}));
}

TEST_CASE("put in: one that can't be opened yet keeps none of the others back, and comes round again") {
  PutIn p;
  const std::vector<File> three = {{L"a.wav", 5, 1}, {L"c.wav", 5, 1}, {L"d.wav", 5, 1}};
  CHECK_FALSE(p.seen(three));
  for (const wchar_t* next : {L"a.wav", L"c.wav", L"d.wav", L"a.wav"}) {
    CHECK(p.seen(three) == std::optional(File{next, 5, 1}));
  }
  // What stood there when the page was left isn't known to have stopped growing when it is opened again.
  CHECK_FALSE(p.look(false, 10));
  REQUIRE(p.look(true, 20));
  CHECK_FALSE(p.seen(three));
  CHECK(p.seen(three));
}
