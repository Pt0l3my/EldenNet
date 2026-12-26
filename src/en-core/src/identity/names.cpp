// The names the game shows (names.hpp; NPC §2.7 item 1; DESIGN §4.5).
#include "en/core/names.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "../speech/text.hpp"

namespace en::core {

void NpcNames::set_tables(NameTables t) {
  if (t == tables_) return;
  tables_ = std::move(t);
  // Other tables are another game's: what was read is not theirs.
  for (auto& [param, row] : rows_) {
    const bool named = row.named;
    row = Row{};
    row.named = named;
  }
  texts_.clear();
  proof_.reset();
}

void NpcNames::want_row(std::uint32_t param) {
  if (param == 0 || !tables_.any() || rows_.size() >= kMaxRows) return;
  rows_.try_emplace(param);
}

void NpcNames::want(std::uint32_t param) {
  want_row(param);
  const auto it = rows_.find(param);
  if (it == rows_.end() || it->second.named) return;
  it->second.named = true;
  if (it->second.name_id != 0) texts_.try_emplace(it->second.name_id);  // its id was read before
}

void NpcNames::want_id(std::uint32_t name_id) {
  if (name_id == 0 || !tables_.any() || texts_.size() >= kMaxRows) return;
  texts_.try_emplace(name_id);
}

bool NpcNames::due(Ask& a, Mono now, bool& gave_up) noexcept {
  if (a.at && now - *a.at < kAgainMs) return false;
  if (a.tries >= kTries) {
    gave_up = true;
    return false;
  }
  a.at = now;
  ++a.tries;
  return true;
}

void NpcNames::step(const proto::WorldSnapshot& s, Mono now, std::vector<proto::GameCommand>& out) {
  if (!tables_.any()) return;
  // The answers: a row's name id, then a name id's text, table by table.
  for (const proto::ParamRowInfo& r : s.new_params) {
    if (r.param != proto::ParamKind::NpcParam) continue;
    const auto it = rows_.find(r.id);
    if (it == rows_.end() || it->second.done) continue;
    it->second.done = it->second.answered = true;
    it->second.missing = r.fields.size() == 0;
    for (const proto::ParamField& f : r.fields) {
      if (f.index == *tables_.npc_name_id && f.value > 0 && f.value <= 0xFFFFFFFF) {
        it->second.name_id = static_cast<std::uint32_t>(f.value);
      }
      if (f.index == tables_.npc_height && f.value > 0 && f.value <= 0xFFFFFFFF) {
        const auto m = std::bit_cast<float>(static_cast<std::uint32_t>(f.value));
        if (m >= kHeightLeastM && m <= kHeightMostM) it->second.height = m;  // never of a number that isn't one
      }
    }
    if (it->second.named && it->second.name_id != 0) texts_.try_emplace(it->second.name_id);
  }
  if (heights() && !proof_) {
    Proof p;
    bool all = true;
    for (const auto& [param, cm] : tables_.known_heights) {
      want_row(param);
      const auto it = rows_.find(param);
      all = all && it != rows_.end() && it->second.done;
      ++p.of;
      p.agree += it != rows_.end() && std::lround(it->second.height * 100.0f) == static_cast<long>(cm) ? 1 : 0;
    }
    if (all) proof_ = p;
  }
  for (const proto::TextEntry& e : s.new_text) {
    const auto it = texts_.find(e.id);
    if (it == texts_.end() || it->second.done || tables_.npc[it->second.table] != e.fmg) continue;
    Text& t = it->second;
    if (e.text && shows(e.text->view())) {
      t.name = std::string(e.text->view());
      t.done = true;
    } else if (++t.table == tables_.npc.size()) {
      t.done = true;  // no table names it
    } else {
      t.ask = Ask{};
    }
  }
  // The asks that are due: one command of rows, and one of texts for each table asked.
  proto::GameCommand::ResolveParams params;
  params.param = proto::ParamKind::NpcParam;
  // Those someone in sight goes by come first: the identity check's rows wait, and whoever waits is silent (NPC §2.6).
  for (const bool named : {true, false}) {
    for (auto& [param, row] : rows_) {
      if (row.named != named || row.done || params.ids.size() == params.ids.capacity()) continue;
      if (due(row.ask, now, row.done)) (void)params.ids.try_push_back(param);
    }
  }
  if (params.ids.size() != 0) out.push_back(proto::GameCommand{std::move(params)});
  for (std::size_t k = 0; k < tables_.npc.size(); ++k) {
    proto::GameCommand::ResolveText text;
    text.fmg = tables_.npc[k];
    for (auto& [id, t] : texts_) {
      if (t.done || t.table != k || text.ids.size() == text.ids.capacity()) continue;
      if (due(t.ask, now, t.done)) (void)text.ids.try_push_back(id);
    }
    if (text.ids.size() != 0) out.push_back(proto::GameCommand{std::move(text)});
  }
}

std::string_view NpcNames::of_row(std::uint32_t param) const noexcept {
  const auto row = rows_.find(param);
  if (row == rows_.end() || row->second.name_id == 0) return {};
  return of_id(row->second.name_id);
}

bool NpcNames::settled(std::uint32_t param) const noexcept {
  const auto row = rows_.find(param);
  if (row == rows_.end() || !row->second.named || !row->second.done) return false;
  if (row->second.name_id == 0) return true;
  const auto text = texts_.find(row->second.name_id);
  return text != texts_.end() && text->second.done;
}

std::string_view NpcNames::of_id(std::uint32_t name_id) const noexcept {
  const auto text = texts_.find(name_id);
  return text != texts_.end() ? std::string_view(text->second.name) : std::string_view();
}

std::optional<std::uint32_t> NpcNames::name_id_of(std::uint32_t param) const noexcept {
  const auto row = rows_.find(param);
  if (row == rows_.end() || row->second.name_id == 0) return std::nullopt;
  return row->second.name_id;
}

std::optional<float> NpcNames::height_of(std::uint32_t param) const noexcept {
  if (!proof_ || !proof_->holds()) return std::nullopt;
  const auto row = rows_.find(param);
  if (row == rows_.end() || row->second.height == 0.0f) return std::nullopt;
  return row->second.height;
}

NpcNames::Known NpcNames::known(std::uint32_t param) const noexcept {
  const auto row = rows_.find(param);
  if (row == rows_.end() || !row->second.done) return Known::Waiting;
  if (!row->second.answered) return Known::NoAnswer;
  return row->second.missing ? Known::Missing : Known::Read;
}

void ItemNames::set_tables(const NameTables& t) {
  if (t.items == tables_) return;
  tables_ = t.items;
  texts_.clear();  // another game's
}

void ItemNames::want(proto::ItemKind kind, std::uint32_t number) {
  if (number == 0 || !readable(kind) || texts_.size() >= kMaxItems) return;
  texts_.try_emplace({kind, proto::item_name_id(kind, number)});
}

void ItemNames::step(const proto::WorldSnapshot& s, Mono now, std::vector<proto::GameCommand>& out) {
  for (const proto::TextEntry& e : s.new_text) {
    for (std::size_t k = 0; k < tables_.size(); ++k) {
      const auto it = texts_.find({static_cast<proto::ItemKind>(k), e.id});
      if (it == texts_.end() || it->second.done || tables_[k][it->second.table] != e.fmg) continue;
      Text& t = it->second;
      if (e.text && NpcNames::shows(e.text->view())) {
        t.name = std::string(e.text->view());
        t.done = true;
      } else if (++t.table == tables_[k].size()) {
        t.done = true;  // no table names it
      } else {
        t.ask = {};
      }
    }
  }
  for (std::size_t k = 0; k < tables_.size(); ++k) {
    for (std::size_t n = 0; n < tables_[k].size(); ++n) {
      proto::GameCommand::ResolveText text;
      text.fmg = tables_[k][n];
      for (auto& [item, t] : texts_) {
        if (item.first != static_cast<proto::ItemKind>(k) || t.done || t.table != n ||
            text.ids.size() == text.ids.capacity()) {
          continue;
        }
        if (NpcNames::due(t.ask, now, t.done)) (void)text.ids.try_push_back(item.second);
      }
      if (text.ids.size() != 0) out.push_back(proto::GameCommand{std::move(text)});
    }
  }
}

std::string_view ItemNames::of(proto::ItemKind kind, std::uint32_t number) const noexcept {
  const auto text = texts_.find({kind, proto::item_name_id(kind, number)});
  return text != texts_.end() ? std::string_view(text->second.name) : std::string_view();
}

bool NpcNames::shows(std::string_view text) noexcept {
  std::size_t chars = 0;
  bool ink = false;
  for (const char ch : text) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x20 || c == 0x7F || c == '<' || c == '>') return false;  // a control, or the game's own markup
    if ((c & 0xC0) != 0x80) ++chars;
    ink = ink || c != ' ';
  }
  return ink && chars <= kMaxChars;
}

bool NpcNames::drawable(std::string_view name) {
  std::vector<speech::Cp> cps;
  speech::decode_utf8(name, true, cps);
  return std::ranges::all_of(cps, [](const speech::Cp& c) {
    return (c.cp >= 0x20 && c.cp <= 0x7E) || (c.cp >= 0xA0 && c.cp <= 0x17F) || (c.cp >= 0x2010 && c.cp <= 0x2027);
  });
}

}  // namespace en::core
