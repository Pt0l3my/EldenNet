// SPDX-License-Identifier: MIT
#pragma once
// The Encyclopedia's page data (proposal 0015 §5; O234; PAGES §4.6): the list of a journey's records and each record's
// document, from the core's proto::Book (book.hpp), in the reader's words.
//
// - **The list** is `encyclopedia/<journey>`: a row a record, in the order of the kinds, with what the search looks at
//   (`words`, the open lines alone) and the two filters' lists. **A record** is `encyclopedia.record/<journey>.<number>`,
//   a document as Docs has them (GraceUI D251). A row's id, a link's `doc` and the record's member are one key, and its
//   number is proto::book_number's: no address says the file's own word for a record (SP9).
// - **The whole book** is the player's own switch and no setting on a page: the command `encyclopedia.whole` with
//   {"on": bool}, its state on `encyclopedia.state`, kept as `[encyclopedia] whole` in settings.toml. With it off
//   nothing still to come is in either body, by count, title, filter, link or word (SP5, SP9): held here as well as in
//   the core, since the switch moves before the core's next book comes.
// - It only reads: nothing here asks a model or changes what anybody knows.
#include <cstdint>
#include <string_view>

#include <nlohmann/json.hpp>

#include "en/proto/book.hpp"

namespace en::overlay {

struct CharacterFacts;

inline constexpr std::string_view kBookFamily = "encyclopedia";
inline constexpr std::string_view kBookRecordFamily = "encyclopedia.record";
inline constexpr std::string_view kBookStateTopic = "encyclopedia.state";
inline constexpr std::string_view kBookWhole = "encyclopedia.whole";  // the command, and the key the DLL keeps

// A kind's words as the list's heading: "Places". Empty for a kind the content does not have.
[[nodiscard]] std::string_view book_kind_words(std::string_view kind) noexcept;
// What a list may be: a view takes it in one frame of 256 KB, and would show none of a longer one. tools/encyclopedia's
// check holds the shipped book well under this; a player's own additions may bring it over, and then the longest texts
// are searched by their beginnings alone, each cut at a word. No row is ever left out.
inline constexpr std::size_t kBookListBytes = 250 * 1024;
// The first GraceUI whose search asks for each typed word by itself, in any order (Grace, 2027-01-01). Before it the whole
// typed text has to stand in the row as one piece. As GRACEUI_VERSION_PACK packs it: 10, 10 and 12 bits.
inline constexpr std::uint32_t kSearchByWord = (0u << 22) | (2u << 12) | 200u;
// The list's body, and a record's document; an empty object for a record that is not there (absence is silent). With
// `by_word` (that search) a row's texts bring each of their words once, a fifth less for the whole list; no page shows them.
[[nodiscard]] nlohmann::json book_list_body(const proto::Book& book, std::uint16_t journey, bool whole,
                                            bool by_word = false);
// `characters`: whose rows a person's record may lead to; null leads to none.
[[nodiscard]] nlohmann::json book_record_body(const proto::Book& book, std::uint16_t journey, std::string_view number,
                                              bool whole, const CharacterFacts* characters);

// Whether `name` holds every word of `title`, in any case: "White Mask Oswin" says "Oswin". Two names of one person that
// do not agree so are two names, and no page puts them together (SP5).
[[nodiscard]] bool says_name(std::string_view name, std::string_view title);

}  // namespace en::overlay
