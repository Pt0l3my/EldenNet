// en_fuzz_tomlkeep: en-proto's toml_keep, which changes a player's settings.toml or providers.toml in its place. The
// input is a byte that chooses a change, a number for where, and a text; or, for the byte '=', two texts split at a NUL
// byte, the second being what the first must read as. A finding is a text said to be kept that does not read as the
// table wanted, and any sanitizer report or abort.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <toml.hpp>

#include "en/proto/toml_check.hpp"
#include "en/proto/toml_keep.hpp"

namespace {

std::optional<toml::table> read(std::string_view text) {
  if (en::proto::unsafe_for_toml(text, en::proto::TomlText::Player)) return std::nullopt;
  toml::parse_result r = toml::parse(text);
  if (!r) return std::nullopt;
  return std::move(r).table();
}

void tables_of(toml::table& t, std::vector<toml::table*>& out) {
  out.push_back(&t);
  for (auto&& [key, value] : t) {
    if (toml::table* sub = value.as_table()) tables_of(*sub, out);
    if (toml::array* list = value.as_array()) {
      for (toml::node& e : *list) {
        if (toml::table* sub = e.as_table()) tables_of(*sub, out);
      }
    }
  }
}

void change(toml::table& root, std::uint8_t what, std::uint8_t where) {
  std::vector<toml::table*> tables;
  tables_of(root, tables);
  toml::table& t = *tables[where % tables.size()];
  std::string some;
  for (auto&& [key, value] : t) some = std::string(key.str());  // the last by name
  switch (what % 6) {
    case 0: t.insert_or_assign("new", 12); break;
    case 1: t.insert_or_assign("a new.key", "with \"quotes\" and \\"); break;
    case 2: t.insert_or_assign("table", toml::table{{"x", 0.25}, {"deep", toml::table{{"y", true}}}}); break;
    case 3: t.erase(some); break;
    case 4: t.insert_or_assign(some, toml::array{1, "two", toml::table{{"three", 3}}}); break;
    default: t.insert_or_assign(some, false); break;
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 2) return 0;
  const std::string_view input(reinterpret_cast<const char*>(data), size);
  std::string_view before;
  std::optional<toml::table> after;
  if (input[0] == '=') {
    const std::size_t cut = input.find('\0', 1);
    if (cut == std::string_view::npos) return 0;
    before = input.substr(1, cut - 1);
    after = read(input.substr(cut + 1));
  } else {
    before = input.substr(2);
    after = read(before);
    if (after) change(*after, data[0], data[1]);
  }
  if (!after) return 0;
  bool kept = false;
  const std::string made = en::proto::toml_keep(before, *after, &kept);
  if (!kept) return 0;
  const std::optional<toml::table> now = read(made);
  if (!now || !(*now == *after)) std::abort();
  return 0;
}
