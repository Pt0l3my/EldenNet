// en_fuzz_launcher_zip: the reader of the zip file a player drops on the launcher's Updates page (src/en-launcher's
// zip.hpp). The input is the file, whole: listed, and each file in it unpacked. The same bytes then go straight into the
// inflating, since a sum in the file would stop most of what a fuzzer changes there. A finding, besides an exception and
// any sanitizer report: a listing beyond its limits or with a name that isn't a plain one, a file that unpacks to another
// size than it was listed with, or more bytes handed on than allowed.
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>

#include "en/launcher/zip.hpp"

namespace {

namespace zip = en::launcher::zip;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

constexpr zip::Limits kLimits{64, std::uint64_t{1} << 20};

// A file that lies in memory alone, by its path.
struct Held {
  int fd = memfd_create("en_fuzz_launcher_zip", 0);
  std::string path = "/proc/self/fd/" + std::to_string(fd);

  void fill(const std::uint8_t* data, std::size_t size) const {
    if (fd < 0 || ftruncate(fd, 0) != 0 || pwrite(fd, data, size, 0) != static_cast<ssize_t>(size)) std::abort();
  }
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  static const Held held;
  held.fill(data, size);
  const zip::Listing all = zip::list(held.path, kLimits);
  if (all.fault != zip::Fault::None && !all.entries.empty()) fail("a refused file with a listing");
  if (all.entries.size() > kLimits.files) fail("more files than allowed");
  std::uint64_t bytes = 0;
  for (const zip::Entry& e : all.entries) {
    bytes += e.size;
    std::string name = e.name;
    if (e.folder && name.ends_with('/')) name.pop_back();
    if (!zip::plain_name(name)) fail("a name that isn't a plain one");
    if (e.folder) continue;
    std::uint64_t got = 0;
    const zip::Fault f = zip::unpack(held.path, e, [&](std::span<const std::uint8_t> piece) {
      got += piece.size();
      return true;
    });
    if (got > e.size || (f == zip::Fault::None && got != e.size)) fail("a file of another size than listed");
  }
  if (bytes > kLimits.bytes) fail("more bytes than allowed");

  std::size_t at = 0;
  std::uint64_t handed = 0;
  const auto more = [&](std::span<std::uint8_t> to) {
    const std::size_t n = std::min(to.size(), size - at);
    if (n != 0) std::memcpy(to.data(), data + at, n);
    at += n;
    return n;
  };
  (void)zip::inflate(more, [&](std::span<const std::uint8_t> piece) {
    handed += piece.size();
    return true;
  }, kLimits.bytes);
  if (handed > kLimits.bytes) fail("more bytes handed on than allowed");
  return 0;
}
