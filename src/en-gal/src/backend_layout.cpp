// A focused job's readings through the build's table (layout_look.hpp): each field asked is read as a snapshot reads it,
// by the item's static, the pointers the layout names and the object's copy with its class's check. Guarded copies
// only, on the reader's thread, within a tick's budget of its own; a copy that is refused is nobody's fault (no group
// is charged), and says so. A group that lacks a field is not read by snapshot(): here its fields are, one by one.
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <span>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"
#include "en/gal/layout_look.hpp"

namespace en::gal {
namespace {

using proto::GameThread;
using proto::Group;
using roles::Cls;
using roles::Fld;
using roles::Item;
using roles::Kind;
using namespace slots;

// Where a class's one object stands this look: its address, and its copy or why there is none.
struct Reached {
  bool asked = false;
  std::uint8_t state = LayoutValue::kUnbound;
  std::uint64_t at = 0;
  ObjView view;
};

// More than any page has cells, and than the box that asks how many takes.
constexpr std::uint64_t kMostPieces = 9'999;

[[nodiscard]] bool plausible(std::uint64_t a) noexcept {
  return a >= 0x10000 && a % 8 == 0 && a < 0x0000'8000'0000'0000ull;
}

}  // namespace

void ErBackend::layout_look(const GameThread& gt, std::span<const LayoutAsk> asks, std::span<const LayoutNear> near,
                            std::span<LayoutValue> out) {
  std::fill(out.begin(), out.end(), LayoutValue{});
  if (inert_) return;
  reader_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  // The leads that a frame reads only where its caller asks (set_summons, set_menu_leads) are asked for here by name.
  const bool summons_asked = summons_, menu_leads_asked = menu_leads_;
  summons_ = menu_leads_ = true;

  std::array<Reached, roles::kClsCount> reached{};
  // The main player's handle and address, read by this look itself: what a handle is told by, and what is told of no
  // number that equals one of them.
  std::uint64_t self_handle = 0, self_at = 0;

  const auto item_of = [&](Cls c) -> std::optional<Item> {
    // (hud and hud_leads are one static's object by two classes: the contract gives each its own item, or the second
    // reads the first's static below.)
    for (std::size_t i = 0; i < roles::kItemCount; ++i) {
      const auto item = static_cast<Item>(i);
      if (roles::class_of(item) == std::optional<Cls>(c)) return item;
    }
    return std::nullopt;
  };
  // The object at `at` as class `c`, into `slot`.
  const auto take = [&](Reached& r, Cls c, std::uint64_t at, std::size_t slot) {
    if (b_.cls(c) == nullptr || b_.size_of(c) == 0) return;
    if (at == 0) {
      r.state = LayoutValue::kAway;
      return;
    }
    r.at = at;
    r.state = LayoutValue::kFailed;
    if (!plausible(at)) return;
    if (const auto view = object(gt, Group::Session, c, at, slot, nullptr, false)) {
      r.view = *view;
      r.state = LayoutValue::kRead;
    }
  };
  // `of`'s pointer `by` to class `c`: nothing further where `of` was not reached.
  const auto behind = [&](Reached& r, const Reached& of, Fld by, Cls c, std::size_t slot) {
    const FieldLayout* const f = b_.field(by);
    if (f == nullptr || of.state == LayoutValue::kUnbound) return;
    if (of.state != LayoutValue::kRead) {
      r.state = of.state;
      return;
    }
    take(r, c, of.view.ptr(f).value_or(0), slot);
  };
  const auto reach = [&](const auto& self, Cls c) -> const Reached& {
    Reached& r = reached[static_cast<std::size_t>(c)];
    if (r.asked) return r;
    r.asked = true;
    switch (c) {
      case Cls::Character:
      case Cls::PlayerCharacter:
        behind(r, self(self, Cls::Characters), Fld::MainPlayer, c, c == Cls::Character ? kChr : kPlayer);
        return r;
      case Cls::Parts: behind(r, self(self, Cls::Character), Fld::ChrParts, c, kParts); return r;
      case Cls::Vitals: behind(r, self(self, Cls::Parts), Fld::PartsVitals, c, kVitals); return r;
      case Cls::Motion: behind(r, self(self, Cls::Parts), Fld::PartsMotion, c, kMotion); return r;
      case Cls::Reaction: behind(r, self(self, Cls::Parts), Fld::PartsReaction, c, kReaction); return r;
      case Cls::Grip: behind(r, self(self, Cls::Parts), Fld::PartsGrip, c, kGrip); return r;
      case Cls::GripNode: behind(r, self(self, Cls::Grip), Fld::GripNodeAt, c, kGripNode); return r;
      case Cls::Speech: behind(r, self(self, Cls::Parts), Fld::PartsSpeech, c, kSpeech); return r;
      case Cls::Animation: behind(r, self(self, Cls::Parts), Fld::PartsAnimation, c, kAnimation); return r;
      case Cls::PlayerData: behind(r, self(self, Cls::SaveData), Fld::SavePlayerData, c, kPlayerData); return r;
      case Cls::Bag: behind(r, self(self, Cls::SaveData), Fld::SavePlayerData, c, kBag); return r;
      case Cls::Settings: behind(r, self(self, Cls::SaveData), Fld::SaveSettings, c, kSettings); return r;
      case Cls::Popup: behind(r, self(self, Cls::Menus), Fld::Popup, c, kPopup); return r;
      case Cls::Windows: behind(r, self(self, Cls::Menus), Fld::MenuWindows, c, kWindows); return r;
      case Cls::Window: {
        // The pointer stays when the window has gone, and what it led to may be anything by then: it is followed only
        // while one is up.
        const Reached& of = self(self, Cls::Windows);
        const FieldLayout* const up = b_.field(Fld::WindowUp);
        if (up == nullptr) return r;
        if (of.state == LayoutValue::kRead && of.view.integer(up).value_or(0) != 1) {
          r.state = LayoutValue::kAway;
          return r;
        }
        behind(r, of, Fld::WindowAt, c, kWindow);
        return r;
      }
      case Cls::WindowList: behind(r, self(self, Cls::Window), Fld::WindowListAt, c, kWindowList); return r;
      case Cls::WindowQuestion: behind(r, self(self, Cls::Window), Fld::WindowQuestionAt, c, kWindowQuestion); return r;
      case Cls::WindowGoods:
      case Cls::WindowKinds: {
        // Another window has something else there: they are followed only where the window is a shop's by its kind.
        const Reached& of = self(self, Cls::Window);
        if (of.state == LayoutValue::kRead &&
            (window_kinds_[2] == 0 || of.view.ptr(b_.field(Fld::WindowKind)) != std::optional(window_kinds_[2]))) {
          r.state = LayoutValue::kAway;
          return r;
        }
        if (c == Cls::WindowGoods) behind(r, of, Fld::WindowGoodsAt, c, kWindowGoods);
        else behind(r, of, Fld::WindowKindsAt, c, kWindowKinds);
        return r;
      }
      case Cls::GoodsCells: behind(r, self(self, Cls::WindowGoods), Fld::GoodsCellsAt, c, kGoodsCells); return r;
      case Cls::KindsRow: behind(r, self(self, Cls::WindowKinds), Fld::KindsRowAt, c, kKindsRow); return r;
      case Cls::AmountDesk: behind(r, self(self, Cls::Menus), Fld::MenuAmounts, c, kAmountDesk); return r;
      case Cls::AmountBox: behind(r, self(self, Cls::AmountDesk), Fld::AmountBoxAt, c, kAmountBox); return r;
      case Cls::Amount: behind(r, self(self, Cls::AmountBox), Fld::AmountAt, c, kAmount); return r;
      case Cls::View: behind(r, self(self, Cls::Camera), Fld::View, c, kView); return r;
      case Cls::TalkRecord: behind(r, self(self, Cls::TalkWorld), Fld::TalkRecordPtr, c, kTalkRecord); return r;
      default: break;
    }
    // The HUD's leads stand in the HUD's own object, copied at their class's size.
    const auto item = c == Cls::HudLeads ? std::optional<Item>(Item::Hud) : item_of(c);
    if (!item || b_.cls(c) == nullptr || b_.size_of(c) == 0) return r;
    const auto slot_addr = d_.address(*item);
    if (!slot_addr) return r;
    const auto inst = reader_.copy<std::uint64_t>(gt, Group::Session, *slot_addr);
    r.state = LayoutValue::kFailed;
    if (!inst) return r;
    r.state = LayoutValue::kUnbound;
    take(r, c, *inst, c == Cls::HudLeads ? static_cast<std::size_t>(kHudLeads) : kItems + roles::index(*item));
    return r;
  };

  // Who a handle names. The main player's own is read first where anything asks for a handle or a number so wide.
  if (const FieldLayout* const handle = b_.field(Fld::ChrHandle)) {
    const Reached& chr = reach(reach, Cls::Character);
    if (chr.state == LayoutValue::kRead) {
      self_handle = chr.view.u64(handle).value_or(0);
      self_at = chr.at;
    }
  }
  const auto tell = [&](const FieldLayout& f, const ObjView& view, LayoutValue& v) {
    const Kind kind = f.type == FieldType::Ptr   ? Kind::Ptr
                      : f.type == FieldType::Bit ? Kind::Bit
                      : f.type == FieldType::F32 ? Kind::F32
                                                 : Kind::Int;
    v.state = LayoutValue::kFailed;
    if (kind == Kind::Bit) {
      if (const auto bit = view.bit(&f)) v = {LayoutValue::kRead, LayoutValue::kNumber, *bit ? 1u : 0u};
      return;
    }
    if (kind == Kind::F32) {
      if (const auto x = view.f32(&f)) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &*x, sizeof bits);
        v = {LayoutValue::kRead, LayoutValue::kFraction, bits};
      }
      return;
    }
    if (kind == Kind::Ptr && &f == b_.field(Fld::WindowKind)) {
      const std::uint64_t image = d_.image().image_base;
      const auto at = view.ptr(&f);
      if (at && *at >= image && *at - image < d_.image().size_of_image) {
        v = {LayoutValue::kRead, LayoutValue::kInImage, *at - image};
      }
      return;
    }
    if (kind == Kind::Ptr) {
      if (const auto at = view.ptr(&f)) v = {LayoutValue::kRead, LayoutValue::kThere, *at != 0 ? 1u : 0u};
      return;
    }
    if (f.size != 8) {
      if (const auto n = view.integer(&f)) v = {LayoutValue::kRead, LayoutValue::kNumber, static_cast<std::uint64_t>(*n)};
      return;
    }
    const auto wide = view.u64(&f);
    if (!wide) return;
    v = {LayoutValue::kRead, LayoutValue::kNumber, *wide};
    if (*wide == 0 || *wide == ~std::uint64_t{0}) {
      if (f.type == FieldType::Handle) v = {LayoutValue::kRead, LayoutValue::kNoOne, *wide == 0 ? 0u : 1u};
      return;
    }
    // A wide number is told by whom it names, whatever the layout calls it, and an address by being one.
    if (*wide == self_handle || *wide == self_at) {
      v = {LayoutValue::kRead, LayoutValue::kSelf, 0};
      return;
    }
    const auto one = std::find_if(near.begin(), near.end(), [&](const LayoutNear& n) { return n.handle == *wide; });
    if (one != near.end()) {
      v = {LayoutValue::kRead, LayoutValue::kNear, one->kind};
    } else if (f.type == FieldType::Handle || self_handle == 0) {
      v = {LayoutValue::kRead, LayoutValue::kAnother, 0};  // (with no handle of the player's to compare, none is told)
    } else if (plausible(*wide)) {
      v = {LayoutValue::kRead, LayoutValue::kThere, 1};
    }
  };

  const FieldLayout* const name = b_.field(Fld::Name);
  const auto touches_name = [&](std::uint64_t from, std::uint64_t size) {
    return name != nullptr && from < std::uint64_t{name->off} + name->size && name->off < from + size;
  };
  for (std::size_t i = 0; i < asks.size() && i < out.size(); ++i) {
    LayoutValue& v = out[i];
    const LayoutRule rule = layout_rule(asks[i].field);
    const FieldLayout* const f = b_.field(asks[i].field);
    if (rule.elements == 0 || asks[i].element >= rule.elements || f == nullptr) continue;
    const Cls c = roles::spec(asks[i].field).cls;
    if (rule.elements == 1) {
      if (c == Cls::PlayerData && touches_name(f->off, f->size)) continue;
      const Reached& r = reach(reach, c);
      v.state = r.state;
      if (r.state == LayoutValue::kRead) tell(*f, r.view, v);
      // Of a window that is of the other kind, or of neither, these are bytes of something else: a number that can be no
      // count of lines and no line is not told.
      if ((c == Cls::WindowList || c == Cls::WindowQuestion) && v.state == LayoutValue::kRead &&
          v.value > proto::Ui::kMostLines) {
        v = {LayoutValue::kFailed, LayoutValue::kNumber, 0};
      }
      // Nor a place, a count or a number of pieces that is none: what stands there may be another thing by then.
      if ((c == Cls::GoodsCells || c == Cls::KindsRow || c == Cls::Amount) && v.state == LayoutValue::kRead &&
          v.value > kMostPieces && v.value != ~std::uint64_t{0}) {
        v = {LayoutValue::kFailed, LayoutValue::kNumber, 0};
      }
      continue;
    }
    // A class that stands in an array: the array's place in its owner, and the element's by the stride.
    const Fld array_field = c == Cls::ItemId ? Fld::Gear : c == Cls::BossBar ? Fld::BossBars : Fld::PlayerSet;
    const Cls owner = c == Cls::ItemId ? Cls::PlayerData : c == Cls::BossBar ? Cls::Hud : Cls::Characters;
    const FieldLayout* const array = b_.field(array_field);
    const std::uint32_t stride = b_.stride_of(c), size = b_.size_of(c);
    if (array == nullptr || stride == 0 || size == 0) continue;
    if (c != Cls::PlayerSlot && asks[i].element >= array->len) continue;
    const Reached& o = reach(reach, owner);
    v.state = o.state;
    if (o.state != LayoutValue::kRead) continue;
    const std::uint64_t in = std::uint64_t{asks[i].element} * stride;
    std::uint64_t at = o.at + array->off + in;
    if (c == Cls::PlayerSlot) {
      const std::uint64_t set = o.view.ptr(array).value_or(0);
      if (set == 0) {
        v.state = LayoutValue::kAway;
        continue;
      }
      const auto count = o.view.integer(b_.field(Fld::PlayerSetLen));
      if (count && static_cast<std::int64_t>(asks[i].element) >= *count) {
        v.state = LayoutValue::kAway;
        continue;
      }
      at = set + in;
    } else if (c == Cls::ItemId && touches_name(array->off + in, size)) {
      v.state = LayoutValue::kUnbound;
      continue;
    }
    v.state = LayoutValue::kFailed;
    if (at % 4 != 0) continue;
    // (An element is a plain record, of a multiple of four bytes: no class's check, and no eight-byte place.)
    const std::span<std::byte> dst = scratch_->slot(kElement, size);
    if (dst.size() == size && reader_.copy_into(gt, Group::Session, at, dst, 4)) tell(*f, ObjView(dst), v);
  }
  summons_ = summons_asked;
  menu_leads_ = menu_leads_asked;
}

StoreProofs ErBackend::stores_proof(const GameThread& gt, const StoreProofs& before) {
  StoreProofs now = before;
  if (inert_) return now;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  const auto one = [&](StoreProofs::One& p, Group g, Item item, const auto& proof, const auto& why) {
    if (p.state == StoreProofs::kPassed || p.state == StoreProofs::kFailed) return;
    if (d_.report().groups[static_cast<std::size_t>(g)] != GroupWhy::None || !d_.address(item)) {
      p = {};
      return;
    }
    // (Off since: reads of it were refused, tick after tick.)
    const PhaseA done = book_.live(g) ? proof() : PhaseA::Failed;
    p.state = done == PhaseA::Passed ? StoreProofs::kPassed : done == PhaseA::Failed ? StoreProofs::kFailed : StoreProofs::kLater;
    if (done != PhaseA::Running) why(p);  // (passed, with a miss: an expansion's table was left out)
  };
  one(now.text, Group::Text, Item::Messages, [&] { return text_phase_a(gt); }, [&](StoreProofs::One& p) {
    p.miss = static_cast<std::uint8_t>(text_miss());
    p.table = text_missed();
  });
  one(now.params, Group::Params, Item::ParamStore, [&] { return params_phase_a(gt); }, [&](StoreProofs::One& p) {
    p.miss = static_cast<std::uint8_t>(param_miss());
    p.table = param_missed();
  });
  return now;
}

StoreName ErBackend::name_of(const GameThread& gt, std::int32_t number, bool place) {
  const auto& fmg = d_.layout().fmg();
  return name_in(gt, !fmg ? nullptr : place ? &fmg->place_names : &fmg->npc_names, number);
}

StoreName ErBackend::name_in(const GameThread& gt, const std::vector<std::uint32_t>* tables, std::int32_t number) {
  StoreName n;
  n.number = number;
  if (number <= 0) {
    n.state = StoreName::kNoNumber;
    return n;
  }
  if (tables == nullptr || !book_.live(Group::Text)) return n;
  for (const std::uint32_t t : *tables) {
    proto::TextEntry e;
    if (!text_lookup(gt, t, static_cast<std::uint32_t>(number), e)) return n;  // a later tick's
    if (!e.text) continue;
    n.state = StoreName::kFound;
    n.table = t;
    for (const char c : e.text->view()) {
      const auto u = static_cast<unsigned char>(c);
      n.units += u >= 0xF0 ? 2 : (u & 0xC0) != 0x80 ? 1 : 0;  // UTF-16 units, by the UTF-8 text's leading bytes
    }
    return n;
  }
  n.state = StoreName::kNoText;
  return n;
}

StoreName ErBackend::number_name(const GameThread& gt, std::int32_t number) {
  if (inert_) return {};
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  return name_of(gt, number);
}

StoreName ErBackend::item_name(const GameThread& gt, proto::ItemKind kind, std::uint32_t number) {
  if (inert_) return {};
  const auto& fmg = d_.layout().fmg();
  const auto* const tables = fmg ? &fmg->item_names[static_cast<std::size_t>(kind)] : nullptr;
  if (tables == nullptr || tables->empty()) {
    StoreName n;
    n.number = static_cast<std::int32_t>(number);
    n.state = StoreName::kNoField;
    return n;
  }
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  return name_in(gt, tables, static_cast<std::int32_t>(proto::item_name_id(kind, number)));
}

GearSeen ErBackend::gear_look(const GameThread& gt) {
  GearSeen seen;
  const auto& places = d_.layout().gear();
  if (inert_ || !places || !book_.live(Group::Player)) return seen;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  // (The sheet holds a whole default character at the title: a player in the world comes first.)
  const auto chars = item_object(gt, Group::World, Item::Characters);
  if (!chars || chars->ptr(b_.field(Fld::MainPlayer)).value_or(0) == 0) return seen;
  const auto save = item_object(gt, Group::Player, Item::SaveData);
  const std::uint64_t at = save ? save->ptr(b_.field(Fld::SavePlayerData)).value_or(0) : 0;
  const auto sheet = at != 0 ? object(gt, Group::Player, Cls::PlayerData, at, kPlayerData) : std::nullopt;
  if (!sheet) return seen;
  seen.sheet = at;
  const auto put = [&](const std::vector<std::uint32_t>& list, proto::ItemKind kind, std::optional<std::size_t> held) {
    for (std::size_t i = 0; i < list.size() && seen.n < seen.ones.size(); ++i) {
      seen.ones[seen.n++] = {static_cast<std::uint8_t>(list[i]), kind, held == i, gear_at(*sheet, list[i])};
    }
  };
  put(places->left, proto::ItemKind::Weapon, slot_in_use(*sheet, places->left.size(), Fld::LeftSlot));
  put(places->right, proto::ItemKind::Weapon, slot_in_use(*sheet, places->right.size(), Fld::RightSlot));
  put(places->ammo, proto::ItemKind::Weapon, std::nullopt);
  put(places->armour, proto::ItemKind::Armour, std::nullopt);
  put(places->talismans, proto::ItemKind::Talisman, std::nullopt);
  return seen;
}

bool ErBackend::goods_look(const GameThread& gt, std::uint64_t sheet, const GoodsList& list, std::vector<GoodsSeen>& out) {
  out.clear();
  if (inert_ || sheet == 0 || list.step < 8 || list.len == 0 || list.len > GoodsList::kMost) return false;
  reader_.begin_tick();
  std::uint64_t base = sheet;
  if (list.at != 0) {
    std::array<std::byte, 8> word{};
    if (!reader_.copy_into(gt, Group::Player, sheet + list.at, word, 8)) return false;
    std::memcpy(&base, word.data(), word.size());
    if (base < kLowestAddress || base >= kAddressEnd || base % 8 != 0) return false;
  }
  // A page's worth of entries a copy at the most, and none past the last one's two words: the list may end its block.
  std::array<std::byte, 0x1000> room{};
  const std::uint32_t each = std::min<std::uint32_t>(static_cast<std::uint32_t>(room.size()) / list.step, list.len);
  for (std::uint32_t done = 0; done < list.len;) {
    const std::uint32_t n = std::min(each, list.len - done);
    if (n == 0) return false;  // (an entry longer than a copy)
    const std::span<std::byte> bytes = std::span(room).first(std::size_t{n - 1} * list.step + 8);
    if (!reader_.copy_into(gt, Group::Player, base + list.off + std::uint64_t{done} * list.step, bytes)) {
      out.clear();
      return false;  // (a refused copy is no fault of the player's group: play does not read this list)
    }
    for (std::uint32_t i = 0; i < n; ++i) {
      std::uint32_t word = 0, count = 0;
      std::memcpy(&word, bytes.data() + std::size_t{i} * list.step, 4);
      std::memcpy(&count, bytes.data() + std::size_t{i} * list.step + 4, 4);
      if (word == 0 || word == 0xFFFF'FFFFu) continue;
      out.push_back({done + i, word >> 28, word & 0x0FFF'FFFFu, count});
    }
    done += n;
  }
  return true;
}

bool ErBackend::bag_look(const GameThread& gt, BagSeen& out) {
  out = {};
  const std::uint32_t step = b_.stride_of(Cls::BagRow);
  const FieldLayout *const handle = b_.field(Fld::RowHandle), *const thing = b_.field(Fld::RowThing),
                    *const many = b_.field(Fld::RowMany);
  if (inert_ || !book_.live(Group::Player) || step == 0 || handle == nullptr || thing == nullptr || many == nullptr) return false;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  // (The sheet holds a whole default character at the title: a player in the world comes first.)
  const auto chars = item_object(gt, Group::World, Item::Characters);
  if (!chars || chars->ptr(b_.field(Fld::MainPlayer)).value_or(0) == 0) return false;
  const auto save = item_object(gt, Group::Player, Item::SaveData);
  const std::uint64_t at = save ? save->ptr(b_.field(Fld::SavePlayerData)).value_or(0) : 0;
  const auto bag = at != 0 ? object(gt, Group::Player, Cls::Bag, at, kBag) : std::nullopt;
  if (!bag) return false;
  const std::uint64_t rows = bag->ptr(b_.field(Fld::BagRows)).value_or(0);
  const std::int64_t rooms = bag->integer(b_.field(Fld::BagRooms)).value_or(0), used = bag->integer(b_.field(Fld::BagUsed)).value_or(-1);
  if (rows < kLowestAddress || rows >= kAddressEnd || rows % 8 != 0) return false;
  if (rooms <= 0 || rooms > BagSeen::kMost || used < 0 || used > rooms) return false;
  // The handles of what is worn. (The object's copy is another's from the next object on.)
  std::vector<std::uint32_t> worn;
  if (const FieldLayout* const list = b_.field(Fld::BagWorn); list != nullptr) {
    for (std::uint32_t i = 0; i < list->len; ++i) {
      const std::size_t from = std::size_t{list->at()} + std::size_t{i} * list->stride;
      if (from + 4 > bag->bytes().size()) break;
      std::uint32_t one = 0;
      std::memcpy(&one, bag->bytes().data() + from, 4);
      if (one != 0 && one != 0xFFFF'FFFFu) worn.push_back(one);
    }
    out.worn_known = true;
  }
  // A page's worth of rows a copy at the most.
  std::array<std::byte, 0x1000> room{};
  const std::uint32_t each = static_cast<std::uint32_t>(room.size()) / step;
  if (each == 0) return false;
  for (std::uint32_t done = 0; done < static_cast<std::uint32_t>(rooms);) {
    const std::uint32_t n = std::min(each, static_cast<std::uint32_t>(rooms) - done);
    const std::span<std::byte> bytes = std::span(room).first(std::size_t{n} * step);
    if (!reader_.copy_into(gt, Group::Player, rows + std::uint64_t{done} * step, bytes, 8)) {
      out = {};  // (a refused copy is no fault of the player's group: play does not read this list)
      return false;
    }
    for (std::uint32_t i = 0; i < n; ++i) {
      const ObjView row(bytes.subspan(std::size_t{i} * step, step));
      const auto number = static_cast<std::uint32_t>(row.integer(thing).value_or(0));
      if (number == 0 || number == 0xFFFF'FFFFu) continue;
      BagThing one{done + i, static_cast<std::uint32_t>(row.integer(handle).value_or(0)), number,
                   static_cast<std::uint32_t>(row.integer(many).value_or(0)), false};
      one.worn = one.handle != 0 && std::ranges::find(worn, one.handle) != worn.end();
      out.things.push_back(one);
    }
    done += n;
  }
  const auto after = object(gt, Group::Player, Cls::Bag, at, kBag);
  out.at = rows;
  out.rooms = static_cast<std::uint32_t>(rooms);
  out.step = step;
  out.used = static_cast<std::uint32_t>(used);
  out.whole = after && after->integer(b_.field(Fld::BagUsed)) == used && out.things.size() == out.used;
  return true;
}

PlaceSeen ErBackend::place_look(const GameThread& gt) {
  PlaceSeen seen;
  if (inert_ || places_.empty() || !book_.live(Group::Params) || !book_.live(Group::Flags)) return seen;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  const auto chars = item_object(gt, Group::World, Item::Characters);
  const std::uint64_t self = chars ? chars->ptr(b_.field(Fld::MainPlayer)).value_or(0) : 0;
  seen.state = PlaceSeen::kNowhere;
  if (self == 0) return seen;
  place_known_ = false;  // the round's own pace, not a snapshot's
  switch (find_place(gt, self)) {
    case PlaceSeen::kUnplaced: seen.state = PlaceSeen::kUnplaced; return seen;
    case PlaceSeen::kLater: seen.state = PlaceSeen::kLater; return seen;
    case PlaceSeen::kNowhere: return seen;
    default: break;
  }
  const auto decimetres = [](float m) { return static_cast<std::uint32_t>(std::min(m * 10.0f, 4.0e9f)); };
  seen.state = near_place_ ? PlaceSeen::kFound : PlaceSeen::kNone;
  if (near_area_) {
    seen.area = near_area_->name;
    seen.area_decimetres = decimetres(near_area_->metres);
  }
  if (near_place_) {
    seen.grace = near_place_->kind == PlaceKind::Grace;
    seen.decimetres = decimetres(near_place_->metres);
    seen.name = name_of(gt, near_place_->name, true);
  }
  return seen;
}

StoreName ErBackend::kind_name(const GameThread& gt, std::uint32_t kind) {
  StoreName n;
  if (inert_ || !book_.live(Group::Params)) return n;
  const ParamLayout* pl = d_.layout().find_param(proto::to_string(proto::ParamKind::NpcParam));
  const auto field = pl == nullptr ? std::size_t{0}
                                   : static_cast<std::size_t>(std::find_if(pl->fields.begin(), pl->fields.end(), [](const FieldLayout& f) {
                                       return f.name == "name_id";
                                     }) - pl->fields.begin());
  if (pl == nullptr || field >= pl->fields.size()) {
    n.state = StoreName::kNoField;
    return n;
  }
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  proto::ParamRowInfo row;
  RowSeen seen = RowSeen::Unread;
  if (prove_params(gt) != PhaseA::Passed || !param_lookup(gt, proto::ParamKind::NpcParam, kind, row, seen)) return n;
  if (seen != RowSeen::Found) {
    n.state = StoreName::kNoRow;
    return n;
  }
  for (const proto::ParamField& f : row.fields) {
    if (f.index == field) return name_of(gt, static_cast<std::int32_t>(f.value));
  }
  n.state = StoreName::kNoField;  // (a field beyond those that a look-up tells)
  return n;
}

}  // namespace en::gal
