#pragma once
// The game's side of the names (names.hpp), for the tests: what the core's commands ask for, answered on the next
// snapshot. Invented rows and names.
#include <doctest.h>

#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "en/proto/command.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core::test {

using Params = proto::GameCommand::ResolveParams;
using Texts = proto::GameCommand::ResolveText;

struct Game {
  std::vector<std::pair<std::uint32_t, std::int64_t>> rows;                       // row id, its name id
  std::vector<std::tuple<std::uint16_t, std::uint32_t, std::string>> texts;  // table, id, text
  bool off = false;  // the params group: no row is answered
  std::size_t asked_rows = 0, asked_texts = 0;
  proto::WorldSnapshot next;

  void take(const std::vector<proto::GameCommand>& cmds) {
    for (const proto::GameCommand& c : cmds) {
      if (const auto* p = std::get_if<Params>(&c.payload)) {
        CHECK(p->param == proto::ParamKind::NpcParam);
        for (const std::uint32_t id : p->ids) {
          ++asked_rows;
          if (off) continue;
          proto::ParamRowInfo r;
          r.id = id;  // a row the param lacks is answered with no fields (the backend's)
          for (const auto& [row, name_id] : rows) {
            if (row != id) continue;
            (void)r.fields.try_push_back(proto::ParamField{0, 77});
            (void)r.fields.try_push_back(proto::ParamField{1, name_id});
          }
          (void)next.new_params.try_push_back(r);
        }
      } else if (const auto* t = std::get_if<Texts>(&c.payload)) {
        for (const std::uint32_t id : t->ids) {
          ++asked_texts;
          proto::TextEntry e;
          e.fmg = t->fmg;
          e.id = id;
          for (const auto& [table, tid, text] : texts) {
            if (table == t->fmg && tid == id) e.text = proto::FixedString<256>::from(text);
          }
          (void)next.new_text.try_push_back(e);
        }
      }
    }
  }
};

}  // namespace en::core::test
