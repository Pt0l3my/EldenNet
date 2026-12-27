// A zip file read: see zip.hpp.
#include "en/launcher/zip.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <memory>
#include <optional>
#include <set>

namespace en::launcher::zip {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kEndSize = 22;       // the end record without its comment
constexpr std::size_t kCommentMost = 0xFFFF;
constexpr std::size_t kCentralSize = 46;   // an entry of the list at the end, without its name
constexpr std::size_t kLocalSize = 30;     // the header before a file's own bytes
constexpr std::uint64_t kListMost = 4u << 20;
constexpr std::size_t kPiece = 1u << 16;

std::uint32_t u16(const std::uint8_t* p) noexcept { return p[0] | static_cast<std::uint32_t>(p[1]) << 8; }
std::uint32_t u32(const std::uint8_t* p) noexcept { return u16(p) | u16(p + 2) << 16; }

constexpr auto kCrc = [] {
  std::array<std::uint32_t, 256> t{};
  for (std::uint32_t i = 0; i < 256; ++i) {
    std::uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    t[i] = c;
  }
  return t;
}();

class File {
 public:
  explicit File(const fs::path& p) : in_(p, std::ios::binary) {
    if (!in_) return;
    in_.seekg(0, std::ios::end);
    const auto end = in_.tellg();
    if (end >= 0) size_ = static_cast<std::uint64_t>(end);
    ok_ = end >= 0 && static_cast<bool>(in_);
  }
  [[nodiscard]] bool ok() const noexcept { return ok_; }
  [[nodiscard]] std::uint64_t size() const noexcept { return size_; }
  bool read(std::uint64_t at, std::span<std::uint8_t> to) {
    if (at > size_ || to.size() > size_ - at) return false;
    in_.clear();
    in_.seekg(static_cast<std::streamoff>(at));
    // SAFETY: a stream fills bytes through characters, which may look at any object's bytes; within the span.
    in_.read(reinterpret_cast<char*>(to.data()), static_cast<std::streamsize>(to.size()));
    return static_cast<bool>(in_);
  }

 private:
  std::ifstream in_;
  std::uint64_t size_ = 0;
  bool ok_ = false;
};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

bool device(std::string_view part) {
  std::string stem = lower(part.substr(0, part.find('.')));
  while (stem.ends_with(' ')) stem.pop_back();  // "nul .txt" is the device to an older Windows
  static constexpr auto kNames = std::to_array<std::string_view>({"con", "prn", "aux", "nul", "conin$", "conout$"});
  if (std::find(kNames.begin(), kNames.end(), stem) != kNames.end()) return true;
  return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' && stem[3] <= '9';
}

// Where the list of files lies, as the zip's end tells it.
struct End {
  std::uint64_t list = 0;
  std::uint64_t size = 0;
  std::size_t files = 0;
};

Fault find_end(File& f, End& out) {
  if (f.size() < kEndSize) return Fault::NotZip;
  const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(f.size(), kEndSize + kCommentMost));
  std::vector<std::uint8_t> tail(n);
  if (!f.read(f.size() - n, tail)) return Fault::Unreadable;
  for (std::size_t i = n - kEndSize + 1; i-- > 0;) {
    const std::uint8_t* const p = tail.data() + i;
    // Its comment runs to the file's very end: a mark of the same bytes within a comment is passed over so.
    if (u32(p) != 0x06054B50u || i + kEndSize + u16(p + 20) != n) continue;
    if (u16(p + 4) != 0 || u16(p + 6) != 0 || u16(p + 8) != u16(p + 10)) return Fault::Other;  // more disks than one
    out.files = u16(p + 10);
    out.size = u32(p + 12);
    out.list = u32(p + 16);
    if (out.files == 0xFFFF || out.size == 0xFFFFFFFFu || out.list == 0xFFFFFFFFu) return Fault::Other;  // zip64
    const std::uint64_t end = f.size() - n + i;
    return out.list <= end && out.size == end - out.list ? Fault::None : Fault::Damaged;
  }
  return Fault::NotZip;
}

// A set of code words, by their lengths (RFC 1951 §3.2.2): how many there are of each length, and their symbols in order.
struct Code {
  std::array<std::uint16_t, 16> count{};
  std::array<std::uint16_t, 288> symbol{};

  // False for more words than their lengths have room for, and for fewer unless there is one word at most.
  bool make(std::span<const std::uint8_t> lengths) {
    count.fill(0);
    for (const std::uint8_t l : lengths) ++count[l];
    int left = 1;
    for (std::size_t l = 1; l < 16; ++l) {
      left = left * 2 - count[l];
      if (left < 0) return false;
    }
    std::array<std::uint16_t, 16> from{};
    for (std::size_t l = 1; l < 15; ++l) from[l + 1] = static_cast<std::uint16_t>(from[l] + count[l]);
    for (std::size_t s = 0; s < lengths.size(); ++s) {
      if (lengths[s] != 0) symbol[from[lengths[s]]++] = static_cast<std::uint16_t>(s);
    }
    const std::size_t used = lengths.size() - count[0];
    count[0] = 0;
    return left == 0 || used <= 1;
  }
};

class Inflater {
 public:
  Inflater(const More& more, const Take& take, std::uint64_t most) : more_(more), take_(take), most_(most) {}

  Fault run() {
    bool last = false;
    while (!last && fault_ == Fault::None) {
      last = bits(1) != 0;
      switch (bits(2)) {
        case 0:
          stored();
          break;
        case 1:
          fixed();
          break;
        case 2:
          dynamic();
          break;
        default:
          fail(Fault::Damaged);
      }
    }
    if (fault_ == Fault::None) flush();
    return fault_;
  }

 private:
  void fail(Fault f) {
    if (fault_ == Fault::None) fault_ = f;
  }
  std::uint32_t byte() {
    if (at_ == have_) {
      have_ = fault_ == Fault::None ? std::min(more_(in_), in_.size()) : 0;
      at_ = 0;
      if (have_ == 0) {
        fail(Fault::Damaged);  // it ends before its end was told
        return 0;
      }
    }
    return in_[at_++];
  }
  std::uint32_t bits(unsigned n) {
    while (held_ < n) {
      hold_ |= byte() << held_;
      held_ += 8;
    }
    const std::uint32_t v = hold_ & ((1u << n) - 1);
    hold_ >>= n;
    held_ -= n;
    return v;
  }
  void put(std::uint8_t b) {
    if (total_ == most_) {
      fail(Fault::TooMuch);
      return;
    }
    ++total_;
    out_[pos_++] = b;
    if (pos_ == out_.size()) flush();
  }
  void flush() {
    if (pos_ != 0 && !take_({out_.data(), pos_})) fail(Fault::Refused);
    pos_ = 0;
  }
  // The next symbol of `c`, or -1 for a word that isn't one.
  int next(const Code& c) {
    int code = 0;
    int first = 0;
    int index = 0;
    for (std::size_t l = 1; l < 16; ++l) {
      code |= static_cast<int>(bits(1));
      const int count = c.count[l];
      const int at = index + (code - first);
      if (code - count < first) return c.symbol[static_cast<std::size_t>(at)];
      index += count;
      first = (first + count) << 1;
      code <<= 1;
    }
    return -1;
  }

  void stored() {
    hold_ = 0;
    held_ = 0;
    const std::uint32_t n = byte() | byte() << 8;
    const std::uint32_t not_n = byte() | byte() << 8;
    if (fault_ == Fault::None && (n ^ not_n) != 0xFFFFu) fail(Fault::Damaged);
    for (std::uint32_t i = 0; i < n && fault_ == Fault::None; ++i) {
      const std::uint32_t b = byte();
      if (fault_ == Fault::None) put(static_cast<std::uint8_t>(b));
    }
  }
  void fixed() {
    std::array<std::uint8_t, 288> l{};
    std::fill(l.begin(), l.begin() + 144, std::uint8_t{8});
    std::fill(l.begin() + 144, l.begin() + 256, std::uint8_t{9});
    std::fill(l.begin() + 256, l.begin() + 280, std::uint8_t{7});
    std::fill(l.begin() + 280, l.end(), std::uint8_t{8});
    std::array<std::uint8_t, 30> d{};
    d.fill(5);
    (void)words_.make(l);
    (void)distances_.make(d);  // 30 of 32 words: the two others don't occur
    block();
  }
  void dynamic() {
    static constexpr auto kOrder =
        std::to_array<std::uint8_t>({16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15});
    const std::size_t words = bits(5) + 257;
    const std::size_t distances = bits(5) + 1;
    const std::size_t lengths = bits(4) + 4;
    if (words > 286 || distances > 30) return fail(Fault::Damaged);
    std::array<std::uint8_t, 320> l{};
    for (std::size_t i = 0; i < lengths; ++i) l[kOrder[i]] = static_cast<std::uint8_t>(bits(3));
    if (!words_.make(std::span(l).first(19))) return fail(Fault::Damaged);
    l.fill(0);
    for (std::size_t i = 0; i < words + distances;) {
      const int s = next(words_);
      if (s < 0 || fault_ != Fault::None) return fail(Fault::Damaged);
      if (s < 16) {
        l[i++] = static_cast<std::uint8_t>(s);
        continue;
      }
      if (s == 16 && i == 0) return fail(Fault::Damaged);
      const std::uint8_t value = s == 16 ? l[i - 1] : std::uint8_t{0};
      const std::size_t times = s == 16 ? 3 + bits(2) : s == 17 ? 3 + bits(3) : 11 + bits(7);
      if (i + times > words + distances) return fail(Fault::Damaged);
      std::fill_n(l.begin() + static_cast<std::ptrdiff_t>(i), times, value);
      i += times;
    }
    if (l[256] == 0) return fail(Fault::Damaged);  // no word for the block's end
    if (!words_.make(std::span(l).first(words)) || !distances_.make(std::span(l).subspan(words, distances))) {
      return fail(Fault::Damaged);
    }
    block();
  }
  void block() {
    static constexpr auto kBase = std::to_array<std::uint16_t>(
        {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258});
    static constexpr auto kExtra = std::to_array<std::uint8_t>(
        {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0});
    static constexpr auto kFar = std::to_array<std::uint16_t>(
        {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577});
    static constexpr auto kFarExtra = std::to_array<std::uint8_t>(
        {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13});
    while (fault_ == Fault::None) {
      const int s = next(words_);
      if (fault_ != Fault::None) return;
      if (s == 256) return;
      if (s >= 0 && s < 256) {
        put(static_cast<std::uint8_t>(s));
        continue;
      }
      const auto w = static_cast<std::size_t>(s - 257);
      if (s < 0 || w >= kBase.size()) return fail(Fault::Damaged);
      const std::uint32_t length = kBase[w] + bits(kExtra[w]);
      const int d = next(distances_);
      if (d < 0 || static_cast<std::size_t>(d) >= kFar.size()) return fail(Fault::Damaged);
      const std::uint32_t far = kFar[static_cast<std::size_t>(d)] + bits(kFarExtra[static_cast<std::size_t>(d)]);
      if (fault_ != Fault::None) return;
      if (far > total_) return fail(Fault::Damaged);  // before the first byte
      for (std::uint32_t i = 0; i < length && fault_ == Fault::None; ++i) {
        put(out_[(pos_ + out_.size() - far) % out_.size()]);
      }
    }
  }

  const More& more_;
  const Take& take_;
  std::uint64_t most_;
  std::uint64_t total_ = 0;
  Fault fault_ = Fault::None;
  std::uint32_t hold_ = 0;
  unsigned held_ = 0;
  std::array<std::uint8_t, kPiece> in_{};
  std::size_t at_ = 0;
  std::size_t have_ = 0;
  std::array<std::uint8_t, 32768> out_{};  // what was put out last: a repeat reaches back this far
  std::size_t pos_ = 0;
  Code words_;
  Code distances_;
};

}  // namespace

const char* to_string(Fault f) noexcept {
  switch (f) {
    case Fault::None:
      return "none";
    case Fault::Unreadable:
      return "unreadable";
    case Fault::NotZip:
      return "not_zip";
    case Fault::Damaged:
      return "damaged";
    case Fault::Other:
      return "other_kind";
    case Fault::Names:
      return "names";
    case Fault::TooMuch:
      return "too_much";
    case Fault::Refused:
      return "refused";
  }
  return "damaged";
}

bool plain_name(std::string_view name) {
  if (name.empty() || name.size() > 200) return false;
  std::size_t start = 0;
  for (std::size_t i = 0; i <= name.size(); ++i) {
    if (i < name.size() && name[i] != '/') {
      const char c = name[i];
      if (c < 0x20 || c > 0x7E || std::string_view("\\:*?\"<>|").find(c) != std::string_view::npos) return false;
      continue;
    }
    const std::string_view part = name.substr(start, i - start);
    if (part.empty() || part.back() == '.' || part.back() == ' ' || device(part)) return false;
    start = i + 1;
  }
  return true;
}

Fault inflate(const More& more, const Take& take, std::uint64_t most) {
  return std::make_unique<Inflater>(more, take, most)->run();
}

Listing list(const fs::path& file, const Limits& limits) {
  Listing r;
  const auto refuse = [&](Fault f) {
    r.entries.clear();
    r.fault = f;
    return r;
  };
  File f(file);
  if (!f.ok()) return refuse(Fault::Unreadable);
  End end;
  if (const Fault e = find_end(f, end); e != Fault::None) return refuse(e);
  if (end.files > limits.files || end.size > kListMost) return refuse(Fault::TooMuch);
  std::vector<std::uint8_t> all(static_cast<std::size_t>(end.size));
  if (!f.read(end.list, all)) return refuse(Fault::Unreadable);
  std::set<std::string> names;
  std::uint64_t size = 0;
  std::uint64_t packed = 0;
  std::size_t at = 0;
  for (std::size_t i = 0; i < end.files; ++i) {
    if (all.size() - at < kCentralSize || u32(&all[at]) != 0x02014B50u) return refuse(Fault::Damaged);
    const std::uint8_t* const p = &all[at];
    const std::size_t name_size = u16(p + 28);
    const std::size_t whole = kCentralSize + name_size + u16(p + 30) + u16(p + 32);
    if (all.size() - at < whole) return refuse(Fault::Damaged);
    Entry e;
    const std::uint32_t flags = u16(p + 8);
    const std::uint32_t method = u16(p + 10);
    e.crc = u32(p + 16);
    e.packed = u32(p + 20);
    e.size = u32(p + 24);
    e.at = u32(p + 42);
    e.name.assign(all.begin() + static_cast<std::ptrdiff_t>(at + kCentralSize),
                  all.begin() + static_cast<std::ptrdiff_t>(at + kCentralSize + name_size));
    e.folder = !e.name.empty() && e.name.back() == '/';
    e.deflated = method == 8;
    // A password (bits 0, 6 and 13), another packing, zip64, or a link as Unix' programs write one.
    const bool link = p[5] == 3 && (u32(p + 38) >> 28) == 0xA;
    if ((flags & 0x2041u) != 0 || (method != 0 && method != 8) || link || e.packed == 0xFFFFFFFFu ||
        e.size == 0xFFFFFFFFu || e.at == 0xFFFFFFFFu) {
      return refuse(Fault::Other);
    }
    const std::string_view plain = std::string_view(e.name).substr(0, e.name.size() - (e.folder ? 1 : 0));
    if (!plain_name(plain) || !names.insert(lower(plain)).second) return refuse(Fault::Names);
    if ((e.folder && e.size != 0) || (!e.deflated && e.packed != e.size)) return refuse(Fault::Damaged);
    size += e.size;
    packed += e.packed + kLocalSize;
    // Two files out of the same bytes, one way to make a small file unpack into a huge one, need more than there are.
    if (e.at >= end.list || packed > end.list) return refuse(Fault::Damaged);
    if (size > limits.bytes) return refuse(Fault::TooMuch);
    r.entries.push_back(std::move(e));
    at += whole;
  }
  if (at != all.size()) return refuse(Fault::Damaged);
  // A file can't be a folder of others too.
  for (const Entry& e : r.entries) {
    for (std::size_t i = e.name.find('/'); i != std::string::npos && i + 1 < e.name.size(); i = e.name.find('/', i + 1)) {
      const std::string above = lower(std::string_view(e.name).substr(0, i));
      if (names.contains(above) && std::none_of(r.entries.begin(), r.entries.end(), [&](const Entry& o) {
            return o.folder && lower(o.name) == above + "/";
          })) {
        return refuse(Fault::Names);
      }
    }
  }
  return r;
}

Fault unpack(const fs::path& file, const Entry& e, const Take& take) {
  if (e.folder) return Fault::None;
  File f(file);
  if (!f.ok()) return Fault::Unreadable;
  std::array<std::uint8_t, kLocalSize> head{};
  if (!f.read(e.at, head)) return Fault::Damaged;
  std::vector<std::uint8_t> name(u16(&head[26]));
  // The two places that name the file agree on what it is; its sizes are the list's, for a header may leave them to later.
  // SAFETY: bytes as characters, which may look at any object's bytes; only read, within the span.
  if (u32(head.data()) != 0x04034B50u || (u16(&head[8]) == 8) != e.deflated || !f.read(e.at + kLocalSize, name) ||
      std::string_view(reinterpret_cast<const char*>(name.data()), name.size()) != e.name) {
    return Fault::Damaged;
  }
  std::uint64_t at = e.at + kLocalSize + name.size() + u16(&head[28]);
  if (at > f.size() || e.packed > f.size() - at) return Fault::Damaged;
  std::uint64_t left = e.packed;
  std::uint64_t got = 0;
  std::uint32_t crc = 0xFFFFFFFFu;
  const Take checked = [&](std::span<const std::uint8_t> piece) {
    for (const std::uint8_t b : piece) crc = kCrc[(crc ^ b) & 0xFF] ^ (crc >> 8);
    got += piece.size();
    return take(piece);
  };
  bool read = true;
  const More more = [&](std::span<std::uint8_t> to) -> std::size_t {
    const auto n = static_cast<std::size_t>(std::min<std::uint64_t>(left, to.size()));
    if (n == 0) return 0;
    read = f.read(at, to.first(n));
    if (!read) return 0;
    at += n;
    left -= n;
    return n;
  };
  Fault fault = Fault::None;
  if (e.deflated) {
    fault = inflate(more, checked, e.size);
  } else {
    std::vector<std::uint8_t> piece(kPiece);
    while (fault == Fault::None && left != 0) {
      const std::size_t n = more(piece);
      if (n == 0) break;
      if (!checked({piece.data(), n})) fault = Fault::Refused;
    }
  }
  if (!read) return Fault::Unreadable;
  if (fault == Fault::TooMuch) return Fault::Damaged;  // more than the list said
  if (fault != Fault::None) return fault;
  return got == e.size && (crc ^ 0xFFFFFFFFu) == e.crc ? Fault::None : Fault::Damaged;
}

}  // namespace en::launcher::zip
