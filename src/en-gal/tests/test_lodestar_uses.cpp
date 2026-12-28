// The functions that use certain places of one object together (lodestar.hpp's uses()), over a made-up image of a few
// functions of our own, in the bytes that the architecture's manual gives for them.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "en/gal/lodestar.hpp"

namespace {

using en::gal::lodestar::Use;
using en::gal::lodestar::UsesFound;

struct Image {
  static constexpr std::uint32_t kText = 0x1000;
  std::vector<std::byte> bytes = std::vector<std::byte>(0x3000, std::byte{0xCC});
  en::gal::ImageInfo info;
  std::uint32_t at = kText;
  Image() {
    info.layout = en::gal::ImageLayout::Memory;
    info.size_of_image = 0x3000;
    en::gal::Section text;
    text.name = ".text";
    text.rva = kText;
    text.virtual_size = 0x1000;
    text.characteristics = en::gal::kSectionExecute;
    info.sections.push_back(text);
  }
  // A function of these bytes, sixteen bytes after the one before at least; where it begins.
  std::uint32_t function(std::initializer_list<int> code) {
    const std::uint32_t begin = at;
    for (const int b : code) bytes[at++] = static_cast<std::byte>(b);
    info.functions.push_back({begin, at, 0});
    at = (at + 31) & ~15u;
    return begin;
  }
  void call(std::uint32_t from, std::uint32_t to) {  // the four bytes after an E8 at `from`
    const std::uint32_t by = to - (from + 5);
    std::memcpy(bytes.data() + from + 1, &by, 4);
  }
  [[nodiscard]] UsesFound uses(std::vector<std::uint32_t> offsets) const {
    return en::gal::lodestar::uses(info, en::gal::SpanSource(bytes), ".text", offsets);
  }
};

}  // namespace

TEST_CASE("the uses of an object's places: the functions that reach two of them, what they do there, and who calls them") {
  Image g;
  // mov al,[rcx+1068h]; mov [rcx+1070h],al; mov [rcx+78h],edx; movss [rcx+1074h],xmm0; mov rax,[rdx+10h]; ret
  const std::uint32_t sets = g.function({0x8A, 0x81, 0x68, 0x10, 0, 0, 0x88, 0x81, 0x70, 0x10, 0, 0, 0x89, 0x51, 0x78, 0xF3, 0x0F, 0x11, 0x81,
                                         0x74, 0x10, 0, 0, 0x48, 0x8B, 0x42, 0x10, 0xC3});
  // cmp byte [r9+1070h],0; movss xmm1,[r9+1074h]; lea r8,[r9+1078h]; add dword [r9+20h],1; ret
  const std::uint32_t reads = g.function({0x41, 0x80, 0xB9, 0x70, 0x10, 0, 0, 0, 0xF3, 0x41, 0x0F, 0x10, 0x89, 0x74, 0x10, 0, 0,
                                          0x4D, 0x8D, 0x81, 0x78, 0x10, 0, 0, 0x41, 0x83, 0x41, 0x20, 0x01, 0xC3});
  // One of the places alone; and two of them as numbers, not as places.
  (void)g.function({0x8A, 0x81, 0x70, 0x10, 0, 0, 0xC3});
  (void)g.function({0xB8, 0x70, 0x10, 0, 0, 0xB9, 0x74, 0x10, 0, 0, 0xC3});
  // From the stack, and with an index beside: no object's places.
  (void)g.function({0x8B, 0x84, 0x24, 0x70, 0x10, 0, 0, 0x8B, 0x84, 0x24, 0x74, 0x10, 0, 0, 0xC3});
  (void)g.function({0x8B, 0x84, 0x91, 0x70, 0x10, 0, 0, 0x8B, 0x84, 0x91, 0x74, 0x10, 0, 0, 0xC3});
  const std::uint32_t calls = g.function({0x90, 0xE8, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0xC3});
  g.call(calls + 1, sets);
  g.call(calls + 6, sets);
  g.call(calls + 11, reads);
  // The bytes of a call within another instruction (mov eax, E8 ..: no call).
  const std::uint32_t none = g.function({0x48, 0xB8, 0, 0xE8, 0, 0, 0, 0, 0, 0, 0xC3});
  g.call(none + 3, sets);

  const UsesFound f = g.uses({0x1068, 0x1070, 0x1074});
  CHECK(f.met == 2);
  REQUIRE(f.functions.size() == 2);
  CHECK(f.functions[0].at == sets);
  CHECK(f.functions[0].length == 28);
  CHECK(f.functions[0].uses == std::vector<Use>{{0x78, Use::Writes, 4}, {0x1068, Use::Reads, 1}, {0x1070, Use::Writes, 1}, {0x1074, Use::Writes, 4}});
  CHECK(f.functions[0].calls == 2);
  CHECK(f.functions[0].callers == std::vector<std::uint32_t>{calls});
  CHECK(f.functions[1].at == reads);
  CHECK(f.functions[1].uses == std::vector<Use>{{0x20, Use::Changes, 4}, {0x1070, Use::Reads, 1}, {0x1074, Use::Reads, 4}, {0x1078, Use::Address, 0}});
  CHECK(f.functions[1].calls == 1);
  // One place asked for: every function that reaches it.
  CHECK(g.uses({0x1070}).met == 3);
  CHECK(g.uses({0x2000, 0x2004}).met == 0);
  CHECK(g.uses({}).functions.empty());
}

TEST_CASE("the uses of an object's places: more functions than there is room for are counted, and so are more places") {
  Image g;
  std::vector<std::uint32_t> all;
  for (std::size_t k = 0; k < en::gal::lodestar::kMaxUsers + 3; ++k) {
    all.push_back(g.function({0x8A, 0x81, 0x68, 0x10, 0, 0, 0x8A, 0x81, 0x70, 0x10, 0, 0, 0xC3}));
  }
  UsesFound f = g.uses({0x1068, 0x1070});
  CHECK(f.met == all.size());
  REQUIRE(f.functions.size() == en::gal::lodestar::kMaxUsers);
  CHECK(f.functions.back().at == all[en::gal::lodestar::kMaxUsers - 1]);
  Image h;
  const std::uint32_t begin = h.at;
  for (int k = 0; k < 70; ++k) {  // mov eax,[rcx+k]
    for (const int b : {0x8B, 0x41, k}) h.bytes[h.at++] = static_cast<std::byte>(b);
  }
  const auto from = h.function({0x8A, 0x81, 0x68, 0x10, 0, 0, 0x8A, 0x81, 0x70, 0x10, 0, 0, 0xC3});
  h.info.functions.back().begin = begin;
  f = h.uses({0x1068, 0x1070});
  REQUIRE(f.functions.size() == 1);
  CHECK(f.functions[0].at == begin);
  CHECK(from > begin);
  CHECK(f.functions[0].uses.size() == en::gal::lodestar::kMaxUsesOf);
  CHECK(f.functions[0].more == 72 - en::gal::lodestar::kMaxUsesOf);
}
