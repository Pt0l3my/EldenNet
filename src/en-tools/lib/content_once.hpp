// The content's parts made once for each set of files in a process (en/core/content_parts.hpp). The eval's sets are
// made of hundreds of short runs, each with a core of its own over the same files, and making the parts was nearly all
// of a run's time. The parts are values a core copies as it takes them, so no run can change another's.
#pragma once

#include <memory>
#include <span>
#include <vector>

#include "en/core/content_parts.hpp"

namespace en::tools {

// The parts of these files for the realm: the ones made before for the same files (their paths, origins and texts), or
// made now; the last few sets are kept. Null when the files do not load, `errors` then saying why; a set that fails is
// not kept.
[[nodiscard]] std::shared_ptr<const core::ContentParts> content_once(std::span<const core::ContentFile> files,
                                                                     core::Realm realm,
                                                                     std::vector<core::ContentError>& errors);

}  // namespace en::tools
