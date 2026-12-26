#pragma once
// A zip file made for the tests, with what each of its entries says of itself given by hand where a test wants a lie.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace en::launcher::test {

struct In {
  std::string name;
  std::string bytes;
  std::optional<std::string> packed{};  // the same, deflated; without it the bytes are stored
  std::uint32_t flags = 0;
  std::optional<std::uint32_t> method{};
  std::uint32_t unix_mode = 0;
};

inline std::uint32_t crc_of(const std::string& s) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (const char b : s) {
    c ^= static_cast<std::uint8_t>(b);
    for (int k = 0; k < 8; ++k) c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
  }
  return c ^ 0xFFFFFFFFu;
}

inline std::string zip_of(const std::vector<In>& files, const std::string& comment = {}) {
  std::string out;
  std::string list;
  const auto put = [](std::string& to, std::uint64_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) to += static_cast<char>(v >> (8 * i) & 0xFF);
  };
  for (const In& f : files) {
    const std::string& body = f.packed ? *f.packed : f.bytes;
    const std::size_t at = out.size();
    std::string shared;  // what the header before the file and its entry in the list have in common
    put(shared, 20, 2);
    put(shared, f.flags, 2);
    put(shared, f.method.value_or(f.packed ? 8 : 0), 2);
    put(shared, 0x5A215A21, 4);
    put(shared, crc_of(f.bytes), 4);
    put(shared, body.size(), 4);
    put(shared, f.bytes.size(), 4);
    put(shared, f.name.size(), 2);
    put(shared, 0, 2);
    out += "PK\x03\x04" + shared + f.name + body;
    list += "PK\x01\x02";
    put(list, f.unix_mode != 0 ? 0x0314 : 20, 2);
    list += shared;
    put(list, 0, 2);
    put(list, 0, 2);
    put(list, 0, 2);
    put(list, static_cast<std::uint64_t>(f.unix_mode) << 16, 4);
    put(list, at, 4);
    list += f.name;
  }
  const std::size_t at = out.size();
  out += list + "PK\x05\x06";
  put(out, 0, 4);
  put(out, files.size(), 2);
  put(out, files.size(), 2);
  put(out, list.size(), 4);
  put(out, at, 4);
  put(out, comment.size(), 2);
  return out + comment;
}

}  // namespace en::launcher::test
