#pragma once
// samples.cpp's part for voice.cpp and the overlay's tick, all of it T6's: who has a sample of their own out of the
// player's game, and what Voice › Voice samples shows and asks.
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "en/voice/samples.hpp"

namespace en::core {
class Core;
}
namespace en::overlay {
struct SampleFacts;
class Space;
}  // namespace en::overlay

namespace eldennet {

struct Shell;

struct SamplesWanted {
  bool own = false;     // the player's switch
  bool server = false;  // voices are on, with a server to send a sample to
  bool page = false;    // somebody looks at the page
};

void samples_people(const std::vector<en::voice::SamplePerson>& people);
// Each wake: what the reader answered, the next question, and the files; true when somebody's sample has changed.
bool samples_tick(Shell& s, en::core::Core& core, const SamplesWanted& wanted, std::uint64_t now);
[[nodiscard]] std::map<std::string, std::shared_ptr<const en::voice::Sample>, std::less<>> samples_now();
// A sentence was made from the recording of this number, and whether the model ran past its end; true when a character's
// recording is given up for it.
bool samples_said(std::string_view sample, bool ran);
[[nodiscard]] std::optional<en::voice::Sound> samples_heard();  // what the player asked to hear, once it is there
// `own_files`: those with a file of the player's.
[[nodiscard]] const en::overlay::SampleFacts& samples_facts(const SamplesWanted& wanted,
                                                            const std::vector<std::string>& own_files);
void samples_asked(en::overlay::Space& space);

}  // namespace eldennet
