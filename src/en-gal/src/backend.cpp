// ErBackend (backend.hpp; ARCH §6.6 to §6.8, §7.1): the snapshot's reads, group by group, with R5's re-resolution and
// vtable compares, the per-tick plausibility checks, phase A and phase B, R11's lifecycle-only reads while loading, and
// the commands. Text, params and flags' tree walk are in readers.cpp.
#include "en/gal/backend.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

#include "backend_slots.hpp"

namespace en::gal {

using proto::Expected;
using proto::GameThread;
using proto::Group;
using proto::Unexpected;
using roles::Cls;
using roles::Enum;
using roles::Fld;
using roles::Item;

const char* to_string(JointLook l) noexcept {
  static constexpr const char* k[kJointLooks] = {"good", "other_body", "no_table", "no_turn", "neck", "height", "aside"};
  return static_cast<std::size_t>(l) < kJointLooks ? k[static_cast<std::size_t>(l)] : "none";
}

const char* to_string(FigureLook l) noexcept {
  static constexpr const char* k[kFigureLooks] = {"good", "no_table", "no_place", "length", "far"};
  return static_cast<std::size_t>(l) < kFigureLooks ? k[static_cast<std::size_t>(l)] : "none";
}

const char* to_string(ReadMode m) noexcept {
  switch (m) {
    case ReadMode::Full: return "full";
    case ReadMode::Dormant: return "dormant";
    case ReadMode::Loading: return "loading";
  }
  return "full";
}

using namespace slots;


namespace {

std::uint32_t list_bytes(const roles::Bound& b) {
  return kWalkMost * std::min<std::uint32_t>(b.stride_of(Cls::NearEntry), kMaxCopyBytes / kWalkMost);
}

template <class E>
E enum_of(std::optional<std::string_view> name, std::initializer_list<std::pair<std::string_view, E>> table, E fallback) {
  if (!name) return fallback;
  for (const auto& [n, v] : table) {
    if (n == *name) return v;
  }
  return fallback;
}

float distance(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool finite3(const std::array<float, 3>& p) { return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]); }

// Nothing, or all ones (no lock reads so in the game, the twenty-third round): neither is a handle.
constexpr bool is_handle(std::uint64_t h) { return h != 0 && h != ~std::uint64_t{0}; }

// Whether a reading in the world says solo play (O230): each of the three the layout carries reads as solo, and the
// player set holds one. The core's gate judges the same, with the anti-cheat's and the co-op mod's marks beside it.
bool solo(const proto::Session& s) {
  return (!s.carries_lobby || s.lobby == proto::LobbyState::None) &&
         (!s.carries_role || s.role == proto::MultiplayRole::Host) && (!s.carries_my_world || s.is_my_world) &&
         s.player_set_len == 1;
}

}  // namespace

ErBackend::ErBackend(SysLayer& sys, const Discovery& discovery, const BackendOptions& options)
    : sys_(sys),
      d_(discovery),
      b_(discovery.bound()),
      opts_(options),
      reader_(sys, options.budget),
      scratch_(std::make_unique<Scratch>(discovery.layout().max_copy_size(),  // far fields' bytes included
                                         list_bytes(discovery.bound()))),
      watch_order_(proto::kMaxWatchFlags, 0) {
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    const GroupWhy why = discovery.report().groups[g];
    if (why != GroupWhy::None) book_.trip(static_cast<Group>(g), why);
  }
  if (const FieldLayout* kinds = b_.field(Fld::OpenKinds)) {
    if (const BitsTable* names = discovery.layout().find_bits(kinds->bits_table)) {
      std::uint32_t status = 0, system = 0, modal = 0, held = 0, pages = 0;
      bool main = false;
      for (const auto& [bit, name] : names->values) {
        if (name == "status") status = bit;
        if (name == "system") system = bit;
        if (name == "modal") modal = bit;
        if (name == "held") held = bit;
        if (name == "grace") grace_menu_ = bit;
        if (name == "main") main = true;
        for (const std::string_view page : {"main", "page", "status", "system", "map", "grace"}) {
          if (name == page) pages |= bit;
        }
      }
      if (main) menu_pages_ = pages;  // without it, none of them up says little
      if (status != 0 && system != 0) name_pages_ = status | system;  // one alone can't say that no name is up
      if (modal != 0 && held != 0) talk_windows_ = modal | held;      // each stands alone at other times
    }
  }
  if (const FieldLayout* kind = b_.field(Fld::WindowKind)) {
    if (const EnumTable* names = discovery.layout().find_enum(kind->enum_table)) {
      for (const auto& [place, name] : names->values) {
        if (name == "list") window_kinds_[0] = discovery.module_base() + static_cast<std::uint64_t>(place);
        if (name == "question") window_kinds_[1] = discovery.module_base() + static_cast<std::uint64_t>(place);
        if (name == "shop") window_kinds_[2] = discovery.module_base() + static_cast<std::uint64_t>(place);
      }
    }
  }
  if (const FieldLayout* offer = b_.field(Fld::OfferKind)) {
    if (const EnumTable* names = discovery.layout().find_enum(offer->enum_table)) {
      for (const auto& [number, name] : names->values) {
        if (name == "talk" && number >= 0 && number < 0xFFFF'FFFF) talk_offer_ = static_cast<std::uint32_t>(number);
      }
    }
  }
  params_.reserve(discovery.layout().params().size());
  for (const ParamLayout& p : discovery.layout().params()) {
    params_.push_back(ParamProof{&p, 0, 0, std::vector<std::uint32_t>(p.rows), 0});
  }
  if (const auto& rows = discovery.layout().place_rows(); rows && discovery.layout().param_list()) {
    for (const ParamLayout* const p : {&rows->points, &rows->graces}) {
      const auto field = [p](std::string_view name) {
        const auto f = std::find_if(p->fields.begin(), p->fields.end(), [&](const FieldLayout& x) { return x.name == name; });
        return f == p->fields.end() ? nullptr : &*f;  // (the layout's reader has made sure of the four)
      };
      places_.push_back(PlaceTable{ParamProof{p, 0, 0, std::vector<std::uint32_t>(p->rows), 0}, field("map"), field("pos"),
                                   field("name"), field("flag"), field("area"), {}, false});
      places_.back().rows.reserve(p->rows);
    }
  }
  if (const auto& fmg = discovery.layout().fmg()) {
    const auto hold = [&](const std::vector<std::uint32_t>& tables) {
      for (const std::uint32_t t : tables) {
        if (std::none_of(texts_.begin(), texts_.end(), [&](const TextProof& p) { return p.table == t; })) {
          texts_.push_back(TextProof{});
          texts_.back().table = t;
        }
      }
    };
    for (const auto* tables : {&fmg->npc_names, &fmg->place_names}) {
      hold(*tables);
      // The layout names an expansion's tables before the game's own.
      if (!tables->empty()) {
        std::find_if(texts_.begin(), texts_.end(), [&](const TextProof& p) { return p.table == tables->back(); })->base = true;
      }
    }
    // The items' come last, and none of them is one that must pass: the characters' names never wait on an item's.
    for (const auto& tables : fmg->item_names) hold(tables);
  }
  if (const auto& words = discovery.layout().talk_words(); words && discovery.layout().param_list()) {
    const auto proofs = [](const std::vector<std::uint32_t>& tables) {
      std::vector<TextProof> out(tables.size());
      for (std::size_t i = 0; i < tables.size(); ++i) out[i].table = tables[i];
      if (!out.empty()) out.back().base = true;  // the game's own, behind an expansion's
      return out;
    };
    talk_.emplace(TalkTables{ParamProof{&words->sheet, 0, 0, std::vector<std::uint32_t>(words->sheet.rows), 0},
                             words->sheet.field("text"), proofs(words->lines), proofs(words->answers)});
  }
  if (const auto& wares = discovery.layout().wares(); wares && discovery.layout().param_list()) {
    const auto proof = [](const ParamLayout& p) { return ParamProof{&p, 0, 0, std::vector<std::uint32_t>(p.rows), 0}; };
    // (Given whole: clang 18 takes the two for types that can't be made from nothing, asked while the class was open.)
    WareTables& t = wares_.emplace(WareTables{});
    if (wares->own) own_.reserve(WaresLayout::kOwnMost);
    t.shop = proof(wares->shop);
    for (const auto& [name, field] : {std::pair{"thing", &t.thing}, std::pair{"kind", &t.kind}, std::pair{"price", &t.price},
                                      std::pair{"coin", &t.coin}, std::pair{"amount", &t.amount}, std::pair{"set", &t.set},
                                      std::pair{"icon", &t.icon}, std::pair{"offer", &t.offer}, std::pair{"stock", &t.stock}}) {
      *field = wares->shop.field(name);
    }
    for (std::size_t k = 0; k < proto::kItemKinds; ++k) {
      const auto& of = wares->things[k];
      if (!of) continue;
      WareTables::Thing& thing = t.things[k].emplace(WareTables::Thing{});
      thing.sheet = proof(of->sheet);
      thing.icon = of->sheet.field("icon");
      thing.group = of->sheet.field("group");
      thing.order = of->sheet.field("order");
      thing.sell = of->sheet.field("sell");
      thing.layout = &*of;
      thing.kind = of->kind;
      for (const auto* const tables : {&of->infos, &of->words}) {
        for (const std::uint32_t id : *tables) {
          thing.texts.push_back(TextProof{});
          thing.texts.back().table = id;
        }
      }
    }
  }
}

ErBackend::~ErBackend() = default;

std::uint64_t ErBackend::now_ms() const noexcept { return sys_.now_us() / 1000; }

void ErBackend::trip(Group g, GroupWhy why) noexcept {
  if (!book_.trip(g, why)) return;
  push_lifecycle(proto::Lifecycle{proto::Lifecycle::GroupTripped{g}});
  if (proto::structural(g)) inert_ = true;
}

void ErBackend::fault(Group g) noexcept {
  if (quiet_) {  // the talk's words: told as not read, and no group's fault
    quiet_hurt_ = true;
    return;
  }
  if (reader_.spent()) return;  // a spent budget abandons the snapshot: a soft fault, not the group's
  const auto bit = static_cast<std::uint16_t>(1u << static_cast<unsigned>(g));
  faulted_tick_ = static_cast<std::uint16_t>(faulted_tick_ | bit);
  // On trial: before a group has passed phase A, and at a world's first readings before it has passed phase B there,
  // those tests alone judge it. The game may fill some of its objects after the player's own is there.
  if (building_ && (book_.state(g) == proto::GroupState::Untested || (phase_b_pending_ && !book_.phase_b(g)))) return;
  if (opts_.steady && building_) {
    // Steady reading: noted, and counted when the snapshot is done, if the group faulted in the one before too, and at
    // most once in fault_gap_ms.
    faulted_now_ = static_cast<std::uint16_t>(faulted_now_ | bit);
    return;
  }
  count_fault(g);
}

void ErBackend::count_spaced(Group g) noexcept {
  std::uint64_t& at = fault_at_[static_cast<std::size_t>(g)];
  const std::uint64_t now = std::max<std::uint64_t>(now_ms(), 1);
  if (at != 0 && now - at < opts_.fault_gap_ms) return;
  at = now;
  count_fault(g);
}

void ErBackend::standing_fault(Group g) noexcept {
  if (!opts_.steady || !building_ || reader_.spent()) return fault(g);
  const auto bit = static_cast<std::uint16_t>(1u << static_cast<unsigned>(g));
  faulted_tick_ = static_cast<std::uint16_t>(faulted_tick_ | bit);
  if (book_.state(g) == proto::GroupState::Untested || (phase_b_pending_ && !book_.phase_b(g))) return;
  count_spaced(g);
}

void ErBackend::fill_health(proto::ReadHealth& out) const noexcept {
  book_.fill(out);
  out.strikers_known = b_.field(Fld::ChrLastHit) != nullptr;
  out.player_striker_known = player_striker_read_;
}

void ErBackend::count_fault(Group g) noexcept {
  if (book_.hard_fault(g, now_ms())) {
    push_lifecycle(proto::Lifecycle{proto::Lifecycle::GroupTripped{g}});
    if (proto::structural(g)) inert_ = true;
  }
}

void ErBackend::soft(Group g) noexcept { ++soft_[static_cast<std::size_t>(g)]; }

void ErBackend::remember(Group g, std::uint64_t address, std::uint64_t value) noexcept {
  if (!opts_.steady || !building_ || word_count_ >= words_.size()) return;
  words_[word_count_++] = Word{g, address, value};
}

// Reads every remembered word again: each static's instance, each object's table of methods, the near list's ends.
// One that cannot be read now, or reads otherwise, means the structure changed while the snapshot was being read.
bool ErBackend::structure_held(const GameThread& gt) {
  for (std::size_t i = 0; i < word_count_ && i < words_.size(); ++i) {
    const auto again = reader_.copy<std::uint64_t>(gt, words_[i].group, words_[i].address);
    if (!again || *again != words_[i].value) return false;
  }
  return true;
}

void ErBackend::push_lifecycle(const proto::Lifecycle& l) noexcept {
  if (life_count_ >= life_.size()) return;  // the core rebuilds what it lost from the snapshots (C2)
  life_[(life_head_ + life_count_) % life_.size()] = l;
  ++life_count_;
}

bool ErBackend::pop_lifecycle(proto::Lifecycle& out) noexcept {
  if (life_count_ == 0) return false;
  out = life_[life_head_];
  life_head_ = (life_head_ + 1) % life_.size();
  --life_count_;
  return true;
}

std::shared_ptr<const std::vector<std::uint32_t>> ErBackend::take_retired() noexcept {
  for (auto& r : retired_) {
    if (r) return std::move(r);
  }
  return nullptr;
}

// ---- Objects ----

std::optional<ObjView> ErBackend::object(const GameThread& gt, Group g, Cls c, std::uint64_t address, std::size_t slot,
                                         bool* mismatch, bool hard) {
  const ClassLayout* layout = b_.cls(c);
  const std::uint32_t size = b_.size_of(c);  // the copy, then the far fields' own bytes
  if (layout == nullptr || size == 0 || address == 0) return std::nullopt;
  const std::span<std::byte> dst = scratch_->slot(slot, size);
  const std::uint32_t copy = size - layout->far_bytes;
  bool read = dst.size() >= size && (copy == 0 || reader_.copy_into(gt, g, address, dst.first(copy), 8).has_value());
  // A far field (WHY§506) lies past the copy, in a large object: it is read where it is, by a copy of its own.
  for (const FieldLayout& f : layout->fields) {
    if (!read || !f.is_far) continue;
    if (!summons_ && (&f == b_.field(Fld::SummonList) || &f == b_.field(Fld::SummonGroups) ||
                      &f == b_.field(Fld::SummonCount))) {
      // The leads of the summoned are read only where the caller asked (set_summons): otherwise their bytes read
      // nothing, and no read is spent on them.
      std::fill_n(dst.begin() + f.far_at, f.size, std::byte{0});
      continue;
    }
    if (&f == b_.field(Fld::PartsTurnCopies)) {
      // The way to the copies of a body's heading: turn_place reads it by itself, and nobody else does.
      std::fill_n(dst.begin() + f.far_at, f.size, std::byte{0});
      continue;
    }
    if (slot != kRenderChr && &f == b_.field(Fld::ChrFigure)) {
      // The way to a body's joints is asked for by the render feed alone.
      std::fill_n(dst.begin() + f.far_at, f.size, std::byte{0});
      continue;
    }
    if (!menu_leads_ && &f == b_.field(Fld::NpcMenu)) {
      // Likewise the far lead of the game's menus (set_menu_leads).
      std::fill_n(dst.begin() + f.far_at, f.size, std::byte{0});
      continue;
    }
    read = reader_.copy_into(gt, g, address + f.off, dst.subspan(f.far_at, f.size), 1).has_value();
  }
  if (!read) {
    if (hard) fault(g);
    return std::nullopt;
  }
  const ObjView view(dst);
  const VtableSet& set = d_.vtables(c);
  if (!set.empty()) {
    std::uint64_t vt = 0;
    std::memcpy(&vt, dst.data(), sizeof vt);
    if (!set.contains(vt)) {
      if (mismatch != nullptr) *mismatch = true;
      return std::nullopt;
    }
    remember(g, address, vt);  // steady reading: the object is still of this class when the snapshot is done
  }
  return view;
}

void ErBackend::read_statics(const GameThread&) {
  // R5: nothing of the last tick is kept; each item's static is re-read on first use this tick (item_object).
  inst_.fill(0);
}

std::optional<ObjView> ErBackend::item_object(const GameThread& gt, Group g, Item item, bool hard) {
  const std::size_t i = roles::index(item);
  const auto cls = roles::class_of(item);
  const auto slot_addr = d_.address(item);
  if (!cls || !slot_addr) return std::nullopt;
  // inst_[i] holds the instance (bit 0 clear) once its static is read this tick; tick_[i] says how its object went.
  std::uint8_t& state = tick_[i];
  if (state == kObjectFailed || state == kNull) return std::nullopt;
  const std::uint32_t size = b_.size_of(*cls);
  if (state == kObjectOk) return ObjView(scratch_->slot(kItems + i, size));
  if (state == kUnread) {
    const auto inst = reader_.copy<std::uint64_t>(gt, g, *slot_addr);
    if (!inst) {
      if (hard) fault(g);
      state = kObjectFailed;
      return std::nullopt;
    }
    inst_[i] = *inst;
    state = kStaticRead;
    remember(g, *slot_addr, *inst);  // steady reading: the static still holds this instance at the snapshot's end
  }
  if (inst_[i] == 0) {
    state = kNull;  // null: not a fault (the title, a load), simply nothing to read
    return std::nullopt;
  }
  bool mismatch = false;
  const auto view = object(gt, g, *cls, inst_[i], kItems + i, &mismatch, hard);
  if (!view) {
    state = kObjectFailed;
    if (mismatch) {
      // R5 #3: the object moved or was torn down. Skipped this tick; a hard fault only once it has been another for
      // test_misses ticks in a row with the main player present, and then on each tick that it still is.
      ++vtable_skips_;
      if (vt_miss_[i] < 255) ++vt_miss_[i];
      if (vt_miss_[i] >= opts_.test_misses && main_player_ != 0 && hard) standing_fault(g);
    }
    return std::nullopt;
  }
  vt_miss_[i] = 0;
  state = kObjectOk;
  return view;
}

// ---- The snapshot ----

proto::Capabilities ErBackend::probe(const GameThread&) {
  proto::Capabilities caps;
  for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
    if (book_.state(static_cast<Group>(g)) == proto::GroupState::Ok) caps.groups = caps.groups | proto::bit_of(static_cast<Group>(g));
  }
  return caps;
}

Expected<void, proto::ReadError> ErBackend::snapshot(const GameThread& gt, proto::WorldSnapshot& out) {
  if (inert_) return Unexpected{proto::ReadError::Inert};
  reading_since_us_ = sys_.now_us();
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  building_ = true;
  word_count_ = 0;
  faulted_now_ = 0;
  faulted_tick_ = 0;
  player_striker_read_ = false;
  // Steady reading's ends: the reading dropped, with nothing counted against any group.
  const auto unsteady = [&](std::uint64_t& counter) -> Expected<void, proto::ReadError> {
    ++counter;
    building_ = false;
    faulted_before_ = 0;  // the next reading is judged on its own
    fill_health(out.health);
    return Unexpected{proto::ReadError::Unsteady};
  };
  out.session = proto::Session{};
  out.life = proto::Life{};
  out.ui = proto::Ui{};
  out.player.reset();
  out.place.reset();
  out.clock.reset();
  out.camera.reset();
  out.boss = proto::Boss{};
  out.chars.clear();
  out.flags.reset();
  out.new_text.clear();
  out.new_params.clear();

  read_lifecycle(gt, out.life);
  if (opts_.steady && !reader_.spent()) look_at_objects(gt);
  if (opts_.steady && !reader_.spent()) {
    // A change of the lifecycle is published at its second sighting running: the first reading that shows it is
    // dropped, so that a pointer or a screen caught between two states starts no playthrough and ends none.
    const LifeSeen seen{true, out.life.main_player, out.life.screen};
    const auto same = [](const LifeSeen& a, const LifeSeen& b) {
      return a.known == b.known && a.main_player == b.main_player && a.screen == b.screen;
    };
    if (!life_published_.known) {
      life_published_ = seen;
    } else if (!same(seen, life_published_)) {
      if (same(seen, life_waiting_)) {
        life_published_ = seen;
        life_waiting_ = LifeSeen{};
      } else {
        life_waiting_ = seen;
        return unsteady(steady_.held);
      }
    } else {
      life_waiting_ = LifeSeen{};
    }
  }
  if (out.life.screen == proto::Screen::Loading) {
    mode_ = ReadMode::Loading;  // R11: the lifecycle subset only
  } else if (!out.life.main_player || out.life.screen == proto::Screen::Title) {
    mode_ = ReadMode::Dormant;
  } else {
    mode_ = ReadMode::Full;
  }
  // What phase A left untested, its objects not there then: the title's own statics, and at a world's first readings
  // the ones that only a loaded save has. Never before the title and never during a loading screen, where the game is
  // making and unmaking them.
  const bool up = game_up(out.life);
  if (up) (void)test_groups(gt, false);
  if (mode_ != ReadMode::Loading && book_.live(Group::Session)) read_session(gt, out);
  if (mode_ == ReadMode::Full) {
    if (book_.state(Group::Session) == proto::GroupState::Ok && !solo(out.session)) mode_ = ReadMode::Dormant;
  }
  if (!out.life.main_player || mode_ == ReadMode::Loading) {
    in_world_ = false;
    seen_count_ = 0;
    kept_n_ = 0;
    called_ = Called{};
    invading_ = Called{};
    invaders_n_ = 0;
  }
  if (mode_ == ReadMode::Full) {
    if (!in_world_ || again_) {
      in_world_ = true;
      again_ = false;
      phase_b_pending_ = true;
      ready_told_ = false;
      wrong_.fill(0);
      seen_as_n_ = 0;
      for (std::size_t g = 0; g < proto::kGroupCount; ++g) book_.set_phase_b(static_cast<Group>(g), false);
      last_play_time_.reset();
    }
    if (ok(Group::Player)) (void)read_player(gt, out);
    if (ok(Group::Camera)) read_camera(gt, out);
    if (ok(Group::World)) read_world(gt, out);
    if (ok(Group::Ui)) read_ui(gt, out);
    if (ok(Group::Place)) read_place(gt, out);
    if (ok(Group::Flags) && phase_b_pending_ && !book_.phase_b(Group::Flags)) {
      // No flag is told before the known one reads as it must in this world.
      book_.set_phase_b(Group::Flags, flags_phase_b(gt));
    }
    if (flag_frame_due_ && ok(Group::Flags) && book_.phase_b(Group::Flags)) read_flags(gt, out);
  }
  if (up) (void)test_groups(gt, true);
  // Last of the frame's parts, so that a tight budget drops it first and nothing else (Engine's K771).
  if (mode_ == ReadMode::Full && ok(Group::World)) {
    const std::size_t near = seen_count_;
    read_followed(gt, out);
    read_invaders(gt, out);
    keep_missed(gt, out, near);
  }
  // Steady reading: the structure this snapshot rests on must still be what it was, before anything is concluded
  // from it (a playthrough's start, phase B) or counted against a group.
  if (opts_.steady && !reader_.spent() && !structure_held(gt)) return unsteady(steady_.torn);
  // The names and rows asked for: an answer leaves its queue, so it is given only in a reading that stands.
  if (mode_ == ReadMode::Full) read_requests(gt, out);
  if (mode_ == ReadMode::Full && phase_b_pending_ && !reader_.spent()) {
    phase_b(gt, out);
    phase_b_pending_ = false;  // until every group is judged
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      const auto group = static_cast<Group>(g);
      phase_b_pending_ = phase_b_pending_ || (book_.live(group) && !book_.phase_b(group));
    }
  }
  if (mode_ == ReadMode::Full && !reader_.spent()) playthrough_ready(out);
  if (mode_ == ReadMode::Full && talk_busy_ && talk_told_n_ == 0 && !reader_.spent()) read_talk(gt);
  if (mode_ == ReadMode::Full && wares_busy_ && wares_told_n_ == 0 && !reader_.spent()) read_wares(gt);
  building_ = false;
  if (opts_.steady && !reader_.spent()) {
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      const auto bit = static_cast<std::uint16_t>(1u << g);
      if ((faulted_now_ & bit) == 0) continue;
      if ((faulted_before_ & bit) != 0) {
        count_spaced(static_cast<Group>(g));  // twice running: the group's fault
      } else {
        ++steady_.unconfirmed;
      }
    }
    faulted_before_ = faulted_now_;
  }
  fill_health(out.health);
  if (reader_.spent()) return Unexpected{proto::ReadError::BudgetSpent};
  if (inert_) return Unexpected{proto::ReadError::Faulted};
  return {};
}

void ErBackend::look_at_objects(const GameThread& gt) {
  if (objects_wait_ != 0) {
    --objects_wait_;
    return;
  }
  objects_wait_ = kObjectsEvery - 1;
  objects_known_ = objects_there_ = 0;
  for (std::size_t i = 0; i < roles::kItemCount; ++i) {
    const auto item = static_cast<Item>(i);
    const auto slot = d_.address(item);
    if (!slot || roles::info(item).kind == roles::ItemKind::Function || item == Item::ModuleHandle) continue;
    objects_known_ |= 1u << i;
    const auto at = reader_.copy<std::uint64_t>(gt, Group::Session, *slot);
    if (at && *at != 0) objects_there_ |= 1u << i;
  }
}

void ErBackend::read_lifecycle(const GameThread& gt, proto::Life& life) {
  // The lifecycle subset (ARCH §6.1): the main player (world), the screen state and the load counter (ui).
  main_player_ = 0;
  if (book_.live(Group::World)) {
    if (const auto chars = item_object(gt, Group::World, Item::Characters)) {
      main_player_ = chars->ptr(b_.field(Fld::MainPlayer)).value_or(0);
    }
  }
  life.main_player = main_player_ != 0;
  // The screen is everyone's: it is read even once the ui group is off, or no world would ever begin again.
  if (const auto menus = item_object(gt, Group::Ui, Item::Menus)) {
    const auto raw = menus->integer(b_.field(Fld::Screen));
    const auto* t = b_.table(Enum::Screen);
    const auto name = raw && t != nullptr ? t->name_of(*raw) : std::nullopt;
    if (name) {
      life.screen = enum_of<proto::Screen>(name, {{"InGame", proto::Screen::InGame},
                                                  {"Loading", proto::Screen::Loading},
                                                  {"Title", proto::Screen::Title}},
                                           proto::Screen::Unknown);
    } else if (raw) {
      odd_screen_ = static_cast<std::uint32_t>(*raw);  // a screen we have no word for: unknown while it stands
    }
  }
  if (d_.address(Item::Loading)) {
    if (const auto loading = item_object(gt, Group::Ui, Item::Loading)) {
      if (const auto n = loading->integer(b_.field(Fld::LoadCounter)); n && *n >= 0 && *n <= 0xFFFF'FFFF) {
        life.load_counter = static_cast<std::uint32_t>(*n);
      }
    }
  }
}

void ErBackend::read_session(const GameThread& gt, proto::WorldSnapshot& out) {
  // What the layout carries of the three must read as solo, and what it doesn't is not asked (O230): the snapshot says
  // which, so that a value never read is told from one that reads otherwise.
  out.session.carries_role = b_.carries(Fld::Role);
  out.session.carries_my_world = b_.carries(Fld::MyWorld);
  out.session.carries_lobby = b_.carries(Fld::Lobby);
  if (out.session.carries_lobby) {
    const auto session = item_object(gt, Group::Session, Item::Session);
    if (!session) return;
    const auto raw = session->integer(b_.field(Fld::Lobby));
    const auto* t = b_.table(Enum::Lobby);
    const auto name = raw && t != nullptr ? t->name_of(*raw) : std::nullopt;
    if (!name) {
      fault(Group::Session);
      return;
    }
    out.session.lobby = enum_of<proto::LobbyState>(name, {{"None", proto::LobbyState::None},
                                                          {"Hosting", proto::LobbyState::Hosting},
                                                          {"Joined", proto::LobbyState::Joined},
                                                          {"Other", proto::LobbyState::Other}},
                                                   proto::LobbyState::Unknown);
  }
  // The role and the own-world flag, from the player's sheet through the save data (Unknown at the title, where the
  // sheet may be empty).
  const bool sheet = out.session.carries_role || out.session.carries_my_world;
  if (const auto save = sheet ? item_object(gt, Group::Session, Item::SaveData) : std::nullopt) {
    const auto pd_addr = save->ptr(b_.field(Fld::SavePlayerData));
    if (pd_addr && *pd_addr != 0) {
      if (const auto pd = object(gt, Group::Session, Cls::PlayerData, *pd_addr, kPlayerData)) {
        const FieldLayout* const role = b_.field(Fld::Role);
        const auto raw = role != nullptr ? pd->integer(role) : std::nullopt;
        const auto* t = b_.table(Enum::Role);
        const auto name = raw && t != nullptr ? t->name_of(*raw) : std::nullopt;
        if (name) {
          out.session.role = enum_of<proto::MultiplayRole>(name, {{"Host", proto::MultiplayRole::Host},
                                                                  {"Cooperator", proto::MultiplayRole::Cooperator},
                                                                  {"Invader", proto::MultiplayRole::Invader},
                                                                  {"Other", proto::MultiplayRole::Other}},
                                                           proto::MultiplayRole::Unknown);
        } else if (out.session.carries_role && out.life.main_player) {
          fault(Group::Session);  // in the world the role must be one the layout names
        }
        if (const FieldLayout* const mine = b_.field(Fld::MyWorld)) {
          const auto v = pd->integer(mine);
          out.session.is_my_world = v && *v != 0 && ObjView::in_range(mine, *v);
        }
      }
    }
  }
  // The player set: its non-null entries.
  if (out.life.main_player) {
    if (const auto chars = item_object(gt, Group::World, Item::Characters)) {
      const auto set = chars->ptr(b_.field(Fld::PlayerSet));
      const auto len = chars->integer(b_.field(Fld::PlayerSetLen));
      const std::uint32_t stride = b_.stride_of(Cls::PlayerSlot);
      if (set && len && *set != 0 && *len > 0 && stride >= 8) {
        const auto n = static_cast<std::uint32_t>(std::min<std::int64_t>(*len, 16));
        const std::span<std::byte> buf = scratch_->players().first(std::min<std::size_t>(std::size_t{n} * stride, 4096));
        if (buf.size() == std::size_t{n} * stride && reader_.copy_into(gt, Group::Session, *set, buf, 8)) {
          std::uint8_t count = 0;
          bool self = false;
          for (std::uint32_t k = 0; k < n; ++k) {
            const ObjView slot(buf.subspan(std::size_t{k} * stride, stride));
            const std::uint64_t chr = slot.ptr(b_.field(Fld::SlotChr)).value_or(0);
            count += chr != 0 ? 1 : 0;
            self = self || (chr != 0 && chr == main_player_);
          }
          // O230 (a): a set of one that holds the player. A set without them is not the players' set: it counts no one,
          // and no world of it is clean.
          out.session.player_set_len = self ? count : std::uint8_t{0};
        } else {
          fault(Group::Session);
        }
      } else if (len && *len < 0) {
        fault(Group::Session);
      }
    }
  }
  out.session.anticheat = false;  // C14's atomics are the DLL's (part 6): it fills them in
  out.session.ersc_loaded = false;
}

bool ErBackend::confirmed(Fld f) const noexcept {
  const FieldLayout* const field = b_.field(f);
  const ClassLayout* const cls = b_.cls(roles::spec(f).cls);
  return field != nullptr && cls != nullptr && field->status.value_or(cls->status) == LayoutStatus::Confirmed;
}

// The number of the animation a character is in, through its parts: nothing where the table places it nowhere, or a copy
// failed (which charges no group: nothing else rests on it).
std::optional<std::int64_t> ErBackend::animation_of(const GameThread& gt, const ObjView& parts) {
  const auto at = parts.ptr(b_.field(Fld::PartsAnimation));
  if (!at || *at == 0 || *at % 8 != 0) return std::nullopt;
  const auto held = object(gt, Group::World, Cls::Animation, *at, kAnimation, nullptr, false);
  return held ? held->integer(b_.field(Fld::AnimationNumber)) : std::nullopt;
}

ErBackend::Parts ErBackend::read_parts(const GameThread& gt, const ObjView& chr_obj, proto::Meter& hp,
                                       std::array<float, 3>& pos, std::int32_t* recv_dmg, std::uint8_t* throw_state,
                                       bool* reels, proto::Meter* fp, proto::Meter* stamina, BodyLeads* leads, bool hard) {
  const auto parts_addr = chr_obj.ptr(b_.field(Fld::ChrParts));
  if (!parts_addr) return Parts::Wrong;
  if (*parts_addr == 0) return Parts::Gone;
  const auto parts = object(gt, Group::World, Cls::Parts, *parts_addr, kParts, nullptr, hard);
  if (!parts) return Parts::Wrong;
  const auto vit_addr = parts->ptr(b_.field(Fld::PartsVitals));
  const auto mot_addr = parts->ptr(b_.field(Fld::PartsMotion));
  if (!vit_addr || !mot_addr) return Parts::Wrong;
  if (*vit_addr == 0 || *mot_addr == 0) return Parts::Gone;
  const auto vit = object(gt, Group::World, Cls::Vitals, *vit_addr, kVitals, nullptr, hard);
  if (!vit) return Parts::Wrong;
  const auto meter = [&](Fld cur, Fld max) -> std::optional<proto::Meter> {
    const auto c = vit->integer(b_.field(cur));
    const auto m = vit->integer(b_.field(max));
    if (!c || !m || *c < 0 || *m < 0 || *c > 0xFFFF'FFFF || *m > 0xFFFF'FFFF) return std::nullopt;
    return proto::Meter{static_cast<std::uint32_t>(*c), static_cast<std::uint32_t>(*m)};
  };
  const auto h = meter(Fld::Hp, Fld::MaxHp);
  if (!h) return Parts::Wrong;
  hp = *h;
  if (fp != nullptr) *fp = meter(Fld::Fp, Fld::MaxFp).value_or(proto::Meter{});
  if (stamina != nullptr) *stamina = meter(Fld::Stamina, Fld::MaxStamina).value_or(proto::Meter{});
  // Round 48's leads: a snapshot says them only once the table calls their places confirmed (Engine's K707).
  if (leads != nullptr && confirmed(Fld::Noticed)) leads->noticed = vit->integer(b_.field(Fld::Noticed));
  const auto mot = object(gt, Group::World, Cls::Motion, *mot_addr, kMotion, nullptr, hard);
  if (!mot) return Parts::Wrong;
  for (std::size_t i = 0; i < 3; ++i) pos[i] = mot->f32(b_.field(Fld::Pos), i).value_or(NAN);
  if (!finite3(pos)) return Parts::Wrong;
  if (leads != nullptr && confirmed(Fld::PartsAnimation) && confirmed(Fld::AnimationNumber)) {
    leads->animation = animation_of(gt, *parts);
  }
  if (book_.live(Group::Combat)) {
    if (recv_dmg != nullptr || reels != nullptr) {
      const auto a = parts->ptr(b_.field(Fld::PartsReaction));
      if (a && *a != 0) {
        if (const auto r = object(gt, Group::Combat, Cls::Reaction, *a, kReaction, nullptr, hard)) {
          if (const FieldLayout* f = b_.field(Fld::RecvDmg); f != nullptr && recv_dmg != nullptr) {
            *recv_dmg = static_cast<std::int32_t>(r->integer(f).value_or(0));
          }
          if (const FieldLayout* f = b_.field(Fld::Reels); f != nullptr && reels != nullptr) {
            *reels = r->integer(f).value_or(0) != 0;
          }
        }
      }
    }
    if (throw_state != nullptr) {
      const auto a = parts->ptr(b_.field(Fld::PartsGrip));
      if (a && *a != 0) {
        const auto part = object(gt, Group::Combat, Cls::Grip, *a, kGrip, nullptr, hard);
        const std::uint64_t node = part ? part->ptr(b_.field(Fld::GripNodeAt)).value_or(0) : 0;
        const auto r = node != 0 ? object(gt, Group::Combat, Cls::GripNode, node, kGripNode, nullptr, hard) : std::nullopt;
        if (r) {
          const auto t = r->integer(b_.field(Fld::Throw)).value_or(0);
          if (t < 0 || t > 6) {
            if (hard) fault(Group::Combat);  // ARCH §6.7: the throw state lies in 0 to 6
          } else {
            *throw_state = static_cast<std::uint8_t>(t);
          }
        }
      }
    }
  }
  return Parts::Read;
}

std::uint32_t ErBackend::gear_at(const ObjView& sheet, std::uint32_t place) const {
  const FieldLayout* const gear = b_.field(Fld::Gear);
  if (gear == nullptr || place >= gear->len) return 0;
  const std::size_t at = std::size_t{gear->at()} + std::size_t{place} * gear->stride;
  if (at + gear->stride > sheet.bytes().size()) return 0;
  const std::int64_t number = ObjView(sheet.bytes().subspan(at, gear->stride)).integer(b_.field(Fld::ItemValue)).value_or(0);
  return number <= 0 || number >= 0xFFFF'FFFF ? 0 : static_cast<std::uint32_t>(number);  // (all ones: nothing there)
}

std::optional<std::size_t> ErBackend::slot_in_use(const ObjView& sheet, std::size_t slots, Fld which) const {
  if (slots == 1) return 0;  // a hand of one slot has no other
  const auto at = sheet.integer(b_.field(which));
  if (!at || *at < 0 || static_cast<std::size_t>(*at) >= slots) return std::nullopt;
  return static_cast<std::size_t>(*at);
}

bool ErBackend::read_player(const GameThread& gt, proto::WorldSnapshot& out) {
  bool mismatch = false;
  const auto p = object(gt, Group::Player, Cls::PlayerCharacter, main_player_, kPlayer, &mismatch);
  if (!p) {
    if (mismatch) {
      ++vtable_skips_;
      soft(Group::Player);
    }
    return false;
  }
  proto::Player pl;
  pl.handle = proto::ChrHandle{p->u64(b_.field(Fld::ChrHandle)).value_or(0)};
  pl.block = proto::BlockId{static_cast<std::uint32_t>(p->integer(b_.field(Fld::ChrBlock)).value_or(0))};
  if (book_.live(Group::Combat)) {
    if (const auto h = p->u64(b_.field(Fld::PlayerLockedOn)); h && is_handle(*h)) pl.locked_on = proto::ChrHandle{*h};
    if (const auto h = p->u64(b_.field(Fld::ChrLastHit)); h && is_handle(*h)) pl.last_hit_by = proto::ChrHandle{*h};
  }
  if (const auto h = p->u64(b_.field(Fld::ChrFelledBy)); h && is_handle(*h)) pl.felled_by = proto::ChrHandle{*h};
  if (const auto* ride = b_.table(Enum::Ride)) {
    if (const auto raw = p->integer(b_.field(Fld::PlayerRide))) pl.riding = ride->name_of(*raw) == std::optional<std::string_view>("Riding");
  }
  std::int32_t recv = 0;
  // What isn't there (a part, the save data, the game state, the sheet) is no fault: the game makes a world and unmakes
  // it piece by piece, and the title has no game state. This reading then has no player.
  const Parts parts = read_parts(gt, *p, pl.hp, pl.pos, &recv, &pl.throw_state, &pl.reels, &pl.fp, &pl.stamina);
  if (parts != Parts::Read) {
    if (parts == Parts::Wrong) fault(Group::Player);
    return false;
  }
  // The main player's death is its health at nothing while its object is there (WHY§657). The bit that marks a dead
  // character of the world does not mark it: in the twentieth round the health read nothing for eleven seconds with
  // that bit clear in every frame (WHY§655). No field is confirmed for the player's own death yet.
  pl.dead = pl.hp.cur == 0;
  const auto save = item_object(gt, Group::Player, Item::SaveData);
  const auto game = item_object(gt, Group::Player, Item::GameState);
  if (!save || !game) return false;  // (one that is there and can't be read has had its fault)
  const auto play = save->integer(b_.field(Fld::PlayTime));
  const auto deaths = save->integer(b_.field(Fld::Deaths));
  const FieldLayout* const ng_field = b_.field(Fld::NgLevel);  // a development build may lack it: the first journey
  const auto ng = ng_field != nullptr ? save->integer(ng_field) : std::optional<std::int64_t>{0};
  const auto slot = game->integer(b_.field(Fld::SaveSlot));
  if (!play || !deaths || !ng || !slot || *play < 0 || *deaths < 0 || *ng < 0 || *ng > 255 || *slot < 0 ||
      *slot > 255 || !ObjView::in_range(b_.field(Fld::SaveSlot), *slot) ||
      (ng_field != nullptr && !ObjView::in_range(ng_field, *ng))) {
    fault(Group::Player);
    return false;
  }
  // Play time never goes back within a playthrough (ARCH §6.7): where it does, the save data are another character's by
  // now, or empty while the game unmakes the world. The next reading begins a world of its own.
  if (last_play_time_ && static_cast<std::uint64_t>(*play) < *last_play_time_) {
    again_ = true;
    return false;
  }
  last_play_time_ = static_cast<std::uint64_t>(*play);
  pl.play_time_ms = static_cast<std::uint64_t>(*play);
  pl.deaths = static_cast<std::uint32_t>(std::min<std::int64_t>(*deaths, 0xFFFF'FFFF));
  pl.ng_lvl = static_cast<std::uint8_t>(*ng);
  pl.save_slot = static_cast<std::uint8_t>(*slot);
  pl.boss_flag = save->integer(b_.field(Fld::BossFight)).value_or(0) != 0;
  const auto pd_addr = save->ptr(b_.field(Fld::SavePlayerData));
  if (pd_addr && *pd_addr == 0) return false;
  const auto pd = pd_addr ? object(gt, Group::Player, Cls::PlayerData, *pd_addr, kPlayerData) : std::nullopt;
  if (!pd) {
    fault(Group::Player);
    return false;
  }
  const auto level = pd->integer(b_.field(Fld::Level));
  if (!level || *level < 0 || *level > 0xFFFF || !ObjView::in_range(b_.field(Fld::Level), *level)) {
    fault(Group::Player);
    return false;
  }
  pl.level = static_cast<std::uint16_t>(*level);
  pl.archetype = static_cast<std::uint8_t>(pd->integer(b_.field(Fld::Archetype)).value_or(0));
  pl.runes_held = static_cast<std::uint32_t>(std::clamp<std::int64_t>(pd->integer(b_.field(Fld::Runes)).value_or(0), 0,
                                                                      0xFFFF'FFFF));
  if (const auto* body = b_.table(Enum::Body)) {
    const auto raw = pd->integer(b_.field(Fld::Body));
    pl.body = enum_of<proto::BodyType>(raw ? body->name_of(*raw) : std::nullopt,
                                       {{"A", proto::BodyType::A}, {"B", proto::BodyType::B}}, proto::BodyType::Unknown);
  }
  // The gear: the weapon in each hand, and the four pieces worn.
  if (const auto& places = d_.layout().gear()) {
    const auto piece = [&](std::uint32_t place) {
      const std::uint32_t number = gear_at(*pd, place);
      return std::ranges::find(places->bare, number) != places->bare.end() ? 0 : number;
    };
    const auto held = [&](const std::vector<std::uint32_t>& slots, Fld which) {
      const auto at = slot_in_use(*pd, slots.size(), which);
      return at ? piece(slots[*at]) : 0;
    };
    const auto& worn = places->armour;
    pl.gear = proto::Gear{held(places->right, Fld::RightSlot), held(places->left, Fld::LeftSlot), piece(worn[0]),
                          piece(worn[1]), piece(worn[2]), piece(worn[3]), proto::Hold::Unknown};
    if (const auto* hold = b_.table(Enum::Hold)) {
      const auto raw = pd->integer(b_.field(Fld::HowHeld));
      pl.gear.hold = enum_of<proto::Hold>(raw ? hold->name_of(*raw) : std::nullopt,
                                          {{"OneEach", proto::Hold::OneEach},
                                           {"RightInBoth", proto::Hold::RightInBoth},
                                           {"LeftInBoth", proto::Hold::LeftInBoth}},
                                          proto::Hold::Unknown);
    }
  }
  note_identity(*pd, pl);
  pl.statuses = proto::StatusSet::None;  // status stays off until S8 (O40)
  out.player = pl;
  if (book_.state(Group::Player) == proto::GroupState::Untested) book_.set_ok(Group::Player);
  return true;
}

namespace {

// A copied view's transform, field of view and aspect. ARCH §6.7: an orthonormal rotation (rows of length 1 ± 0.01,
// orthogonal within 0.01), and a field of view of 0.02 to 2.5 rad: the game films its own scenes through a long lens
// (WHY§1746), and three faults trip the group for good.
template <class Layout>
bool view_of(const Layout& b, const ObjView& view, std::array<float, 16>& m, float& fov, float& aspect) {
  for (std::size_t i = 0; i < 16; ++i) m[i] = view.f32(b.field(Fld::ViewMatrix), i).value_or(NAN);
  fov = view.f32(b.field(Fld::ViewFov)).value_or(NAN);
  aspect = view.f32(b.field(Fld::ViewAspect)).value_or(0.0f);
  if (!std::isfinite(fov) || fov < 0.02f || fov > 2.5f) return false;
  for (std::size_t r = 0; r < 3; ++r) {
    const float len = std::sqrt(m[4 * r] * m[4 * r] + m[4 * r + 1] * m[4 * r + 1] + m[4 * r + 2] * m[4 * r + 2]);
    if (!std::isfinite(len) || std::fabs(len - 1.0f) > 0.01f) return false;
    for (std::size_t s = r + 1; s < 3; ++s) {
      const float dot = m[4 * r] * m[4 * s] + m[4 * r + 1] * m[4 * s + 1] + m[4 * r + 2] * m[4 * s + 2];
      if (std::fabs(dot) > 0.01f) return false;
    }
  }
  return true;
}

}  // namespace

void ErBackend::read_camera(const GameThread& gt, proto::WorldSnapshot& out) {
  cam_ok_ = false;
  const auto cam = item_object(gt, Group::Camera, Item::Camera);
  if (!cam) return;
  const auto view_addr = cam->ptr(b_.field(Fld::View));
  if (!view_addr || *view_addr == 0) return;
  const auto view = object(gt, Group::Camera, Cls::View, *view_addr, kView);
  if (!view) return;
  if (!view_of(b_, *view, cam_, cam_fov_, cam_aspect_)) {
    fault(Group::Camera);
    return;
  }
  cam_ok_ = true;
  view_ends_ = {view->f32(b_.field(Fld::ViewNear)).value_or(0.0f), view->f32(b_.field(Fld::ViewFar)).value_or(0.0f)};
  out.camera = proto::CameraView{cam_, cam_fov_, cam_aspect_};  // the journey's pictures' crop (S14.3.e)
  if (book_.state(Group::Camera) == proto::GroupState::Untested) book_.set_ok(Group::Camera);
}

// One character of a snapshot from its object's copy: the near list's, or one followed there by its handle, whose reads
// charge no group (`hard` off).
ErBackend::Body ErBackend::read_chr(const GameThread& gt, const ObjView& c, const proto::WorldSnapshot& out, float dist,
                                    proto::Chr& ch, bool hard) {
  const bool combat = book_.live(Group::Combat);
  // The camera's forward, for the bearing: the view's third row, flattened (S1 confirms the convention).
  const float fx = cam_ok_ ? cam_[8] : 0.0f, fz = cam_ok_ ? cam_[10] : 0.0f;
  ch.handle = proto::ChrHandle{c.u64(b_.field(Fld::ChrHandle)).value_or(0)};
  ch.param = static_cast<std::uint32_t>(c.integer(b_.field(Fld::ChrParam)).value_or(0));
  ch.model = static_cast<std::uint32_t>(c.integer(b_.field(Fld::ChrModel)).value_or(0));
  ch.entity = static_cast<std::uint32_t>(c.integer(b_.field(Fld::ChrEntity)).value_or(0));
  ch.kind = static_cast<std::uint8_t>(c.integer(b_.field(Fld::ChrType)).value_or(0));
  ch.team = static_cast<std::uint8_t>(c.integer(b_.field(Fld::ChrTeam)).value_or(0));
  ch.block = proto::BlockId{static_cast<std::uint32_t>(c.integer(b_.field(Fld::ChrBlock)).value_or(0))};
  ch.on_screen = c.bit(b_.field(Fld::ChrOnScreen)).value_or(false);
  // Asked only while a great foe's fight is on, where a helper's team may be the only thing that tells; and never of the
  // spirits, who have a set of their own.
  if (called_.foe != 0 && call_told(false) && set_of(ch.handle.raw) != d_.layout().chr_sets()->summoned) {
    ch.called = called_by(ch.kind, ch.team, c.bit(b_.field(Fld::ChrSwitchedOn)));
  }
  if (const auto h = c.u64(b_.field(Fld::ChrFelledBy)); h && is_handle(*h)) ch.felled_by = proto::ChrHandle{*h};
  if (combat) {
    if (const auto h = c.u64(b_.field(Fld::ChrLastHit)); h && is_handle(*h)) ch.last_hit_by = proto::ChrHandle{*h};
  }
  std::int32_t recv = 0;
  std::uint8_t thr = 0;
  BodyLeads leads;
  if (read_parts(gt, c, ch.hp, ch.pos, &recv, &thr, &ch.reels, nullptr, nullptr, &leads, hard) != Parts::Read) {
    return reader_.spent() || book_.state(Group::World) == proto::GroupState::Tripped ? Body::Stop : Body::Skip;
  }
  // ARCH §6.7: 0 < max_hp <= 100000 and hp <= max_hp, per entry.
  if (ch.hp.max == 0 || ch.hp.max > 100000 || ch.hp.cur > ch.hp.max) {
    return Body::Skip;
  }
  // Dead by both: the bit alone stood on a foe that fought on (round 41), and every foe that fell had both at once.
  ch.dead = ch.hp.cur == 0 && c.bit(b_.field(Fld::ChrDead)).value_or(false);
  if (!ch.dead) {
    if (leads.animation) ch.rests = rests_in_a_pose(*leads.animation);
    if (leads.noticed && *leads.noticed >= 1) ch.noticed = *leads.noticed > 1;
    // Loaded, near and not there: the reader's own answer, which the core's There then leaves alone.
    if (confirmed(Fld::ChrSwitchedOn)) {
      if (const auto on = c.bit(b_.field(Fld::ChrSwitchedOn))) ch.off = !*on;
    }
  }
  ch.recv_dmg_type = recv;
  ch.throw_state = thr;
  ch.dist_m = out.player ? distance(ch.pos, out.player->pos) : dist;
  if (cam_ok_ && out.player) {
    const float dx = ch.pos[0] - out.player->pos[0], dz = ch.pos[2] - out.player->pos[2];
    const float a = std::atan2(dx * fz - dz * fx, dx * fx + dz * fz);
    ch.bearing_deg = a * 57.29578f;
  } else {
    ch.bearing_deg = NAN;
  }
  return Body::Read;
}

void ErBackend::read_world(const GameThread& gt, proto::WorldSnapshot& out) {
  seen_count_ = 0;
  near_all_ = 0;
  const auto chars = item_object(gt, Group::World, Item::Characters);
  if (!chars) return;
  const FieldLayout* vec = b_.field(Fld::ByDistance);
  const auto begin = chars->u64(vec);
  const auto end = chars->second(vec);
  const std::uint32_t stride = b_.stride_of(Cls::NearEntry);
  // ARCH §6.6 #4: bounds that make sense (aligned, the end not before the start, a whole number of entries, no
  // more than a megabyte of them; an empty list may be two nulls) or a fault. A list longer than a snapshot walks
  // is no fault: the game's held 119 in the open world (WHY§572). Its first kWalkMost entries are looked at, and of
  // those within reach the nearest kWalkEntries are read.
  if (!begin || !end || stride == 0 || (*begin == 0 && *end != 0) || *begin % 8 != 0 || *end < *begin ||
      (*end - *begin) % stride != 0 || *end - *begin > kMaxNearListBytes) {
    fault(Group::World);
    return;
  }
  near_all_ = static_cast<std::uint32_t>((*end - *begin) / stride);
  const std::uint32_t count = std::min(near_all_, kWalkMost);
  // Steady reading: the list's two ends are still these when the snapshot is done.
  if (vec != nullptr && instance(Item::Characters) != 0) {
    remember(Group::World, instance(Item::Characters) + vec->off, *begin);
    remember(Group::World, instance(Item::Characters) + vec->off + 8, *end);
  }
  if (count == 0) return;
  const std::span<std::byte> list = scratch_->list().first(std::min<std::size_t>(std::size_t{count} * stride, scratch_->list().size()));
  if (list.size() != std::size_t{count} * stride || !reader_.copy_into(gt, Group::World, *begin, list, 8)) {
    fault(Group::World);
    return;
  }
  const std::uint32_t keep = most_near();
  const float within = throttled_ ? opts_.throttled_within_m : opts_.keep_within_m;
  const bool combat = book_.live(Group::Combat);
  // Those within reach, nearest first by our own sorting. This reader runs beside the game, and catches the list between
  // being filled anew and being sorted: in 31 of 6,838 lists on the rounds' tapes somebody beyond 40 m stood before one
  // within (Lodestar 55), and a walk that ended there would lose everybody after them (K1150).
  struct Near {
    float dist = 0;
    std::uint32_t place = 0;  // in the list, for two as far
    std::uint64_t at = 0;
  };
  std::array<Near, kWalkMost> all{};
  std::uint32_t there = 0;
  float last = std::numeric_limits<float>::lowest();  // whoever stands at hand is told at less than zero
  for (std::uint32_t k = 0; k < count; ++k) {
    const ObjView entry(list.subspan(std::size_t{k} * stride, stride));
    const auto chr = entry.ptr(b_.field(Fld::NearChr));
    const auto dist = entry.f32(b_.field(Fld::NearDistance));
    if (!chr || !dist || *chr == 0 || *chr % 8 != 0 || !std::isfinite(*dist)) {
      if (k < kWalkEntries) soft(Group::World);
      continue;
    }
    if (*dist <= within) {
      if (*dist + 0.5f < last) soft(Group::World);  // not ascending within 0.5 m: counted, kept
      all[there++] = Near{*dist, k, *chr};
    }
    last = std::max(last, *dist);
  }
  std::sort(all.begin(), all.begin() + there, [](const Near& x, const Near& y) {
    return x.dist != y.dist ? x.dist < y.dist : x.place < y.place;
  });
  // Caught as the game sorts it in place, the list can name one body twice, and another not at all (keep_missed's).
  std::uint32_t once = 0;
  for (std::uint32_t k = 0; k < there; ++k) {
    const auto told = all.begin() + once;
    if (std::any_of(all.begin(), told, [&](const Near& o) { return o.at == all[k].at; })) {
      soft(Group::World);
      continue;
    }
    all[once++] = all[k];
  }
  there = once;
  std::uint32_t examined = 0, mismatched = 0;
  for (std::uint32_t k = 0; k < std::min(there, kWalkEntries) && out.chars.size() < keep; ++k) {
    ++examined;
    bool mismatch = false;
    const auto c = object(gt, Group::World, Cls::Character, all[k].at, kChr, &mismatch);
    if (!c) {
      if (!mismatch) return;  // a copy fault: a hard fault for world, counted; the walk stops
      ++mismatched;
      soft(Group::World);  // R5 #4: an entry whose vtable is no character's is dropped from this snapshot
      continue;
    }
    proto::Chr ch;
    const Body got = read_chr(gt, *c, out, all[k].dist, ch, true);
    if (got == Body::Stop) return;
    if (got == Body::Skip) {
      soft(Group::World);
      continue;
    }
    if (out.chars.try_push_back(ch) && seen_count_ < seen_.size()) {
      seen_[seen_count_++] = Seen{ch.handle.raw, all[k].at, ch.dist_m};
    }
  }
  // More than a quarter of the entries examined mismatching in one tick is a hard fault for world (ARCH §6.5).
  if (examined > 0 && mismatched * 4 > examined) fault(Group::World);
  if (book_.state(Group::World) == proto::GroupState::Untested && !reader_.spent()) book_.set_ok(Group::World);
  if (combat && book_.state(Group::Combat) == proto::GroupState::Untested) book_.set_ok(Group::Combat);
}

void ErBackend::read_ui(const GameThread& gt, proto::WorldSnapshot& out) {
  if (const auto hud = item_object(gt, Group::Ui, Item::Hud)) {
    const auto raw = hud->integer(b_.field(Fld::HudState));
    const auto* t = b_.table(Enum::Hud);
    const auto name = raw && t != nullptr ? t->name_of(*raw) : std::nullopt;
    if (raw && !name) odd_hud_ = static_cast<std::uint32_t>(*raw);  // no word for it: Unknown while it stands
    out.ui.hud = enum_of<proto::HudState>(name, {{"HideAll", proto::HudState::HideAll},
                                                 {"ShowAll", proto::HudState::ShowAll},
                                                 {"PopupMenu", proto::HudState::PopupMenu},
                                                 {"Default", proto::HudState::Default}},
                                          proto::HudState::Unknown);
    const auto banner = hud->integer(b_.field(Fld::Banner)).value_or(0);
    if (banner != 0 && banner != -1) {
      if (banner < 0 || banner > 0xFFFF || !ObjView::in_range(b_.field(Fld::Banner), banner)) {
        fault(Group::Ui);
        return;
      }
      out.ui.banner = static_cast<std::uint16_t>(banner);
    }
    if (const FieldLayout* bars = b_.field(Fld::BossBars)) {
      for (std::uint32_t k = 0; k < std::min<std::uint32_t>(bars->len, 3); ++k) {
        const std::size_t at = std::size_t{bars->at()} + std::size_t{k} * bars->stride;
        if (at + bars->stride > hud->bytes().size()) break;
        const ObjView bar(hud->bytes().subspan(at, bars->stride));
        const auto h = bar.u64(b_.field(Fld::BarHandle)).value_or(0);
        if (!is_handle(h)) continue;  // an empty slot: a phantom bar would hold boss.active true
        (void)out.boss.bars.try_push_back(proto::BossBar{
            proto::ChrHandle{h}, static_cast<std::int32_t>(bar.integer(b_.field(Fld::BarNameId)).value_or(0)),
            static_cast<std::int32_t>(bar.integer(b_.field(Fld::BarDamage)).value_or(0))});
      }
    }
  }
  out.boss.active = !out.boss.bars.empty() || (out.player && out.player->boss_flag);
  if (const auto menus = item_object(gt, Group::Ui, Item::Menus)) {
    const auto popup = menus->ptr(b_.field(Fld::Popup));
    if (popup && *popup != 0 && b_.cls(Cls::Popup) != nullptr) {
      if (const auto p = object(gt, Group::Ui, Cls::Popup, *popup, kPopup)) {
        const auto talk = p->integer(b_.field(Fld::PopupTalk));
        if (talk && *talk >= 0) out.ui.popup_talk_id = static_cast<std::uint32_t>(*talk);
      }
    }
    if (const auto n = menus->integer(b_.field(Fld::OpenKinds)); n && *n >= 0 && *n <= 0xFFFF'FFFF) {
      const auto kinds = static_cast<std::uint32_t>(*n);
      if (name_pages_ != 0) out.ui.name_page = (kinds & name_pages_) != 0;
      if (menu_pages_ != 0) out.ui.menu_page = (kinds & menu_pages_) != 0;
      // A grace's own menu has both as well (Lodestar's rounds), and a bit of its own beside them.
      if (talk_windows_ != 0) out.ui.talk_window = (kinds & (talk_windows_ | grace_menu_)) == talk_windows_;
    }
    // A subtitle of the game's own on the screen, a talk's or an event's: its place holds this value while one stands,
    // and another after the session's first (the layout's notes; WHY§1005, WHY§1748).
    constexpr std::int64_t kSubtitleShown = 3;
    for (const Fld place : {Fld::SubtitleTalk, Fld::SubtitleEvent}) {
      out.ui.subtitle = out.ui.subtitle || menus->integer(b_.field(place)) == kSubtitleShown;
    }
  }
  if (const auto game = item_object(gt, Group::Ui, Item::GameState)) {
    if (const auto cam = game->integer(b_.field(Fld::TalkCam))) out.ui.talk_cam = *cam != -1;
  }
  // The game's talk record, where the build places the talks' static and the layout binds its rows: who speaks
  // and the line's id, each empty where the record holds none.
  const WorldAlone::TalkRead talk = talk_record(gt);
  talk_into(talk, out.ui);
  // The same record names who struck the player last, the player alone (Engine's K401): it says who and never when.
  if (talk.player_struck_by && out.player && book_.live(Group::Combat)) {
    out.player->last_hit_by.reset();
    if (is_handle(*talk.player_struck_by)) out.player->last_hit_by = proto::ChrHandle{*talk.player_struck_by};
    player_striker_read_ = true;
  }
  // The game's offer of an act with a character at hand, where the build places its two statics and the layout
  // binds their rows: its kind, whether it is on screen, and the character it is with.
  offer_into(offer_to_talk(gt), out.ui);
  if (talk_offer_ && out.ui.offer_kind) out.ui.offer_talk = out.ui.offer_kind == talk_offer_;
  else out.ui.offer_talk.reset();
  if (talk_asked_) read_choice(gt, out.ui);
  if (const auto save = item_object(gt, Group::Ui, Item::SaveData)) {
    const auto s = save->ptr(b_.field(Fld::SaveSettings));
    if (s && *s != 0 && b_.cls(Cls::Settings) != nullptr) {
      if (const auto set = object(gt, Group::Ui, Cls::Settings, *s, kSettings)) {
        if (const auto on = set->integer(b_.field(Fld::Subtitles))) out.ui.subtitles_on = *on != 0;
      }
    }
  }
}

// Leads all: copies of their own, so that one that fails costs its number alone and not the menus.
void ErBackend::read_choice(const GameThread& gt, proto::Ui& out) {
  const auto at = d_.address(Item::Menus);
  if (!at) return;
  const auto object_at = [&](std::uint64_t address) -> std::optional<std::uint64_t> {
    const auto o = reader_.copy<std::uint64_t>(gt, Group::Ui, address);
    if (!o || *o < 0x10000 || *o % 8 != 0 || *o >= 0x0000'8000'0000'0000ull) return std::nullopt;
    return *o;
  };
  const auto behind = [&](std::uint64_t object, Fld f) {
    const FieldLayout* const at = b_.field(f);
    return at != nullptr ? object_at(object + at->off) : std::nullopt;
  };
  const auto number = [&](std::uint64_t object, Fld f) -> std::optional<std::uint32_t> {
    const FieldLayout* const at = b_.field(f);
    if (at == nullptr) return std::nullopt;
    const auto n = reader_.copy<std::uint32_t>(gt, Group::Ui, object + at->off);
    return n ? std::optional(*n) : std::nullopt;
  };
  const auto menus = object_at(*at);
  if (!menus) return;
  out.talk_entry = number(*menus, Fld::NpcMenu);
  const auto windows = behind(*menus, Fld::MenuWindows);
  if (!windows) return;
  out.talk_choice = number(*windows, Fld::WindowChoice);
  // The window's pointer stays when it has gone, and what it led to may be anything by then.
  out.talk_window_number = window_number_;
  const auto up = number(*windows, Fld::WindowUp);
  if (up && *up != 1) window_at_ = 0;
  const auto window = up == 1u ? behind(*windows, Fld::WindowAt) : std::nullopt;
  if (!window) return;
  if (std::exchange(window_at_, *window) != *window) out.talk_window_number = ++window_number_;
  const auto lines = [&](Fld way, Fld count, Fld lit) -> std::optional<proto::Ui::Lines> {
    const auto of = behind(*window, way);
    const auto all = of ? number(*of, count) : std::nullopt;
    if (!all || *all == 0 || *all > proto::Ui::kMostLines) return std::nullopt;
    const auto on = number(*of, lit);
    if (!on || *on >= *all) return std::nullopt;
    return proto::Ui::Lines{static_cast<std::uint8_t>(*all), static_cast<std::uint8_t>(*on)};
  };
  out.talk_list = lines(Fld::WindowListAt, Fld::ListCount, Fld::ListLit);
  out.talk_question = lines(Fld::WindowQuestionAt, Fld::QuestionCount, Fld::QuestionLit);
  // Which of the two it is, only where the layout names the class, and the lines read are that one's alone. A shop's
  // window is a third, and has no lines. Where no class is named for it, its place in the image is all there is to tell.
  const FieldLayout* const kind = b_.field(Fld::WindowKind);
  if (kind == nullptr) return;
  const auto is = reader_.copy<std::uint64_t>(gt, Group::Ui, *window + kind->off);
  const std::uint64_t image = d_.image().image_base;
  if (!is || *is < image || *is - image >= d_.image().size_of_image) return;
  out.talk_class = static_cast<std::uint32_t>(*is - image);
  if (*is == window_kinds_[0] && out.talk_list && !out.talk_question) out.talk_kind = proto::Ui::Window::List;
  if (*is == window_kinds_[1] && out.talk_question && !out.talk_list) out.talk_kind = proto::Ui::Window::Question;
  if (*is != window_kinds_[2] || window_kinds_[2] == 0) return;
  out.talk_list.reset();
  out.talk_question.reset();
  // A shop's page: which cell is lit, and by the page's own list what stands there.
  const auto goods = behind(*window, Fld::WindowGoodsAt);
  const auto cells = goods ? behind(*goods, Fld::GoodsCellsAt) : std::nullopt;
  const auto all = cells ? number(*cells, Fld::GoodsCount) : std::nullopt;
  const auto lit = cells ? number(*cells, Fld::GoodsLit) : std::nullopt;
  if (!all || !lit || *all > proto::Ui::kMostCells || (*all != 0 && *lit >= *all)) return;
  proto::Ui::Page& page = out.shop_page.emplace();
  page.cells = static_cast<std::uint16_t>(*all);
  page.lit = static_cast<std::uint16_t>(*all != 0 ? *lit : 0);
  page.box = number(*menus, Fld::MenuBox) == 1u;
  const auto across = number(*cells, Fld::GoodsColumns);
  if (across && *across >= 1 && *across <= 32) page.across = static_cast<std::uint8_t>(*across);
  const auto kinds = behind(*window, Fld::WindowKindsAt);
  const auto row = kinds ? behind(*kinds, Fld::KindsRowAt) : std::nullopt;
  const auto tab = row ? number(*row, Fld::KindsLit) : std::nullopt;
  if (tab && *tab < proto::Ui::kMostTabs) page.tab = static_cast<std::uint8_t>(*tab);
  const auto things = behind(*goods, Fld::PageThingsAt);
  const auto first = things ? behind(*things, Fld::ThingsFirst) : std::nullopt;
  const auto end = things ? behind(*things, Fld::ThingsEnd) : std::nullopt;
  const std::uint32_t step = b_.stride_of(Cls::PageThing);
  if (!first || !end || *end < *first || step == 0 || (*end - *first) % step != 0) return;
  if ((*end - *first) / step > proto::Ui::kMostCells) return;
  page.listed = static_cast<std::uint16_t>((*end - *first) / step);
  // By its place the entry is the lit cell's only where the list has one for every cell.
  if (*all == 0 || page.listed != page.cells) return;
  const FieldLayout *const many = b_.field(Fld::ThingMany), *const thing = b_.field(Fld::ThingNumber),
                    *const handle = b_.field(Fld::ThingHandle);
  read_page(gt, *things, *first, *end, step, out);
  std::array<std::byte, 0x100> room{};
  const auto& wares = d_.layout().wares();
  if (many == nullptr || thing == nullptr || handle == nullptr || step > room.size() || !wares || !wares->own) return;
  const std::span<std::byte> bytes = std::span(room).first(step);
  if (!reader_.copy_into(gt, Group::Ui, *first + std::uint64_t{page.lit} * step, bytes, 8)) return;
  // (The page may have gone to another cell or another list meanwhile: then this look doesn't say.)
  if (number(*cells, Fld::GoodsLit) != lit || behind(*things, Fld::ThingsFirst) != first) return;
  const ObjView entry(bytes);
  const auto is_it = static_cast<std::uint32_t>(entry.integer(thing).value_or(0));
  if (is_it == 0 || is_it == 0xFFFF'FFFFu) {
    page.told = true;  // an empty cell
    return;
  }
  const auto& bits = wares->own->kinds;  // by the same four bits as in the player's list
  const auto sort = std::ranges::find(bits, is_it >> 28);
  const auto n = static_cast<std::uint32_t>(entry.integer(many).value_or(0));
  if (sort == bits.end() || n == 0) return;
  page.told = true;
  page.kind = static_cast<proto::ItemKind>(sort - bits.begin());
  page.number = is_it & 0x0FFF'FFFFu;
  page.one = static_cast<std::uint32_t>(entry.integer(handle).value_or(0));
  page.many = n;
}

// The page's whole list, looked through a stretch a snapshot, over and over while the page is up. How many of its entries
// hold a thing is told from the first time on that all were. What stands in each cell is told once every entry has read
// the same twice in a row, and no longer as soon as one doesn't: a list that is sorted anew or filled for another tab
// meanwhile is never told half old and half new. An entry of a kind that no list has is never told, nor is its list.
void ErBackend::read_page(const GameThread& gt, std::uint64_t things, std::uint64_t first, std::uint64_t end,
                          std::uint32_t step, proto::Ui& out) {
  const FieldLayout *const thing = b_.field(Fld::ThingNumber), *const handle = b_.field(Fld::ThingHandle),
                    *const begins = b_.field(Fld::ThingsFirst), *const ends = b_.field(Fld::ThingsEnd);
  constexpr std::size_t kPiece = 0x1000, kPieces = 4, kLeft = 128u << 10;
  if (thing == nullptr || step > kPiece) return;
  proto::ShopPage& page = *out.shop_page;
  PageList& l = page_list_;
  if (l.first != first || l.listed != page.listed || l.tab != page.tab || l.window != window_number_) {
    l = {};
    l.first = first;
    l.window = window_number_;
    l.listed = page.listed;
    l.tab = page.tab;
  }
  const auto& wares = d_.layout().wares();
  const auto read = [&](const ObjView& entry) -> std::optional<proto::PageThing> {
    const auto is = static_cast<std::uint32_t>(entry.integer(thing).value_or(0));
    if (is == 0 || is == 0xFFFF'FFFFu) return proto::PageThing{};
    ++l.filling;
    if (handle == nullptr || !wares || !wares->own || (is & 0x0FFF'FFFFu) == 0) return std::nullopt;
    const auto sort = std::ranges::find(wares->own->kinds, is >> 28);
    if (sort == wares->own->kinds.end()) return std::nullopt;
    return proto::PageThing{
        proto::page_thing(static_cast<proto::ItemKind>(sort - wares->own->kinds.begin()), is & 0x0FFF'FFFFu),
        static_cast<std::uint32_t>(entry.integer(handle).value_or(0))};
  };
  std::array<std::byte, kPiece> room{};
  for (std::size_t piece = 0; piece < kPieces; ++piece) {
    if (piece != 0 && reader_.bytes_left() < kLeft) break;  // what is read after the menus comes first
    const auto n = std::min<std::uint32_t>(static_cast<std::uint32_t>(kPiece / step), l.listed - l.at);
    const std::span<std::byte> bytes = std::span(room).first(std::size_t{n} * step);
    if (!reader_.copy_into(gt, Group::Ui, first + std::uint64_t{l.at} * step, bytes, 8)) {
      l = {};  // from the beginning
      return;
    }
    for (std::uint32_t i = 0; i < n; ++i) {
      const auto is = read(ObjView(bytes.subspan(std::size_t{i} * step, step)));
      const std::uint32_t at = l.at + i;
      if (at >= l.things.size()) continue;  // no list as long is told
      l.same = is == l.things[at] ? std::min<std::uint32_t>(l.same + 1, l.listed) : 0;
      l.things[at] = is;
    }
    l.at += n;
    if (l.at < l.listed) continue;
    l.filled = static_cast<std::uint16_t>(l.filling);
    l.counted = true;
    l.at = l.filling = 0;
    break;  // once round at the most
  }
  // (The list may have gone to another place meanwhile, and what was read there may be anything.)
  const auto now = [&](const FieldLayout* f) {
    return reader_.copy<std::uint64_t>(gt, Group::Ui, things + f->off).value_or(0);
  };
  if (begins == nullptr || ends == nullptr || now(begins) != first || now(ends) != end) {
    l = {};
    return;
  }
  page.filled = l.filled;
  page.counted = l.counted;
  if (l.same < l.listed || l.listed > l.things.size()) return;
  for (std::uint32_t i = 0; i < l.listed; ++i) {
    if (!l.things[i] || !out.page_things.try_push_back(*l.things[i])) {
      out.page_things.clear();
      return;
    }
  }
}

void ErBackend::read_place(const GameThread& gt, proto::WorldSnapshot& out) {
  // The area's object is read for its number alone, and only where the build has no tables of places: with them, no found
  // place near is no place, whatever that number says.
  const bool numbered = places_.empty() && b_.carries(Fld::PlaceId);
  const auto area = numbered ? item_object(gt, Group::Place, Item::FieldArea) : std::nullopt;
  const auto clock = item_object(gt, Group::Place, Item::WorldClock);
  if ((numbered && !area) || !clock) return;
  const auto hour = clock->integer(b_.field(Fld::Hour));
  const auto minute = clock->integer(b_.field(Fld::Minute));
  if (!hour || !minute || *hour < 0 || *hour >= 24 || *minute < 0 || *minute >= 60) {
    fault(Group::Place);  // ARCH §6.7: the hour below 24
    return;
  }
  out.clock = proto::Clock{static_cast<std::uint8_t>(*hour), static_cast<std::uint8_t>(*minute)};
  proto::Place place;
  if (const auto id = area ? area->integer(b_.field(Fld::PlaceId)) : std::nullopt; id && *id > 0 && *id <= 0xFFFF'FFFF) {
    place.place_id = static_cast<std::uint32_t>(*id);
  }
  if (!places_.empty()) {
    (void)find_place(gt, main_player_);
    if (near_place_) {
      place.place_id = static_cast<std::uint32_t>(near_place_->name);
      place.place_kind = near_place_->kind;
      place.place_m = near_place_->metres;
    }
    if (near_area_) {
      place.area_id = static_cast<std::uint32_t>(near_area_->name);
      place.area_m = near_area_->metres;
    }
    if (grace_way_ && out.player) {  // the two frames' axes are taken as the same: only the bearing rests on it
      const auto& [dx, dy, dz] = *grace_way_;
      const float fx = cam_ok_ ? cam_[8] : 0.0F, fz = cam_ok_ ? cam_[10] : 0.0F;
      place.grace = proto::NearGrace{
          std::sqrt(dx * dx + dy * dy + dz * dz),
          cam_ok_ ? std::atan2(dx * fz - dz * fx, dx * fx + dz * fz) * 57.29578F : std::numeric_limits<float>::quiet_NaN(),
          {out.player->pos[0] + dx, out.player->pos[1] + dy, out.player->pos[2] + dz}};
    }
  }
  out.place = place;  // the region, legacy and overworld are the core's, from the block (regions.toml)
  if (book_.state(Group::Place) == proto::GroupState::Untested) book_.set_ok(Group::Place);
}

// ---- Phase A and phase B (ARCH §6.7) ----

GroupCheck ErBackend::first_tick(const GameThread& gt, bool check_group) {
  sys_.note_own_stack();
  reader_.bind_thread();
  reader_.begin_tick();
  tick_.fill(kUnread);
  GroupCheck out;
  if (!check_group) {  // a reader on a thread of our own is in no group of the game's
    out.ok = true;
    return out;
  }
  const auto& task = d_.layout().task();
  const auto hub = item_object(gt, Group::Session, Item::TaskHub, false);  // counted nowhere: boot has no breaker
  if (!task || task->partial || !hub) return out;
  const auto table = hub->ptr(b_.field(Fld::HubGroups));
  const auto count = hub->integer(b_.field(Fld::HubGroupCount));
  const std::uint32_t stride = b_.stride_of(Cls::TaskGroup);
  if (!table || !count || *table == 0 || *count <= 0 || *count > 4096 || stride == 0) return out;
  out.readable = true;
  const FieldLayout* name_f = b_.field(Fld::GroupName);
  const auto name_matches = [&](std::uint32_t index) -> std::optional<bool> {
    const auto entry =
        object(gt, Group::Session, Cls::TaskGroup, *table + std::uint64_t{index} * stride, kTaskGroup, nullptr, false);
    if (!entry) return std::nullopt;
    std::array<char16_t, 128> units{};
    const auto len = entry->utf16(name_f, units);
    if (!len || *len != task->group_name.size()) return false;
    for (std::size_t c = 0; c < *len; ++c) {
      if (units[c] != static_cast<char16_t>(static_cast<unsigned char>(task->group_name[c]))) return false;
    }
    return true;
  };
  if (task->group_index < *count) out.ok = name_matches(task->group_index).value_or(false);
  if (!out.ok) {
    // Where the name is, for the probe's record; the task goes inert either way (ARCH §3.2's FirstTick).
    const auto n = static_cast<std::uint32_t>(std::min<std::int64_t>(*count, 256));
    for (std::uint32_t i = 0; i < n && !reader_.spent(); ++i) {
      if (name_matches(i).value_or(false)) {
        out.found_at = i;
        break;
      }
    }
  }
  return out;
}

PhaseA ErBackend::phase_a(const GameThread& gt) {
  if (phase_a_done_) return inert_ ? PhaseA::Failed : PhaseA::Passed;
  ++phase_a_ticks_;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  building_ = true;  // on trial: its faults are the tests' to judge (fault)
  proto::Life life;
  read_lifecycle(gt, life);
  bool waiting = !game_up(life);
  if (!waiting) {
    const bool cheap = test_groups(gt, false);
    waiting = test_groups(gt, true) || cheap;
  }
  building_ = false;
  if (!inert_ && waiting && phase_a_ticks_ < kPhaseATicks) return PhaseA::Running;
  phase_a_done_ = true;  // what still waits, the snapshots test
  return inert_ ? PhaseA::Failed : PhaseA::Passed;
}

bool ErBackend::test_groups(const GameThread& gt, bool proofs) {
  bool waiting = false;
  const bool world = mode_ == ReadMode::Full && building_;
  // The texts and the tables count these readings too, so that a group with nothing behind it in the world is told off
  // and what rests on it falls back (DESIGN §4.4).
  if (proofs && world && (!tested(Group::Text) || !tested(Group::Params))) ++untested_readings_;
  // One group's outcome: passed, failed (test_misses running, for an object may be caught half made), or not yet (an
  // instance still null).
  const auto settle = [&](Group g, std::optional<bool> passed) {
    if (book_.state(g) != proto::GroupState::Untested) return;
    std::uint8_t& misses = misses_[static_cast<std::size_t>(g)];
    if (passed && *passed) {
      book_.set_ok(g);
    } else if (passed && ++misses >= opts_.test_misses) {
      trip(g, GroupWhy::PhaseA);
    } else {
      if (!passed) misses = 0;
      waiting = true;
      if (proofs && untested_readings_ >= kProofReadings) trip(g, GroupWhy::PhaseA);
    }
  };
  const auto inst_ok = [&](Group g, Item i) -> std::optional<bool> {
    if (item_object(gt, g, i)) return true;
    return tick_[roles::index(i)] == kNull ? std::nullopt : std::optional<bool>(false);
  };
  if (proofs) {
    // text: at least 20 tables; params: each table proved the layout's, and the known rows found.
    if (!tested(Group::Text)) {
      const PhaseA t = text_phase_a(gt);
      if (t == PhaseA::Failed && text_miss() != TextMiss::None) trip(Group::Text, GroupWhy::Proof);
      settle(Group::Text, t == PhaseA::Running ? std::nullopt : std::optional<bool>(t == PhaseA::Passed));
    }
    if (!tested(Group::Params)) {
      const PhaseA t = params_phase_a(gt);
      if (param_miss() != ParamMiss::None) trip(Group::Params, GroupWhy::Proof);
      settle(Group::Params, t == PhaseA::Running ? std::nullopt : std::optional<bool>(t == PhaseA::Passed));
    }
    return waiting;
  }
  // session: where the layout carries the lobby's state, its object's vtable and the state in its enum; else the
  // characters' static, which holds the player set.
  if (book_.state(Group::Session) == proto::GroupState::Untested) {
    const bool lobby = b_.carries(Fld::Lobby);
    std::optional<bool> ok = inst_ok(Group::Session, lobby ? Item::Session : Item::Characters);
    if (lobby && ok && *ok) {
      const auto v = item_object(gt, Group::Session, Item::Session);
      const auto raw = v ? v->integer(b_.field(Fld::Lobby)) : std::nullopt;
      ok = raw && b_.table(Enum::Lobby) != nullptr && b_.table(Enum::Lobby)->name_of(*raw).has_value();
    }
    settle(Group::Session, ok);
  }
  // world: the characters' static resolves (the main player may be null at the title).
  if (book_.state(Group::World) == proto::GroupState::Untested) settle(Group::World, inst_ok(Group::World, Item::Characters));
  if (book_.state(Group::Combat) == proto::GroupState::Untested && book_.state(Group::World) == proto::GroupState::Ok) {
    settle(Group::Combat, true);
  }
  // player: the save data and the game state, non-null, with their vtables.
  if (book_.state(Group::Player) == proto::GroupState::Untested) {
    const auto a = inst_ok(Group::Player, Item::SaveData);
    const auto b = inst_ok(Group::Player, Item::GameState);
    settle(Group::Player, !a || !b ? std::nullopt : std::optional<bool>(*a && *b));
  }
  // flags: the divisor is 1000.
  if (book_.state(Group::Flags) == proto::GroupState::Untested) {
    std::optional<bool> ok = inst_ok(Group::Flags, Item::EventFlags);
    if (ok && *ok) {
      const auto v = item_object(gt, Group::Flags, Item::EventFlags);
      ok = v && v->integer(b_.field(Fld::Divisor)) == std::optional<std::int64_t>(kFlagDivisor);
    }
    settle(Group::Flags, ok);
  }
  // ui: the HUD's state and the screen state within their enums; a number that is in neither is one the rounds have not
  // met, and is waited out.
  if (book_.state(Group::Ui) == proto::GroupState::Untested) {
    const auto a = inst_ok(Group::Ui, Item::Hud);
    const auto b = inst_ok(Group::Ui, Item::Menus);
    std::optional<bool> ok = !a || !b ? std::nullopt : std::optional<bool>(*a && *b);
    if (ok && *ok) {
      const auto hud = item_object(gt, Group::Ui, Item::Hud);
      const auto menus = item_object(gt, Group::Ui, Item::Menus);
      const auto h = hud ? hud->integer(b_.field(Fld::HudState)) : std::nullopt;
      const auto s = menus ? menus->integer(b_.field(Fld::Screen)) : std::nullopt;
      const std::int64_t hud_is = h.value_or(0);
      const bool named = h && s && b_.table(Enum::Hud) != nullptr && b_.table(Enum::Screen) != nullptr &&
                         b_.table(Enum::Hud)->name_of(hud_is) && b_.table(Enum::Screen)->name_of(*s);
      if (h && !named && b_.table(Enum::Hud) != nullptr && !b_.table(Enum::Hud)->name_of(hud_is)) {
        odd_hud_ = static_cast<std::uint32_t>(hud_is);
      }
      if (!named) ok = std::nullopt;
    }
    settle(Group::Ui, ok);
  }
  // place and camera: nothing before the world (phase B); their instances must exist.
  if (book_.state(Group::Place) == proto::GroupState::Untested) {
    const auto a = b_.carries(Fld::PlaceId) ? inst_ok(Group::Place, Item::FieldArea) : std::optional<bool>(true);
    const auto b = inst_ok(Group::Place, Item::WorldClock);
    settle(Group::Place, !a || !b ? std::nullopt : std::optional<bool>(*a && *b));
  }
  if (book_.state(Group::Camera) == proto::GroupState::Untested) settle(Group::Camera, inst_ok(Group::Camera, Item::Camera));
  return waiting;
}

ErBackend::FlagsAlone ErBackend::flags_alone(const GameThread& gt, proto::WorldSnapshot& out) {
  FlagsAlone done;
  out.flags.reset();
  if (inert_ || !book_.live(Group::Flags)) return done;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  read_flags(gt, out);
  done.read = out.flags.has_value();
  // The known flag, as phase B reads it: through the same tree, one byte of its block.
  if (const auto flags = item_object(gt, Group::Flags, Item::EventFlags)) {
    if (const auto block = flag_block(gt, *flags, kFlagKnownSet / kFlagDivisor)) {
      std::array<std::byte, 1> byte{};
      const std::uint32_t at = (kFlagKnownSet % kFlagDivisor) / 8;
      if (reader_.copy_into(gt, Group::Flags, *block + at, byte)) {
        done.known = ((static_cast<unsigned>(byte[0]) >> (7 - kFlagKnownSet % 8)) & 1u) != 0;
      }
    } else if (!reader_.spent()) {
      done.known = false;  // no such group: its flags read false (ARCH §6.9)
    }
  }
  return done;
}

ErBackend::WorldAlone::TalkRead ErBackend::talk_record(const GameThread& gt) {
  WorldAlone::TalkRead talk;
  // The game's talk record (confirmed by the thirty-third round, WHY§1309), where the build's table places the
  // talks' static (Item::TalkWorld) and the layout binds the pointer and at least one of the record's fields. Three guarded
  // copies at the most: the static's word, its object's first bytes, the record's far fields. A word that is
  // nothing, unaligned or unreadable ends the look there with no value and no second try; nothing here is the
  // group's fault: a lead is read or it is not.
  const std::optional<std::uint64_t> talk_static = d_.address(Item::TalkWorld);
  if (const FieldLayout* rec_ptr = b_.field(Fld::TalkRecordPtr);
      talk_static.has_value() && rec_ptr != nullptr && b_.size_of(Cls::TalkWorld) != 0 && b_.size_of(Cls::TalkRecord) != 0 &&
      (b_.field(Fld::TalkSpeaker) != nullptr || b_.field(Fld::TalkLastSpeaker) != nullptr ||
       b_.field(Fld::TalkLine) != nullptr || b_.field(Fld::PlayerStruckBy) != nullptr)) {
    talk.asked = true;
    const auto plausible = [](std::uint64_t at) { return at >= 0x10000 && at % 8 == 0 && at < 0x0000'8000'0000'0000ull; };
    const auto owner_at = reader_.copy<std::uint64_t>(gt, Group::Ui, *talk_static);
    if (!owner_at) {
      talk.failed = true;
    } else if (plausible(*owner_at)) {
      std::uint64_t record_at = 0;
      if (const auto owner = object(gt, Group::Ui, Cls::TalkWorld, *owner_at, kTalkWorld, nullptr, false)) {
        record_at = owner->ptr(rec_ptr).value_or(0);
      } else {
        talk.failed = true;
      }
      if (plausible(record_at)) {
        if (const auto record = object(gt, Group::Ui, Cls::TalkRecord, record_at, kTalkRecord, nullptr, false)) {
          talk.way = true;
          if (const FieldLayout* f = b_.field(Fld::TalkSpeaker)) talk.speaker = record->u64(f);
          if (const FieldLayout* f = b_.field(Fld::TalkLastSpeaker)) talk.last_speaker = record->u64(f);
          if (const FieldLayout* f = b_.field(Fld::TalkLine)) {
            if (const auto n = record->u64(f)) talk.line = static_cast<std::uint32_t>(*n);
          }
          if (const FieldLayout* f = b_.field(Fld::TalkFade)) talk.fade = record->f32(f);
          if (const FieldLayout* f = b_.field(Fld::PlayerStruckBy)) talk.player_struck_by = record->u64(f);
        } else {
          talk.failed = true;
        }
      }
    }
  }
  return talk;
}

std::optional<std::uint64_t> ErBackend::spoken_to(const GameThread& gt, const ObjView& chr) {
  // A character's speech part (confirmed by the thirty-fourth round for what it showed): whom it speaks to, as
  // read, behind the character's parts. Two guarded copies at the most (the parts, the part); nothing where the
  // layout binds no row of the way or a word is no address.
  if (b_.field(Fld::ChrParts) == nullptr || b_.size_of(Cls::Parts) == 0 || b_.field(Fld::PartsSpeech) == nullptr ||
      b_.size_of(Cls::Speech) == 0 || b_.field(Fld::SpokenTo) == nullptr) {
    return std::nullopt;
  }
  const std::uint64_t parts_at = chr.ptr(b_.field(Fld::ChrParts)).value_or(0);
  if (parts_at < 0x10000 || parts_at % 8 != 0) return std::nullopt;
  const auto parts = object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false);
  const std::uint64_t speech_at = parts ? parts->ptr(b_.field(Fld::PartsSpeech)).value_or(0) : 0;
  if (speech_at < 0x10000 || speech_at % 8 != 0) return std::nullopt;
  const auto speech = object(gt, Group::World, Cls::Speech, speech_at, kSpeech, nullptr, false);
  return speech ? speech->u64(b_.field(Fld::SpokenTo)) : std::nullopt;
}

ErBackend::WorldAlone::OfferRead ErBackend::offer_to_talk(const GameThread& gt, bool spoken) {
  // The offer to talk (confirmed by the thirty-fourth round; Engine's K211), where the build's table places the two
  // statics (Item::SpeechA, Item::SpeechB) and the layout binds the rows: of the first object two fields; behind
  // the second's pointer the character the offer is with and its handle. A word that is nothing, unaligned or
  // unreadable ends that part of the look with no value and no second try; nothing here is a group's fault.
  WorldAlone::OfferRead offer;
  const auto plausible = [](std::uint64_t at) { return at >= 0x10000 && at % 8 == 0 && at < 0x0000'8000'0000'0000ull; };
  const std::optional<std::uint64_t> static_a = d_.address(Item::SpeechA), static_b = d_.address(Item::SpeechB);
  const bool has_a = static_a.has_value() && b_.size_of(Cls::SpeechA) != 0 &&
                     (b_.field(Fld::OfferKind) != nullptr || b_.field(Fld::OfferShown) != nullptr);
  const bool has_b = static_b.has_value() && b_.size_of(Cls::SpeechB) != 0 && b_.field(Fld::AtHand) != nullptr &&
                     b_.size_of(Cls::Character) != 0;
  offer.asked = has_a || has_b;
  if (has_a) {
    const auto at = reader_.copy<std::uint64_t>(gt, Group::Ui, *static_a);
    if (!at) {
      offer.failed = true;
    } else if (plausible(*at)) {
      if (const auto a = object(gt, Group::Ui, Cls::SpeechA, *at, kSpeechA, nullptr, false)) {
        if (const FieldLayout* f = b_.field(Fld::OfferKind)) {
          if (const auto n = a->u64(f)) offer.kind = static_cast<std::uint32_t>(*n);
        }
        if (const FieldLayout* f = b_.field(Fld::OfferShown)) offer.shown = a->f32(f);
      } else {
        offer.failed = true;
      }
    }
  }
  if (has_b) {
    const auto at = reader_.copy<std::uint64_t>(gt, Group::Ui, *static_b);
    if (!at) {
      offer.failed = true;
    } else if (plausible(*at)) {
      std::uint64_t chr_at = 0;
      if (const auto b = object(gt, Group::Ui, Cls::SpeechB, *at, kSpeechB, nullptr, false)) {
        chr_at = b->ptr(b_.field(Fld::AtHand)).value_or(0);
      } else {
        offer.failed = true;
      }
      // Only an object of a character's class is copied as one.
      std::optional<std::uint64_t> first;
      if (plausible(chr_at)) {
        if (const auto word = reader_.copy<std::uint64_t>(gt, Group::World, chr_at)) first = *word;
      }
      if (first && d_.vtables(Cls::Character).contains(*first)) {
        if (const auto chr = object(gt, Group::World, Cls::Character, chr_at, kChr, nullptr, false)) {
          offer.at_hand = true;
          if (const FieldLayout* f = b_.field(Fld::ChrHandle)) offer.at_hand_handle = chr->u64(f);
          if (spoken) offer.at_hand_spoken = spoken_to(gt, *chr);
        }
      }
    }
  }
  return offer;
}

ErBackend::WorldAlone ErBackend::world_alone(const GameThread& gt, bool fields) {
  WorldAlone done;
  self_handle_seen_ = 0;
  self_at_seen_ = 0;
  // What the layout binds, part by part: a part with a lead missing is not read at all.
  const FieldLayout* slot_field = b_.field(Fld::SaveSlot);
  const FieldLayout* main_field = b_.field(Fld::MainPlayer);
  const FieldLayout* list_field = b_.field(Fld::ByDistance);
  const std::uint32_t stride = b_.stride_of(Cls::NearEntry);
  const bool has_slot = d_.address(Item::GameState).has_value() && slot_field != nullptr;
  const bool has_chars = d_.address(Item::Characters).has_value();
  // The player's class where the build gives its tables of methods, a character's otherwise (the player's is one).
  const VtableSet& player_set =
      !d_.vtables(Cls::PlayerCharacter).empty() ? d_.vtables(Cls::PlayerCharacter) : d_.vtables(Cls::Character);
  const bool has_player = has_chars && main_field != nullptr && !player_set.empty();
  const bool has_parts = has_player && b_.size_of(Cls::Character) != 0 && b_.field(Fld::ChrParts) != nullptr &&
                         b_.size_of(Cls::Parts) != 0 && b_.field(Fld::PartsVitals) != nullptr &&
                         b_.field(Fld::PartsMotion) != nullptr && b_.size_of(Cls::Vitals) != 0 &&
                         b_.field(Fld::Hp) != nullptr && b_.field(Fld::MaxHp) != nullptr &&
                         b_.size_of(Cls::Motion) != 0 && b_.field(Fld::Pos) != nullptr;
  const bool has_near = has_chars && list_field != nullptr && stride >= 8 && b_.field(Fld::NearChr) != nullptr &&
                        b_.field(Fld::NearDistance) != nullptr && !d_.vtables(Cls::Character).empty();
  // A character's other fields: each one the layout binds is read, and the others are left alone.
  const FieldLayout* const handle_field = b_.field(Fld::ChrHandle);
  const FieldLayout* const param_field = b_.field(Fld::ChrParam);
  const FieldLayout* const model_field = b_.field(Fld::ChrModel);
  const FieldLayout* const entity_field = b_.field(Fld::ChrEntity);
  const FieldLayout* const team_field = b_.field(Fld::ChrTeam);
  const FieldLayout* const dead_field = b_.field(Fld::ChrDead);
  const FieldLayout* const screen_field = b_.field(Fld::ChrOnScreen);
  const FieldLayout* const type_field = b_.field(Fld::ChrType);
  const FieldLayout* const block_field = b_.field(Fld::ChrBlock);
  const FieldLayout* const felled_field = b_.field(Fld::ChrFelledBy);
  // The round's shape for a block's id: its lowest byte nothing and its highest an area's number.
  const auto block_of = [](std::optional<std::int64_t> v) -> std::optional<std::uint32_t> {
    if (!v || *v <= 0 || *v > 0xFFFF'FFFFLL) return std::nullopt;
    const auto u = static_cast<std::uint32_t>(*v);
    return (u & 0xFF) == 0 && (u >> 24) >= 10 && (u >> 24) <= 61 ? std::optional<std::uint32_t>(u) : std::nullopt;
  };
  const bool has_clock = d_.address(Item::WorldClock).has_value() && b_.field(Fld::Hour) != nullptr &&
                         b_.field(Fld::Minute) != nullptr;
  const bool has_play = d_.address(Item::SaveData).has_value() && b_.field(Fld::PlayTime) != nullptr;
  const bool has_sheet = d_.address(Item::SaveData).has_value() && b_.field(Fld::SavePlayerData) != nullptr &&
                         b_.size_of(Cls::PlayerData) != 0 && b_.field(Fld::Level) != nullptr;
  if (b_.size_of(Cls::Character) != 0) {
    done.fields_bound = (handle_field != nullptr ? WorldAlone::kHandle : 0u) |
                        (param_field != nullptr ? WorldAlone::kParam : 0u) |
                        (model_field != nullptr ? WorldAlone::kModel : 0u) |
                        (entity_field != nullptr ? WorldAlone::kEntity : 0u) |
                        (team_field != nullptr ? WorldAlone::kTeam : 0u) |
                        (dead_field != nullptr ? WorldAlone::kDead : 0u) |
                        (screen_field != nullptr ? WorldAlone::kOnScreen : 0u) |
                        (type_field != nullptr ? WorldAlone::kType : 0u) |
                        (block_field != nullptr ? WorldAlone::kBlock : 0u);
  }
  done.fields = fields && done.fields_bound != 0;
  done.lacks = (has_slot ? 0u : WorldAlone::kSlot) | (has_player ? 0u : WorldAlone::kPlayer) |
               (has_parts ? 0u : WorldAlone::kParts) | (has_near ? 0u : WorldAlone::kNear) |
               (done.fields_bound != 0 ? 0u : WorldAlone::kFields) | (has_clock ? 0u : WorldAlone::kClock) |
               (has_play ? 0u : WorldAlone::kPlay) | (has_sheet ? 0u : WorldAlone::kSheet);
  if (inert_ || (!has_slot && !has_player && !has_near && !has_clock && !has_play && !has_sheet)) return done;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  // An object's first word, one read; nothing where the address is none or the read is refused.
  const auto first_word = [&](std::uint64_t at) -> std::optional<std::uint64_t> {
    if (at == 0 || at % 8 != 0) return std::nullopt;
    const auto word = reader_.copy<std::uint64_t>(gt, Group::World, at);
    return word ? std::optional<std::uint64_t>(*word) : std::nullopt;
  };
  if (has_slot) {
    if (const auto game = item_object(gt, Group::Player, Item::GameState, false)) {
      done.state = true;
      if (const auto slot = game->integer(slot_field); slot && *slot >= -1 && *slot <= 255) {
        done.save_slot = static_cast<std::int32_t>(*slot);
      }
    }
  }
  if (has_clock) {
    if (const auto clock = item_object(gt, Group::Place, Item::WorldClock, false)) {
      const auto hour = clock->integer(b_.field(Fld::Hour));
      const auto minute = clock->integer(b_.field(Fld::Minute));
      if (hour && minute && *hour >= 0 && *hour < 24 && *minute >= 0 && *minute < 60) {
        done.clock = proto::Clock{static_cast<std::uint8_t>(*hour), static_cast<std::uint8_t>(*minute)};
      }
    }
  }
  if (d_.address(Item::Camera).has_value() && b_.field(Fld::View) != nullptr && b_.field(Fld::ViewMatrix) != nullptr) {
    if (const auto cam = item_object(gt, Group::Camera, Item::Camera, false)) {
      const std::uint64_t view_at = cam->ptr(b_.field(Fld::View)).value_or(0);
      if (view_at != 0 && view_at % 8 == 0) {
        if (const auto view = object(gt, Group::Camera, Cls::View, view_at, kView, nullptr, false)) {
          WorldAlone::CameraRead read;
          bool whole = true;
          for (std::size_t i = 0; i < 16; ++i) {
            const auto v = view->f32(b_.field(Fld::ViewMatrix), i);
            whole = whole && v.has_value();
            read.matrix[i] = v.value_or(0.0f);
          }
          read.fov = view->f32(b_.field(Fld::ViewFov)).value_or(0.0f);
          read.aspect = view->f32(b_.field(Fld::ViewAspect)).value_or(0.0f);
          if (whole) done.camera = read;
        }
      }
    }
  }
  if (d_.address(Item::Menus).has_value() && b_.field(Fld::OpenKinds) != nullptr) {
    if (const auto menus = item_object(gt, Group::Ui, Item::Menus, false)) {
      if (const auto n = menus->integer(b_.field(Fld::OpenKinds)); n && *n >= 0 && *n <= 0xFFFF'FFFF) {
        done.open_kinds = static_cast<std::uint32_t>(*n);
      }
      // The subtitles' two states (the twenty-eighth round), a byte each.
      for (const auto& [field, into] : {std::pair{Fld::SubtitleTalk, &done.subtitle_talk},
                                        std::pair{Fld::SubtitleEvent, &done.subtitle_event}}) {
        if (b_.field(field) == nullptr) continue;
        if (const auto n = menus->integer(b_.field(field)); n && *n >= 0 && *n <= 0xFF) {
          *into = static_cast<std::uint32_t>(*n);
        }
      }
    }
  }
  // The leads for the game's menus that the thirty-fifth round kept (Engine's K264), only where the caller asked:
  // two fields of the menus' object and one of the HUD's, from copies of this tick. An object that is not there or
  // whose copy is refused leaves its values empty; nothing here is a group's fault.
  if (menu_leads_) {
    WorldAlone::MenuLeads& leads = done.menu_leads;
    const auto at = [](Fld f) { return roles::index(f) - roles::index(Fld::MenuUp); };
    const auto plausible = [](std::uint64_t a) { return a >= 0x10000 && a % 8 == 0 && a < 0x0000'8000'0000'0000ull; };
    const auto take = [&](const ObjView& view, Fld f) {
      if (const FieldLayout* row = b_.field(f)) leads.values[at(f)] = view.u64(row);
    };
    const bool menus_bound = d_.address(Item::Menus).has_value() && b_.size_of(Cls::Menus) != 0;
    const bool hud_bound = d_.address(Item::Hud).has_value() && b_.size_of(Cls::HudLeads) != 0 &&
                           b_.field(Fld::HudLeadState) != nullptr;
    leads.asked = menus_bound || hud_bound;
    if (menus_bound) {
      if (const auto menus = item_object(gt, Group::Ui, Item::Menus, false)) {
        take(*menus, Fld::MenuUp);
        take(*menus, Fld::NpcMenu);
      } else {
        leads.failed = true;
      }
    }
    if (hud_bound) {
      // The HUD's object by its static, read here at the lead's own class and size (a null instance is no fault:
      // the title, a load).
      const auto inst = reader_.copy<std::uint64_t>(gt, Group::Ui, *d_.address(Item::Hud));
      if (!inst) {
        leads.failed = true;
      } else if (plausible(*inst)) {
        if (const auto hud = object(gt, Group::Ui, Cls::HudLeads, *inst, kHudLeads, nullptr, false)) {
          take(*hud, Fld::HudLeadState);
        } else {
          leads.failed = true;
        }
      }
    }
  }
  const auto spoken_to_of = [&](const ObjView& chr) { return spoken_to(gt, chr); };
  // The game's talk record (confirmed by the thirty-third round, WHY§1309): read as snapshot() reads it.
  done.talk = talk_record(gt);
  // The offer to talk (confirmed by the thirty-fourth round), with whom the character at hand speaks to.
  done.offer = offer_to_talk(gt, true);
  if (d_.address(Item::Loading).has_value() && b_.field(Fld::LoadCounter) != nullptr) {
    if (const auto loading = item_object(gt, Group::Ui, Item::Loading, false)) {
      if (const auto n = loading->integer(b_.field(Fld::LoadCounter)); n && *n >= 0 && *n <= 0xFFFF'FFFF) {
        done.load_counter = static_cast<std::uint32_t>(*n);
      }
    }
  }
  const bool has_deaths = d_.address(Item::SaveData).has_value() && b_.field(Fld::Deaths) != nullptr;
  if (has_play || has_sheet || has_deaths) {
    if (const auto save = item_object(gt, Group::Player, Item::SaveData, false)) {
      if (const auto play = save->integer(b_.field(Fld::PlayTime)); has_play && play && *play >= 0) {
        done.play_time = static_cast<std::uint64_t>(*play);
      }
      if (const auto deaths = save->integer(b_.field(Fld::Deaths)); has_deaths && deaths && *deaths >= 0 &&
                                                                    *deaths <= 0xFFFF'FFFF) {
        done.deaths = static_cast<std::uint32_t>(*deaths);
      }
      // The sheet, by the save data's own word; read before anything else is copied (the save data's copy is the
      // items' own, and stays).
      const std::uint64_t sheet_at = has_sheet ? save->ptr(b_.field(Fld::SavePlayerData)).value_or(0) : 0;
      if (sheet_at != 0 && sheet_at % 8 == 0) {
        if (const auto sheet = object(gt, Group::Player, Cls::PlayerData, sheet_at, kPlayerData, nullptr, false)) {
          done.sheet = true;
          const FieldLayout* const level_field = b_.field(Fld::Level);
          if (const auto level = sheet->integer(level_field);
              level && *level >= 0 && *level <= 0xFFFF && ObjView::in_range(level_field, *level)) {
            done.level = static_cast<std::uint32_t>(*level);
          }
          std::array<char16_t, 64> units{};
          if (const auto len = sheet->utf16(b_.field(Fld::Name), units);
              len && *len >= 1 && *len <= 16 &&
              std::all_of(units.begin(), units.begin() + static_cast<std::ptrdiff_t>(*len),
                          [](char16_t c) { return c >= 0x20 && c != 0x7F && (c < 0xD800 || c > 0xDFFF); })) {
            done.name_units = static_cast<std::uint32_t>(*len);
          }
          units.fill(u'\0');  // nothing of the letters stays on this thread's stack
        }
      }
    }
  }
  if (!has_player && !has_near) return done;
  const auto chars = item_object(gt, Group::World, Item::Characters, false);
  if (!chars) return done;
  done.characters = true;
  std::uint64_t main = 0;
  std::uint64_t self_lock = 0;
  std::uint64_t self_handle = 0;  // the main player's, for this call's own comparisons: told to no caller
  std::optional<std::int64_t> self_team;
  if (has_player) {
    main = chars->ptr(main_field).value_or(0);
    // The class by the object's first word, one read.
    const auto first = first_word(main);
    done.player = first && player_set.contains(*first);
    if (done.player && (has_parts || done.fields)) {
      // (Copied as the player's own class where the layout binds the lock: its copy holds a character's too.)
      const FieldLayout* lock_field = b_.field(Fld::PlayerLockedOn);
      const auto chr = object(gt, Group::World, lock_field != nullptr ? Cls::PlayerCharacter : Cls::Character, main,
                              kPlayer, nullptr, false);
      if (const auto lock = chr && lock_field != nullptr ? chr->u64(lock_field) : std::nullopt) {
        done.lock_read = true;
        done.lock_set = *lock != 0 && *lock != ~std::uint64_t{0};
        done.lock_on = done.lock_set ? *lock : 0;
        self_lock = *lock;
      }
      if (const FieldLayout* ride_field = b_.field(Fld::PlayerRide); chr && ride_field != nullptr) {
        if (const auto ride = chr->integer(ride_field); ride && *ride >= 0 && *ride <= 0xFFFF'FFFF) {
          done.ride = static_cast<std::uint32_t>(*ride);
        }
      }
      if (chr) {
        const FieldLayout* const at = b_.field(Fld::MapPos);
        const auto x = chr->f32(at, 0), y = chr->f32(at, 1), z = chr->f32(at, 2);
        if (x && y && z && std::isfinite(*x) && std::isfinite(*y) && std::isfinite(*z)) done.map_pos = {*x, *y, *z};
        if (const auto map = chr->integer(b_.field(Fld::MapId))) done.map_id = static_cast<std::uint32_t>(*map);
      }
      if (chr && done.fields) {
        done.self_object = true;
        self_handle = chr->u64(handle_field).value_or(0);
        done.self_handle = self_handle != 0;
        self_handle_seen_ = self_handle;
        self_at_seen_ = main;
        done.self_param = chr->integer(param_field).value_or(0) != 0;
        done.self_dead = chr->bit(dead_field).value_or(false);
        self_team = chr->integer(team_field);
        done.self_type_none = chr->integer(type_field) == std::optional<std::int64_t>(0);
        done.self_block = block_of(chr->integer(block_field));
      }
      const auto parts_addr = chr && has_parts ? chr->ptr(b_.field(Fld::ChrParts)) : std::nullopt;
      const auto parts = parts_addr && *parts_addr != 0
                             ? object(gt, Group::World, Cls::Parts, *parts_addr, kParts, nullptr, false)
                             : std::nullopt;
      const std::uint64_t vit_addr = parts ? parts->ptr(b_.field(Fld::PartsVitals)).value_or(0) : 0;
      const std::uint64_t mot_addr = parts ? parts->ptr(b_.field(Fld::PartsMotion)).value_or(0) : 0;
      if (vit_addr != 0) {
        if (const auto vit = object(gt, Group::World, Cls::Vitals, vit_addr, kVitals, nullptr, false)) {
          const auto cur = vit->integer(b_.field(Fld::Hp));
          const auto max = vit->integer(b_.field(Fld::MaxHp));
          if (cur && max && *cur >= 0 && *max >= 0 && *cur <= 0xFFFF'FFFF && *max <= 0xFFFF'FFFF) {
            done.hp = proto::Meter{static_cast<std::uint32_t>(*cur), static_cast<std::uint32_t>(*max)};
          }
          const auto pair = [&](Fld now, Fld most) -> std::optional<proto::Meter> {
            if (b_.field(now) == nullptr || b_.field(most) == nullptr) return std::nullopt;
            const auto c = vit->integer(b_.field(now));
            const auto m = vit->integer(b_.field(most));
            if (!c || !m || *c < 0 || *m < 0 || *c > 0xFFFF'FFFF || *m > 0xFFFF'FFFF) return std::nullopt;
            return proto::Meter{static_cast<std::uint32_t>(*c), static_cast<std::uint32_t>(*m)};
          };
          done.fp = pair(Fld::Fp, Fld::MaxFp);
          done.stamina = pair(Fld::Stamina, Fld::MaxStamina);
        }
      }
      if (mot_addr != 0) {
        if (const auto mot = object(gt, Group::World, Cls::Motion, mot_addr, kMotion, nullptr, false)) {
          std::array<float, 3> pos{};
          for (std::size_t i = 0; i < 3; ++i) pos[i] = mot->f32(b_.field(Fld::Pos), i).value_or(NAN);
          if (finite3(pos)) done.pos = pos;
        }
      }
    }
  }
  // The player's summoned spirits (the twenty-eighth round), where the layout binds the manager's pointer to their
  // list: the two counts, the character at the list's start and the ones in its slots, each with its type and,
  // through its parts, where it stands. Only where the caller asked (set_summons). Every read is the guarded
  // reader's; the list's pointer is checked before the walk; a refused read ends the look there, told as failed and
  // not tried again; a handle is taken only where it is something, as the near list's. Nothing here is the group's
  // fault: a lead is read or it is not.
  if (const FieldLayout* list_ptr = b_.field(Fld::SummonList);
      summons_ && list_ptr != nullptr && !d_.vtables(Cls::Character).empty()) {
    WorldAlone::SummonsRead read;
    for (const auto& [field, into] : {std::pair{Fld::SummonGroups, &read.groups}, std::pair{Fld::SummonCount, &read.count}}) {
      if (b_.field(field) == nullptr) continue;
      if (const auto n = chars->integer(b_.field(field)); n && *n >= 0 && *n <= 0xFFFF'FFFFLL) {
        *into = static_cast<std::uint32_t>(*n);
      }
    }
    const std::uint64_t list_at = chars->ptr(list_ptr).value_or(0);
    const FieldLayout* const slots = b_.field(Fld::SummonSlots);
    const FieldLayout* const slot_chr = b_.field(Fld::SummonChr);
    const bool list_ok = list_at != 0 && list_at % 8 == 0 && b_.size_of(Cls::Summons) != 0;
    const auto list = list_ok ? object(gt, Group::World, Cls::Summons, list_at, kSummons, nullptr, false) : std::nullopt;
    if (list_ok && !list) read.failed = true;
    if (list) {
      read.list = true;
      // The addresses first (the list's copy is not kept past the first character's).
      std::array<std::uint64_t, WorldAlone::SummonsRead::kOnes> at{}, listed{};  // each one's, and its place's
      std::array<bool, WorldAlone::SummonsRead::kOnes> head{};
      std::size_t n = 0;
      if (const FieldLayout* h = b_.field(Fld::SummonHead)) {
        if (const std::uint64_t v = list->ptr(h).value_or(0); v != 0) {
          at[n] = v;
          listed[n] = list_at + h->off;
          head[n++] = true;
        }
      }
      for (std::uint32_t k = 0; slots != nullptr && slot_chr != nullptr && slots->stride >= 8 && k < slots->len; ++k) {
        const std::size_t off = std::size_t{slots->off} + std::size_t{k} * slots->stride;
        if (off + slots->stride > list->bytes().size()) break;
        const ObjView slot(list->bytes().subspan(off, slots->stride));
        const std::uint64_t v = slot.ptr(slot_chr).value_or(0);
        if (v == 0) continue;
        ++read.slots_set;
        if (n < at.size()) {
          at[n] = v;
          listed[n++] = list_at + off + slot_chr->off;
        }
      }
      std::array<std::size_t, WorldAlone::SummonsRead::kOnes> which{};
      for (std::size_t k = 0; k < n && !reader_.spent(); ++k) {
        const auto first = first_word(at[k]);
        if (!first) {
          read.failed = true;
          break;
        }
        if (!d_.vtables(Cls::Character).contains(*first)) {
          ++read.not_chr;
          continue;
        }
        const auto c = object(gt, Group::World, Cls::Character, at[k], kChr, nullptr, false);
        if (!c) {
          read.failed = true;
          break;
        }
        which[read.n] = k;
        WorldAlone::SummonOne& one = read.ones[read.n++];
        one.head = head[k];
        one.at = at[k];
        if (const auto h = c->u64(handle_field); h && *h != 0) one.handle = *h;
        if (const auto t = c->integer(type_field); t && *t >= 0 && *t <= 0xFFFF'FFFF) {
          one.type = static_cast<std::uint32_t>(*t);
          one.has_type = true;
        }
        if (const auto v = c->integer(entity_field); v && *v > 0 && *v <= 0xFFFF'FFFFLL) {
          one.entity = static_cast<std::uint32_t>(*v);
        }
        if (const auto v = c->integer(param_field); v && *v > 0 && *v <= 0xFFFF'FFFFLL) {
          one.param = static_cast<std::uint32_t>(*v);
        }
        one.dead = c->bit(dead_field).value_or(false);
        one.on_screen = c->bit(screen_field).value_or(false);
        const std::uint64_t parts_at = has_parts ? c->ptr(b_.field(Fld::ChrParts)).value_or(0) : 0;
        const auto parts = parts_at != 0 ? object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false)
                                         : std::nullopt;
        const std::uint64_t mot_at = parts ? parts->ptr(b_.field(Fld::PartsMotion)).value_or(0) : 0;
        if (const auto mot = mot_at != 0 ? object(gt, Group::World, Cls::Motion, mot_at, kMotion, nullptr, false)
                                         : std::nullopt) {
          std::array<float, 3> pos{};
          for (std::size_t i = 0; i < 3; ++i) pos[i] = mot->f32(b_.field(Fld::Pos), i).value_or(NAN);
          if (finite3(pos)) one.pos = pos;
        }
      }
      // The list was copied before its characters: one who is no longer at their place in it has left since, and may
      // be told here by what they have become. They are left out.
      std::uint32_t kept = 0;
      for (std::uint32_t i = 0; i < read.n; ++i) {
        const auto now = first_word(listed[which[i]]);
        if (now && *now == at[which[i]]) read.ones[kept++] = read.ones[i];
      }
      std::fill(read.ones.begin() + kept, read.ones.begin() + read.n, WorldAlone::SummonOne{});
      read.n = kept;
    }
    for (std::uint32_t i = 0; summons_near_ && done.fields && i < read.n; ++i) {
      const WorldAlone::SummonOne& from = read.ones[i];
      if (from.head || from.handle == 0) continue;
      WorldAlone::NearOne& one = done.near_ones[done.near_one_n++];  // (kOnes at most, far under the list's room)
      one.handle = from.handle;
      one.at = from.at;
      one.type = from.type;
      one.has_type = from.has_type;
      one.entity = from.entity;
      one.param = from.param;
      one.dead = from.dead;
      one.on_screen = from.on_screen;
      one.summoned = true;
      if (from.pos && done.pos) {
        one.distance = std::hypot((*from.pos)[0] - (*done.pos)[0], (*from.pos)[1] - (*done.pos)[1],
                                  (*from.pos)[2] - (*done.pos)[2]);
      }
    }
    done.summons = read;
  }
  if (has_near) {
    const auto begin = chars->u64(list_field);
    const auto end = chars->second(list_field);
    // Bounds that make sense: aligned, the end not before the start, and no more than a megabyte of elements.
    if (begin && end && *begin != 0 && *begin % 8 == 0 && *end >= *begin && (*end - *begin) % stride == 0 &&
        *end - *begin <= kMaxNearListBytes) {
      done.list = true;
      done.near_all = static_cast<std::uint32_t>((*end - *begin) / stride);
      const std::uint32_t count = std::min<std::uint32_t>(done.near_all, walk_);
      const std::size_t bytes = std::size_t{count} * stride;
      if (count != 0 && bytes <= scratch_->list().size()) {
        const std::span<std::byte> list = scratch_->list().first(bytes);
        if (reader_.copy_into(gt, Group::World, *begin, list, 8)) {
          float last = -1.0f;
          // What the fields' counts need of each character, for this call only: nothing of it leaves the function.
          std::array<std::uint64_t, kWalkMost> handles{}, params{}, entities{}, teams{}, types{}, felled{};
          std::size_t handle_n = 0, param_n = 0, entity_n = 0, team_n = 0, type_n = 0;
          for (std::uint32_t k = 0; k < count && !reader_.spent(); ++k) {
            const ObjView entry(list.subspan(std::size_t{k} * stride, stride));
            ++done.near_read;
            const std::uint64_t chr = entry.ptr(b_.field(Fld::NearChr)).value_or(0);
            const auto first = first_word(chr);
            const bool is_chr = first && d_.vtables(Cls::Character).contains(*first);
            if (is_chr) ++done.near_chr;
            // The distance, element by element: an element that holds no plain fraction is counted out, no more.
            const auto dist = entry.f32(b_.field(Fld::NearDistance));
            if (dist && std::isfinite(*dist) && *dist >= 0.0f && *dist <= 1.0e6f) {
              ++done.near_distance;
              if (*dist >= last) ++done.near_rising;
              last = *dist;
            }
            if (!is_chr || !done.fields) continue;
            if (chr == main) {
              ++done.near_self;
              continue;
            }
            const auto c = object(gt, Group::World, Cls::Character, chr, kChr, nullptr, false);
            if (!c) continue;
            ++done.near_object;
            if (const auto h = c->u64(handle_field); h && *h != 0) {
              ++done.near_handle;
              handles[handle_n++] = *h;
            }
            // The talk's speaker among them: whom its speech part names (a lead), once in the call.
            if (done.talk.speaker && *done.talk.speaker != ~std::uint64_t{0} && !done.talk.spoken_read &&
                c->u64(handle_field) == done.talk.speaker) {
              if (const auto to = spoken_to_of(*c)) {
                done.talk.spoken_read = true;
                done.talk.spoken_to = to;
                done.talk.spoken_self = self_handle != 0 && *to == self_handle;
              }
            }
            const auto param = c->integer(param_field);
            if (param && *param >= 10'000'000 && *param < 0x8000'0000LL) {
              ++done.near_param;
              params[param_n++] = static_cast<std::uint64_t>(*param);
              if (const auto model = c->integer(model_field); model && *model == *param / 10'000) ++done.near_kin;
            }
            if (const auto e = c->integer(entity_field); e && *e != 0) {
              ++done.near_entity;
              entities[entity_n++] = static_cast<std::uint64_t>(*e);
            }
            if (const auto t = c->integer(team_field)) teams[team_n++] = static_cast<std::uint64_t>(*t);
            if (const auto t = c->integer(type_field)) types[type_n++] = static_cast<std::uint64_t>(*t);
            const auto told = [&] {  // one of the summoned that the list holds all the same
              const std::uint64_t handle = c->u64(handle_field).value_or(0);
              return std::any_of(done.near_ones.begin(), done.near_ones.begin() + done.near_one_n,
                                 [&](const WorldAlone::NearOne& one) { return one.summoned && one.handle == handle; });
            };
            if (done.near_one_n < WorldAlone::kNearOnes && !told()) {
              WorldAlone::NearOne& one = done.near_ones[done.near_one_n++];
              one.handle = c->u64(handle_field).value_or(0);
              one.at = chr;
              if (const auto t = c->integer(type_field); t && *t >= 0 && *t <= 0xFFFF'FFFF) {
                one.type = static_cast<std::uint32_t>(*t);
                one.has_type = true;
              }
              if (const auto e = c->integer(entity_field); e && *e > 0 && *e <= 0xFFFF'FFFFLL) {
                one.entity = static_cast<std::uint32_t>(*e);
              }
              if (param && *param > 0 && *param <= 0xFFFF'FFFFLL) one.param = static_cast<std::uint32_t>(*param);
              if (dist && std::isfinite(*dist) && *dist >= 0.0f && *dist <= 1.0e6f) one.distance = *dist;
              one.dead = c->bit(dead_field).value_or(false);
              one.on_screen = c->bit(screen_field).value_or(false);
              if (one.dead && has_parts) {
                proto::Meter hp{};
                std::array<float, 3> pos{};
                one.lives = read_parts(gt, *c, hp, pos, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false) ==
                                Parts::Read && hp.cur > 0;
              }
              if (const auto by = felled_field != nullptr ? c->u64(felled_field) : std::nullopt) {
                one.felled = WorldAlone::NearOne::kByAnother;  // (told apart below, once every handle is known)
                felled[done.near_one_n - 1] = *by;
              }
              if (near_leads_ && one.distance <= opts_.keep_within_m) {  // (below zero: the one at hand)
                // What a job asks of each: as the table has it, lead or not.
                one.switched_on = c->bit(b_.field(Fld::ChrSwitchedOn));
                const std::uint64_t parts_at = c->ptr(b_.field(Fld::ChrParts)).value_or(0);
                const auto parts = parts_at != 0 ? object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false)
                                                 : std::nullopt;
                if (parts) {
                  one.animation = animation_of(gt, *parts);
                  const std::uint64_t vit_at = parts->ptr(b_.field(Fld::PartsVitals)).value_or(0);
                  const auto vit = vit_at != 0 && b_.field(Fld::Noticed) != nullptr
                                       ? object(gt, Group::World, Cls::Vitals, vit_at, kVitals, nullptr, false)
                                       : std::nullopt;
                  if (vit) one.noticed = vit->integer(b_.field(Fld::Noticed));
                }
              }
            }
            if (const auto block = block_of(c->integer(block_field))) {
              ++done.near_block;
              done.near_block_self += done.self_block == block ? 1 : 0;
            }
            done.near_dead += c->bit(dead_field).value_or(false) ? 1 : 0;
            done.near_on_screen += c->bit(screen_field).value_or(false) ? 1 : 0;
          }
          // How many different ones, and the largest group of one value.
          const auto different = [](std::array<std::uint64_t, kWalkMost>& v, std::size_t n, std::uint32_t* most) {
            std::sort(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(n));
            std::uint32_t distinct = 0, run = 0;
            for (std::size_t i = 0; i < n; ++i) {
              run = i != 0 && v[i] == v[i - 1] ? run + 1 : 1;
              distinct += run == 1 ? 1 : 0;
              if (most != nullptr) *most = std::max(*most, run);
            }
            return distinct;
          };
          // Whom each one's felled_by names, by the handles of this call: the number itself stays here.
          for (std::uint32_t i = 0; i < done.near_one_n; ++i) {
            WorldAlone::NearOne& one = done.near_ones[i];
            const std::uint64_t by = felled[i];
            if (one.felled == WorldAlone::NearOne::kNotRead) continue;
            if (!is_handle(by)) {
              one.felled = WorldAlone::NearOne::kByNoOne;
            } else if (by == self_handle) {
              one.felled = WorldAlone::NearOne::kBySelf;
            } else {
              const auto end = done.near_ones.begin() + static_cast<std::ptrdiff_t>(done.near_one_n);
              const auto who = std::find_if(done.near_ones.begin(), end,
                                            [&](const WorldAlone::NearOne& n) { return n.handle == by; });
              if (who != end) {
                one.felled = WorldAlone::NearOne::kByNear;
                one.felled_kind = who->param;
              }
            }
          }
          if (done.fields) {
            if (self_team) {
              done.self_team_alone = true;
              for (std::size_t i = 0; i < team_n; ++i) {
                if (teams[i] == static_cast<std::uint64_t>(*self_team)) done.self_team_alone = false;
              }
            }
            for (std::size_t i = 0; done.lock_set && i < handle_n; ++i) {
              if (handles[i] == self_lock) done.lock_near = true;
            }
            done.near_handles = different(handles, handle_n, nullptr);
            done.near_kinds = different(params, param_n, nullptr);
            done.near_entities = different(entities, entity_n, nullptr);
            done.near_teams = different(teams, team_n, &done.near_team_most);
            done.near_types = different(types, type_n, &done.near_type_most);
          }
        }
      }
    }
  }
  return done;
}

void ErBackend::phase_b(const GameThread& gt, const proto::WorldSnapshot& out) {
  const auto due = [&](Group g) { return ok(g) && !book_.phase_b(g); };
  // Passed; or read, and not as it can be (false); or not there yet (nothing), which is waited for.
  const auto judge = [&](Group g, std::optional<bool> passed) {
    const auto i = static_cast<std::size_t>(g);
    const auto bit = static_cast<std::uint16_t>(1u << i);
    book_.set_phase_b(g, passed.value_or(false));
    if (passed.value_or(false)) {
      proved_ = static_cast<std::uint16_t>(proved_ | bit);
    } else if (passed && !reader_.spent() && (proved_ & bit) == 0 && ++wrong_[i] >= opts_.world_readings) {
      trip(g, GroupWhy::PhaseB);
    }
  };
  const auto faulted = [&](Group g) { return (faulted_tick_ >> static_cast<unsigned>(g) & 1u) != 0; };
  // session: solo play reads Host and the own world, where the layout carries them, with one player in the set.
  if (due(Group::Session)) {
    const proto::Session& s = out.session;
    judge(Group::Session, (s.carries_lobby && s.lobby != proto::LobbyState::None) || solo(s));
  }
  // player: the main player's class, a name of 1 to 16 printable units, a slot in its range. While a character is being
  // made they have no name yet, for as long as the player likes.
  if (due(Group::Player)) {
    std::optional<bool> passed;
    if (faulted(Group::Player)) {
      passed = false;
    } else if (out.player && (seen_as_.fair || seen_as_.units != 0)) {
      passed = seen_as_.fair;
    }
    judge(Group::Player, passed);
  }
  // world: what was walked passed its checks entry by entry, and nothing of it faulted.
  if (due(Group::World)) judge(Group::World, !faulted(Group::World));
  if (due(Group::Combat)) {
    judge(Group::Combat, std::all_of(out.chars.begin(), out.chars.end(), [](const proto::Chr& c) { return c.throw_state <= 6; }));
  }
  // flags: no flag is told before the known one is set, and that is waited for: a new character may not have it yet.
  if (due(Group::Flags)) judge(Group::Flags, flags_phase_b(gt) ? std::optional<bool>(true) : std::nullopt);
  if (due(Group::Text)) {
    // A table that was not there at the title is proved before anything of it is used.
    const PhaseA proved = prove_text(gt);
    if (proved == PhaseA::Failed) {
      trip(Group::Text, GroupWhy::Proof);
    } else {
      judge(Group::Text, proved == PhaseA::Passed ? std::optional<bool>(text_phase_b(gt)) : std::nullopt);
    }
  }
  if (due(Group::Ui)) judge(Group::Ui, !faulted(Group::Ui));
  const auto there = [&](Group g, bool passed) {  // a pass, a fault of this reading, or nothing to read yet
    return passed ? std::optional<bool>(true) : faulted(g) ? std::optional<bool>(false) : std::nullopt;
  };
  if (due(Group::Place)) judge(Group::Place, there(Group::Place, out.clock.has_value()));
  if (due(Group::Camera)) judge(Group::Camera, there(Group::Camera, cam_ok_));
  if (due(Group::Params)) judge(Group::Params, true);
}

// flags: the known flag is set.
bool ErBackend::flags_phase_b(const GameThread& gt) {
  const auto flags = item_object(gt, Group::Flags, Item::EventFlags);
  const auto block = flags ? flag_block(gt, *flags, kFlagKnownSet / kFlagDivisor) : std::nullopt;
  std::array<std::byte, 1> byte{};
  const std::uint32_t at = (kFlagKnownSet % kFlagDivisor) / 8;
  return block && reader_.copy_into(gt, Group::Flags, *block + at, byte) &&
         ((static_cast<unsigned>(byte[0]) >> (7 - kFlagKnownSet % 8)) & 1u) != 0;
}

void ErBackend::note_identity(const ObjView& sheet, const proto::Player& player) {
  Identity now;
  now.slot = player.save_slot;
  now.archetype = player.archetype;
  now.keepsake = static_cast<std::uint8_t>(sheet.integer(b_.field(Fld::Keepsake)).value_or(0));
  std::array<char16_t, 64> units{};
  const std::size_t len = sheet.utf16(b_.field(Fld::Name), units).value_or(0);
  now.units = static_cast<std::uint8_t>(std::min<std::size_t>(len, 0xFF));
  now.fair = len >= 1 && len <= now.name.size() &&
             std::all_of(units.begin(), units.begin() + static_cast<std::ptrdiff_t>(len),
                         [](char16_t c) { return c >= 0x20 && c != 0x7F && (c < 0xD800 || c > 0xDFFF); });
  if (now.fair) std::copy_n(units.begin(), len, now.name.begin());
  seen_as_n_ = seen_as_n_ != 0 && now == seen_as_ ? seen_as_n_ + (seen_as_n_ < 0xFFFF ? 1 : 0) : 1;
  seen_as_ = now;
}

// PlaythroughReady, once the structural groups have passed in this world and the sheet has told the same character for
// same_identity readings running. Again if it then tells another (the sheet lagged behind the body): the key of the
// character's memories is made of it (ARCH §7.1), and must never be another's.
void ErBackend::playthrough_ready(const proto::WorldSnapshot& out) {
  if (!out.player || inert_ || !seen_as_.fair || seen_as_n_ < opts_.same_identity) return;
  if (!book_.phase_b(Group::Session) || !book_.phase_b(Group::World) || !book_.phase_b(Group::Player)) return;
  if (ready_told_ && seen_as_ == told_) return;
  ready_told_ = true;
  told_ = seen_as_;
  proto::Lifecycle::PlaythroughReady ready;
  ready.slot = told_.slot;
  ready.archetype = told_.archetype;
  ready.keepsake = told_.keepsake;
  ready.play_time_ms = out.player->play_time_ms;
  // The name goes out only here (ARCH §7.1): UTF-16 to UTF-8, every unit of it printable (note_identity).
  std::array<char, 48> utf8{};
  std::size_t n = 0;
  for (std::size_t k = 0; k < told_.units; ++k) {
    const char16_t c = told_.name[k];
    if (c < 0x80) {
      utf8[n++] = static_cast<char>(c);
    } else if (c < 0x800) {
      utf8[n++] = static_cast<char>(0xC0 | (c >> 6));
      utf8[n++] = static_cast<char>(0x80 | (c & 0x3F));
    } else {
      utf8[n++] = static_cast<char>(0xE0 | (c >> 12));
      utf8[n++] = static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      utf8[n++] = static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  (void)ready.name.assign_prefix(std::string_view(utf8.data(), n));  // 16 units of three bytes at the most
  push_lifecycle(proto::Lifecycle{ready});
}

// ---- Commands and the render feed ----

Expected<void, proto::ApplyError> ErBackend::apply(const GameThread&, const proto::GameCommand& cmd) {
  if (inert_) return Unexpected{proto::ApplyError::Inert};
  if (const auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&cmd.payload)) {
    if (w->ids && w->ids->size() > proto::kMaxWatchFlags) return Unexpected{proto::ApplyError::Invalid};
    // The old list goes back to the core (C5): never freed here. With no room, the newer list is refused.
    if (watch_) {
      auto room = std::find_if(retired_.begin(), retired_.end(), [](const auto& r) { return !r; });
      if (room == retired_.end()) return Unexpected{proto::ApplyError::Invalid};
      *room = std::move(watch_);
    }
    watch_ = w->ids;
    watch_version_ = w->version;
    watch_count_ = watch_ ? watch_->size() : 0;
    for (std::size_t k = 0; k < watch_count_; ++k) watch_order_[k] = static_cast<std::uint16_t>(k);
    if (watch_) {
      const auto& ids = *watch_;
      std::sort(watch_order_.begin(), watch_order_.begin() + static_cast<std::ptrdiff_t>(watch_count_),
                [&ids](std::uint16_t a, std::uint16_t b) { return ids[a] / kFlagDivisor < ids[b] / kFlagDivisor; });
    }
    return {};
  }
  if (const auto* t = std::get_if<proto::GameCommand::SetTracked>(&cmd.payload)) {
    tracked_count_ = 0;
    for (const proto::ChrHandle h : t->handles) tracked_[tracked_count_++] = h;
    figure_wanted_ = t->figure;
    return {};
  }
  if (const auto* r = std::get_if<proto::GameCommand::ResolveText>(&cmd.payload)) {
    for (const std::uint32_t id : r->ids) {
      if (text_count_ >= text_asks_.size()) return Unexpected{proto::ApplyError::Invalid};
      text_asks_[text_count_++] = TextAsk{r->fmg, id};
    }
    return {};
  }
  if (const auto* r = std::get_if<proto::GameCommand::ResolveParams>(&cmd.payload)) {
    for (const std::uint32_t id : r->ids) {
      if (param_count_ >= param_asks_.size()) return Unexpected{proto::ApplyError::Invalid};
      param_asks_[param_count_++] = ParamAsk{r->param, id};
    }
    return {};
  }
  return {};  // Noop
}

bool ErBackend::camera_now(const GameThread& gt, proto::RenderFeed& out) {
  if (book_.state(Group::Camera) != proto::GroupState::Ok) return false;
  const auto slot_addr = d_.address(Item::Camera);
  if (!slot_addr) return false;
  const auto inst = reader_.copy<std::uint64_t>(gt, Group::Camera, *slot_addr);
  if (!inst || *inst == 0) return false;
  const auto cam = object(gt, Group::Camera, Cls::Camera, *inst, kRenderCamera, nullptr, false);
  const auto view_addr = cam ? cam->ptr(b_.field(Fld::View)) : std::nullopt;
  if (!view_addr || *view_addr == 0) return false;
  const auto view = object(gt, Group::Camera, Cls::View, *view_addr, kRenderView, nullptr, false);
  return view && view_of(b_, *view, out.view, out.fov_rad, out.aspect);
}

namespace {

// One row of the table: three times four floats, the last of each its place, the others its turn and its size.
struct JointRow {
  std::array<float, 3> at{}, size{};  // the lengths of the three
  float lean = 0.0f;                  // the most that two of them are off the right angle, as a cosine
};
JointRow joint_row(const std::array<float, 12>& row) {
  JointRow j;
  const auto dot = [&row](std::size_t p, std::size_t q) {
    return row[4 * p] * row[4 * q] + row[4 * p + 1] * row[4 * q + 1] + row[4 * p + 2] * row[4 * q + 2];
  };
  for (std::size_t r = 0; r < 3; ++r) j.at[r] = row[4 * r + 3], j.size[r] = std::sqrt(dot(r, r));
  for (std::size_t p = 0; p < 3; ++p) {
    const std::size_t q = (p + 1) % 3;
    if (const float by = j.size[p] * j.size[q]; by > 0.0f) j.lean = std::max(j.lean, std::fabs(dot(p, q)) / by);
  }
  return j;
}
// A place in the body's own axes, brought into the world's by the body's turn (x, y, z and w) and its place.
std::array<float, 3> in_world(const std::array<float, 4>& turn, const std::array<float, 3>& feet, const float* own) {
  const auto cross = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return std::array<float, 3>{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
  };
  const std::array<float, 3> axis{turn[0], turn[1], turn[2]}, v{own[0], own[1], own[2]};
  const std::array<float, 3> once = cross(axis, v), twice = cross(axis, once);
  std::array<float, 3> out{};
  for (std::size_t i = 0; i < 3; ++i) out[i] = feet[i] + v[i] + 2.0f * (turn[3] * once[i] + twice[i]);
  return out;
}
bool is_turn(const float* q) {
  const float whole = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
  return whole > 0.98f && whole < 1.02f;
}
// One row of the table in the body's own axes: a place, a turn and a size, four floats for each. One whose turn is none
// comes out with no size at all, which is how a row that holds nothing looks (stands, below).
JointRow own_row(const std::array<float, 12>& row, const std::array<float, 4>& turn, const std::array<float, 3>& feet) {
  JointRow j;
  j.at = in_world(turn, feet, row.data());
  if (is_turn(row.data() + 4)) j.size = {std::fabs(row[8]), std::fabs(row[9]), std::fabs(row[10])};
  return j;
}
// Whether anything stands there at all. The three needn't be of one length nor at right angles: a body made taller or
// broader than the common one draws its joints with it. In the owner's evening with 0.1.0-prealpha.17 not one of 12,788
// looks at people of the common body held to that, though the player and one other had (WHY§2063). What tells a head
// from something else is where it stands: a neck's length from the neck, over the feet and near them.
bool stands(const JointRow& j) {
  return finite3(j.at) && std::all_of(j.size.begin(), j.size.end(), [](float s) { return s > 0.1f && s < 10.0f; });
}
std::int32_t thousandths(float v) {
  return std::isfinite(v) ? static_cast<std::int32_t>(std::clamp(v, -999.0f, 999.0f) * 1000.0f) : 999'999;
}

}  // namespace

// Whether the layout tells the way to the one table of a body's joints or to the other.
bool ErBackend::joints_told(bool own_axes) const noexcept {
  const auto all = [&](std::initializer_list<Fld> way) {
    return std::ranges::all_of(way,
                               [&](Fld f) { return b_.field(f) != nullptr && (opts_.joint_leads || confirmed(f)); });
  };
  return own_axes ? all({Fld::ChrFigure, Fld::FigureRigAt, Fld::RigJoints, Fld::BodyTurn})
                  : all({Fld::ChrFigure, Fld::FigurePoseAt, Fld::PoseJoints});
}

// Where that table stands now, from a body's pointer to its figure.
std::optional<std::uint64_t> ErBackend::joint_table(const GameThread& gt, std::optional<std::uint64_t> figure,
                                                    bool own_axes) {
  const auto good = [](const std::optional<std::uint64_t>& at) { return at && *at != 0 && *at % 8 == 0; };
  const auto next = [&](const std::optional<std::uint64_t>& at, Cls c, std::size_t slot) {
    return good(at) ? object(gt, Group::World, c, *at, slot, nullptr, false) : std::nullopt;
  };
  const auto f = next(figure, Cls::Figure, kRenderFigure);
  const auto holder = !f         ? std::nullopt
                      : own_axes ? next(f->ptr(b_.field(Fld::FigureRigAt)), Cls::FigureRig, kRenderRig)
                                 : next(f->ptr(b_.field(Fld::FigurePoseAt)), Cls::FigurePose, kRenderPose);
  const auto joints = holder ? holder->ptr(b_.field(own_axes ? Fld::RigJoints : Fld::PoseJoints)) : std::nullopt;
  return good(joints) ? joints : std::nullopt;
}

// The Tarnished's own outline: every rod of their body's, or none. A rod whose joints are farther apart or nearer to
// each other than a body's can be is no rod, and neither is one far from where they stand.
void ErBackend::figure_now(const GameThread& gt, std::int64_t model, const std::array<float, 3>& feet,
                           proto::RenderFeed& out) {
  const auto& known = d_.layout().joints();
  const JointBody* const body = known ? known->of(model) : nullptr;
  if (body == nullptr || body->rods.empty() || body->own_axes || !joints_told(false)) return;
  if (!opts_.joint_leads && body->status != LayoutStatus::Confirmed) return;
  const auto none = [&](FigureLook why) {
    ++figure_looks_[static_cast<std::size_t>(why)];
    out.figure.clear();
  };
  const auto figure = reader_.copy<std::uint64_t>(gt, Group::World, main_player_ + b_.field(Fld::ChrFigure)->off);
  const auto joints = joint_table(gt, figure ? std::optional(*figure) : std::nullopt, false);
  if (!joints) return none(FigureLook::NoTable);
  struct Seen {
    std::uint32_t joint = 0;
    std::array<float, 3> at{};
  };
  std::array<Seen, 2 * proto::kFigureRods> seen{};  // most rods share a joint with another
  std::size_t count = 0;
  const auto place = [&](std::uint32_t joint) -> std::optional<std::array<float, 3>> {
    for (std::size_t i = 0; i < count; ++i) {
      if (seen[i].joint == joint) return seen[i].at;
    }
    const auto row =
        reader_.copy<std::array<float, 12>>(gt, Group::World, *joints + std::uint64_t{joint} * known->row_size);
    const JointRow j = row ? joint_row(*row) : JointRow{};
    if (!stands(j)) return std::nullopt;
    seen[count++] = {joint, j.at};
    return j.at;
  };
  constexpr float kReachM = 2.5f;  // of a joint from the feet
  for (const JointRod& r : body->rods) {
    const auto a = place(r.from), b = place(r.to);
    if (!a || !b) return none(FigureLook::NoPlace);
    std::array<float, 3> along{};
    float whole = 0.0f, off = 0.0f;
    for (std::size_t i = 0; i < 3; ++i) {
      along[i] = (*b)[i] - (*a)[i];
      whole += along[i] * along[i];
      off += ((*b)[i] - feet[i]) * ((*b)[i] - feet[i]);
    }
    whole = std::sqrt(whole);
    if (!(whole >= r.least_m && whole <= r.most_m)) return none(FigureLook::Length);
    if (!(off <= kReachM * kReachM)) return none(FigureLook::Far);
    proto::Rod rod{*a, *b, r.radius_m};
    for (std::size_t i = 0; i < 3; ++i) rod.b[i] += along[i] / whole * r.past_m;
    (void)out.figure.try_push_back(rod);
  }
  ++figure_looks_[static_cast<std::size_t>(FigureLook::Good)];
}

std::optional<ErBackend::HeadAt> ErBackend::head_joint(const GameThread& gt, const ObjView& chr,
                                                       const std::array<float, 3>& feet,
                                                       const std::array<float, 4>& turn) {
  const auto& known = d_.layout().joints();
  if (!known) return std::nullopt;
  const bool in_the_world = joints_told(false);
  const bool in_its_own = joints_told(true);
  if (!in_the_world && !in_its_own) return std::nullopt;
  const auto none = [&](JointLook why) {
    ++joint_looks_[static_cast<std::size_t>(why)];
    return std::nullopt;
  };
  const JointBody* const body = known->of(chr.integer(b_.field(Fld::ChrModel)).value_or(-1));
  const bool told = body != nullptr && (opts_.joint_leads || body->status == LayoutStatus::Confirmed);
  if (!told || !(body->own_axes ? in_its_own : in_the_world)) return none(JointLook::OtherBody);
  const bool own = body->own_axes;
  const auto joints = joint_table(gt, chr.ptr(b_.field(Fld::ChrFigure)), own);
  if (!joints) return none(JointLook::NoTable);
  const auto row = [&](std::uint32_t at) {
    return reader_.copy<std::array<float, 12>>(gt, Group::World, *joints + std::uint64_t{at} * known->row_size);
  };
  const auto neck_row = row(body->neck), head_row = row(body->head);
  if (!neck_row || !head_row) return none(JointLook::NoTable);
  // Without the body's turn a place in its own axes says nothing of the world.
  if (own && !is_turn(turn.data())) return none(JointLook::NoTurn);
  const JointRow neck = own ? own_row(*neck_row, turn, feet) : joint_row(*neck_row);
  const JointRow head = own ? own_row(*head_row, turn, feet) : joint_row(*head_row);
  const auto length = [](float x, float y, float z) { return std::sqrt(x * x + y * y + z * z); };
  const std::array<float, 3>&h = head.at, &n = neck.at;
  const float long_m = length(h[0] - n[0], h[1] - n[1], h[2] - n[2]), up = h[1] - feet[1];
  const float aside = length(h[0] - feet[0], 0.0f, h[2] - feet[2]);
  const auto refused = [&](JointLook why) {
    joint_seen_ = {thousandths(head.size[0]), thousandths(head.size[1]), thousandths(head.size[2]),
                   thousandths(head.lean),    thousandths(long_m),       thousandths(up),
                   thousandths(aside)};
    return none(why);
  };
  if (!stands(neck) || !stands(head)) return refused(JointLook::NoTurn);
  if (!(long_m >= body->neck_from_m && long_m <= body->neck_to_m)) return refused(JointLook::Neck);
  if (!(up >= body->low_m && up <= body->high_m)) return refused(JointLook::Height);
  if (!(aside <= body->aside_m)) return refused(JointLook::Aside);
  ++joint_looks_[static_cast<std::size_t>(JointLook::Good)];
  return HeadAt{h, body->crown_m};
}

Expected<void, proto::ReadError> ErBackend::render_feed(const GameThread& gt, std::span<const proto::ChrHandle> want,
                                                        proto::RenderFeed& out) {
  if (inert_) return Unexpected{proto::ReadError::Inert};
  if (mode_ != ReadMode::Full) return Unexpected{proto::ReadError::Loading};
  // The camera as it stands this frame (the snapshot's is up to a quarter of a second old, and text over a head must
  // stay over it while the player turns), and each wanted handle's position, through the address the last walk found it
  // at, checked again now: its vtable a character's and its handle the same (ARCH §7.4; WHY§159).
  reader_.begin_tick();
  out.camera_ok = camera_now(gt, out);
  out.heads.clear();
  const auto motion = [&](const ObjView& c) -> std::optional<ObjView> {
    const auto parts_addr = c.ptr(b_.field(Fld::ChrParts));
    const auto parts = parts_addr
                           ? object(gt, Group::World, Cls::Parts, *parts_addr, kRenderParts, nullptr, false)
                           : std::nullopt;
    const auto mot_addr = parts ? parts->ptr(b_.field(Fld::PartsMotion)) : std::nullopt;
    return mot_addr ? object(gt, Group::World, Cls::Motion, *mot_addr, kRenderMotion, nullptr, false) : std::nullopt;
  };
  // The Tarnished's own feet, by the last snapshot's address of them; as below, no fault where they are gone since.
  out.self = {};
  out.self_ok = false;
  out.figure.clear();
  if (main_player_ != 0) {
    const auto p = object(gt, Group::Player, Cls::PlayerCharacter, main_player_, kRenderChr, nullptr, false);
    const std::int64_t model = p ? p->integer(b_.field(Fld::ChrModel)).value_or(-1) : -1;
    if (const auto mot = p ? motion(*p) : std::nullopt) {
      for (std::size_t i = 0; i < 3; ++i) out.self[i] = mot->f32(b_.field(Fld::Pos), i).value_or(NAN);
      out.self_ok = finite3(out.self);
      if (!out.self_ok) out.self = {};
    }
    if (out.self_ok && figure_wanted_) figure_now(gt, model, out.self, out);
  }
  for (const proto::ChrHandle h : want) {
    proto::Head head{h};
    for (std::size_t k = 0; k < seen_count_; ++k) {
      if (seen_[k].handle != h.raw) continue;
      bool mismatch = false;
      // Not the group's faults: a character gone since the snapshot is simply not present.
      const auto c = object(gt, Group::World, Cls::Character, seen_[k].address, kRenderChr, &mismatch, false);
      if (c && c->u64(b_.field(Fld::ChrHandle)) == std::optional<std::uint64_t>(h.raw)) {
        if (const auto mot = motion(*c)) {
          for (std::size_t i = 0; i < 3; ++i) head.pos[i] = mot->f32(b_.field(Fld::Pos), i).value_or(NAN);
          head.present = finite3(head.pos);
          std::array<float, 4> turn{};
          for (std::size_t i = 0; i < 4 && b_.field(Fld::BodyTurn) != nullptr; ++i) {
            turn[i] = mot->f32(b_.field(Fld::BodyTurn), i).value_or(0.0f);
          }
          head.way_known =
              head.present && is_turn(turn.data()) && std::fabs(turn[0]) < 0.05f && std::fabs(turn[2]) < 0.05f;
          if (head.way_known) head.way = 2.0f * std::atan2(turn[1], turn[3]);
          if (const auto joint = head.present ? head_joint(gt, *c, head.pos, turn) : std::nullopt) {
            head.joint = joint->at;
            head.crown_m = joint->crown_m;
            head.joint_known = true;
          }
        }
      }
      break;
    }
    if (!out.heads.try_push_back(head)) break;
  }
  return {};
}

std::optional<BodyFacing> ErBackend::body_facing(const GameThread& gt, proto::ChrHandle who) {
  const FieldLayout* const handle = b_.field(Fld::ChrHandle);
  const FieldLayout* const parts_at = b_.field(Fld::ChrParts);
  const FieldLayout* const motion_at = b_.field(Fld::PartsMotion);
  const FieldLayout* const turn_at = b_.field(Fld::BodyTurn);
  if (inert_ || mode_ != ReadMode::Full || handle == nullptr || parts_at == nullptr || motion_at == nullptr ||
      turn_at == nullptr || b_.field(Fld::Pos) == nullptr) {
    return std::nullopt;
  }
  reader_.begin_tick();
  for (std::size_t k = 0; k < seen_count_; ++k) {
    if (seen_[k].handle != who.raw) continue;
    bool mismatch = false;
    const auto chr = object(gt, Group::World, Cls::Character, seen_[k].address, kRenderChr, &mismatch, false);
    if (!chr || chr->u64(handle) != std::optional<std::uint64_t>(who.raw)) return std::nullopt;
    const auto parts_addr = chr->ptr(parts_at);
    const auto parts =
        parts_addr ? object(gt, Group::World, Cls::Parts, *parts_addr, kRenderParts, nullptr, false) : std::nullopt;
    const auto motion_addr = parts ? parts->ptr(motion_at) : std::nullopt;
    const auto motion = motion_addr
                            ? object(gt, Group::World, Cls::Motion, *motion_addr, kRenderMotion, nullptr, false)
                            : std::nullopt;
    if (!motion) return std::nullopt;
    BodyFacing f;
    f.guard = {{{seen_[k].address + handle->off, who.raw},
                {seen_[k].address + parts_at->off, *parts_addr},
                {*parts_addr + motion_at->off, *motion_addr}}};
    f.address = *motion_addr + turn_at->off;
    for (std::size_t i = 0; i < 4; ++i) f.is[i] = motion->f32(turn_at, i).value_or(NAN);
    for (std::size_t i = 0; i < 3; ++i) f.feet[i] = motion->f32(b_.field(Fld::Pos), i).value_or(NAN);
    const float whole = f.is[1] * f.is[1] + f.is[3] * f.is[3];
    if (!finite3(f.feet) || !(std::abs(f.is[0]) < 1e-3f) || !(std::abs(f.is[2]) < 1e-3f) ||
        !(std::abs(whole - 1.0f) < 1e-3f)) {
      return std::nullopt;
    }
    constexpr std::int64_t kCommonBody = 0;
    if (chr->integer(b_.field(Fld::ChrModel)) == std::optional<std::int64_t>(kCommonBody)) {
      if (const auto head = head_joint(gt, *chr, f.feet, f.is)) f.head_m = head->at[1] - f.feet[1];
    }
    return f;
  }
  return std::nullopt;
}

}  // namespace en::gal
