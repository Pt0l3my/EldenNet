#pragma once
// Talk scripts made up for the tests, in the form that en/dk/talk.hpp tells of.
#include <cstdint>
#include <vector>

#include "invented.hpp"

namespace invented {

// What a branch or a call works out. The closing byte is put behind it when a script is written.
struct Words {
  Bytes bytes;
};
Words plain(std::int64_t n);
Words part(float n);  // a number with a part behind the point
Words flag(std::int64_t n);  // whether it is set
Words flag(const Words& n);
Words elsewise();                 // something the game knows that is no flag
Words ask(std::int64_t question);  // such a thing, by its number
Words ask(std::int64_t question, const Words& given);
Words still_out();                 // whether the machine that was called is still at it
Words handed(std::int64_t turn);  // a number the machine was handed
Words came_back();                // what the machine that was called came back with
Words with(std::uint8_t what, const Words& a, const Words& b);
Words is(const Words& a, std::int64_t n);
Words both(const Words& a, const Words& b);
Words either(const Words& a, const Words& b);
Words no(const Words& a);
Words kept(std::uint8_t place, const Words& a);  // and kept for the words that come after
Words fetched(std::uint8_t place);

struct TalkCall {
  std::int32_t bank = 0, kind = 0;
  std::vector<Words> numbers = {};
};
struct TalkBranch {
  Words words;
  int to = -1;  // the machine's state
  std::vector<TalkCall> calls = {};
  std::vector<TalkBranch> within = {};
};
struct TalkState {
  std::vector<TalkBranch> branches = {};
  std::vector<TalkCall> begins = {}, ends = {}, lasts = {};
};
struct TalkMachine {
  std::int64_t number = 1;
  std::vector<TalkState> states;
  std::size_t begins = 0;
};
Bytes talk(const std::vector<TalkMachine>& machines);

// Somebody in the frame that the game's own talks have LIKELY: one part looks after their being there at all, one after
// harm, one after meeting them; and in it one waits for the key and the next talks. A part that calls another looks first
// for the number it came back with, then whether it is done, and then for what breaks it off.
// With flag 6001 on and 6000 off they talk. At the key they say 100, then 110 as flag 10 is set; with it on 200, then 210 as
// 11 is set. Struck, they say 700. `kind` is the call of bank 1 that speaks.
// What they talk of, the machine at 5, isn't called by the frame: it is part 1000 of the script, or of the number given,
// which the frame asks for, begins, and waits for until it says that it is over. With 0 it is called.
std::vector<TalkMachine> framed(std::int32_t kind, std::int64_t part = 1000);

}  // namespace invented
