#pragma once
// The bigger search model, the player's choice (O284; proposal 0023 R7): Bekko Embedding v1 a25m, a ModernBERT net, out
// of the one file its author publishes for it (GGUF, one byte a number, the word list inside).
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "en/recall/model.hpp"
#include "kernels.hpp"

namespace en::recall {

// Bytes of the file from a place on, into `to`; false when they can't be had. Any thread may ask, one at a time or
// together.
using Rows = std::function<bool(std::uint64_t from, std::span<char> to)>;

// The net, which is to be called `name`, out of the file's `bytes`, which it needs no longer afterwards: three quarters
// of them are the numbers of 256,000 pieces of every language, and those of the few pieces a text has are read through
// `rows` when it comes.
[[nodiscard]] proto::Expected<std::shared_ptr<const Model>, std::string> open_modern(std::string_view bytes, Rows rows,
                                                                                    const Kernels& kernels,
                                                                                    std::string name);

}  // namespace en::recall
