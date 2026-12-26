// Where the numbers of a line of the talk's sheet stand (O268; backend.hpp's lines_ready, line_place and last_line): for
// the DLL of the trials alone, which hands the places to the file that may change them. A round's own look, outside a
// snapshot; the sheet's proof is the one that the talk's words rest on (talk_words.cpp), a stretch of it a look. Pure
// reads, no game function called, nothing allocated.
#include <algorithm>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"

namespace en::gal {

using proto::GameThread;
using proto::Group;
using roles::Cls;
using roles::Fld;
using roles::Item;
using namespace slots;

ErBackend::LinesReady ErBackend::lines_ready(const GameThread& gt) {
  if (inert_ || !talk_ || talk_->off || !book_.live(Group::Params)) return LinesReady::Off;
  if (talk_->sheet.block != 0 && talk_->sheet.done == talk_->sheet.layout->rows) return LinesReady::Ready;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  const bool was = quiet_;
  quiet_ = true;  // a fault here is the trials' own, and no group's
  std::uint32_t read = 0;
  ParamMiss miss = ParamMiss::None;
  const PhaseA proved = prove_rows(gt, talk_->sheet, read, miss);
  quiet_ = was;
  return proved == PhaseA::Passed ? LinesReady::Ready : proved == PhaseA::Running ? LinesReady::Proving : LinesReady::Off;
}

std::optional<ErBackend::LinePlace> ErBackend::line_place(const GameThread& gt, std::uint32_t id) {
  if (lines_ready(gt) != LinesReady::Ready) return std::nullopt;
  ParamProof& p = talk_->sheet;
  reader_.begin_tick();
  book_.begin_tick();
  const bool was = quiet_;
  quiet_ = true;
  std::span<const std::byte> row;
  RowSeen seen = RowSeen::Unread;
  const bool read = row_lookup(gt, p, id, row, seen);
  quiet_ = was;
  if (!read || seen != RowSeen::Found) return std::nullopt;
  // The look-up has just held the row's reference to its number and its place: both stand where they stood.
  const auto n = static_cast<std::uint64_t>(std::lower_bound(p.ids.begin(), p.ids.end(), id) - p.ids.begin());
  const std::uint64_t ref = p.block + d_.layout().param_list()->refs_off + n * b_.stride_of(Cls::ParamRow);
  const FieldLayout *ref_id = b_.field(Fld::PrId), *ref_data = b_.field(Fld::PrData);
  if (ref_id == nullptr || ref_data == nullptr) return std::nullopt;
  LinePlace out;
  out.id = id;
  out.id_at = ref + ref_id->off;
  out.offset = std::uint64_t{p.first} + std::uint64_t{p.layout->row_size} * n;
  out.offset_at = ref + ref_data->off;
  const std::uint64_t data = p.block + out.offset;
  const auto number = [&](const char* name, LinePlace::Number& to) {
    const FieldLayout* f = p.layout->field(name);
    const auto is = f == nullptr ? std::nullopt : ObjView(row).integer(f);
    if (!is) return false;
    to = {data + f->off, static_cast<std::uint32_t>(*is)};
    return true;
  };
  // All four or none: a trial that changed one body's numbers alone would show nothing to the other.
  if (!number("text", out.text) || !number("voice", out.voice) || !number("text_f", out.text_f) ||
      !number("voice_f", out.voice_f)) {
    return std::nullopt;
  }
  return out;
}

std::uint32_t ErBackend::line_now(const GameThread& gt) {
  if (inert_) return 0;
  reader_.begin_tick();
  book_.begin_tick();
  const bool was = quiet_;
  quiet_ = true;
  const std::uint32_t line = talk_record(gt).line.value_or(0);
  quiet_ = was;
  return line == 0xFFFF'FFFFu ? 0 : line;
}

std::uint32_t ErBackend::last_line() const noexcept {
  return talk_ && talk_->sheet.block != 0 && !talk_->sheet.ids.empty() ? talk_->sheet.ids.back() : 0;
}

}  // namespace en::gal
