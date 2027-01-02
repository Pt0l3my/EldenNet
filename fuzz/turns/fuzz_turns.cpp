// en_fuzz_turns: what a turn of a talk takes from the knowledge files (Knowledge::knowledge_lines, turn_keys,
// turn_asked and line_read), over the shipped content: a talk of up to four lines of the Tarnished's, with whoever the
// input names, at one of the fixtures' states and in any land. The input is the talk, and a byte pair from 0x80 on is
// one of the content's own phrases, so that a few bytes make "I had a dog and a horse. Any caves in the snow?". A
// finding, besides an exception and any sanitizer report: a line that isn't open to the speaker, or not with that text;
// one given twice; more lines than the turn holds, or more titles than the prompt takes; a key given twice, or one the
// talk is about that isn't among the turn's; a line that loses all its words, or gains one, when what is only said to
// somebody is left out; or an answer that differs from one time to the next.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/conversation.hpp"
#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/speech_lint.hpp"

namespace {

using namespace en;
using namespace en::core;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

struct In {
  const std::uint8_t* at;
  std::size_t left;
  std::uint32_t byte() {
    if (left == 0) return 0;
    --left;
    return *at++;
  }
};

struct Stood {
  FlagState flags;
  WorldView view;
};

// Loaded once: the shipped content, the fixtures' states, and the phrases that the content reads a line by.
struct World {
  ContentPack pack;
  Knowledge knowledge;
  std::vector<Stood> states;
  std::vector<std::string> phrases;
};

// What stands between quotes in a file of word lists.
void quoted(std::string_view text, std::vector<std::string>& out) {
  for (std::size_t from = 0; (from = text.find('"', from)) != std::string_view::npos;) {
    const std::size_t to = text.find_first_of("\"\n", from + 1);
    if (to == std::string_view::npos) return;
    if (text[to] == '"' && to > from + 1) out.emplace_back(text.substr(from + 1, to - from - 1));
    from = to + 1;
  }
}

World load() {
  const std::vector<ContentFile> files = builtin_content();
  auto pack = load_content(files);
  if (!pack) fail("the shipped content doesn't load");
  auto model = Knowledge::build(*pack);
  if (!model) fail("the shipped knowledge doesn't load");
  World w{std::move(*pack), std::move(*model), {}, {}};
  w.states.push_back({w.knowledge.unread(), w.knowledge.derive(w.knowledge.unread())});
  std::vector<std::filesystem::path> at;
  for (const auto& f : std::filesystem::directory_iterator(EN_FLAGSTATES)) at.push_back(f.path());
  std::ranges::sort(at);
  for (const std::filesystem::path& p : at) {
    std::ifstream in(p, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    const auto flags = w.knowledge.fixture(text);
    if (!flags) continue;  // one of the fixtures' own world
    w.states.push_back({*flags, w.knowledge.derive(*flags)});
  }
  if (w.states.size() < 5) fail("the fixtures' states don't load");
  for (const ContentFile& f : files) {
    if (f.path == kAliasesPath || f.path == kPublicLexiconPath) quoted(f.text, w.phrases);
  }
  for (const Region& r : w.knowledge.regions()) w.phrases.push_back(r.name.empty() ? r.key : r.name);
  for (std::size_t s = 0; s < w.knowledge.subjects(); ++s) {
    for (const OpenUnit& u : w.knowledge.open_units(s, w.states.back().flags, w.states.back().view)) {
      w.phrases.insert(w.phrases.end(), u.topics.begin(), u.topics.end());
      w.phrases.insert(w.phrases.end(), u.at_hand.begin(), u.at_hand.end());
    }
  }
  std::ranges::sort(w.phrases);
  const auto twice = std::ranges::unique(w.phrases);
  w.phrases.erase(twice.begin(), twice.end());
  return w;
}

// The talk: lines split at a line break, the speaker's own first.
std::vector<std::string> talk_of(In& in, const World& w) {
  std::vector<std::string> out(1);
  while (in.left != 0) {
    const std::uint32_t b = in.byte();
    if (b == '\n') {
      if (out.size() == 5) break;
      out.emplace_back();
    } else if (b < 0x80) {
      out.back() += static_cast<char>(b);
    } else {
      out.back() += w.phrases[((b & 0x7f) << 8 | in.byte()) % w.phrases.size()] + " ";
    }
  }
  return out;
}

// A line's text is the unit's own; where that describes somebody whose name has been said, the name is added.
bool says(std::string_view text, const OpenUnit& u) {
  if (!text.starts_with(u.text)) return false;
  text.remove_prefix(u.text.size());
  if (text.empty() || u.named.empty()) return text.empty();
  return text == " That is " + u.named + "." || text == " That was " + u.named + ", who is there no longer.";
}

void once_each(const std::vector<std::string>& keys, const char* what) {
  for (std::size_t i = 0; i < keys.size(); ++i) {
    if (keys[i].empty() || std::find(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(i), keys[i]) !=
                               keys.begin() + static_cast<std::ptrdiff_t>(i)) {
      fail(what);
    }
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  static const World w = load();
  const Knowledge& k = w.knowledge;
  In in{data, size};
  const std::size_t who = in.byte() % k.subjects();
  const Stood& state = w.states[in.byte() % w.states.size()];
  TurnSituation situation;
  const std::uint32_t where = in.byte();
  if (const auto lands = k.regions(); where % (lands.size() + 1) != 0) {
    situation.region = lands[where % (lands.size() + 1) - 1].key;
  }
  const std::uint32_t how = in.byte();
  if ((how & 1) != 0) situation.nearby.emplace_back(k.subject_id(in.byte() % k.subjects()));
  std::vector<std::string> said = talk_of(in, w);

  const std::vector<OpenUnit> open = k.open_units(who, state.flags, state.view);
  std::size_t always = 0;
  for (const OpenUnit& u : open) always += u.block == UnitBlock::Known && u.mode == UnitMode::Always ? 1 : 0;
  const std::vector<std::string> offered = k.ground(who, state.flags, state.view).offered;
  const std::vector<std::string> leave = {"Tarnished One"};
  // One pick takes a tenth of a second under the sanitizers, so most talks ask once and take the keys at their end.
  const bool again = size % 4 == 0;
  std::vector<std::string> player, shown;
  for (std::size_t i = 1; i < said.size(); ++i) {
    player.push_back(clean_line(said[i]));
    TurnTalk talk;
    talk.player = player;
    talk.npc_last = said[0];
    talk.shown_last = shown;
    talk.offered = offered;
    talk.situation = &situation;
    talk.leave = leave;
    talk.of_ground = (how & 2) != 0;
    if ((how & 4) != 0) talk.lines = 1 + (how >> 4);
    const std::vector<KnowledgeLine> lines = k.knowledge_lines(who, state.flags, state.view, talk);
    if (again && lines != k.knowledge_lines(who, state.flags, state.view, talk)) fail("other lines for the same talk");
    if (lines.size() > std::max(talk.lines, always)) fail("more lines than the turn holds");
    std::vector<std::string> ids;
    for (const KnowledgeLine& l : lines) {
      if (l.text.empty()) fail("a line with no text");
      if (l.offer) {
        if (std::ranges::find(offered, l.id) == offered.end()) fail("an item that wasn't offered");
      } else if (std::ranges::none_of(open, [&](const OpenUnit& u) {
                   return u.id == l.id && u.version == l.version && u.block == UnitBlock::Known && says(l.text, u);
                 })) {
        fail("a line that isn't open to the speaker");
      }
      ids.push_back(l.id);
    }
    once_each(ids, "a line twice");
    if (i + 1 == said.size()) {
      std::vector<std::string> spoken;
      const std::vector<std::string> keys = k.turn_keys(who, state.flags, state.view, talk, {}, {}, &spoken);
      once_each(keys, "a key twice, or an empty one");
      for (const std::string& s : spoken) {
        if (std::ranges::find(keys, s) == keys.end()) fail("the talk is about what is no key of the turn");
      }
    }
    // What is left of a line once the addresses are out: something, and no word that the line hasn't.
    const std::vector<std::string> had = lint_words(player.back()), left = lint_words(k.said_to(who, player.back()));
    if (had.empty() != left.empty()) fail("an address took the whole line");
    std::size_t at = 0;
    for (const std::string& word : left) {
      while (at < had.size() && had[at] != word) ++at;
      if (at++ >= had.size()) fail("a word that the line hasn't, or out of its order");
    }
    const TurnAsked asked = k.turn_asked(who, state.flags, state.view, player.back(), {}, {}, leave);
    if (again && asked != k.turn_asked(who, state.flags, state.view, player.back(), {}, {}, leave))
      fail("asked for other things");
    if (asked.unknown.size() > kAskedMax || asked.told.size() > kToldMax) fail("more titles than the prompt takes");
    shown = std::move(ids);  // the talk's view of the last turn's ends here
  }
  return 0;
}
