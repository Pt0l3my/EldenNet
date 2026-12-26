// Sound files put into a character's folder by hand (O277): which one is taken, and when.
#include <doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "en/voice/put_in.hpp"

namespace {

using en::voice::PutIn;
using File = PutIn::File;

}  // namespace

TEST_CASE("put in: a sound file by its ending, and the number of one that is called as EldenNet's own are") {
  for (const wchar_t* good : {L"a line.wav", L"A LINE.WAV", L"x.mp3", L"x.xwm", L"x.Fuz", L"12.mp3", L"1.wav"}) {
    CHECK(PutIn::sound(good));
  }
  for (const wchar_t* bad : {L".wav", L"", L"wav", L"x.txt", L"x.wav.part", L"1.wav.part", L"x.lip", L"files.json"}) {
    CHECK_FALSE(PutIn::sound(bad));
    CHECK(PutIn::number(bad) == 0);
  }
  CHECK(PutIn::number(L"1.wav") == 1);
  CHECK(PutIn::number(L"12.WAV") == 12);  // the same file to Windows
  CHECK(PutIn::number(L"4294967295.wav") == 4294967295u);
  for (const wchar_t* none : {L"4294967296.wav", L"99999999999.wav", L"0.wav", L"01.wav", L"1a.wav", L"1.mp3", L"1 .wav"}) {
    CHECK(PutIn::number(none) == 0);
  }
}

TEST_CASE("put in: the open page's folder every two seconds, and another's at once") {
  PutIn p;
  CHECK_FALSE(p.look("", 1'000));
  CHECK(p.look("keeper", 1'000) == std::optional<std::string>("keeper"));
  CHECK_FALSE(p.look("keeper", 2'900));
  CHECK(p.look("keeper", 3'000));
  CHECK(p.look("ferry", 3'100) == std::optional<std::string>("ferry"));
  CHECK_FALSE(p.look("", 9'000));
  CHECK(p.look("ferry", 9'100));
  p.later(9'200);  // nobody there to read them
  CHECK_FALSE(p.look("ferry", 20'000));
  CHECK(p.look("ferry", 39'300));
}

TEST_CASE("put in: one at a time, once it has stopped growing, and never the same twice") {
  PutIn p;
  REQUIRE(p.look("keeper", 0));
  CHECK_FALSE(p.seen("keeper", {{L"b.wav", 10, 1}, {L"a.mp3", 5, 1}}));  // not known yet whether they still grow
  CHECK(p.seen("keeper", {{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}) == std::optional(File{L"b.wav", 10, 1}));
  p.tried("keeper", {L"b.wav", 10, 1});
  CHECK(p.seen("keeper", {{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}) == std::optional(File{L"a.mp3", 9, 2}));
  p.tried("keeper", {L"a.mp3", 9, 2});
  CHECK_FALSE(p.seen("keeper", {{L"b.wav", 10, 1}, {L"a.mp3", 9, 2}}));
  // One that can't be opened yet keeps none of the others back, and comes round again.
  REQUIRE(p.look("miller", 50));
  CHECK_FALSE(p.seen("miller", {{L"a.wav", 5, 1}, {L"c.wav", 5, 1}, {L"d.wav", 5, 1}}));
  for (const wchar_t* next : {L"a.wav", L"c.wav", L"d.wav", L"a.wav"}) {
    CHECK(p.seen("miller", {{L"a.wav", 5, 1}, {L"c.wav", 5, 1}, {L"d.wav", 5, 1}}) == std::optional(File{next, 5, 1}));
  }
  REQUIRE(p.look("keeper", 60));
  // Another file by the same name is another file.
  CHECK_FALSE(p.seen("keeper", {{L"b.wav", 12, 7}}));
  CHECK(p.seen("keeper", {{L"b.wav", 12, 7}}) == std::optional(File{L"b.wav", 12, 7}));
  // Empty ones wait, and an answer for a page that has been left is none.
  CHECK_FALSE(p.seen("keeper", {{L"c.wav", 0, 1}}));
  CHECK_FALSE(p.seen("keeper", {{L"c.wav", 0, 1}}));
  REQUIRE(p.look("ferry", 100));
  CHECK_FALSE(p.seen("keeper", {{L"b.wav", 12, 7}}));
  CHECK_FALSE(p.seen("ferry", {{L"b.wav", 12, 7}}));
  CHECK(p.seen("ferry", {{L"b.wav", 12, 7}}));
}
