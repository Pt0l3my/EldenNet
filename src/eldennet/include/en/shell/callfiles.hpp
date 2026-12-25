#pragma once
// The model calls' two files (O240; PAGES §4.9's PV4), as SkyrimNet keeps them: every request as it went out goes into
// requests.log and every answer as it came back into replies.log, beside EldenNet's own log, on the player's PC. This is
// the text of one entry, portable and tested on Linux; the log's thread writes it (win/logger.cpp), and ai.cpp feeds it
// from the same bodies and events as AI › Payloads (payloads.hpp).
//
// - **An entry** is a header, `[date time] ` by the PC's own clock, and one JSON object over as many lines as it takes:
//   first EldenNet's version (the build's label, as the owner asked on 2026-12-25: an entry says by itself which test it
//   is from), what the two files are paired and read by (the request's id, the attempt, the log's own `t`, what the call
//   was for, who spoke as the pages show them, the provider), then the request's body, or the answer with its reasoning, its
//   finish reason, its tokens, its times and each attempt's error in class. Whole, never cut: the page's bounds are not
//   these files'.
// - **Masked** as on the page (PV5): each configured key's value by the DLL's scrub, a model id shaped like a path, and
//   every word shaped like a path, a local address or a SteamID. Never a header, a base URL or a server's own message:
//   none is taken. The Tarnished's name stays where a message holds it, as on the page. The game's own lines that a prompt
//   carries (proposal 0017) are left out, where the page shows them: the files are for sharing.
// - **They go nowhere by themselves**: no report, page or stream reads them. Each start of the game begins them anew and
//   keeps the last time's beside them (<name>.1.log), one file past kCallFileBytes is moved aside likewise, and a forget
//   deletes them all, for what they hold can't be told apart by person.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "en/core/calls.hpp"
#include "en/proto/llm.hpp"

namespace en::shell {

enum class CallFile : std::uint8_t { Requests, Replies };
inline constexpr std::array<std::string_view, 2> kCallFileNames = {"requests", "replies"};  // each `.log`
inline constexpr std::uint64_t kCallFileBytes = 32u << 20;    // one file's size before it is moved aside
inline constexpr std::size_t kCallFileWaiting = 16u << 20;    // bytes waiting for the log's thread; past it, left out

// What stands in requests.log for the game's own lines that a prompt carries, to be told in the person's own words
// (proposal 0017): the files are for sharing, and hold no text of the game's.
inline constexpr std::string_view kGameLinesLeftOut = "[a line of the game's own, left out]";

// Takes each configured key's value out of a text (the DLL's).
using CallScrub = std::function<std::string(std::string_view)>;

// The entry of one attempt's body, as en-llm's SentBody gives it: `version` the build's label, `when` the PC's date and
// time, `at_ms` the log's `t`.
[[nodiscard]] std::string request_entry(const core::CallRecord& calls, const CallScrub& scrub, std::string_view version,
                                        std::string_view when, std::uint64_t at_ms, proto::RequestId id, std::size_t attempt,
                                        const proto::AttemptInfo& info, std::string_view body);

// The entry of a request's end, chat or decision call; empty for every other event.
[[nodiscard]] std::string reply_entry(const core::CallRecord& calls, const CallScrub& scrub, std::string_view version,
                                      std::string_view when, std::uint64_t at_ms, const proto::LlmEvent& e);

}  // namespace en::shell
