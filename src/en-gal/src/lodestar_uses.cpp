// Which of the image's functions use the places of one object together (lodestar.hpp's uses()): the functions that read
// and write the compass's switch, which the game sets in every frame (rounds 69 and 70). Numbers alone come out of it:
// places, lengths, the object's offsets, and whether each is read or written; no instruction and no byte of one. And who
// sets a byte of a part of the object, where the functions are handed the part alone.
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

// Where the function begins that this one is a piece of, by the unwind information that is chained to another entry's;
// nothing for a whole one, or where the chain can't be read to its end.
std::optional<std::uint32_t> whole_of(const ImageBytes& img, const RuntimeFunction& piece) {
  RuntimeFunction f = piece;
  for (int steps = 0; steps < 16; ++steps) {
    std::uint32_t at = f.unwind & ~1u;
    if ((f.unwind & 1u) == 0) {
      const auto head = img.u32(f.unwind);
      if (!head) return std::nullopt;
      if (((*head & 0xFF) >> 3 & 4) == 0) return steps == 0 ? std::nullopt : std::optional(f.begin);
      const std::uint32_t codes = *head >> 16 & 0xFF;  // two bytes each, an even number of them
      at = f.unwind + 4 + (codes + 1) / 2 * 4;
    }
    const auto begin = img.u32(at), end = img.u32(at + 4), unwind = img.u32(at + 8);
    if (!begin || !end || !unwind || *begin >= *end) return std::nullopt;
    f = {*begin, *end, *unwind};
  }
  return std::nullopt;
}

// The search for who sets a byte of a part (lodestar.hpp's SettersFound).
class Setters {
 public:
  Setters(const ImageBytes& img, const SectionCopy& text, PartByte asked) : img_(img), text_(text), asked_(asked) {}

  SettersFound find() {
    const ImageInfo& image = img_.image();
    const std::size_t size = text_.bytes.size();
    // Who holds the part's place as a number: of them alone it is asked whether they take its address.
    std::set<std::uint32_t> holds;
    for (std::size_t p = 0; p + 4 <= size; ++p) {
      std::uint32_t v = 0;
      std::memcpy(&v, text_.bytes.data() + p, 4);
      if (v != asked_.part) continue;
      if (const auto* f = function_at(image, static_cast<std::uint32_t>(text_.rva + p))) holds.insert(f->begin);
    }
    for (const std::uint32_t at : holds) go_through({at, 0, 0, false, true});
    for (std::size_t k = 0; k < next_.size(); ++k) {
      ++out_.handed;
      const One one = next_[k];  // (a copy: the list grows while it is gone through)
      go_through(one);
    }
    std::sort(out_.setters.begin(), out_.setters.end(), [](const Setter& a, const Setter& b) { return a.at < b.at; });
    return std::move(out_);
  }

 private:
  static constexpr unsigned kFirst = 1u << 1;                // the register of a first argument
  static constexpr unsigned kKept = 0xF0E8;                  // those a call leaves as they are: 3, 5 to 7, 12 to 15
  struct One {
    std::uint32_t at = 0;
    std::uint8_t depth = 0;
    std::uint32_t from = 0;
    bool from_table = false;
    bool taker = false;  // it has the object, and may take the part's address; else it is handed the part
  };

  void hand(std::uint32_t to, const One& by, std::uint32_t from, bool from_table) {
    if (by.depth >= kMaxHands || !seen_.insert(to).second) return;
    if (next_.size() >= kMaxHanded) {
      ++out_.more;
      return;
    }
    next_.push_back({to, static_cast<std::uint8_t>(by.depth + 1), from, from_table, false});
  }

  // The functions that a table at the part's start holds, one after another, as far as they are functions.
  void table(std::uint32_t at, const One& by) {
    if (!tables_.insert(at).second) return;
    std::uint32_t n = 0;
    for (; n < kMaxInTable; ++n) {
      const auto va = img_.u64(at + n * 8);
      const auto to = va ? img_.rva_of(*va) : std::nullopt;
      if (!to || *to < text_.rva || *to - text_.rva >= text_.bytes.size()) break;
      hand(*to, by, at, true);
    }
    out_.tables += n != 0 ? 1 : 0;
  }

  // Where one without an entry of its own ends (the smallest have none): at a return or a jump away that no branch
  // before it leads past.
  std::uint32_t end_of(std::uint32_t at) const {
    const ImageInfo& image = img_.image();
    const auto after = std::upper_bound(image.functions.begin(), image.functions.end(), at,
                                        [](std::uint32_t r, const RuntimeFunction& f) { return r < f.begin; });
    std::uint32_t last = std::min(at + 0x200, static_cast<std::uint32_t>(text_.rva + text_.bytes.size()));
    if (after != image.functions.end()) last = std::min(last, after->begin);
    std::uint32_t furthest = at;
    for (const code::Decoded& d : code::decode_range(image, text_, at, last)) {
      if (d.insn.flow == x86::Flow::Branch || d.insn.flow == x86::Flow::Jump) {
        if (const auto to = code::branch_target(img_, text_, d); to && *to < last) furthest = std::max(furthest, *to);
      }
      const bool ends = d.insn.flow == x86::Flow::Return || d.insn.flow == x86::Flow::Jump ||
                        d.insn.flow == x86::Flow::JumpIndirect || d.insn.flow == x86::Flow::Trap;
      if (ends && d.end() > furthest) return d.end();
    }
    return last;
  }

  void go_through(const One& one) {
    const ImageInfo& image = img_.image();
    const RuntimeFunction* entry = function_at(image, one.at);
    if (entry != nullptr && entry->begin != one.at) return;  // into the middle of another: no function
    const std::uint32_t end = entry != nullptr ? entry->end : end_of(one.at);
    unsigned held = one.taker ? 0 : kFirst, ever = held;
    bool took = false;
    walk(one, one.at, end, held, ever, took);
    // The pieces of it that stand elsewhere: they are entered with what it has in the registers that calls leave alone.
    const std::uint32_t whole = entry != nullptr ? whole_of(img_, *entry).value_or(one.at) : one.at;
    if (whole == one.at) {
      for (const std::uint32_t piece : pieces_of(one.at)) {
        unsigned there = ever & (one.taker ? kKept : kKept | kFirst);
        if (there == 0) break;
        walk(one, piece, function_at(image, piece)->end, there, ever, took);
      }
    }
    if (one.taker && took) ++out_.takers;
  }

  // `held`: the registers that hold the part's address, a bit each; `ever`: those that did at any time.
  void walk(const One& one, std::uint32_t from, std::uint32_t end, unsigned held, unsigned& ever, bool& took) {
    std::map<std::uint8_t, std::uint32_t> named;  // registers that hold an address in the image, and which
    std::optional<Use::How> sets;
    for (const code::Decoded& d : code::decode_range(img_.image(), text_, from, end)) {
      const x86::Instruction& i = d.insn;
      const auto bytes = code::bytes_of(text_, d);
      const auto place = place_in(i, bytes);
      const auto has = [&](std::uint8_t reg) { return (held >> reg & 1) != 0; };
      if (place && has(place->first) && place->second == static_cast<std::int32_t>(asked_.byte)) {
        const Does what = does(i);
        if (what.size == 1 && (what.how == Use::Writes || what.how == Use::Changes)) sets = what.how;
      }
      const bool one_byte_map = i.map == 0 && i.encoding == Encoding::Legacy;
      // A table's address set at the part's start: [part], or [object + part's place].
      if (one_byte_map && i.opcode == 0x89 && i.wide && named.count(i.reg()) != 0) {
        const bool at_start = i.mod() == 0 && !i.has_sib && !i.rip_relative && has(i.rm());
        if (at_start || (one.taker && place && place->second == static_cast<std::int32_t>(asked_.part))) {
          took = took || one.taker;
          table(named[i.reg()], one);
        }
      }
      // What the instruction leaves in a register.
      const auto leaves = [&](std::uint8_t reg, bool part) {
        held = part ? held | 1u << reg : held & ~(1u << reg);
        ever |= held;
        named.erase(reg);
      };
      if (one_byte_map && i.opcode == 0x8D && i.has_modrm) {
        const bool part = one.taker && i.wide && place && place->second == static_cast<std::int32_t>(asked_.part);
        took = took || part;
        leaves(i.reg(), part);
        if (const auto to = code::rip_target(img_, text_, d); to) named[i.reg()] = *to;
      } else if (one_byte_map && i.opcode == 0x8B) {
        leaves(i.reg(), i.wide && i.mod() == 3 && has(i.rm()));
      } else if (one_byte_map && i.opcode == 0x89 && i.mod() == 3) {
        leaves(i.rm(), i.wide && has(i.reg()));
      } else if (one_byte_map && i.opcode == 0x81 && i.mod() == 3 && i.wide && (i.modrm >> 3 & 7) == 0) {
        const bool part = one.taker && x86::immediate(i, bytes) == std::optional<std::int64_t>(asked_.part);
        took = took || part;
        leaves(i.rm(), part);
      } else if (one_byte_map && (i.opcode == 0x63 || (i.opcode < 0x38 && (i.opcode & 7) == 3))) {
        leaves(i.reg(), false);  // read into it, or summed into it
      } else if (one_byte_map && i.opcode < 0x38 && (i.opcode & 7) == 1 && i.mod() == 3) {
        leaves(i.rm(), false);
      } else if (one_byte_map && i.opcode >= 0xB8 && i.opcode <= 0xBF) {
        leaves(i.opcode_reg(), false);
      } else if (i.map == 1 && i.encoding == Encoding::Legacy &&
                 (i.opcode == 0xB6 || i.opcode == 0xB7 || i.opcode == 0xBE || i.opcode == 0xBF)) {
        leaves(i.reg(), false);
      }
      if (i.flow == x86::Flow::Call || i.flow == x86::Flow::Jump) {
        const auto to = code::branch_target(img_, text_, d);
        const bool away = to && (*to < from || *to >= end);
        if (away && has(1)) hand(*to, one, one.at, one.from_table);
      } else if ((i.flow == x86::Flow::CallIndirect || i.flow == x86::Flow::JumpIndirect) && has(1)) {
        ++out_.indirect;
      }
      if (i.flow == x86::Flow::Call || i.flow == x86::Flow::CallIndirect) {
        held &= kKept;
        for (auto it = named.begin(); it != named.end();) it = (kKept >> it->first & 1) == 0 ? named.erase(it) : std::next(it);
      }
    }
    if (!sets) return;
    if (out_.setters.size() >= kMaxSetters) {
      ++out_.more;
      return;
    }
    Setter s;
    s.at = from;
    s.length = end - from;
    const RuntimeFunction* entry = function_at(img_.image(), from);
    s.whole = entry != nullptr ? whole_of(img_, *entry).value_or(0) : 0;
    s.how = *sets;
    s.depth = one.depth;
    s.from_table = one.from_table;
    s.from = one.from;
    out_.setters.push_back(s);
  }

  const std::vector<std::uint32_t>& pieces_of(std::uint32_t whole) {
    if (!pieces_read_) {
      pieces_read_ = true;
      for (const RuntimeFunction& f : img_.image().functions) {
        if (const auto of = whole_of(img_, f)) pieces_[*of].push_back(f.begin);
      }
    }
    return pieces_[whole];
  }

  const ImageBytes& img_;
  const SectionCopy& text_;
  PartByte asked_;
  SettersFound out_;
  std::vector<One> next_;
  std::set<std::uint32_t> seen_, tables_;
  std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> pieces_;
  bool pieces_read_ = false;
};

}  // namespace

UsesFound uses(const ImageInfo& image, const ByteSource& source, std::string_view section,
               std::span<const std::uint32_t> offsets, std::optional<PartByte> part_of) {
  UsesFound out;
  const ImageBytes img(image, source);
  const SectionCopy* text = img.named(section);
  if (text == nullptr || text->bytes.size() < 8) return out;
  if (part_of) out.part = Setters(img, *text, *part_of).find();
  if (offsets.empty()) return out;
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
    one.whole = whole_of(img, *f).value_or(0);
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
  // Who calls them, by a call or a jump with a relative target: a piece is reached through the function it is one of.
  std::unordered_multimap<std::uint32_t, Function*> begins;
  for (Function& f : out.functions) begins.emplace(f.whole != 0 ? f.whole : f.at, &f);
  for (std::size_t p = 0; p + 5 <= size && !begins.empty(); ++p) {
    const auto op = std::to_integer<std::uint8_t>(text->bytes[p]);
    if (op != 0xE8 && op != 0xE9) continue;
    const auto [it, past] = begins.equal_range(static_cast<std::uint32_t>(text->rva + p + 5 + word(p + 1)));
    if (it == past) continue;
    const auto here = static_cast<std::uint32_t>(text->rva + p);
    const RuntimeFunction* caller = function_at(image, here);
    // (Not where the bytes stand within another instruction.)
    if (caller == nullptr || !code::decode_to(image, *text, here)) continue;
    for (auto one = it; one != past; ++one) {
      Function& f = *one->second;
      ++f.calls;
      const bool told = std::find(f.callers.begin(), f.callers.end(), caller->begin) != f.callers.end();
      if (!told && f.callers.size() < kMaxCallers) f.callers.push_back(caller->begin);
    }
  }
  return out;
}

}  // namespace en::gal::lodestar
