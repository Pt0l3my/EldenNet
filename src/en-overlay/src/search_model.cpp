// The bigger search model's row (search_model.hpp).
#include "en/overlay/search_model.hpp"

#include <string>

namespace en::overlay {
namespace {

using json = nlohmann::json;
using State = SearchFacts::State;
using Trouble = SearchFacts::Trouble;

std::string mb(std::uint64_t bytes) { return std::to_string(bytes / 1'000'000); }

std::string words_of(const SearchFacts& f) {
  const std::string whole = mb(f.size) + " MB";
  switch (f.state) {
    case State::Fetching:
      return mb(f.have) + " of " + whole + " are here";
    case State::Checking:
      return "Being checked and opened";
    case State::Removing:
      return "Being removed";
    case State::Here:
      if (f.trouble == Trouble::Held) return "Still being read. Try again in a moment.";
      return f.picked ? "In use" : "On this PC, not in use";
    case State::Away:
      break;
  }
  const std::string kept = f.have == 0 ? "" : " " + mb(f.have) + " of " + whole + " are here and stay.";
  switch (f.trouble) {
    case Trouble::None:
      if (f.have != 0) return "Not whole yet: " + mb(f.have) + " of " + whole + " are here";
      return "Not on this PC. It is " + whole + ", from huggingface.co";
    case Trouble::Stopped:
      return "Stopped." + kept;
    case Trouble::NoConnection:
      return "huggingface.co can't be reached." + kept;
    case Trouble::Busy:
      return "huggingface.co has too much to do now. Try again later." + kept;
    case Trouble::Refused:
      return "huggingface.co doesn't give this file any more.";
    case Trouble::NotIt:
      return "What came wasn't the right file, and is gone again.";
    case Trouble::NoRoom:
      return "The disk has no room for it, or can't be written to. It needs " + whole + ".";
    case Trouble::Unread:
      return "Its file can't be read. Fetch it again.";
    case Trouble::Held:
      return "What came of it couldn't be removed." + kept;
  }
  return {};
}

}  // namespace

bool search_can(const SearchFacts& f, SearchAsk what) noexcept {
  switch (what) {
    case SearchAsk::Fetch:
      return f.state == State::Away && f.picked;  // picking it fetches it: this is for when that came to nothing
    case SearchAsk::Stop:
      return f.state == State::Fetching;
    case SearchAsk::Remove:
      return !f.picked && (f.state == State::Here || (f.state == State::Away && f.have != 0));
  }
  return false;
}

json search_model_body(const SearchFacts& f) {
  const bool serves = f.picked && f.state == State::Here;
  json own{{"id", "small"}, {"name", "EldenNet's own"}, {"state", serves ? "Not in use" : "In use"}};
  if (!f.own) {
    own["state"] = std::string("Its file is missing or damaged.") +
                   (serves ? "" : " Memories are found by their words alone.") + " Install EldenNet again to get it back.";
    own["mark"] = "Not here", own["tone"] = "ember";
  }
  json bigger{{"id", kSearchBigger}, {"name", "The bigger one"}, {"state", words_of(f)}};
  if (search_can(f, SearchAsk::Fetch)) bigger["fetch"] = kSearchBigger;
  if (search_can(f, SearchAsk::Stop)) bigger["stop"] = kSearchBigger;
  if (search_can(f, SearchAsk::Remove)) bigger["remove"] = kSearchBigger;
  if (f.state == State::Away && f.trouble != Trouble::None && f.trouble != Trouble::Stopped) {
    bigger["mark"] = "Not here", bigger["tone"] = "ember";
  }
  return json{{"columns", json::array({json{{"id", "name"}, {"label", "Model"}, {"tag", "mark"}, {"tag_tone", "tone"}},
                                       json{{"id", "state"}, {"label", "State"}}})},
              {"rows", json::array({std::move(own), std::move(bigger)})}};
}

}  // namespace en::overlay
