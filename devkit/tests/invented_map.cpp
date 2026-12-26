#include "invented_map.hpp"

#include <array>
#include <bit>
#include <map>
#include <span>
#include <string_view>

namespace invented {
namespace {

void append(Bytes& out, std::span<const std::byte> bytes) { out.insert(out.end(), bytes.begin(), bytes.end()); }

// A file written from the front: numbers go to its end, and a place left open is filled in later.
struct Out {
  Bytes b;
  [[nodiscard]] std::size_t here() const { return b.size(); }
  void num(std::uint64_t v, unsigned n) {
    for (unsigned i = 0; i < n; ++i) b.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xff));
  }
  void u32(std::uint64_t v) { num(v, 4); }
  void u64(std::uint64_t v) { num(v, 8); }
  void f32(float v) { num(std::bit_cast<std::uint32_t>(v), 4); }
  void point(const en::dk::Point& p) { f32(p.x), f32(p.y), f32(p.z); }
  void zeros(std::size_t n) { b.resize(b.size() + n); }
  void text(std::string_view s) {
    for (const char c : s) num(static_cast<unsigned char>(c), 2);
    num(0, 2);
  }
  void letters(std::string_view s) {
    for (const char c : s) num(static_cast<unsigned char>(c), 1);
  }
  void round(std::size_t to) { zeros((to - b.size() % to) % to); }
};

}  // namespace

void set(Bytes& bytes, std::size_t at, std::uint64_t value, unsigned length) {
  for (unsigned i = 0; i < length; ++i) bytes.at(at + i) = static_cast<std::byte>((value >> (8 * i)) & 0xff);
}

Bytes model(const ModelSpec& s) {
  std::uint32_t sets = 0, buffers = 0;
  for (const Mesh& m : s.meshes) {
    sets += static_cast<std::uint32_t>(m.sets.size());
    buffers += (m.other_first ? 2 : 1) + (m.spots_apart ? 1 : 0);
  }
  // The data first, as the tables point into it.
  Out data;
  struct Buffer {
    std::size_t at, bytes;
    std::uint32_t each, count, layout;
  };
  std::vector<Buffer> buffer;
  std::vector<std::size_t> numbers_at;
  // The position's or the normal's type and place, and which of the two it is; then the spots' type and place, or none.
  struct Members {
    std::uint32_t type, place, holds, spot_type = 0, spot_place = 0;
  };
  std::vector<Members> layout;
  for (const Mesh& m : s.meshes) {
    const auto count = static_cast<std::uint32_t>(m.corners.size());
    if (m.other_first) {
      buffer.push_back({data.here(), 8u * count, 8, count, static_cast<std::uint32_t>(layout.size())});
      layout.push_back({0x02, 0, 0});
      data.zeros(8u * count);
    }
    const std::uint32_t spot_bytes = m.spots.empty() ? 0 : 4 * m.spots_each;
    const auto spots_of = [&](std::size_t corner) {
      for (std::size_t i = 0; i < 2 * m.spots_each; ++i) {
        data.num(static_cast<std::uint16_t>(m.spots[corner * 2 * m.spots_each + i]), 2);
      }
    };
    const std::uint32_t with = m.spots_apart ? 0 : spot_bytes;
    const std::uint32_t each = m.before + (m.four ? 16 : 12) + with + m.after;
    buffer.push_back({data.here(), std::size_t{each} * count, each, count, static_cast<std::uint32_t>(layout.size())});
    layout.push_back({m.four ? 0x03u : 0x02u, m.before, 1});
    if (with != 0) layout.back().spot_type = m.spot_form, layout.back().spot_place = m.before + (m.four ? 16 : 12);
    for (std::size_t c = 0; c < m.corners.size(); ++c) {
      const en::dk::Point& p = m.corners[c];
      for (unsigned i = 0; i < m.before; ++i) data.num(0xa5, 1);
      data.point(p);
      if (m.four) data.f32(1);
      if (with != 0) spots_of(c);
      for (unsigned i = 0; i < m.after; ++i) data.num(0x5a, 1);
    }
    if (m.spots_apart) {
      data.round(16);
      buffer.push_back({data.here(), std::size_t{spot_bytes} * count, spot_bytes, count,
                        static_cast<std::uint32_t>(layout.size())});
      layout.push_back({0x02, 0, 0, m.spot_form, 0});
      for (std::size_t c = 0; c < m.corners.size(); ++c) spots_of(c);
    }
    data.round(16);
    for (const Set& x : m.sets) {
      numbers_at.push_back(data.here());
      for (const std::uint32_t n : x.numbers) data.num(n, x.bits / 8);
      data.round(16);
    }
  }
  std::uint32_t pictures = 0;
  for (const ModelMaterial& m : s.worn) pictures += static_cast<std::uint32_t>(m.pictures.size());
  const auto materials = s.worn.empty() ? s.materials : static_cast<std::uint32_t>(s.worn.size());
  Out o;
  o.letters("FLVER");
  o.num(0, 1);
  o.letters("L");
  o.num(0, 1);
  o.u32(s.version);
  o.u32(0);  // where the data begins
  o.u32(data.b.size());
  o.u32(s.dummies), o.u32(materials), o.u32(s.joints.empty() ? s.bones : s.joints.size()), o.u32(s.meshes.size()), o.u32(buffers);
  o.point(s.box.low), o.point(s.box.high);
  o.u32(0), o.u32(0);
  o.num(s.bits, 1), o.num(1, 1), o.num(0, 2);
  o.u32(0);
  o.u32(sets), o.u32(layout.size()), o.u32(pictures);
  o.zeros(0x80 - o.here());
  o.zeros(64u * s.dummies);
  const std::size_t materials_at = o.here();
  o.zeros(32u * materials + (s.joints.empty() ? 128u * s.bones : 0u));
  for (const auto& j : s.joints) {
    o.point(j.place), o.u32(0), o.point(j.turn), o.num(static_cast<std::uint16_t>(j.parent), 2), o.num(0, 2);
    o.point(j.scale), o.zeros(128 - 44);
  }
  // Behind the tables stand the lists the meshes point to, then the layouts' members.
  const std::size_t tables = o.here() + 48 * s.meshes.size() + 32u * sets + 32u * buffers + 16 * layout.size() +
                             32u * pictures;
  Out lists;
  std::uint32_t next_set = 0, next_buffer = 0;
  for (const Mesh& m : s.meshes) {
    const std::size_t set_list = tables + lists.here();
    for (std::size_t i = 0; i < m.sets.size(); ++i) lists.u32(next_set++);
    const std::size_t buffer_list = tables + lists.here();
    const std::uint32_t own = (m.other_first ? 2 : 1) + (m.spots_apart ? 1 : 0);
    for (std::uint32_t i = 0; i < own; ++i) lists.u32(next_buffer++);
    o.u32(m.weighted), o.u32(m.material), o.u32(0), o.u32(0), o.u32(static_cast<std::uint32_t>(m.joint)), o.u32(0), o.u32(0), o.u32(0);
    o.u32(m.sets.size()), o.u32(set_list), o.u32(own), o.u32(buffer_list);
  }
  std::size_t which = 0;
  for (const Mesh& m : s.meshes) {
    for (const Set& x : m.sets) {
      o.u32(x.flags), o.num(x.strip ? 1 : 0, 1), o.num(1, 1), o.num(0, 2);
      o.u32(x.numbers.size()), o.u32(numbers_at[which++]);
      o.u32(x.numbers.size() * x.bits / 8), o.u32(0), o.u32(x.says_bits ? x.bits : 0), o.u32(0);
    }
  }
  for (std::uint32_t i = 0; i < buffers; ++i) {
    const Buffer& f = buffer[i];
    o.u32(i), o.u32(f.layout), o.u32(f.each), o.u32(f.count), o.u32(0), o.u32(0), o.u32(f.bytes), o.u32(f.at);
  }
  for (std::size_t i = 0; i < layout.size(); ++i) {
    const Members& own = layout[i];
    o.u32(own.spot_type != 0 ? 3 : 2), o.u32(0), o.u32(0), o.u32(tables + lists.here());
    // Something else of the corner, then the position, or a normal where this buffer has none.
    lists.u32(0), lists.u32(0), lists.u32(0x13), lists.u32(10), lists.u32(0);
    lists.u32(0), lists.u32(own.place), lists.u32(own.type), lists.u32(own.holds != 0 ? 0 : 3), lists.u32(0);
    if (own.spot_type != 0) {
      lists.u32(0), lists.u32(own.spot_place), lists.u32(own.spot_type), lists.u32(5), lists.u32(0);
    }
  }
  // The materials' pictures, and the names, which the records before them point to.
  const auto name = [&](std::string_view text) {
    const std::size_t at = tables + lists.here();
    lists.text(text);
    return at;
  };
  std::uint32_t next_picture = 0;
  for (std::size_t i = 0; i < s.worn.size(); ++i) {
    const ModelMaterial& m = s.worn[i];
    const std::size_t at = materials_at + i * 32;
    set(o.b, at, name("a piece"), 4), set(o.b, at + 4, name(m.file), 4);
    set(o.b, at + 8, m.pictures.size(), 4), set(o.b, at + 12, next_picture, 4);
    next_picture += static_cast<std::uint32_t>(m.pictures.size());
    for (const en::dk::MaterialPicture& p : m.pictures) {
      o.u32(name(p.path)), o.u32(name(p.kind)), o.f32(1), o.f32(1), o.zeros(16);
    }
  }
  append(o.b, lists.b);
  o.round(16);
  set(o.b, 0x0c, o.here(), 4);
  append(o.b, data.b);
  return o.b;
}

Bytes material(const MaterialSpec& s) {
  Out o, names;
  const std::size_t tables = 56 + 40u * s.numbers + 48 * s.pictures.size();
  const auto name = [&](std::string_view text) {
    const std::size_t at = tables + names.here();
    names.text(text);
    return at;
  };
  o.letters("MAB");
  o.num(0, 1), o.u32(s.version), o.u64(name("a:\\shader.x")), o.u64(name("a:\\source.y")), o.u32(77), o.u32(s.numbers);
  o.u32(s.pictures.size()), o.zeros(20);
  for (std::uint32_t i = 0; i < s.numbers; ++i) o.u64(name("a number")), o.u64(8), o.u32(i), o.u32(1), o.zeros(16);
  for (const en::dk::MaterialPicture& p : s.pictures) {
    o.u64(name(p.kind)), o.u64(name(p.path)), o.u32(5), o.f32(1), o.f32(1), o.zeros(20);
  }
  append(o.b, names.b);
  return o.b;
}

Bytes placement(const PlacementSpec& s) {
  Out o;
  o.letters("MSB ");
  o.u32(1), o.u32(0x10), o.num(0, 2), o.num(1, 1), o.num(0xff, 1);
  struct List {
    std::string name;
    std::vector<Bytes> records;
  };
  const auto model_list = [&] {
    List list{"MODEL_PARAM_ST", {}};
    std::map<std::uint32_t, std::uint32_t> turns;
    for (const PlacedModel& m : s.models) {
      Out r;
      const bool last = list.records.size() + 1 == s.models.size();
      r.u64(0x28), r.u32(m.type), r.u32(turns[m.type]++ + (last ? s.model_off : 0));
      r.u64(0), r.u32(1), r.u32(0), r.u64(0);
      r.text(m.name);
      r.round(8);
      list.records.push_back(r.b);
    }
    return list;
  };
  const auto part_list = [&] {
    List list{"PARTS_PARAM_ST", {}};
    std::map<std::uint32_t, std::uint32_t> turns;
    for (const PlacedPart& p : s.parts) {
      Out r;
      const bool last = list.records.size() + 1 == s.parts.size();
      r.u64(0xb8), r.u32(7), r.u32(p.type), r.u32(turns[p.type]++ + (last ? s.part_off : 0));
      r.u32(static_cast<std::uint32_t>(p.model));
      r.u64(0);
      r.point(p.position), r.point(p.turn), r.point(p.scale);
      r.u32(0), r.u32(0), r.u32(0);
      const bool grouped = p.block && p.character && !p.character->cramped;
      const std::uint32_t character = grouped ? 0x108 : 0xd0;
      r.u64(0), r.u64(0), r.u64(p.block ? 0xc8 : 0), r.u64(p.character ? character : 0);
      r.zeros(0xb8 - r.here());
      r.text("part");
      r.zeros(0xc8 - r.here());
      if (p.block) r.u32(p.entity), r.u32(0);
      if (grouped) {
        r.zeros(0xe4 - r.here());
        for (const std::uint32_t g : p.character->groups) r.u32(g);
      }
      if (p.character) {
        r.zeros(character - r.here());
        r.u32(0), r.u32(p.character->odd ? 1 : 0), r.u32(77);
        r.u32(static_cast<std::uint32_t>(p.character->row));
        r.u32(static_cast<std::uint32_t>(p.character->talk)), r.u32(0);
      }
      list.records.push_back(r.b);
    }
    return list;
  };
  const auto other = [&](const char* name) {
    List list{name, {}};
    for (std::uint32_t i = 0; i < s.others; ++i) list.records.push_back(Bytes(24));
    return list;
  };
  std::vector<List> lists;
  if (s.parts_first) lists.push_back(part_list());
  lists.push_back(model_list());
  lists.push_back(other("INVENTED_ONE_ST"));
  lists.push_back(other("INVENTED_TWO_ST"));
  if (!s.parts_first) lists.push_back(part_list());
  for (std::size_t l = 0; l < lists.size(); ++l) {
    const List& list = lists[l];
    const std::size_t at = o.here(), places = at + 0x10;
    o.u32(s.version), o.u32(list.records.size() + 1), o.u64(0);
    o.zeros(8 * (list.records.size() + 1));
    set(o.b, at + 8, o.here(), 8);
    o.text(list.name);
    o.round(8);
    for (std::size_t i = 0; i < list.records.size(); ++i) {
      set(o.b, places + 8 * i, o.here(), 8);
      append(o.b, list.records[i]);
      o.round(8);
    }
    if (l + 1 < lists.size()) set(o.b, places + 8 * list.records.size(), o.here(), 8);
  }
  return o.b;
}

Bytes dds(const DdsSpec& s) {
  Out o;
  o.letters("DDS ");
  o.u32(124), o.u32(0x1007 | (s.levels > 1 ? 0x2'0000 : 0)), o.u32(s.height), o.u32(s.width), o.u32(0), o.u32(0);
  o.u32(s.levels > 1 ? s.levels : 0);
  o.zeros(76 - o.here());
  o.u32(32);
  const bool plain = s.dxgi == 0 && s.letters.empty();
  o.u32(plain ? 0x40 : 0x4);
  if (plain) {
    o.u32(0);
  } else {
    o.letters(s.dxgi != 0 ? "DX10" : s.letters);
  }
  o.u32(s.bits), o.u32(s.red), o.u32(s.green), o.u32(s.blue), o.u32(0);
  o.zeros(128 - o.here());
  if (s.dxgi != 0) o.u32(s.dxgi), o.u32(3), o.u32(0), o.u32(1), o.u32(0);
  append(o.b, s.pixels);
  return o.b;
}

Bytes bmp(const BmpSpec& s) {
  Out o;
  o.letters("BM");
  o.u32(0), o.u32(0), o.u32(54), o.u32(40), o.u32(s.width), o.u32(s.from_below ? s.height : 0u - s.height);
  o.num(1, 2), o.num(s.bits, 2);
  o.zeros(54 - o.here());
  for (std::uint32_t row = 0; row < s.height; ++row) {
    const std::uint32_t y = s.from_below ? s.height - 1 - row : row;
    for (std::uint32_t x = 0; x < s.width; ++x) o.num(s.pixels[std::size_t{y} * s.width + x], s.bits / 8);
    while ((o.here() - 54) % 4 != 0) o.num(0xee, 1);
  }
  set(o.b, 2, o.here(), 4);
  return o.b;
}

Bytes textures(std::vector<PackedTexture> list, bool wide) {
  Out o;
  o.letters("TPF");
  o.num(0, 1);
  o.u32(0), o.u32(list.size()), o.num(0, 1), o.num(3, 1), o.num(wide ? 1 : 2, 1), o.num(0, 1);
  std::vector<std::size_t> record;
  for (const PackedTexture& t : list) {
    record.push_back(o.here());
    o.u32(0), o.u32(t.file.size()), o.num(102, 1), o.num(0, 1), o.num(1, 1), o.num(0, 1), o.u32(0);
    o.u32(t.numbers ? 1 : 0);
    if (t.numbers) o.u32(5), o.u32(12), o.zeros(12);
  }
  for (std::size_t i = 0; i < list.size(); ++i) {
    set(o.b, record[i] + 12, o.here(), 4);
    if (wide) {
      o.text(list[i].name);
    } else {
      o.letters(list[i].name);
      o.num(0, 1);
    }
  }
  for (std::size_t i = 0; i < list.size(); ++i) {
    o.round(16);
    set(o.b, record[i], o.here(), 4);
    append(o.b, list[i].file);
  }
  return o.b;
}

Bytes text_table(const std::vector<TextGroup>& groups) {
  std::size_t numbers = 0;
  for (const TextGroup& g : groups) numbers += g.texts.size();
  Out o;
  o.num(0, 1), o.num(0, 1), o.num(2, 1), o.num(0, 1), o.u32(0), o.num(1, 1), o.num(0xff, 1), o.num(0, 2);
  o.u32(groups.size()), o.u32(numbers), o.u32(255);
  const std::size_t places = 0x28 + 16 * groups.size();
  o.u64(places), o.u64(0);
  std::uint32_t place = 0;
  for (const TextGroup& g : groups) {
    o.u32(place), o.u32(static_cast<std::uint32_t>(g.first));
    place += static_cast<std::uint32_t>(g.texts.size());
    o.u32(static_cast<std::uint32_t>(g.first) + static_cast<std::uint32_t>(g.texts.size()) - 1), o.u32(0);
  }
  o.zeros(8 * numbers);
  std::size_t at = places;
  for (const TextGroup& g : groups) {
    for (const auto& text : g.texts) {
      if (text) {
        set(o.b, at, o.here(), 8);
        for (const char16_t c : *text) o.num(c, 2);
        o.num(0, 2);
      }
      at += 8;
    }
  }
  set(o.b, 4, o.here(), 4);
  return o.b;
}

Bytes numbers(std::initializer_list<Wide> list) {
  Out o;
  for (const Wide& n : list) o.round(n.bytes), o.num(n.value, n.bytes);
  o.round(4);
  return o.b;
}

Bytes script(const std::vector<ScriptEvent>& events) {
  std::size_t steps = 0, puts = 0, bytes = 0;
  for (const ScriptEvent& e : events) {
    steps += e.steps.size(), puts += e.puts.size();
    for (const ScriptStep& s : e.steps) bytes += s.numbers.size();
  }
  constexpr std::size_t kHeader = 0x90, kEvent = 0x30, kRow = 0x20;
  const std::size_t steps_at = kHeader + events.size() * kEvent, puts_at = steps_at + steps * kRow;
  const std::size_t bytes_at = puts_at + puts * kRow, end = bytes_at + bytes;
  Out o;
  o.letters("EVD"), o.num(0, 1), o.num(0, 1), o.num(0xff, 1), o.num(1, 1), o.num(0xff, 1), o.u32(0xcd), o.u32(end);
  const auto table = [&](std::size_t count, std::size_t at) { o.u64(count), o.u64(at); };
  table(events.size(), kHeader), table(steps, steps_at), table(0, puts_at), table(0, puts_at), table(puts, puts_at);
  table(0, bytes_at), table(bytes, bytes_at), table(0, end);
  std::size_t step = 0, put = 0;
  for (const ScriptEvent& e : events) {
    o.u64(e.number), o.u64(e.steps.size()), o.u64(step * kRow), o.u64(e.puts.size());
    o.u64(e.puts.empty() ? ~std::uint64_t{0} : put * kRow), o.u32(1), o.u32(0);
    step += e.steps.size(), put += e.puts.size();
  }
  std::size_t at = 0;
  for (const ScriptEvent& e : events) {
    for (const ScriptStep& s : e.steps) {
      o.u32(s.bank), o.u32(s.kind), o.u64(s.numbers.size());
      o.u32(s.numbers.empty() ? 0xffff'ffffu : at), o.u32(0), o.u64(~std::uint64_t{0});
      at += s.numbers.size();
    }
  }
  for (const ScriptEvent& e : events) {
    for (const auto& p : e.puts) o.u64(p.step), o.u64(p.to), o.u64(p.from), o.u32(p.bytes), o.u32(0);
  }
  for (const ScriptEvent& e : events) {
    for (const ScriptStep& s : e.steps) append(o.b, s.numbers);
  }
  return o.b;
}

}  // namespace invented
