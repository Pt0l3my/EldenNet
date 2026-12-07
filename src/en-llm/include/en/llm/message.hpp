#pragma once
// Chat messages as en-prompt hands them over (NPC §7.1's markers), with their cache marks. The types are en-proto's
// (llm.hpp), shared with the core; this header keeps their en-llm names and adds the reader of the tools' files.
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/llm.hpp"

namespace en::llm {

using en::proto::Message;
using en::proto::normalise;
using en::proto::Part;
using en::proto::picture_type;
using en::proto::Role;
using en::proto::to_string;

// Reads messages from JSON. Accepted shapes: an array of messages, or an object with a "messages" array. A message
// is {"role": "system" | "developer" | "user" | "assistant", "content": text or parts}, optionally with a mark for
// its end: "cache": "A" (any label), "cache": true, or "cache_break": true. Parts are {"text": ...} or
// {"type": "text", "text": ...}, each optionally marked the same way or with an OpenAI-style "cache_control", and
// they join exactly. A user message may also hold a picture as OpenAI's image part, {"type": "image_url",
// "image_url": {"url": "data:image/jpeg;base64,..."}} (or the URL alone), JPEG or PNG inline; a URL elsewhere is
// refused, since EldenNet sends its pictures inline and fetches nothing (proposal 0011). en-prompt's own form (render-prompt --json) also has "parts": [{"text", "cache"}], which then
// hold the message and its marks, and must join to its "content".
// Throws std::invalid_argument naming the message index; it never quotes the content.
std::vector<Message> parse_messages(const nlohmann::json& document);

// A request's pictures (proposal 0011, O214): only in user messages of a request named on the `vision` slot, JPEG or
// PNG, at most four (OmniSight's item views were four) of at most 4 MiB each (GraceUI's longest side, 2,048 px, at its
// JPEG quality, is well under it), so that the dialogue model never sees a picture (0011 §1). The service refuses a
// request that breaks the rule as Invalid, and the client throws std::invalid_argument for one.
inline constexpr std::size_t kMaxPictures = 4;
inline constexpr std::size_t kMaxPictureBytes = std::size_t{4} << 20;

// What breaks that rule in the request, in words that quote nothing of it; empty when it keeps the rule.
std::string picture_problem(const en::proto::ChatRequest& request);

}  // namespace en::llm
