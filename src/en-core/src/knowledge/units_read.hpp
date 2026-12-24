#pragma once
// The reader of the knowledge files (units.hpp), for Knowledge::build. Internal to en-core.
#include <span>
#include <string>

#include "../content/schema.hpp"
#include "en/core/units.hpp"

namespace en::core {

// Reads every `knowledge/lore/*/*.toml` and `knowledge/npcs/*.toml` among the pack's other files: each file's schema
// and caps, ids unique and in agreement with their files, each level's spoiler at least its parent's, and every
// reference (`link`, `over`, `see`) resolved to an entry or a part, never a version. `regions` are regions.toml's keys
// (a place's subcategory is one; empty: unchecked). What needs the rest of the content (the NPC a file is for, `about`,
// a `news` item, the criteria) is Knowledge's to check. A personal file of one of `off` (the personas turned off) is
// left unread, as its persona file is. What could be read is returned whatever the errors.
[[nodiscard]] KnowledgeFiles read_knowledge_files(const ContentPack& pack, std::span<const std::string> regions,
                                                  std::span<const std::string> off, schema::Errors& errors);

// The encyclopedia's files, once the library is read: their schema, each record in its kind's file, ids and titles once
// each, themes of themes.toml's list, regions of regions.toml, and every entry and link resolved. What an author must also hold and a load can do without
// (links both ways, every entry in a record, `opens` as the lines say) is KN15's.
void read_book_files(const ContentPack& pack, std::span<const std::string> regions, schema::Errors& errors,
                     KnowledgeFiles& out);

}  // namespace en::core
