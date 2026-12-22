#pragma once
// The overrides folder read again while the game runs (ARCH §11.6; DESIGN §11.4): its files checked and made into the
// content's parts away from the core, which takes them between two steps (Core::take_content). Pure (ARCH §2.3): the
// shell reads the files, on its watcher's thread, and calls this there.
//
// - **A file of the player's own stands alone** (a layer, a character of theirs, their own bio; profile.hpp). One that
//   holds an error as it stands now keeps the version that loaded last, so a slip of the pen never takes a character
//   back to how they shipped; one with no such version is refused alone, as at the start.
// - **Any other file refuses the whole load**, as at the start: no parts, and the core keeps the content it has.
#include <map>
#include <span>
#include <string>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/content_parts.hpp"
#include "en/core/profile.hpp"

namespace en::core {

struct ContentAgain {
  std::vector<ContentFile> files;  // the shipped ones, then the folder's, as read
  std::vector<LayerFinding> held;  // what is wrong with each file kept at the version before (record_load's)
  proto::Expected<ContentParts, std::vector<ContentError>> parts;
};

// The version of each of the player's own files that loaded last: one of these lives as long as the folder is watched.
class LastLoaded {
 public:
  // `files` as the content in use was loaded from; nothing is checked until a file of them is needed.
  explicit LastLoaded(std::span<const ContentFile> files);
  // The parts of `files` (the shipped ones, then the folder's), each file of the player's that is refused now at the
  // version before, where that one loads. The versions kept move on only when the parts are made.
  [[nodiscard]] ContentAgain make(std::vector<ContentFile> files, Realm realm);
  // A file of the player's that was checked before it was written (the profile editor's): it is not checked again.
  void checked(const std::string& path, std::string text);

 private:
  struct Version {
    std::string text;
    bool checked = false;  // known to load; one read at the start may have been refused then
  };
  std::map<std::string, Version> versions_;  // by path
};

// Whether two sets of files hold the same overrides, in whatever order the folder gave them.
[[nodiscard]] bool same_overrides(std::span<const ContentFile> a, std::span<const ContentFile> b);

}  // namespace en::core
