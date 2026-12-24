#pragma once
// AI › Payloads (PAGES §4.6.2; O183 to O187; proposal 0007 §9): the calls the model calls' record keeps, as one
// compact list, a line each, and the call a player opens in it: its requests exactly as they were sent and its answers
// exactly as they came, below its line (GraceUI 0.2.149's row_detail; the owner's word of 2026-12-22), in both views
// and with no gate. The DLL keeps the payloads (en-shell's payloads.hpp) and hands them over in the facts (en-proto's
// PayloadsView).
//
// - `payloads`: the table, {columns, rows}, a row per call the record keeps (CallsView; O239), newest first, keyed by
//   the record's row id as words: what the call was for with its job as a chip and how it ended as a dot, the speaker as
//   shown, the model as the configuration names it (a model list has none: its provider), its first words, its total,
//   its tokens, how it ended and when it was sent. A figure the record hasn't is left out. Colour says nothing its words don't: a job's chip has its own, how it ended
//   and the times a player waits on (System › Traces' rule: a reply's first words, a quick answer's whole) are moss,
//   ember or rot. No text of the call's.
// - `payload/<row>`: the opened call's, published only while watched, a document (GraceUI D251's, its document.h):
//   "Sent" (each request's settings as the body carried them, then each message, its role a heading and its text in
//   code blocks, line breaks kept), and beside it, where there is the width, "Received" (the whole answer and the
//   reasoning in code blocks, then how it ended, its tokens and its times). A call with two requests shows each in
//   turn, labelled ("First request", "Regeneration"). Last, "What EldenNet made of it" (O239, from the record): the words
//   that reached the screen, where they are not the answer's own, and what the light check caught (O224), by what came of
//   each and its keys' short ids, never a word. A call with no payload kept (a model list's always) shows its figures
//   alone, a failure as its error class in words. Once the record no longer keeps the call, the member is a document of
//   one line, "This call is no longer kept." (a document block has no empty words of its own).
// - Invariant 1's one exception (PAGES §3, SP1; the owner's word, O183): the prompt and the whole answer, as sent and
//   as received, the Tarnished's name with them. The DLL masked each configured key's value (kKeyMask); here, as it is
//   published, each word shaped like a path is kPathMask, like a local address kAddressMask, and a SteamID64's shape
//   kSteamIdMask (PV5), visibly. Never a base URL, a server's own message or a header: none is in the facts. The topic
//   is private (GraceUI D274): its words are drawn in its blocks alone.
// - Within GraceUI's caps on a document (kDoc*, its document.h at the pinned build): past them a block is left out
//   silently, and a whole document past kDocBytesMax is not drawn at all. So a text is split into code blocks of at
//   most kPayloadCodeMax bytes (at a line break where one is near), and the member is kept within kPayloadDocMax: the
//   messages are cut first, the longest first, then the reasoning, then the answer, each at a character's start and
//   down to kPayloadKeepFloor before the next kind is cut, and each cut says in a line of its own how many bytes it
//   left out. The keeper still holds the whole of each (en-proto's bounds); only the page's view is cut.
#include <cstddef>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "en/proto/calls.hpp"
#include "en/proto/payloads.hpp"

namespace en::overlay {

inline constexpr std::string_view kPayloadsTopic = "payloads";  // the list
inline constexpr std::string_view kPayloadFamily = "payload";   // each call's payload: payload/<row>

// GraceUI's caps on a document member (its document.h and web/src/model/document.ts, which measure alike).
inline constexpr std::size_t kDocBytesMax = 64 * 1024;  // the member's JSON as published; past it nothing is drawn
inline constexpr std::size_t kDocBlocksMax = 400;       // blocks drawn; those after are left out
inline constexpr std::size_t kDocCodeMax = 16 * 1024;   // a code block's bytes (never empty); past it, left out
inline constexpr std::size_t kDocTextMax = 2000;        // a paragraph's, a note's or a list item's characters
inline constexpr std::size_t kDocHeadingMax = 120;      // a heading's characters, and the title's
inline constexpr std::size_t kDocItemsMax = 100;        // a list's items

// A payload's member within them, with margins.
inline constexpr std::size_t kPayloadDocMax = kDocBytesMax - 4 * 1024;  // 60 KiB of published JSON
inline constexpr std::size_t kPayloadBlocksMax = kDocBlocksMax - 10;
inline constexpr std::size_t kPayloadCodeMax = kDocCodeMax - 1024;      // 15 KiB a code block
inline constexpr std::size_t kPayloadKeepFloor = 1024;                  // bytes a text keeps before the next is cut

// The list's body, from the calls' record; without one, the payloads' own words; an empty list without facts.
[[nodiscard]] nlohmann::json payloads_body(const proto::PayloadsView* view, const proto::CallsView* calls);
// A call's payload by its key (the row id as words), a document within kPayloadDocMax; its figures alone when no payload
// was kept; payload_gone() when the record no longer keeps it, or for a key that names no row.
[[nodiscard]] nlohmann::json payload_body(const proto::PayloadsView* view, const proto::CallsView* calls,
                                          std::string_view key);
// The document that stands for a call the record no longer keeps: "This call is no longer kept."
[[nodiscard]] nlohmann::json payload_gone();
// The row id a member's key names; 0 for anything but a row id's digits.
[[nodiscard]] std::uint64_t payload_row(std::string_view key) noexcept;
// A payload's text as it is published (PV5): each word shaped like a path kPathMask, like an IPv4 address kAddressMask
// (a URL's scheme among them), and a SteamID64's shape (17 digits from 7656119) kSteamIdMask; everything else, its
// spaces and line breaks, as it was. A word of one character is never a path.
[[nodiscard]] std::string payload_scrubbed(std::string_view text);

}  // namespace en::overlay
