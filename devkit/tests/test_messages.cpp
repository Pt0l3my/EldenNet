// What the dashboard and the devkit's reader say to each other (0013 §13.3): every message there and back, and every
// rule broken in turn.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/dk/messages.hpp"

using namespace en::dk::messages;

namespace {

struct Split {
  std::string head, body;
};
Split split(const std::string& bytes, std::size_t most) {
  REQUIRE(bytes.size() >= kLengthsBytes);
  std::array<char, kLengthsBytes> begin{};
  std::copy_n(bytes.begin(), begin.size(), begin.begin());
  const auto lengths = most == kMostAsked ? question_lengths(begin) : answer_lengths(begin);
  REQUIRE(lengths);
  REQUIRE(bytes.size() == kLengthsBytes + lengths->head + lengths->body);
  return {bytes.substr(kLengthsBytes, lengths->head), bytes.substr(kLengthsBytes + lengths->head)};
}

void asked(const Question& question, std::string_view head) {
  const Split s = split(bytes_of(question), kMostAsked);
  CHECK(s.head == head);
  const auto read = read_question(s.head, s.body);
  REQUIRE(read);
  CHECK(*read == question);
}
void answered(const Answer& answer, std::string_view head) {
  const Split s = split(bytes_of(answer), kMostAnswered);
  CHECK(s.head == head);
  const auto read = read_answer(s.head, s.body);
  REQUIRE(read);
  CHECK(*read == answer);
}

std::string asking(std::string_view head, std::string_view body = {}) {
  const auto read = read_question(head, body);
  return std::string(read ? "read" : to_string(read.error()));
}
std::string answering(std::string_view head, std::string_view body = {}) {
  const auto read = read_answer(head, body);
  return std::string(read ? "read" : to_string(read.error()));
}

// `text` with its one `from` as `to`.
std::string with(std::string text, std::string_view from, std::string_view to) {
  const std::size_t at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

constexpr std::string_view kTileAsked = R"({"column":40,"id":7,"level":0,"map":"base","row":0,"t":"tile"})";
constexpr std::string_view kReady =
    R"({"archives":6,"game":[1,2,3,4],"label":"0.1.0-devkit.9","lowered":true,"oodle":"ok","t":"ready","usable":5,"v":18})";
constexpr std::string_view kChecked =
    R"({"id":1,"millis":812,"parts":{"items":"ok","masks":"ok","menus":"busy","model":"not_found","placement":"ok","tile":"ok","tiles":"no_oodle"},"t":"check"})";
constexpr std::string_view kImageAsked =
    R"({"column":63,"id":4,"image":127,"kind":"icons","level":0,"number":9,"row":63,"t":"image"})";
constexpr std::string_view kSmallAsked = R"({"id":5,"kind":"icons","number":4294967295,"side":64,"t":"small"})";
constexpr std::string_view kPicturedAsked =
    R"({"id":6,"kind":"icons","numbers":[0,7,4294967295],"t":"pictured"})";
constexpr std::string_view kSmall = R"({"height":2,"id":8,"seen":5,"t":"small","width":3})";
constexpr std::string_view kPack =
    R"({"after":12,"before":null,"id":5,"images":[["bc7",1024,512,3,1],["other",0,0,0,0]],"more":7,"quality":"low","t":"pack","why":"ok"})";
constexpr std::string_view kLinesAsked =
    R"({"chosen":[1,-1],"entity":77,"id":3,"known":[[4,-2],[9,1]],"map":1009394688,"off":[5,8],"on":[6],"row":12,"t":"lines","talk":0})";
constexpr std::string_view kLines =
    R"({"asks":null,"behind":[[1,300,"flag",44,[21,22]],[2,null,"over",null,[]]],"id":3,"lines":[11,12],"more":true,"needs":[44,45],"of":"talk","stays":[],"t":"lines","talk":901,"why":"choice"})";

PackFound pack() {
  using Format = PackFound::Format;
  return {5, PackFound::Quality::Low, Outcome::Ok, std::nullopt, 12,
          {{"Quillonb\xc3\xa4rry", Format::Bc7, 1024, 512, 3, 1}, {"", Format::Other, 0, 0, 0, 0}}, 7};
}

Lines lines_asked() {
  Lines q;
  q.id = 3, q.map = 0x3c2a'2400, q.entity = 77, q.row = 12;
  q.on = {6}, q.off = {5, 8}, q.known = {{4, -2}, {9, 1}}, q.chosen = {1, -1};
  return q;
}
LinesFound lines_found() {
  using Why = LinesFound::Why;
  LinesFound a;
  a.id = 3, a.of = LinesFound::Of::Talk, a.talk = 901, a.lines = {11, 12}, a.why = Why::Choice;
  a.behind = {{1, 300, Why::Flag, 44, {21, 22}}, {2, std::nullopt, Why::Over, std::nullopt, {}}};
  a.needs = {44, 45}, a.more = true;
  return a;
}

constexpr std::string_view kSpeakers = R"({"id":9,"more":true,"t":"speakers","unread":2})";
SpeakersFound speakers_found() {
  return {9, {{0, 1, 0, {}, {}}, {712, 300, 41, {5, 523'000'010}, {712'000'010}}}, 2, true};
}
constexpr std::string_view kSays =
    R"({"id":10,"language":"engus","sayings":[[712000001,0,7012,true,9,2],[712000002,0,900,false,0,0],[712000002,3,60000,false,3,1]],"t":"says","total":300})";
SaysFound says_found() {
  return {10, 300, "engus",
          {{712'000'001, 0, 7'012, true, "H\xc3\xa4rrow,\n", {5, 523'000'010}}, {712'000'002, 0, 900, false, ""},
           {712'000'002, 3, 60'000, false, "fen", {40}}}};
}

constexpr std::string_view kSilence =
    R"({"id":15,"t":"silence","voices":[[2147483647,60000,"own"],[5,8500,"own"],[1,8500,"common"],[6,1,"common"]]})";
SilenceFound silence_found() {
  using Where = SilenceFound::Where;
  return {15, {{2'147'483'647, 60'000, Where::Own}, {5, 8'500, Where::Own}, {1, 8'500, Where::Common}, {6, 1, Where::Common}}};
}

constexpr std::string_view kWords =
    R"({"files":3,"id":12,"lines":2,"millis":812,"names":1,"places":[["knowledge/a_b-1.toml",1,1,6,1,"part"],["personas/x.toml",40,12,9,4294967295,"whole"],["personas/x.toml",3,1,7,2,"name"]],"t":"words","texts":120000,"words":700})";
WordsFound words_found() {
  using Kind = WordsFound::Kind;
  return {12, 3, 700, 120'000, 2, 1,
          {{"knowledge/a_b-1.toml", 1, 1, 6, 1, Kind::Part}, {"personas/x.toml", 40, 12, 9, 0xffff'ffff, Kind::Whole},
           {"personas/x.toml", 3, 1, 7, 2, Kind::Name}}, 812};
}

Choices choices_asked() {
  Choices q;
  q.id = 19, q.map = 0x3c2a'2400, q.entity = 77, q.row = 12, q.on = {5, 8}, q.off = {6}, q.known = {{4, -2}, {9, 1}};
  return q;
}
constexpr std::string_view kChoicesAsked =
    R"({"entity":77,"id":19,"known":[[4,-2],[9,1]],"map":1009394688,"off":[6],"on":[5,8],"row":12,"t":"choices","talk":0})";
constexpr std::string_view kChoices =
    R"({"asks":[[1,8],[1,47]],"id":19,"lists":[["list",true,null,0,4123456789],["box",false,31,4,7]],"more":false,"needs":[44,45],"of":"talk","opens":[[0,22,100500,100549,true],[0,46,-1,-1,false]],"rows":[[0,1,900,true,3,"calls"],[0,2,901,false,0,"lines"],[0,99,null,true,0,"leaves"],[1,1,null,true,0,"list"],[1,2,null,true,0,"nothing"]],"t":"choices","talk":901,"under":[[1,0,1],[1,0,99]]})";
constexpr std::string_view kChoicesWords = "Ay?\nBuy";
ChoicesFound choices_found() {
  ChoicesFound a;
  a.id = 19, a.of = LinesFound::Of::Talk, a.talk = 901, a.needs = {44, 45};
  ChoicesFound::List list, box;
  list.first = true, list.mark = 4'123'456'789, box.mark = 7;
  using Leads = ChoicesFound::Leads;
  list.rows = {{1, 900, true, {}, {{22, 100'500, 100'549, true}, {46, -1, -1, false}}, "Buy", Leads::Calls},
               {2, 901, false, {8, 47}, {}, "", Leads::Lines}, {99, std::nullopt, true, {}, {}, "", Leads::Leaves}};
  box.box = true, box.says = 31, box.words = "Ay?\n", box.under = {{0, 1}, {0, 99}};
  box.rows = {{1, std::nullopt, true, {}, {}, "", Leads::List}, {2, std::nullopt, true, {}, {}, "", Leads::Nothing}};
  a.lists = {list, box};
  return a;
}

}  // namespace

constexpr std::string_view kViewAsked =
    R"({"column":15,"id":4,"level":0,"number":2010,"piece":127,"row":15,"t":"view","tilt":-6,"turn":23})";
constexpr std::string_view kModel =
    R"({"after":2100,"before":null,"has":true,"id":5,"more":2,"pieces":[["ok",12,9,true],["malformed",0,0,false]],"size":[600,1000000000,0],"t":"model","triangles":9,"why":"ok"})";
constexpr std::string_view kNoModel =
    R"({"after":null,"before":3,"has":false,"id":6,"more":0,"pieces":[],"size":[0,0,0],"t":"model","triangles":0,"why":"ok"})";

TEST_CASE("messages: every question there and back") {
  asked(Open{"/games/a g\xc3\xa4me/agame.exe"}, R"({"t":"open","v":18})");
  asked(NoGame{}, R"({"t":"no_game","v":18})");
  asked(Check{1}, R"({"id":1,"t":"check"})");
  asked(Maps{0xffff'ffff}, R"({"id":4294967295,"t":"maps"})");
  asked(Tile{7, Map::Base, 0, 40, 0}, kTileAsked);
  asked(Tile{8, Map::Expansion, 2, 8, 8}, R"({"column":8,"id":8,"level":2,"map":"expansion","row":8,"t":"tile"})");
  asked(Tables{2, Binder::Menus}, R"({"binder":"menus","id":2,"t":"tables"})");
  asked(Text{3, Binder::Items, 2'147'483'647, -5},
        R"({"binder":"items","id":3,"number":-5,"t":"text","table":2147483647})");
  asked(Packs{1, Pictures::Icons}, R"({"id":1,"kind":"icons","t":"packs"})");
  asked(Pack{2, Pictures::Icons, 0xffff'ffff}, R"({"id":2,"kind":"icons","number":4294967295,"t":"pack"})");
  asked(Image{4, Pictures::Icons, 9, 127, 0, 63, 63}, kImageAsked);
  asked(Small{5, Pictures::Icons, 0xffff'ffff, 64}, kSmallAsked);
  asked(Pictured{6, Pictures::Icons, {0, 7, 0xffff'ffff}}, kPicturedAsked);
  asked(Pictured{6, Pictures::Icons, {}}, R"({"id":6,"kind":"icons","numbers":[],"t":"pictured"})");
  asked(Models{1}, R"({"id":1,"t":"models"})");
  asked(Model{2, 0xffff'ffff}, R"({"id":2,"number":4294967295,"t":"model"})");
  asked(View{4, 2010, 127, 23, -6, 0, 15, 15}, kViewAsked);
  asked(View{4, 7, std::nullopt, 0, 6, 4, 0, 0},
        R"({"column":0,"id":4,"level":4,"number":7,"piece":null,"row":0,"t":"view","tilt":6,"turn":0})");
  asked(lines_asked(), kLinesAsked);
  Lines by_number;
  by_number.id = 1, by_number.talk = 1000;
  asked(by_number,
        R"({"chosen":[],"entity":0,"id":1,"known":[],"map":0,"off":[],"on":[],"row":0,"t":"lines","talk":1000})");
  asked(choices_asked(), kChoicesAsked);
  asked(Words{12}, R"({"id":12,"t":"words"})");
  asked(File{13, 9, 4, std::string("a\0b\xff", 4)}, R"({"from":4,"id":13,"t":"file","total":9})");
  asked(File{13, kMostFile, kMostFile - 1, "x"}, R"({"from":33554431,"id":13,"t":"file","total":33554432})");
  asked(FileSound{14, 480'000}, R"({"from":480000,"id":14,"t":"file_sound"})");
  asked(Speakers{9}, R"({"id":9,"t":"speakers"})");
  asked(Says{10, 712, 99'999, 100}, R"({"count":100,"from":99999,"id":10,"key":712,"t":"says"})");
  asked(Sound{11, 712'000'001, 999, 480'000}, R"({"from":480000,"id":11,"t":"sound","voice":712000001,"which":999})");
  asked(Silence{15, 712'000'001}, R"({"id":15,"t":"silence","voice":712000001})");
}

TEST_CASE("messages: every answer there and back") {
  answered(Ready{"0.1.0-devkit.9", std::array<std::uint32_t, 4>{1, 2, 3, 4}, 6, 5, Outcome::Ok, true}, kReady);
  answered(Ready{"0.1.0", std::nullopt, 1, 0, Outcome::NoOodle, false},
           R"({"archives":1,"game":null,"label":"0.1.0","lowered":false,"oodle":"no_oodle","t":"ready","usable":0,"v":18})");
  Checked checked{1, {}, 812};
  checked.parts = {Outcome::Ok,   Outcome::NoOodle, Outcome::Ok,      Outcome::Ok,
                   Outcome::Busy, Outcome::Ok,      Outcome::NotFound};
  answered(checked, kChecked);
  answered(MapsFound{2, 1369, 418, 0}, R"({"base":1369,"expansion":0,"id":2,"t":"maps","under":418})");
  answered(TileDrawn{3, 0, {}}, R"({"id":3,"seen":0,"t":"tile"})");
  answered(TileDrawn{3, 65'536, std::string(kTileBytes, '\x80')}, R"({"id":3,"seen":65536,"t":"tile"})");
  answered(TablesFound{4, 1, {{10, 300, 212}, {11, 0, 0}}},
           R"({"id":4,"refused":1,"t":"tables","tables":[[10,300,212],[11,0,0]]})");
  answered(TextFound{5, TextFound::Has::Text, -7, std::nullopt, "H\xc3\xa4rrow\nfen"},
           R"({"after":null,"before":-7,"has":"text","id":5,"t":"text"})");
  answered(TextFound{5, TextFound::Has::Text, std::nullopt, std::nullopt, ""},
           R"({"after":null,"before":null,"has":"text","id":5,"t":"text"})");
  answered(TextFound{6, TextFound::Has::NoText, std::nullopt, 9, {}},
           R"({"after":9,"before":null,"has":"no_text","id":6,"t":"text"})");
  answered(Fault{0, Outcome::NoKey}, R"({"id":0,"t":"fault","why":"no_key"})");
  answered(Fault{9, Outcome::Failed}, R"({"id":9,"t":"fault","why":"failed"})");
  answered(PacksFound{1, 2972, 0}, R"({"first":0,"id":1,"packs":2972,"t":"packs"})");
  answered(PacksFound{1, 0, std::nullopt}, R"({"first":null,"id":1,"packs":0,"t":"packs"})");
  answered(pack(), kPack);
  answered(PackFound{6, std::nullopt, Outcome::Ok, 3, std::nullopt, {}, 0},
           R"({"after":null,"before":3,"id":6,"images":[],"more":0,"quality":null,"t":"pack","why":"ok"})");
  answered(PackFound{6, PackFound::Quality::High, Outcome::TooLarge, std::nullopt, std::nullopt, {}, 0},
           R"({"after":null,"before":null,"id":6,"images":[],"more":0,"quality":"high","t":"pack","why":"too_large"})");
  answered(ImageDrawn{7, 0, {}}, R"({"id":7,"seen":0,"t":"image"})");
  answered(SmallDrawn{8, 3, 2, 5, std::string(24, '\x07')}, kSmall);
  answered(SmallDrawn{8, 256, 1, 0, {}}, R"({"height":1,"id":8,"seen":0,"t":"small","width":256})");
  answered(PicturedFound{9, {0, 0xffff'ffff}}, R"({"id":9,"numbers":[0,4294967295],"t":"pictured"})");
  answered(PicturedFound{9, {}}, R"({"id":9,"numbers":[],"t":"pictured"})");
  answered(ModelsFound{1, 426, 0}, R"({"first":0,"id":1,"models":426,"t":"models"})");
  answered(ModelsFound{1, 0, std::nullopt}, R"({"first":null,"id":1,"models":0,"t":"models"})");
  answered(ModelFound{5, true, Outcome::Ok, std::nullopt, 2100, {600, 1'000'000'000, 0}, 9,
                      {{Outcome::Ok, 12, 9, true}, {Outcome::Malformed, 0, 0, false}}, 2}, kModel);
  answered(ModelFound{6, false, Outcome::Ok, 3, std::nullopt, {}, 0, {}, 0}, kNoModel);
  answered(ViewDrawn{7, 0, {}}, R"({"id":7,"seen":0,"t":"view"})");
  answered(ViewDrawn{7, 1, std::string(kTileBytes, '\x01')}, R"({"id":7,"seen":1,"t":"view"})");
  answered(lines_found(), kLines);
  LinesFound none;
  none.id = 4;
  answered(none, R"({"asks":null,"behind":[],"id":4,"lines":[],"more":false,"needs":[],"of":"unknown","stays":[],"t":"lines","talk":0,"why":"over"})");
  answered(choices_found(), kChoices);
  ChoicesFound nobody;
  nobody.id = 4;
  answered(nobody,
           R"({"asks":[],"id":4,"lists":[],"more":false,"needs":[],"of":"unknown","opens":[],"rows":[],"t":"choices","talk":0,"under":[]})");
  answered(ImageDrawn{7, 65'536, std::string(kTileBytes, '\x01')},
           R"({"id":7,"seen":65536,"t":"image"})");
  answered(words_found(), kWords);
  answered(WordsFound{13, 336, 420'000, 9, 0, 0, {}, 7},
           R"({"files":336,"id":13,"lines":0,"millis":7,"names":0,"places":[],"t":"words","texts":9,"words":420000})");
  answered(speakers_found(), kSpeakers);
  answered(SpeakersFound{9, {}, 0, false}, R"({"id":9,"more":false,"t":"speakers","unread":0})");
  answered(says_found(), kSays);
  answered(SaysFound{10, 0, "engus", {}}, R"({"id":10,"language":"engus","sayings":[],"t":"says","total":0})");
  answered(SoundFound{11, 48'000, 4, std::string("\x00\x01\xff\x7f", 4)}, R"({"id":11,"rate":48000,"t":"sound","total":4})");
  answered(SoundFound{11, 48'000, 4, {}}, R"({"id":11,"rate":48000,"t":"sound","total":4})");
  answered(SoundFound{11, 0, 0, {}}, R"({"id":11,"rate":0,"t":"sound","total":0})");
  answered(silence_found(), kSilence);
  answered(SilenceFound{15, {}}, R"({"id":15,"t":"silence","voices":[]})");
  answered(SoundFound{14, kFileRate, kMostFileSamples, std::string(2, 'x')},
           R"({"id":14,"rate":24000,"t":"sound","total":14400000})");
  answered(FileTaken{.id = 13}, R"({"channels":0,"id":13,"kind":"other","longer":false,"rate":0,"t":"file","total":0,"whole":false,"why":"ok"})");
  answered(FileTaken{13, true, FileTaken::Kind::Mp3, Outcome::Ok, 44'100, 2, 240'000, false},
           R"({"channels":2,"id":13,"kind":"mp3","longer":false,"rate":44100,"t":"file","total":240000,"whole":true,"why":"ok"})");
  answered(FileTaken{13, true, FileTaken::Kind::Fuz, Outcome::Unsupported, 44'100, 1, 0, false},
           R"({"channels":1,"id":13,"kind":"fuz","longer":false,"rate":44100,"t":"file","total":0,"whole":true,"why":"unsupported"})");
}

TEST_CASE("messages: a file's pieces and what came of it are held to their rules") {
  const auto piece = [](std::string_view total, std::string_view from) {
    return R"({"from":)" + std::string(from) + R"(,"id":13,"t":"file","total":)" + std::string(total) + "}";
  };
  CHECK(asking(piece("9", "4"), "abcde") == "read");
  CHECK(asking(piece("9", "4"), "abcdef") == "body_length");  // one more than are left
  CHECK(asking(piece("9", "4"), "") == "body_length");
  CHECK(asking(piece("9", "9"), "a") == "body_length");
  CHECK(asking(piece("0", "0"), "a") == "range");
  CHECK(asking(piece("33554433", "0"), "a") == "range");
  CHECK(asking(R"({"from":14400000,"id":14,"t":"file_sound"})", "") == "range");
  CHECK(asking(R"({"from":0,"id":14,"t":"file_sound"})", "a") == "body_length");

  const std::string good = R"({"channels":2,"id":13,"kind":"mp3","longer":false,"rate":44100,"t":"file","total":9,"whole":true,"why":"ok"})";
  CHECK(answering(good) == "read");
  CHECK(answering(good, "a") == "body_length");
  CHECK(answering(with(good, R"("total":9)", R"("total":0)")) == "range");
  CHECK(answering(with(good, R"("total":9)", R"("total":14400001)")) == "range");
  CHECK(answering(with(good, R"("why":"ok")", R"("why":"malformed")")) == "range");  // no sound came of it, and yet nine
  CHECK(answering(with(good, R"("whole":true)", R"("whole":false)")) == "range");
  CHECK(answering(with(good, R"("channels":2)", R"("channels":256)")) == "range");
  // What no file that is read can have, and a file that was cut before its ten minutes were full.
  CHECK(answering(with(good, R"("channels":2)", R"("channels":9)")) == "range");
  CHECK(answering(with(good, R"("channels":2)", R"("channels":0)")) == "range");
  CHECK(answering(with(good, R"("rate":44100)", R"("rate":7999)")) == "range");
  CHECK(answering(with(good, R"("rate":44100)", R"("rate":192001)")) == "range");
  const std::string cut = with(good, R"("longer":false)", R"("longer":true)");
  CHECK(answering(cut) == "range");
  CHECK(answering(with(cut, R"("total":9)", R"("total":14400000)")) == "read");
  CHECK(answering(with(good, "mp3", "flac")) == "word");
}

TEST_CASE("messages: an image's levels and tiles") {
  CHECK(levels_of(1, 1) == 1);
  CHECK(levels_of(256, 256) == 1);
  CHECK(levels_of(257, 1) == 1 + 1);
  CHECK(levels_of(512, 512) == 2);
  CHECK(levels_of(513, 4) == 2);  // 256 at the second: half of an odd side is rounded down
  CHECK(levels_of(1024, 1024) == 3);
  CHECK(levels_of(4, 16'384) == 7);
  CHECK(side_at(5, 1) == 2);
  CHECK(side_at(1, 6) == 1);
  CHECK(tiles_along(1024, 0) == 4);
  CHECK(tiles_along(1025, 0) == 5);
  CHECK(tiles_along(1025, 1) == 2);
  CHECK(tiles_along(1, 6) == 1);
}

TEST_CASE("messages: the most images of a pack fit, with their names") {
  PackFound most{0xffff'ffff, PackFound::Quality::High, Outcome::Ok, 0xffff'ffff, 0xffff'ffff, {}, 0xffff'ffff};
  most.images.assign(kMostImages, {std::string(768, 'n'), PackFound::Format::Bgra8, 16'384, 16'384, 7, 15});
  const std::string bytes = bytes_of(most);
  const Split s = split(bytes, kMostAnswered);
  const auto read = read_answer(s.head, s.body);
  REQUIRE(read);
  CHECK(*read == Answer(most));
  most.images.push_back(most.images.front());
  const Split more = split(bytes_of(most), kMostAnswered);
  CHECK(answering(more.head, more.body) == "range");
}

TEST_CASE("messages: the most places of our own text fit their head, and each is held to its rules") {
  WordsFound most{0xffff'ffff, 0xffff'ffff, 0xffff'ffff, 0xffff'ffff, 0xffff'ffff, 0xffff'ffff, {}, 0xffff'ffff};
  most.places.assign(kMostAlike, {std::string(kMostOwnName, 'n'), 0xffff'ffff, 0xffff'ffff, 0xffff'ffff, 0xffff'ffff, WordsFound::Kind::Whole});
  const std::string bytes = bytes_of(most);
  CHECK(bytes.size() <= kLengthsBytes + kMostHead);
  const Split s = split(bytes, kMostAnswered);
  const auto read = read_answer(s.head, s.body);
  REQUIRE(read);
  CHECK(*read == Answer(most));
  most.places.push_back(most.places.front());
  const Split more = split(bytes_of(most), kMostAnswered);
  CHECK(answering(more.head, more.body) == "range");

  const std::string words(kWords);
  CHECK(answering(words) == "read");
  CHECK(answering(words, "a") == "body_length");
  CHECK(answering(with(words, R"("lines":2)", R"("lines":3)")) == "range");  // one is missing
  CHECK(answering(with(words, R"("lines":2)", R"("lines":1)")) == "range");
  CHECK(answering(with(words, ",1,1,6,1,", ",0,1,6,1,")) == "range");
  CHECK(answering(with(words, ",1,1,6,1,", ",1,0,6,1,")) == "range");
  CHECK(answering(with(words, ",1,1,6,1,", ",1,1,5,1,")) == "range");
  CHECK(answering(with(words, ",1,1,6,1,", ",1,1,6,0,")) == "range");
  CHECK(answering(with(words, R"("names":1)", R"("names":0)")) == "range");
  CHECK(answering(with(words, R"("names":1)", R"("names":2)")) == "range");
  CHECK(answering(with(words, R"(,1,"part"])", R"(,1,"name"])")) == "range");  // a name before one that is none
  CHECK(answering(with(words, R"(,1,"part"])", R"(,1,"line"])")) == "word");
  CHECK(answering(with(words, R"(,1,"part"])", ",1,0]")) == "fields");
  CHECK(answering(with(words, R"(,1,"part"])", ",1]")) == "fields");
  CHECK(answering(with(words, "a_b-1.toml", "a b.toml")) == "word");
  CHECK(answering(with(words, "knowledge/a_b-1.toml", "")) == "word");
  CHECK(answering(with(words, "knowledge/a_b-1.toml", std::string(kMostOwnName + 1, 'n'))) == "word");
  CHECK(answering(with(words, R"("knowledge/a_b-1.toml")", "7")) == "fields");
}

TEST_CASE("messages: the longest list of tables fits its head") {
  TablesFound most{0xffff'ffff, 0xffff'ffff, {}};
  most.tables.assign(kMostTables, {2'147'483'647, 0xffff'ffff, 0xffff'ffff});
  const std::string bytes = bytes_of(most);
  CHECK(bytes.size() <= kLengthsBytes + kMostHead);
  const Split s = split(bytes, kMostAnswered);
  CHECK(read_answer(s.head, s.body));
  most.tables.push_back({});
  const std::string more = bytes_of(most);
  CHECK(answering(std::string_view(more).substr(kLengthsBytes)) != "read");
}

TEST_CASE("messages: the longest question of a talk and the longest answer fit their heads") {
  Lines q;
  q.id = 0xffff'ffff, q.map = 0xffff'ffff, q.entity = 0xffff'ffff, q.row = 2'147'483'647;
  for (std::uint32_t i = 0; i < kMostFlags; ++i) (i % 2 == 0 ? q.on : q.off).push_back(0xffff'ffff - kMostFlags + i);
  for (std::uint32_t i = 0; i < kMostKnown; ++i) q.known.push_back({0xffff'0000 + i, -2'147'483'647});
  q.chosen.assign(kMostChosen, -2'147'483'647);
  Split s = split(bytes_of(q), kMostAsked);
  const auto read = read_question(s.head, s.body);
  REQUIRE(read);
  CHECK(*read == Question(q));
  q.off.push_back(0xffff'ffff);  // one flag too many, though neither list is too long
  s = split(bytes_of(q), kMostAsked);
  CHECK(asking(s.head) == "range");

  LinesFound a;
  a.id = 0xffff'ffff, a.of = LinesFound::Of::Talk, a.talk = 2'147'483'647, a.why = LinesFound::Why::Choice, a.more = true;
  a.lines.assign(kMostLines, 2'147'483'647);
  a.behind.assign(kMostOffers, {-2'147'483'647, -2'147'483'647, LinesFound::Why::Flag, 0xffff'ffff, a.lines});
  for (std::uint32_t i = 0; i < kMostFlags; ++i) a.needs.push_back(0xffff'ffff - kMostFlags + i);
  s = split(bytes_of(a), kMostAnswered);
  const auto back = read_answer(s.head, s.body);
  REQUIRE(back);
  CHECK(*back == Answer(a));
  for (int over = 0; over < 4; ++over) {
    CAPTURE(over);
    LinesFound more = a;
    if (over == 0) more.behind.clear(), more.lines.push_back(1);
    if (over == 1) more.needs = {1}, more.behind.push_back(more.behind.front());
    if (over == 2) more.needs = {1}, more.behind.back().lines.push_back(1);
    if (over == 3) more.behind.clear(), more.needs.push_back(0xffff'ffff);
    s = split(bytes_of(more), kMostAnswered);
    CHECK(answering(s.head) == "range");
  }
}

TEST_CASE("messages: the most rows that a person's lists may have fit their head") {
  ChoicesFound a;
  a.id = 0xffff'ffff, a.of = LinesFound::Of::Talk, a.talk = 2'147'483'647;
  a.lists.resize(kMostLists);
  std::size_t rows = 0, asks = 0;
  for (std::size_t l = 0; l < kMostLists; ++l) {
    a.lists[l].box = true, a.lists[l].says = -2'147'483'647, a.lists[l].words = std::string(kMostRowWords, 'a');
    for (std::uint32_t u = 0; u < kMostUnder / kMostLists; ++u) {
      a.lists[l].under.push_back({static_cast<std::uint32_t>(l == 15 ? 14 : 15), -2'147'483'647 + static_cast<std::int32_t>(u)});
    }
    a.lists[l].rows.push_back({1, 1, true, {}, {}, std::string(kMostRowWords, 'b'), ChoicesFound::Leads::Nothing}), ++rows;
  }
  for (; rows < kMostRows; ++rows) {
    ChoicesFound::Row r{-2'147'483'647, -2'147'483'647, false, {}, {}, "", ChoicesFound::Leads::Nothing};
    for (std::uint32_t i = 0; i < kMostRowAsks && asks < kMostRowsAsk; ++i, ++asks) r.asks.push_back(0xffff'ff00 + i);
    a.lists.back().rows.push_back(r);
  }
  a.lists.back().rows.back().opens.assign(kMostOpens, {0xffff'ffff, -2'147'483'647, -2'147'483'647, false});
  for (std::uint32_t i = 0; i < kMostFlags; ++i) a.needs.push_back(0xffff'ffff - kMostFlags + i);
  Split s = split(bytes_of(a), kMostAnswered);
  CHECK(s.head.size() <= kMostHead);
  const auto back = read_answer(s.head, s.body);
  REQUIRE(back);
  CHECK(*back == Answer(a));
  for (int over = 0; over < 6; ++over) {
    CAPTURE(over);
    ChoicesFound more = a;
    more.needs = {1};
    ChoicesFound::Row& last = more.lists.back().rows.back();
    if (over == 0) more.lists.push_back(more.lists.front());
    if (over == 1) more.lists.back().rows.push_back(last);
    if (over == 2) last.asks = {1};
    if (over == 3) last.opens.push_back({});
    if (over == 4) more.lists.back().under.push_back({14, 9});
    if (over == 5) more.lists.front().rows.front().words += 'c';
    s = split(bytes_of(more), kMostAnswered);
    CHECK(answering(s.head, s.body) == "range");
  }
}

TEST_CASE("messages: lengths") {
  const auto bytes = [](std::uint32_t head, std::uint32_t body) {
    std::array<char, kLengthsBytes> out{};
    for (unsigned i = 0; i < 4; ++i) {
      out[i] = static_cast<char>(head >> (8 * i));
      out[4 + i] = static_cast<char>(body >> (8 * i));
    }
    return out;
  };
  const auto lengths = question_lengths(bytes(0x0102, 0x01'0304));
  REQUIRE(lengths);
  CHECK(lengths->head == 0x0102);
  CHECK(lengths->body == 0x01'0304);
  CHECK(question_lengths(bytes(16'384, 131'072)));
  CHECK(question_lengths(bytes(1, 262'145)).error() == Broken::BodyLength);
  CHECK(answer_lengths(bytes(16'384, 1'048'576)));
  CHECK(answer_lengths(bytes(1, 1'048'577)).error() == Broken::BodyLength);
  for (const std::uint32_t head : {0u, 16'385u, 0xffff'ffffu}) {
    CHECK(question_lengths(bytes(head, 0)).error() == Broken::HeadLength);
    CHECK(answer_lengths(bytes(head, 0)).error() == Broken::HeadLength);
  }
}

TEST_CASE("messages: a head is written in one way only") {
  const std::string tile(kTileAsked);
  REQUIRE(asking(tile) == "read");
  for (const std::string& head : std::vector<std::string>{
           "", "7", "[]", "null", "nonsense", tile + " ", " " + tile, tile + tile, tile.substr(0, tile.size() - 1),
           with(tile, R"("id":7)", R"("id":7,"id":7)"), with(tile, R"("id":7)", R"("id":7,"id":8)"),
           with(tile, R"("id":7)", R"("id": 7)"), with(tile, R"("id":7)", R"("id":07)"),
           with(tile, R"("id":7)", R"("id":7e0)"), with(tile, "base", R"(b\u0061se)"),
           R"({"t":"tile","column":40,"id":7,"level":0,"map":"base","row":0})",
           R"({"id":[[[[[1]]]]],"t":"check"})"}) {
    CAPTURE(head);
    CHECK(asking(head) == "not_ours");
    CHECK(answering(head) == "not_ours");
  }
}

TEST_CASE("messages: a field left out, added or of another kind") {
  for (const auto& [head, answer] : std::vector<std::pair<std::string, bool>>{
           {std::string(kTileAsked), false}, {R"({"binder":"items","id":3,"number":5,"t":"text","table":1})", false},
           {std::string(kImageAsked), false}, {R"({"id":1,"kind":"icons","t":"packs"})", false},
           {std::string(kPicturedAsked), false}, {R"({"id":9,"numbers":[1,2],"t":"pictured"})", true},
           {std::string(kSmallAsked), false}, {R"({"height":2,"id":8,"seen":0,"t":"small","width":3})", true},
           {std::string(kLinesAsked), false}, {std::string(kLines), true},
           {std::string(kChoicesAsked), false},
           {R"({"asks":[],"id":4,"lists":[],"more":false,"needs":[],"of":"unknown","opens":[],"rows":[],"t":"choices","talk":0,"under":[]})", true},
           {R"({"id":1,"t":"models"})", false}, {R"({"id":2,"number":3,"t":"model"})", false},
           {std::string(kViewAsked), false}, {R"({"first":0,"id":1,"models":426,"t":"models"})", true},
           {std::string(kModel), true}, {R"({"id":7,"seen":0,"t":"view"})", true},
           {R"({"id":1,"kind":"icons","number":3,"t":"pack"})", false},
           {R"({"first":2,"id":1,"packs":1,"t":"packs"})", true},
           {R"({"after":null,"before":3,"id":6,"images":[],"more":0,"quality":"high","t":"pack","why":"ok"})", true},
           {R"({"id":7,"seen":0,"t":"image"})", true},
           {std::string(kReady), true}, {std::string(kChecked), true},
           {R"({"base":1,"expansion":0,"id":2,"t":"maps","under":4})", true},
           {R"({"id":4,"refused":1,"t":"tables","tables":[[1,2,2]]})", true},
           {R"({"after":null,"before":1,"has":"no_text","id":5,"t":"text"})", true},
           {R"({"id":9,"t":"fault","why":"io"})", true}}) {
    const auto read = [is_answer = answer](const std::string& h) { return is_answer ? answering(h) : asking(h); };
    CAPTURE(head);
    REQUIRE(read(head) == "read");
    CHECK(read(with(head, R"("t":)", R"("sz":0,"t":)")) == "fields");
    // Each field on its own: left out, and with something else in its place.
    std::size_t at = 1;
    while (at < head.size()) {
      const std::size_t colon = head.find(':', at);
      int deep = 0;
      std::size_t end = colon + 1;
      while (deep > 0 || (head[end] != ',' && head[end] != '}')) {
        deep += head[end] == '{' || head[end] == '[' ? 1 : head[end] == '}' || head[end] == ']' ? -1 : 0;
        ++end;
      }
      std::string without = head.substr(0, at) + head.substr(end + (head[end] == ',' ? 1 : 0));
      if (without.ends_with(",}")) without.erase(without.size() - 2, 1);
      CAPTURE(without);
      const std::string seen = read(without);
      CHECK((seen == "fields" || seen == "word"));
      for (const char* other : {"{}", "1.5", R"("no such word")"}) {
        const std::string changed = head.substr(0, colon + 1) + other + head.substr(end);
        CAPTURE(changed);
        const std::string answer_to = read(changed);
        CHECK((answer_to == "fields" || answer_to == "word" || answer_to == "range"));
      }
      at = end + 1;
    }
  }
  CHECK(asking("{}") == "word");
  CHECK(asking(R"({"t":"ready"})") == "word");
  CHECK(asking(R"({"t":7})") == "word");
  CHECK(answering(R"({"t":"open","v":18})") == "word");
  CHECK(answering(with(std::string(kChecked), R"("items":"ok",)", "")) != "read");
  CHECK(answering(with(std::string(kChecked), R"("items":"ok",)", R"("items":"ok","keys":"ok",)")) == "fields");
}

TEST_CASE("messages: a number out of its range") {
  const std::string tile(kTileAsked);
  for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
           {R"("id":7)", R"("id":0)"}, {R"("id":7)", R"("id":-1)"}, {R"("id":7)", R"("id":4294967296)"},
           {R"("column":40)", R"("column":41)"}, {R"("row":0)", R"("row":41)"}, {R"("level":0)", R"("level":3)"},
           {R"("level":0)", R"("level":1)"}, {R"("level":0)", R"("level":2)"}}) {
    CAPTURE(to);
    CHECK(asking(with(tile, from, to)) == "range");
  }
  CHECK(asking(R"({"column":30,"id":8,"level":1,"map":"under","row":30,"t":"tile"})") == "read");
  CHECK(asking(R"({"column":30,"id":8,"level":1,"map":"under","row":31,"t":"tile"})") == "range");
  CHECK(asking(R"({"column":9,"id":8,"level":2,"map":"under","row":8,"t":"tile"})") == "range");
  const std::string text = R"({"binder":"items","id":3,"number":5,"t":"text","table":1})";
  CHECK(asking(with(text, ":5,", ":-2147483648,")) == "read");
  CHECK(asking(with(text, ":5,", ":-2147483649,")) == "range");
  CHECK(asking(with(text, ":5,", ":2147483648,")) == "range");
  CHECK(asking(with(text, ":1}", ":-1}")) == "range");
  CHECK(asking(with(text, ":1}", ":2147483648}")) == "range");
  CHECK(asking(R"({"t":"open","v":1})", "/a") == "range");
  CHECK(asking(R"({"t":"no_game","v":10})") == "range");
  CHECK(asking(R"({"t":"no_game","v":18})", "/a") == "body_length");
  const std::string ready(kReady);
  CHECK(answering(with(ready, R"("v":18)", R"("v":0)")) == "range");
  CHECK(answering(with(ready, R"("usable":5)", R"("usable":7)")) == "range");
  CHECK(answering(with(ready, "[1,2,3,4]", "[1,2,3,65536]")) == "range");
  CHECK(answering(with(ready, "[1,2,3,4]", "[1,2,3]")) == "fields");
  CHECK(answering(with(ready, "[1,2,3,4]", "[1,2,3,4,5]")) == "fields");
  for (const std::string& label : {std::string(), std::string("a b"), std::string("a/b"), std::string(65, 'a')}) {
    CHECK(answering(with(ready, "0.1.0-devkit.9", label)) == "range");
  }
  CHECK(answering(with(ready, "0.1.0-devkit.9", std::string(64, 'a'))) == "read");
  CHECK(answering(R"({"base":1682,"expansion":0,"id":2,"t":"maps","under":4})") == "range");
  CHECK(answering(R"({"id":4,"refused":1,"t":"tables","tables":[[1,2,3]]})") == "range");
  CHECK(answering(R"({"id":4,"refused":1,"t":"tables","tables":[[2147483648,2,2]]})") == "range");
  CHECK(answering(R"({"id":4,"refused":1,"t":"tables","tables":[[1,2,2],[1,2]]})") == "fields");
  CHECK(answering(R"({"id":9,"t":"fault","why":"ok"})") == "word");
}

TEST_CASE("messages: which numbers have a picture: each once and rising, and no more than fit") {
  const std::string asks(kPicturedAsked), tells = R"({"id":9,"numbers":[1,2],"t":"pictured"})";
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {"[0,7,", "[7,0,", "range"}, {"[0,7,", "[7,7,", "range"}, {"[0,7,", "[-1,7,", "range"},
           {"4294967295", "4294967296", "range"}, {"[0,7,", R"(["0",7,)", "fields"}, {"icons", "characters", "word"},
           {R"("id":6)", R"("id":0)", "range"}}) {
    CAPTURE(to);
    CHECK(asking(with(asks, from, to)) == why);
  }
  CHECK(asking(asks, "x") == "body_length");
  CHECK(answering(with(tells, "[1,2]", "[2,1]")) == "range");
  CHECK(answering(with(tells, "[1,2]", "[1,1]")) == "range");
  CHECK(answering(tells, "x") == "body_length");
  // The most there may be still fits a message's head, asked and told.
  std::vector<std::uint32_t> most;
  for (std::uint32_t i = 0; i < kMostPictured; ++i) most.push_back(0xffff'ffff - kMostPictured + i);
  Split s = split(bytes_of(Pictured{0xffff'ffff, Pictures::Icons, most}), kMostAsked);
  CHECK(asking(s.head) == "read");
  s = split(bytes_of(PicturedFound{0xffff'ffff, most}), kMostAnswered);
  CHECK(answering(s.head) == "read");
  most.push_back(0xffff'ffff);
  s = split(bytes_of(Pictured{1, Pictures::Icons, most}), kMostAsked);
  CHECK(asking(s.head) == "range");
}

TEST_CASE("messages: a small picture's numbers, and as many bytes as it has pixels") {
  const std::string small(kSmallAsked), drawn(kSmall);
  for (const std::uint32_t side : kSmallSides) {
    CHECK(asking(with(small, R"("side":64)", R"("side":)" + std::to_string(side))) == "read");
  }
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"("side":64)", R"("side":0)", "range"}, {R"("side":64)", R"("side":65)", "range"},
           {R"("side":64)", R"("side":32)", "range"}, {R"("side":64)", R"("side":512)", "range"},
           {R"("id":5)", R"("id":0)", "range"}, {R"("number":4294967295)", R"("number":4294967296)", "range"},
           {"icons", "characters", "word"}}) {
    CAPTURE(to);
    CHECK(asking(with(small, from, to)) == why);
  }
  CHECK(asking(small, "x") == "body_length");
  const std::string pixels(24, '\x07');
  REQUIRE(answering(drawn, pixels) == "read");
  CHECK(answering(drawn, pixels.substr(1)) == "body_length");
  CHECK(answering(drawn, pixels + "x") == "body_length");
  CHECK(answering(drawn) == "body_length");  // seen, and nothing to see
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"("seen":5)", R"("seen":6)", "read"}, {R"("seen":5)", R"("seen":7)", "range"},
           {R"("seen":5)", R"("seen":0)", "body_length"}, {R"("width":3)", R"("width":0)", "range"},
           {R"("height":2)", R"("height":0)", "range"}, {R"("width":3)", R"("width":257)", "range"},
           {R"("height":2)", R"("height":257)", "range"}, {R"("height":2)", R"("height":3)", "body_length"}}) {
    CAPTURE(to);
    CHECK(answering(with(drawn, from, to), pixels) == why);
  }
}

TEST_CASE("messages: a picture's numbers out of their range") {
  const std::string image(kImageAsked);
  for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
           {R"("id":4)", R"("id":0)"}, {R"("image":127)", R"("image":128)"}, {R"("number":9)", R"("number":-1)"},
           {R"("number":9)", R"("number":4294967296)"}, {R"("column":63)", R"("column":64)"},
           {R"("row":63)", R"("row":64)"}, {R"("level":0)", R"("level":1)"}, {R"("level":0)", R"("level":7)"}}) {
    CAPTURE(to);
    CHECK(asking(with(image, from, to)) == "range");
  }
  CHECK(asking(R"({"column":0,"id":4,"image":0,"kind":"icons","level":6,"number":9,"row":0,"t":"image"})") == "read");
  CHECK(asking(R"({"column":1,"id":4,"image":0,"kind":"icons","level":6,"number":9,"row":0,"t":"image"})") == "range");
  CHECK(asking(with(image, "icons", "characters")) == "word");
  CHECK(answering(R"({"first":null,"id":1,"packs":2,"t":"packs"})") == "range");
  CHECK(answering(R"({"first":2,"id":1,"packs":0,"t":"packs"})") == "range");
  CHECK(answering(R"({"id":7,"seen":65537,"t":"image"})") == "range");

  const std::string pack(kPack);
  const std::string_view names = "a\n\n";
  REQUIRE(answering(pack, names) == "read");
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {"1024,512,3,1", "1024,512,2,1", "range"}, {"1024,512,3,1", "1024,512,4,1", "range"},
           {"1024,512,3,1", "1024,512,3,0", "range"}, {"1024,512,3,1", "0,512,2,1", "range"},
           {"1024,512,3,1", "16385,512,7,1", "range"}, {"1024,512,3,1", "1024,512,3,16", "range"},
           {"1024,512,3,1", "1024,512,0,1", "read"}, {"1024,512,3,1", "1024,512,3", "fields"},
           {"1024,512,3,1", "1024,512,3,1,1", "fields"}, {R"("bc7")", R"("bc8")", "word"}, {R"("bc7")", "7", "fields"},
           {R"(["other",0,0,0,0])", "{}", "fields"}, {R"("low")", R"("middle")", "word"}, {R"("low")", "null", "range"},
           {R"("low")", "3", "fields"}, {R"("after":12)", R"("after":-12)", "range"},
           {R"("why":"ok")", R"("why":"io")", "range"}, {R"("why":"ok")", R"("why":"no")", "word"}}) {
    CAPTURE(to);
    CHECK(answering(with(pack, from, to), names) == why);
  }
  const std::string without = R"({"after":null,"before":3,"id":6,"images":[],"more":1,"quality":null,"t":"pack","why":"ok"})";
  CHECK(answering(without) == "range");
  CHECK(answering(with(without, R"("more":1)", R"("more":0)")) == "read");
  CHECK(answering(with(with(without, R"("more":1)", R"("more":0)"), R"("ok")", R"("io")")) == "range");
}

TEST_CASE("messages: a model's numbers out of their range") {
  const std::string view(kViewAsked);
  for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
           {R"("piece":127)", R"("piece":128)"}, {R"("turn":23)", R"("turn":24)"}, {R"("tilt":-6)", R"("tilt":-7)"},
           {R"("tilt":-6)", R"("tilt":7)"}, {R"("level":0)", R"("level":5)"}, {R"("level":0)", R"("level":1)"},
           {R"("column":15)", R"("column":16)"}, {R"("row":15)", R"("row":16)"}, {R"("id":4)", R"("id":0)"}}) {
    CAPTURE(to);
    CHECK(asking(with(view, from, to)) == "range");
  }
  CHECK(asking(R"({"column":1,"id":4,"level":3,"number":7,"piece":0,"row":1,"t":"view","tilt":0,"turn":0})") == "read");
  CHECK(asking(R"({"column":1,"id":4,"level":4,"number":7,"piece":0,"row":0,"t":"view","tilt":0,"turn":0})") == "range");
  CHECK(answering(R"({"first":null,"id":1,"models":2,"t":"models"})") == "range");
  CHECK(answering(R"({"first":2,"id":1,"models":0,"t":"models"})") == "range");
  const std::string model(kModel);
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {"1000000000", "1000000001", "range"}, {"[600,1000000000,0]", "[600,0]", "fields"},
           {R"("malformed",0,0,)", R"("malformed",1,0,)", "range"}, {R"("malformed",0,0,)", R"("malformed",0,1,)", "range"},
           {R"("malformed",0,0,false)", R"("malformed",0,0,true)", "range"}, {R"("malformed",0,0)", R"("odd",0,0)", "word"},
           {R"("malformed",0,0,false)", R"("ok",0,0)", "fields"}, {R"("malformed",0,0,false)", R"("ok",0,0,1)", "fields"},
           {R"(["malformed",0,0,false])", "7", "fields"}, {R"("malformed",0,0,false)", R"("ok",0,0,true)", "read"},
           {R"("malformed",0,0,false)", R"("ok",0,0,false)", "read"},
           {R"("has":true)", R"("has":false)", "range"}, {R"("why":"ok")", R"("why":"io")", "range"}}) {
    CAPTURE(to);
    CHECK(answering(with(model, from, to)) == why);
  }
  const std::string none(kNoModel);
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"("why":"ok")", R"("why":"io")", "range"}, {R"("has":false)", R"("has":true)", "read"},
           {R"("more":0)", R"("more":1)", "range"}, {"[0,0,0]", "[0,1,0]", "range"},
           {R"("triangles":0)", R"("triangles":1)", "range"}, {R"("pieces":[])", R"("pieces":[["ok",0,0,false]])", "range"}}) {
    CAPTURE(to);
    CHECK(answering(with(none, from, to)) == why);
  }
  CHECK(answering(with(with(none, R"("why":"ok")", R"("why":"io")"), R"("has":false)", R"("has":true)")) == "read");
  // The most pieces fit their head; one more doesn't pass.
  ModelFound most{0xffff'ffff, true, Outcome::Ok, 0xffff'ffff, 0xffff'ffff, {kMostLength, kMostLength, kMostLength},
                  0xffff'ffff, {}, 0xffff'ffff};
  most.pieces.assign(kMostPieces, {Outcome::Ok, 0xffff'ffff, 0xffff'ffff, false});
  const std::string bytes = bytes_of(most);
  std::array<char, kLengthsBytes> begin{};
  std::copy_n(bytes.begin(), begin.size(), begin.begin());
  REQUIRE(answer_lengths(begin));
  CHECK(read_answer(std::string_view(bytes).substr(kLengthsBytes), {}) == Answer(most));
  most.pieces.push_back({});
  CHECK(read_answer(std::string_view(bytes_of(most)).substr(kLengthsBytes), {}).error() == Broken::Range);
}

TEST_CASE("messages: a talk's numbers out of their range") {
  const std::string ask(kLinesAsked);
  REQUIRE(asking(ask) == "read");
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"("talk":0)", R"("talk":9)", "range"},           // a talk's number and a body
           {R"("map":1009394688)", R"("map":0)", "range"},    // a body without its map
           {R"("entity":77)", R"("entity":0)", "read"},       // its row alone will do
           {R"("row":12)", R"("row":0)", "read"},             // and so will its entity
           {R"("row":12)", R"("row":2147483648)", "range"},
           {"[5,8]", "[8,5]", "range"}, {"[5,8]", "[5,5]", "range"}, {"[5,8]", "[5,6]", "range"},
           {"[5,8]", "[0,8]", "range"}, {"[5,8]", "[-5,8]", "range"}, {"[5,8]", "[5,true]", "fields"},
           {"[4,-2],[9,1]", "[9,-2],[4,1]", "range"}, {"[4,-2],[9,1]", "[9,-2],[9,1]", "range"},
           {"[4,-2],[9,1]", "[4,-2,0]", "fields"}, {"[4,-2],[9,1]", "4,-2", "fields"},
           {"[1,-1]", "[1,2147483648]", "range"}, {"[1,-1]", "[1,1.5]", "fields"},
           {"[1,-1]", "[1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1]", "read"},
           {"[1,-1]", "[1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1]", "range"}}) {
    CAPTURE(to);
    CHECK(asking(with(ask, from, to)) == why);
  }
  CHECK(asking(with(with(ask, R"("entity":77)", R"("entity":0)"), R"("row":12)", R"("row":0)")) == "range");
  CHECK(asking(ask, "a") == "body_length");

  const std::string found(kLines);
  REQUIRE(answering(found) == "read");
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"("asks":null)", R"("asks":4)", "range"},              // a choice asks no flag
           {R"("flag",44)", R"("flag",null)", "range"}, {R"("over",null)", R"("over",3)", "range"},
           {R"("flag",44)", R"("asks",0)", "read"}, {R"("flag",44)", R"("flags",44)", "word"},
           {R"("why":"choice")", R"("why":"waits")", "range"},      // answers with nothing asked
           {R"("why":"choice")", R"("why":"elsewhere")", "range"}, {R"("over",null)", R"("elsewhere",null)", "read"},
           {R"("talk":901)", R"("talk":0)", "range"}, {R"("of":"talk")", R"("of":"silent")", "range"},
           {"[11,12]", "[0,12]", "range"}, {"[11,12]", "[12,11]", "read"}, {"[11,12]", "[11,2147483648]", "range"},
           {"[44,45]", "[45,44]", "range"}, {R"([2,null,"over",null,[]])", R"([2,null,"over",null])", "fields"},
           {R"([2,null,"over",null,[]])", R"([2,null,"over",null,[],0])", "fields"},
           {R"([2,null,"over",null,[]])", "{}", "fields"}}) {
    CAPTURE(to);
    CHECK(answering(with(found, from, to)) == why);
  }
  const std::string stays = with(with(with(found, R"([[1,300,"flag",44,[21,22]],[2,null,"over",null,[]]])", "[]"), R"("choice")", R"("waits")"),
                                 R"("stays":[])", R"("stays":[[true,15,"same",1,3],[false,345,"bare",null,1]])");
  CHECK(answering(stays) == "read");
  for (const auto& [from, to, why] : std::vector<std::array<std::string_view, 3>>{
           {R"("waits")", R"("round")", "read"}, {R"("waits")", R"("over")", "range"}, {"true,15", "1,15", "fields"},
           {R"("same",1,3)", R"("same",101,3)", "range"}, {R"("same",1,3)", R"("same",1,0)", "range"},
           {R"("same")", R"("like")", "word"}, {R"("bare",null,1])", R"("bare",null])", "fields"}, {"true,15", "true,-1", "range"}}) {
    CAPTURE(to);
    CHECK(answering(with(stays, from, to)) == why);
  }
  const std::string none =
      R"({"asks":null,"behind":[],"id":4,"lines":[],"more":false,"needs":[],"of":"silent","stays":[],"t":"lines","talk":0,"why":"over"})";
  CHECK(answering(none) == "read");
  CHECK(answering(with(none, R"("lines":[])", R"("lines":[1])")) == "range");
  CHECK(answering(with(none, R"("needs":[])", R"("needs":[1])")) == "range");
  CHECK(answering(with(none, "false", "true")) == "range");
  CHECK(answering(with(none, R"("why":"over")", R"("why":"waits")")) == "range");
  CHECK(answering(none, "a") == "body_length");
}

TEST_CASE("messages: bodies") {
  const std::string open = R"({"t":"open","v":18})";
  CHECK(asking(open, std::string(kMostAsked, 'a')) == "read");
  CHECK(asking(open, std::string(kMostAsked + 1, 'a')) == "body_length");
  CHECK(asking(open, "") == "body");
  CHECK(asking(open, std::string_view("/a\0b", 4)) == "body");
  CHECK(asking(open, "/a\xff") == "body");
  CHECK(asking(R"({"id":1,"t":"check"})", "a") == "body_length");
  CHECK(asking(kTileAsked, "a") == "body_length");
  const std::string pixels(kTileBytes, 'a');
  CHECK(answering(R"({"id":3,"seen":0,"t":"tile"})", pixels) == "body_length");
  CHECK(answering(R"({"id":3,"seen":1,"t":"tile"})") == "body_length");
  CHECK(answering(R"({"id":3,"seen":1,"t":"tile"})", pixels.substr(1)) == "body_length");
  CHECK(answering(R"({"id":3,"seen":1,"t":"tile"})", pixels + "a") == "body_length");
  CHECK(answering(R"({"id":3,"seen":65537,"t":"tile"})", pixels) == "range");
  const std::string text = R"({"after":null,"before":null,"has":"text","id":5,"t":"text"})";
  CHECK(answering(text, std::string(kMostAnswered, 'a')) == "read");
  CHECK(answering(text, std::string(kMostAnswered + 1, 'a')) == "body_length");
  CHECK(answering(text, "\xed\xa0\x80") == "body");
  CHECK(answering(with(text, R"("text","id")", R"("no_text","id")"), "a") == "body_length");
  CHECK(answering(kChecked, "a") == "body_length");
  CHECK(answering(R"({"id":7,"seen":1,"t":"image"})") == "body_length");
  CHECK(answering(R"({"id":7,"seen":1,"t":"image"})", pixels) == "read");
  CHECK(answering(R"({"id":7,"seen":0,"t":"image"})", pixels) == "body_length");
  // A line for each image, and nothing else.
  CHECK(answering(kPack, "one\ntwo\n") == "read");
  for (const char* names :
       {"", "one\n", "one\ntwo", "o\tne\ntwo\n", "one\rtwo\n\n", "o\x7fne\ntwo\n", "\xff\ntwo\n"}) {
    CAPTURE(names);
    CHECK(answering(kPack, names) == "body");
  }
  CHECK(answering(kPack, "one\ntwo\nthree\n") == "body_length");
  CHECK(answering(kPack, std::string_view("o\0ne\ntwo\n", 9)) == "body");
}

TEST_CASE("messages: a person's lists out of their range") {
  REQUIRE(asking(std::string(kChoicesAsked)) == "read");
  CHECK(asking(with(std::string(kChoicesAsked), "[5,8]", "[5,6]")) == "range");
  CHECK(asking(with(std::string(kChoicesAsked), R"("map":1009394688)", R"("map":0)")) == "range");
  CHECK(asking(std::string(kChoicesAsked), "a") == "body_length");

  const std::string found(kChoices), words(kChoicesWords);
  REQUIRE(answering(found, words) == "read");
  const std::string buy = R"([0,1,900,true,3,"calls"])", leave = R"([0,99,null,true,0,"leaves"])",
                    no = R"([1,2,null,true,0,"nothing"])", yes = R"([1,1,null,true,0,"list"])";
  for (const auto& [from, to, why] : std::vector<std::array<std::string, 3>>{
           {R"(["list",true,null,0,4123456789])", R"(["list",false,null,0,4123456789])", "range"},  // it comes from nowhere
           {R"(["list",true,null,0,4123456789])", R"(["list",true,5,0,4123456789])", "range"},      // a list says nothing itself
           {R"(["list",true,null,0,4123456789])", R"(["lists",true,null,0,4123456789])", "word"},
           {R"(["list",true,null,0,4123456789])", R"(["list",1,null,0,4123456789])", "fields"},
           {R"(["list",true,null,0,4123456789])", R"(["list",true,null,0])", "fields"},
           {R"(["list",true,null,0,4123456789])", R"(["list",true,null,0,-1])", "range"},
           {R"(["list",true,null,0,4123456789])", R"(["list",true,null,0,4294967296])", "range"},
           {R"(["list",true,null,0,4123456789])", R"(["list",true,null,0,7])", "read"},  // the same list twice
           {R"(["box",false,31,4,7])", R"(["box",false,null,4,7])", "range"},     // words without a text
           {R"(["box",false,31,4,7])", R"(["box",true,31,4,7])", "read"},
           {"[[1,0,1],[1,0,99]]", "[[1,0,99],[1,0,1]]", "range"}, {"[[1,0,1],[1,0,99]]", "[[1,0,1],[1,0,1]]", "range"},
           {"[[1,0,1],[1,0,99]]", "[[1,1,1]]", "range"}, {"[[1,0,1],[1,0,99]]", "[[2,0,1]]", "range"},
           {"[[1,0,1],[1,0,99]]", "[[1,2,1]]", "range"}, {"[[1,0,1],[1,0,99]]", "[]", "range"},
           {"[[1,0,1],[1,0,99]]", "[[1,0,-7]]", "read"}, {"[[1,0,1],[1,0,99]]", "[[1,0]]", "fields"},
           {leave, R"([0,1,null,true,0,"leaves"])", "read"},  // another with the same answer
           {leave, R"([1,99,null,true,0,"leaves"])", "read"}, {leave, R"([0,99,null,1,0,"leaves"])", "fields"},
           {no, R"([0,2,null,true,0,"nothing"])", "range"}, {no, R"([2,2,null,true,0,"nothing"])", "range"},
           {buy, R"([0,1,900,false,3,"calls"])", "read"},     // one that isn't sure has its words too
           {buy, R"([0,1,null,true,3,"calls"])", "range"}, {buy, R"([0,1,900,true,4,"calls"])", "body_length"},
           {buy, R"([0,1,900,true,2,"calls"])", "body_length"}, {buy, "[0,1,900,true,3]", "fields"},
           {buy, R"([0,1,900,true,3,"shop"])", "word"},
           {"[[1,8],[1,47]]", "[[0,8]]", "range"},              // a sure one asks nothing more
           {"[[1,8],[1,47]]", "[[1,47],[1,8]]", "range"}, {"[[1,8],[1,47]]", "[[5,8]]", "range"},
           {"[[1,8],[1,47]]", "[[1,1],[1,2],[1,3],[1,4],[1,5],[1,6],[1,7],[1,8]]", "read"},
           {"[[1,8],[1,47]]", "[[1,1],[1,2],[1,3],[1,4],[1,5],[1,6],[1,7],[1,8],[1,9]]", "range"},
           {"[0,46,-1,-1,false]", "[0,46,-1,-1]", "fields"}, {"[0,46,-1,-1,false]", "[0,46,-1,-1,0]", "fields"},
           {"[0,46,-1,-1,false]", "[5,46,-1,-1,false]", "range"}, {"[44,45]", "[45,44]", "range"},
           {R"("talk":901)", R"("talk":0)", "range"}, {R"("of":"talk")", R"("of":"silent")", "range"}}) {
    CAPTURE(to);
    CHECK(answering(with(found, from, to), words) == why);
  }
  CHECK(answering(found, words + "a") == "body_length");
  CHECK(answering(found, "") == "body_length");
  CHECK(answering(found, "Ay?\nBu\xff") == "body");
  // What a box says, whether one of its answers is sure or not.
  const std::string unsure = with(with(found, yes, R"([1,1,null,false,0,"list"])"), no, R"([1,2,null,false,0,"nothing"])");
  CHECK(answering(unsure, words) == "read");
  CHECK(answering(with(unsure, "31,4,7", "31,0,7"), "Buy") == "read");
  // One without a talk has no list.
  const std::string none =
      R"({"asks":[],"id":4,"lists":[],"more":false,"needs":[],"of":"silent","opens":[],"rows":[],"t":"choices","talk":0,"under":[]})";
  CHECK(answering(none) == "read");
  CHECK(answering(with(none, R"("needs":[])", R"("needs":[1])")) == "range");
  CHECK(answering(with(none, "false", "true")) == "range");
  CHECK(answering(with(none, R"("rows":[])", R"("rows":[[0,1,1,false,0,"lines"]])")) == "range");
}

TEST_CASE("messages: an id is told of either") {
  CHECK(id_of(Question(Open{"/a"})) == 0);
  CHECK(id_of(Question(NoGame{})) == 0);
  CHECK(id_of(Question(Text{12, Binder::Items, 1, 1})) == 12);
  CHECK(id_of(Question(Image{14, Pictures::Icons, 1, 0, 0, 0, 0})) == 14);
  CHECK(id_of(Answer(PackFound{15, {}, {}, {}, {}, {}, 0})) == 15);
  CHECK(id_of(Question(Words{16})) == 16);
  CHECK(id_of(Question(Small{17})) == 17);
  CHECK(id_of(Answer(SmallDrawn{18, 1, 1, 0, {}})) == 18);
  CHECK(id_of(Question(Pictured{20, Pictures::Icons, {}})) == 20);
  CHECK(id_of(Answer(PicturedFound{20, {}})) == 20);
  CHECK(id_of(Question(choices_asked())) == 19);
  CHECK(id_of(Answer(choices_found())) == 19);
  CHECK(id_of(Answer(words_found())) == 12);
  CHECK(id_of(Answer(Ready{})) == 0);
  CHECK(id_of(Answer(Fault{13, Outcome::Io})) == 13);
}

TEST_CASE("messages: speakers as they lie in the body, and those that can't be right") {
  using namespace std::string_view_literals;
  using Speaker = SpeakersFound::Speaker;
  const Split s = split(bytes_of(SpeakersFound{9, {{7, 3, 1, {5}, {0x0102'0304}}}, 0, false}), kMostAnswered);
  CHECK(s.body == "\7\0\0\0\3\0\0\0\1\0\0\0\1\0\1\0\5\0\0\0\4\3\2\1"sv);
  const auto read = [&](std::vector<Speaker> all) {
    return answering(s.head, split(bytes_of(SpeakersFound{9, std::move(all), 0, false}), kMostAnswered).body);
  };
  const Speaker one{7, 3, 1, {5, 6}, {8}};
  REQUIRE(read({one, {8, 1, 1, {}, {}}}) == "read");
  CHECK(read({one, one}) == "body");  // the keys rise
  CHECK(read({{7, 0, 0, {}, {}}}) == "body");
  CHECK(read({{7, 100'001, 0, {}, {}}}) == "body");
  CHECK(read({{7, 3, 4, {}, {}}}) == "body");
  CHECK(read({{7, 3, 1, {6, 5}, {}}}) == "body");
  CHECK(read({{7, 3, 1, {0}, {}}}) == "body");
  CHECK(read({{7, 3, 1, {}, {0xffff'ffff}}}) == "body");
  CHECK(read({{7, 3, 1, {}, {5, 5}}}) == "body");
  for (std::size_t cut = 1; cut < s.body.size(); ++cut) {
    CHECK(answering(s.head, s.body.substr(0, cut)) == (cut < 16 ? "body_length" : "body"));
  }

  SpeakersFound most{0xffff'ffff, {}, 0xffff'ffff, true};
  for (std::uint32_t i = 0; i < kMostSpeakers; ++i) most.speakers.push_back({i, 100'000, 100'000, {}, {}});
  for (Speaker& all : most.speakers) {
    for (std::int32_t n = 1; n <= static_cast<std::int32_t>(kMostBodies); ++n) {
      all.rows.push_back(n), all.talks.push_back(static_cast<std::uint32_t>(n));
    }
  }
  const Split long_one = split(bytes_of(most), kMostAnswered);
  const auto back = read_answer(long_one.head, long_one.body);
  REQUIRE(back);
  CHECK(*back == Answer(most));
  most.speakers.push_back({5'000, 1, 0, {}, {}});
  CHECK(answering(long_one.head, split(bytes_of(most), kMostAnswered).body) == "body_length");
  most.speakers = {one};
  most.speakers[0].rows.resize(kMostBodies);
  for (std::int32_t n = 0; n < static_cast<std::int32_t>(kMostBodies); ++n) most.speakers[0].rows[static_cast<std::size_t>(n)] = n + 1;
  most.speakers[0].rows.push_back(1'000);
  CHECK(answering(long_one.head, split(bytes_of(most), kMostAnswered).body) == "body");
}

TEST_CASE("messages: what somebody says, and what can't be right in it") {
  const Split s = split(bytes_of(says_found()), kMostAnswered);
  REQUIRE(answering(s.head, s.body) == "read");
  const auto as = [&](std::string_view from, std::string_view to) { return answering(with(s.head, from, to), s.body); };
  CHECK(answering(s.head, s.body.substr(0, s.body.size() - 1)) == "body_length");
  CHECK(answering(s.head, s.body + "a") == "body_length");
  CHECK(answering(s.head, s.body.substr(0, 8) + "\xff" + s.body.substr(9)) == "body");
  CHECK(as("900,false,0,0]", "900,false,8,0]") == "body_length");
  CHECK(as("true,9,2],[712000002,0,900,false,0,0]", "true,2,2],[712000002,0,900,false,7,0]") == "body");  // cut within a letter
  // Its rows rise from above 0, and are all there.
  CHECK(answering(s.head, s.body.substr(4, 4) + s.body.substr(0, 4) + s.body.substr(8)) == "body");
  CHECK(answering(s.head, std::string(4, '\0') + s.body.substr(4)) == "body");
  CHECK(as("false,3,1]", "false,3,2]") == "body");
  CHECK(as("[712000002,0,", "[712000001,0,") == "range");  // they rise
  CHECK(as("[712000001,0,", "[0,0,") == "range");
  CHECK(as("712000002,3,", "712000002,1000,") == "range");
  CHECK(as("7012", "0") == "range");
  CHECK(as("60000", "60001") == "range");
  CHECK(as("7012,true", "7012,1") == "fields");
  CHECK(as("7012,true,9,2]", "7012,true,9]") == "fields");
  CHECK(as("7012,true,9,2]", "7012,true,9,65]") == "range");
  CHECK(as(R"("total":300)", R"("total":2)") == "range");
  CHECK(as("engus", "enGus") == "word");
  CHECK(as("engus", "eng") == "word");

  SaysFound most{0xffff'ffff, kMostSayingsOfOne, "engus", {}};
  for (std::uint32_t i = 0; i < kMostSayings; ++i) most.sayings.push_back({2'147'483'647, 900 + i, kMostMillis, false, {}});
  for (std::int32_t row = 1; row <= std::int32_t{kMostBodies}; ++row) most.sayings[3].rows.push_back(row);
  most.sayings[7].words = std::string(kMostAnswered - kMostBodies * 4, 'a');
  Split long_one = split(bytes_of(most), kMostAnswered);
  const auto back = read_answer(long_one.head, long_one.body);
  REQUIRE(back);
  CHECK(*back == Answer(most));
  most.sayings.insert(most.sayings.begin(), {1, 0, 1, true, {}});
  long_one = split(bytes_of(most), kMostAnswered);
  CHECK(answering(long_one.head, long_one.body) == "range");

  const std::string asks = R"({"count":1,"from":0,"id":10,"key":0,"t":"says"})";
  REQUIRE(asking(asks) == "read");
  CHECK(asking(asks, "a") == "body_length");
  CHECK(asking(with(asks, R"("count":1)", R"("count":0)")) == "range");
  CHECK(asking(with(asks, R"("count":1)", R"("count":101)")) == "range");
  CHECK(asking(with(asks, R"("from":0)", R"("from":100000)")) == "range");
}

TEST_CASE("messages: silent voices, and what can't be right in them") {
  const Split s = split(bytes_of(silence_found()), kMostAnswered);
  REQUIRE(answering(s.head, s.body) == "read");
  const auto as = [&](std::string_view from, std::string_view to) { return answering(with(s.head, from, to), s.body); };
  CHECK(answering(s.head, "a") == "body_length");
  CHECK(as("[1,8500", "[0,8500") == "range");
  CHECK(as("[6,1,", "[6,0,") == "range");
  CHECK(as("60000", "60001") == "range");
  CHECK(as("[6,1,", "[6,8501,") == "range");                             // the longest first
  CHECK(as(R"([1,8500,"common"])", R"([1,8500,"own"])") == "range");  // each length once in either place, the own one first
  CHECK(as(R"([5,8500,"own"])", R"([5,8500,"common"])") == "range");
  CHECK(as(R"([6,1,"common"])", R"([6,1,"near"])") == "word");
  CHECK(as(R"([6,1,"common"])", R"([6,1])") == "fields");
  CHECK(as(R"([6,1,"common"])", R"([-6,1,"common"])") == "range");
  SilenceFound most{15, {}};
  for (std::uint32_t i = 0; i < kMostSilent; ++i) most.voices.push_back({1, 100 - i, SilenceFound::Where::Common});
  Split long_one = split(bytes_of(most), kMostAnswered);
  CHECK(answering(long_one.head, long_one.body) == "read");
  most.voices.push_back({1, 1, SilenceFound::Where::Common});
  long_one = split(bytes_of(most), kMostAnswered);
  CHECK(answering(long_one.head, long_one.body) == "range");

  const std::string asks = R"({"id":15,"t":"silence","voice":1})";
  REQUIRE(asking(asks) == "read");
  CHECK(asking(asks, "a") == "body_length");
  CHECK(asking(with(asks, R"("voice":1)", R"("voice":0)")) == "range");
  CHECK(asking(with(asks, R"("voice":1)", R"("voice":2147483648)")) == "range");
}

TEST_CASE("messages: a recording's sound, and what can't be right in it") {
  const std::string asks = R"({"from":0,"id":11,"t":"sound","voice":1,"which":0})";
  REQUIRE(asking(asks) == "read");
  CHECK(asking(asks, "a") == "body_length");
  CHECK(asking(with(asks, R"("voice":1)", R"("voice":0)")) == "range");
  CHECK(asking(with(asks, R"("which":0)", R"("which":1000)")) == "range");
  CHECK(asking(with(asks, R"("from":0)", R"("from":11520000)")) == "range");
  const std::string found = R"({"id":11,"rate":48000,"t":"sound","total":2})";
  REQUIRE(answering(found, "abcd") == "read");
  CHECK(answering(found, "abc") == "body_length");
  CHECK(answering(found, "abcdef") == "body_length");
  CHECK(answering(with(found, "48000", "0"), "abcd") == "range");
  CHECK(answering(with(found, "48000", "192001"), "abcd") == "range");
  CHECK(answering(with(found, R"("total":2)", R"("total":0)")) == "range");
  CHECK(answering(with(found, R"("total":2)", R"("total":14400001)")) == "range");
  const std::string whole = with(found, R"("total":2)", R"("total":11520000)"), most(2 * kMostSamplesAtOnce, 'a');
  CHECK(answering(whole, most) == "read");
  CHECK(answering(whole, most + "aa") == "body_length");
}
