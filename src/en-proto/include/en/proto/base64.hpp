#pragma once
// Base64 (RFC 4648 §4, with padding): a picture's bytes in JSON and in a data URL (proposal 0011, O214).
#include <optional>
#include <string>
#include <string_view>

namespace en::proto {

std::string base64_encode(std::string_view bytes);

// The bytes, or nothing when the text is not canonical padded base64 (a stray character, a wrong length, padding in
// the middle or bits set past the end).
std::optional<std::string> base64_decode(std::string_view text);

}  // namespace en::proto
