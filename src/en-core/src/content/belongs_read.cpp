// The one reader of `[belongs]` (proposal 0009 §2.1): see belongs_read.hpp.
#include "belongs_read.hpp"

namespace en::core {

using schema::is_slug;
using schema::line_of;
using schema::strings_at;

Criteria read_when(const toml::table& t) {
  Criteria c;
  if (const toml::node* n = t.get("when")) {
    c.given = true;
    c.line = line_of(*n);
    c.source = strings_at(t, "when");
  } else {
    c.source = {"true"};
    c.line = line_of(t);
  }
  return c;
}

Belongs read_belongs(const toml::table& bt, const std::string& file, schema::Errors& errors) {
  Belongs b;
  b.given = true;
  b.file = file;
  b.line = line_of(bt);
  b.ground_given = bt.contains("ground");
  b.ground = strings_at(bt, "ground");
  b.been = strings_at(bt, "been");
  b.heard = strings_at(bt, "heard");
  b.kinds = strings_at(bt, "kinds");
  b.apart = bt["apart"].value_or(false);
  b.without = strings_at(bt, "without");
  const auto error = [&](std::size_t line, const std::string& where, const char* what) { errors.add(file, line, where + ": " + what); };
  const auto each = [&](const char* key, std::vector<Belonging>& into, bool tie) {
    const toml::array* rows = bt[key].as_array();
    if (rows == nullptr) return;
    for (std::size_t i = 0; i < rows->size(); ++i) {
      const toml::table& row = *rows->get(i)->as_table();
      Belonging m;
      m.at = std::string("belongs.") + key + "[" + std::to_string(i) + "]";
      m.when = read_when(row);
      m.spoiler = static_cast<std::uint8_t>(row["spoiler"].value_or(std::int64_t{0}));
      if (m.spoiler > 0 && !m.when.given) error(m.when.line, m.at + ".spoiler", "a level is for a membership opened by criteria");
      if (tie) {
        m.to = row["to"].value_or(std::string());
        if (const std::size_t hash = m.to.find('#'); hash != std::string::npos) {
          m.part = m.to.substr(hash + 1);
          m.to.resize(hash);
        }
        m.as = row["as"].value_or(std::string());
        m.inside = row["inside"].value_or(false);
        if (m.inside && !m.when.given) error(m.when.line, m.at + ".inside", "an involvement from inside names the criteria that open it");
        if (!m.as.empty() && !is_slug(m.as, 32)) error(m.when.line, m.at + ".as", "must be a slug of at most 32 characters");
      } else {
        m.race = row["race"].value_or(std::string());
        m.faction = row["faction"].value_or(std::string());
        m.kind = row["kind"].value_or(std::string());
        const int named = int(!m.race.empty()) + int(!m.faction.empty()) + int(!m.kind.empty());
        if (named != 1) error(m.when.line, m.at, "names one of race, faction or kind");
      }
      into.push_back(std::move(m));
    }
  };
  each("also", b.also, false);
  each("tie", b.ties, true);
  return b;
}

}  // namespace en::core
