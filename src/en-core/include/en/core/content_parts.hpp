// The content's parts, made whole from the files alone (ARCH §2.3): the pack read and checked, its prompts and lexicon,
// the player's layers merged, quest and world awareness, who may speak, the own-initiative triggers, and every warning.
// Making them is nearly all of a load's time. They hold values and shared read-only parts, and nothing of a core, so
// one set, made once, may be copied into any number of cores (Core::take_content): each keeps its own from then on.
// The game's shell loads by Core::load_content, which makes a set and takes it; the eval keeps the sets it has made.
#pragma once

#include <span>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/triggers.hpp"
#include "en/core/who.hpp"

namespace en::core {

struct ContentParts {
  ContentPack pack;  // the player's layers merged into their personas
  SpeechContent speech;
  Knowledge knowledge;
  Identity identity;  // of no generation yet: the core that takes it gives it one
  Triggers triggers;
  std::vector<LayerFinding> layer_findings;
  // disable.toml's, then block 2's, then who.hpp's, then the player's layers', then knowledge's notes.
  std::vector<ContentError> warnings;
  Realm realm = Realm::Game;
};

// The files' parts for the realm, or their errors: any one refuses the whole pack.
[[nodiscard]] proto::Expected<ContentParts, std::vector<ContentError>> make_content(std::span<const ContentFile> files,
                                                                                   Realm realm);

}  // namespace en::core
