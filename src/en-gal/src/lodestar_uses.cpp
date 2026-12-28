// Which of the image's functions use the places of one object together (lodestar.hpp's uses()): the functions that read
// and write the compass's switch, which the game sets in every frame (rounds 69 and 70). Numbers alone come out of it:
// places, lengths, the object's offsets, and whether each is read or written; no instruction and no byte of one.
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "code.hpp"
#include "en/gal/image_bytes.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/x86.hpp"

namespace en::gal::lodestar {
namespace {

using x86::Encoding;

// What an instruction does with its operand in memory, from the documented opcode maps; and of how many bytes.
struct Does {
  Use::How how = Use::Reads;
  std::uint8_t size = 0;
};
Does does(const x86::Instruction& i) {
  const std::uint8_t whole = i.wide ? 8 : i.opsize ? 2 : 4, op = i.opcode, digit = i.modrm >> 3 & 7;
  if (i.map == 0) {
    const auto by = [&](bool bytes) { return bytes ? std::uint8_t{1} : whole; };
    if (op < 0x40) {  // the eight kinds of sum and compare: to memory, to memory, from it, from it
      const bool to = (op & 7) < 2, compare = op >> 3 == 7;
      return {to && !compare ? Use::Changes : Use::Reads, by((op & 1) == 0)};
    }
    switch (op) {
      case 0x63: return {Use::Reads, 4};
      case 0x80: case 0x81: case 0x83: return {digit == 7 ? Use::Reads : Use::Changes, by(op == 0x80)};
      case 0x84: case 0x85: return {Use::Reads, by(op == 0x84)};
      case 0x86: case 0x87: return {Use::Changes, by(op == 0x86)};
      case 0x88: case 0x89: case 0xC6: case 0xC7: return {Use::Writes, by((op & 1) == 0)};
      case 0x8A: case 0x8B: return {Use::Reads, by(op == 0x8A)};
      case 0x8D: return {Use::Address, 0};
      case 0xF6: case 0xF7: return {digit == 2 || digit == 3 ? Use::Changes : Use::Reads, by(op == 0xF6)};
      case 0xFE: case 0xFF: return digit < 2 ? Does{Use::Changes, by(op == 0xFE)} : Does{Use::Reads, 8};
      default: return {Use::Reads, 0};
    }
  }
  if (i.map != 1) return {Use::Reads, 0};
  if (op >= 0x90 && op <= 0x9F && i.encoding == Encoding::Legacy) return {Use::Writes, 1};
  if (op >= 0x40 && op <= 0x4F) return {Use::Reads, whole};
  // (The one- and two-number moves say so by a prefix; VEX and EVEX hold it elsewhere, and their size is not told.)
  const std::uint8_t moved = i.encoding != Encoding::Legacy ? 0 : i.rep == 0xF3 ? 4 : i.rep == 0xF2 ? 8 : 16;
  switch (op) {
    case 0x11: case 0x29: case 0x2B: case 0xE7: return {Use::Writes, moved};
    case 0x13: case 0x17: case 0xD6: return {Use::Writes, 8};
    case 0x7E: return i.rep == 0xF3 ? Does{Use::Reads, 8} : Does{Use::Writes, whole};
    case 0x7F: return {Use::Writes, 16};
    case 0xC3: return {Use::Writes, whole};
    case 0xB0: case 0xC0: return {Use::Changes, 1};
    case 0xAB: case 0xB1: case 0xB3: case 0xBB: case 0xC1: return {Use::Changes, whole};
    case 0xBA: return {digit > 4 ? Use::Changes : Use::Reads, whole};
    case 0xB6: case 0xBE: return {Use::Reads, 1};
    case 0xB7: case 0xBF: return {Use::Reads, 2};
    case 0x10: case 0x28: case 0x2E: case 0x2F: case 0x58: case 0x59: case 0x5C: case 0x5E: return {Use::Reads, moved};
    default: return {Use::Reads, 0};
  }
}

// The register an operand in memory is counted from, and how far: nothing for one that is no register and a number.
std::optional<std::pair<std::uint8_t, std::int32_t>> place_in(const x86::Instruction& i,
                                                              std::span<const std::byte> bytes) {
  if (!i.has_modrm || i.mod() == 3 || i.mod() == 0 || i.rip_relative) return std::nullopt;
  if (i.encoding != Encoding::Legacy) return std::nullopt;
  if (i.has_sib && (i.sib >> 3 & 7) != 4) return std::nullopt;  // an index beside it
  const std::uint8_t base = i.has_sib ? static_cast<std::uint8_t>((i.sib & 7) | ((i.rex & 1) != 0 ? 8 : 0)) : i.rm();
  const auto far_from = x86::displacement(i, bytes);
  if (!far_from || base == 4) return std::nullopt;  // (4: the stack's)
  return std::pair(base, static_cast<std::int32_t>(*far_from));
}

const RuntimeFunction* function_at(const ImageInfo& image, std::uint32_t rva) {
  const auto it = std::upper_bound(image.functions.begin(), image.functions.end(), rva,
                                   [](std::uint32_t r, const RuntimeFunction& f) { return r < f.begin; });
  return it == image.functions.begin() || rva >= (it - 1)->end ? nullptr : &*(it - 1);
}

}  // namespace

UsesFound uses(const ImageInfo& image, const ByteSource& source, std::string_view section,
               std::span<const std::uint32_t> offsets) {
  UsesFound out;
  const ImageBytes img(image, source);
  const SectionCopy* text = img.named(section);
  if (text == nullptr || text->bytes.size() < 8 || offsets.empty()) return out;
  const std::size_t size = text->bytes.size();
  const auto word = [&](std::size_t p) {
    std::uint32_t v = 0;
    std::memcpy(&v, text->bytes.data() + p, 4);
    return v;
  };
  const auto asked = [&](std::uint32_t offset) { return std::find(offsets.begin(), offsets.end(), offset) != offsets.end(); };
  const auto [first, last] = std::minmax_element(offsets.begin(), offsets.end());
  const std::uint32_t from = *first < kBeside ? 0 : *first - kBeside, to = *last + kBeside;

  // Functions that hold one of the offsets at least, or a place's address (8D) beside them: only of them is it asked
  // what they do.
  std::set<const RuntimeFunction*> holds;
  for (std::size_t p = 3; p + 4 <= size; ++p) {
    const std::uint32_t v = word(p);
    if (v < from || v > to) continue;
    if (!asked(v) && text->bytes[p - 2] != std::byte{0x8D} && text->bytes[p - 3] != std::byte{0x8D}) continue;
    const RuntimeFunction* f = function_at(image, static_cast<std::uint32_t>(text->rva + p));
    if (f != nullptr) holds.insert(f);
  }
  using One = std::tuple<std::uint32_t, std::uint8_t, std::uint8_t>;
  std::array<std::vector<Function>, Function::kKinds> found;
  for (const RuntimeFunction* f : holds) {
    // By register: which offsets it is counted to, and how.
    std::map<std::uint8_t, std::set<One>> by;
    for (const code::Decoded& d : code::decode_range(image, *text, f->begin, f->end)) {
      const auto place = place_in(d.insn, code::bytes_of(*text, d));
      if (!place || place->second < 0) continue;
      const Does what = does(d.insn);
      by[place->first].emplace(static_cast<std::uint32_t>(place->second), what.how, what.size);
    }
    // The registers that lead to the object: those counted to one of the offsets at least, or to a part beside them.
    std::set<std::uint32_t> seen;
    std::set<One> all;
    bool sets = false, part = false;
    for (const auto& [reg, places] : by) {
      bool leads = false;
      for (const auto& [offset, how, bytes] : places) {
        const bool address = how == Use::Address && offset >= from && offset <= *last;
        leads = leads || asked(offset) || address;
        part = part || address;
        if (!asked(offset)) continue;
        seen.insert(offset);
        sets = sets || how == Use::Writes || how == Use::Changes;
      }
      if (leads) all.insert(places.begin(), places.end());
    }
    Function one;
    if (seen.size() >= std::min<std::size_t>(2, offsets.size())) one.kind = Function::Together;
    else if (sets) one.kind = Function::Sets;
    else if (part) one.kind = Function::Part;
    else continue;
    ++out.met[one.kind];
    if (found[one.kind].size() >= kMaxUsers) continue;
    one.at = f->begin;
    one.length = f->length();
    one.fragment = is_fragment(image, source, *f).value_or(true);
    for (const auto& [offset, how, bytes] : all) {
      if (one.kind != Function::Together && (offset < from || offset > to)) continue;
      if (one.uses.size() < kMaxUsesOf) one.uses.push_back({offset, static_cast<Use::How>(how), bytes});
      else ++one.more;
    }
    found[one.kind].push_back(std::move(one));
  }
  for (std::vector<Function>& kind : found) {
    std::sort(kind.begin(), kind.end(), [](const Function& a, const Function& b) { return a.at < b.at; });
    std::move(kind.begin(), kind.end(), std::back_inserter(out.functions));
  }
  // Who calls them, by a call or a jump with a relative target.
  std::unordered_map<std::uint32_t, Function*> begins;
  for (Function& f : out.functions) begins.emplace(f.at, &f);
  for (std::size_t p = 0; p + 5 <= size && !begins.empty(); ++p) {
    const auto op = std::to_integer<std::uint8_t>(text->bytes[p]);
    if (op != 0xE8 && op != 0xE9) continue;
    const auto it = begins.find(static_cast<std::uint32_t>(text->rva + p + 5 + word(p + 1)));
    if (it == begins.end()) continue;
    const auto here = static_cast<std::uint32_t>(text->rva + p);
    const RuntimeFunction* caller = function_at(image, here);
    // (Not where the bytes stand within another instruction.)
    if (caller == nullptr || !code::decode_to(image, *text, here)) continue;
    Function& f = *it->second;
    ++f.calls;
    const bool told = std::find(f.callers.begin(), f.callers.end(), caller->begin) != f.callers.end();
    if (!told && f.callers.size() < kMaxCallers) f.callers.push_back(caller->begin);
  }
  return out;
}

}  // namespace en::gal::lodestar
