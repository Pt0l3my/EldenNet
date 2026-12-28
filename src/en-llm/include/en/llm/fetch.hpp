#pragma once
// A published file fetched whole onto the disk, once, because the player pressed for it: the bigger search model (O284;
// proposal 0023 R7). Its size and its sum are known beforehand, so it doesn't matter which host the publisher's address
// sends us on to: what comes is that file or is thrown away.
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

#include "en/llm/transport.hpp"

namespace en::llm {

struct FetchAsk {
  std::string url;          // https; http for a server on this PC alone, as the tests have it
  std::uint64_t size = 0;   // the file's, to the byte
  std::filesystem::path to;  // what has come stands beside it as <to>.part until all is there, and is gone on with
  // Whether the whole part is the file that was meant: its sum. Asked once, at the end.
  std::function<bool(const std::filesystem::path&)> right;
  std::chrono::milliseconds idle{30'000};  // so long without a byte, and the connection counts as lost
  std::chrono::milliseconds pause{2'000};  // before it is asked again, twice as long each time
  int tries = 5;                           // lost connections in a row, with nothing come in between
};

enum class FetchEnd : std::uint8_t {
  Here,          // it stands at `to`
  Stopped,       // the caller said so; what came stays for the next time
  NoConnection,  // the server can't be reached, or was lost again and again; what came stays
  Busy,          // the server says that it has too much to do (429, 5xx); what came stays
  Refused,       // it hasn't got the file, or sent us to an address that isn't safe
  NotIt,         // what came isn't that file, and is gone
  NoRoom,        // the disk has no room for it, or can't be written to
};

// Fetches the file on the caller's thread, which it keeps until it ends. `go_on` is told the bytes that are there, some
// times a second; false stops the fetch. Nothing is sent but the question for the file.
[[nodiscard]] FetchEnd fetch_file(const FetchAsk& ask, TransportFactory& net,
                                  const std::function<bool(std::uint64_t)>& go_on);

// Where a server's answer sends us on to from `from`: the whole address, or nothing when we don't follow it, since it
// isn't https (or, from a server on this PC, on this PC too). For the tests.
[[nodiscard]] std::string sent_on(const std::string& from, const std::string& location);

}  // namespace en::llm
