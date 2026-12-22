// A player's TOML file with a change made and the rest of it kept (toml_keep.hpp).
#include "en/proto/toml_keep.hpp"

#include <doctest.h>

#include <string>

using en::proto::toml_keep;

namespace {

toml::table read(std::string_view text) {
  toml::parse_result r = toml::parse(text);
  REQUIRE(static_cast<bool>(r));
  return std::move(r).table();
}

// `text` with the table `change` makes of it; the answer must be the player's own text with the change made.
template <class F>
std::string kept(std::string_view text, F change) {
  toml::table t = read(text);
  change(t);
  bool own = false;
  const std::string out = toml_keep(text, t, &own);
  CHECK(own);
  CHECK(read(out) == t);
  return out;
}

}  // namespace

TEST_CASE("toml keep: a value changes in its place, and every comment, blank line and order stays") {
  const std::string_view text =
      "# My own notes.\n"
      "schema = 2\n"
      "\n"
      "debug = { panel = false, log_level = \"debug\" }  # loud on purpose\n"
      "\n"
      "[chat]   # the box\n"
      "rows = 9      # more than six\n"
      "# x = 0.5\n"
      "\n"
      "[features]\n"
      "callout = false\n";
  CHECK(kept(text, [](toml::table&) {}) == text);
  CHECK(kept(text, [](toml::table& t) { t["chat"].as_table()->insert_or_assign("rows", 4); }) ==
        "# My own notes.\n"
        "schema = 2\n"
        "\n"
        "debug = { panel = false, log_level = \"debug\" }  # loud on purpose\n"
        "\n"
        "[chat]   # the box\n"
        "rows = 4      # more than six\n"
        "# x = 0.5\n"
        "\n"
        "[features]\n"
        "callout = false\n");
  // A key of a table written on one line, and one new to it: the line's own comment stays.
  CHECK(kept(text, [](toml::table& t) { t["debug"].as_table()->insert_or_assign("panel", true); })
            .find("panel = true") != std::string::npos);
  const std::string more = kept(text, [](toml::table& t) { t["debug"].as_table()->insert_or_assign("extra", 1); });
  CHECK(more.find("extra = 1") != std::string::npos);
  CHECK(more.find("}  # loud on purpose\n") != std::string::npos);
}

TEST_CASE("toml keep: a new key follows its table's last, a new table goes at the end") {
  const std::string_view text = "schema = 2\n\n[chat]\nrows = 9\n# not yet\n\n[features]\ncallout = false";
  CHECK(kept(text, [](toml::table& t) { t["chat"].as_table()->insert_or_assign("follow_text", true); }) ==
        "schema = 2\n\n[chat]\nrows = 9\nfollow_text = true\n# not yet\n\n[features]\ncallout = false\n");
  CHECK(kept(text, [](toml::table& t) { t.insert_or_assign("journey", toml::table{{"pictures", 120}}); }) ==
        "schema = 2\n\n[chat]\nrows = 9\n# not yet\n\n[features]\ncallout = false\n\n[journey]\npictures = 120\n");
  // One below another that the file has not got: one header, no empty one.
  CHECK(kept(text, [](toml::table& t) {
          t.insert_or_assign("reactions", toml::table{{"combat", toml::table{{"on", false}}}});
        }).ends_with("callout = false\n\n[reactions.combat]\non = false\n"));
  // Keys written with their table's name follow each other so.
  CHECK(kept("schema = 2\nchat.rows = 9\n",
             [](toml::table& t) { t["chat"].as_table()->insert_or_assign("x", 0.4495); }) ==
        "schema = 2\nchat.rows = 9\nchat.x = 0.4495\n");
  // An empty table takes its first key after its header.
  CHECK(kept("schema = 2\n[chat] # box\n[features]\nnews = true\n",
             [](toml::table& t) { t["chat"].as_table()->insert_or_assign("rows", 4); }) ==
        "schema = 2\n[chat] # box\nrows = 4\n[features]\nnews = true\n");
}

TEST_CASE("toml keep: a key or a table taken out goes with its line; the notes around it stay") {
  const std::string_view text =
      "schema = 1\n\n# the box in the hall\n[[provider]]\nid = \"box\"  # old\nurl = \"http://a\"\n\n"
      "[[provider]]\nid = \"cloud\"\nurl = \"https://b\"\n\n[slots.dialogue]\nprovider = \"box\"\n# keep me\n";
  CHECK(kept(text, [](toml::table& t) {
          t["provider"].as_array()->erase(t["provider"].as_array()->begin());
          t.erase("slots");
        }) == "schema = 1\n\n# the box in the hall\n\n[[provider]]\nid = \"cloud\"\nurl = \"https://b\"\n# keep me\n");
  // One more, at the end; taken out again, the file is as it was.
  const std::string more = kept(text, [](toml::table& t) {
    t["provider"].as_array()->push_back(toml::table{{"id", "new"}, {"url", "https://c"}});
  });
  CHECK(more == std::string(text) + "\n[[provider]]\nid = \"new\"\nurl = \"https://c\"\n");
  CHECK(kept(more, [](toml::table& t) { t["provider"].as_array()->pop_back(); }) == text);
  // A value inside one of them.
  CHECK(kept(text, [](toml::table& t) {
          (*t["provider"].as_array())[1].as_table()->insert_or_assign("key_ref", "secrets:cloud");
        }).find("url = \"https://b\"\nkey_ref = \"secrets:cloud\"\n\n[slots") != std::string::npos);
}

TEST_CASE("toml keep: Windows line ends, words outside ASCII and a byte-order mark are no trouble") {
  CHECK(kept("schema = 2\r\n# \xC3\xA9t\xC3\xA9\r\n[chat]\r\nname = \"\xC3\xA9\xC3\xA8\" # \xC3\xA9\r\nrows = 9\r\n",
             [](toml::table& t) {
               t["chat"].as_table()->insert_or_assign("name", "x");
               t["chat"].as_table()->insert_or_assign("x", 1);
             }) ==
        "schema = 2\r\n# \xC3\xA9t\xC3\xA9\r\n[chat]\r\nname = \"x\" # \xC3\xA9\r\nrows = 9\r\nx = 1\r\n");
  const std::string marked = "\xEF\xBB\xBFschema = 2 # mine\n";
  toml::table t = read(marked);
  t.insert_or_assign("schema", 3);
  CHECK(toml_keep(marked, t) == "\xEF\xBB\xBFschema = 3 # mine\n");
}

TEST_CASE("toml keep: what it cannot change in place is written whole, and reads as it must") {
  // A list of tables in another order.
  const std::string_view text = "[[p]]\nid = \"a\"\n[[p]]\nid = \"b\"\n# note\n";
  toml::table t = read(text);
  toml::array swapped;
  swapped.push_back(toml::table{{"id", "b"}});
  swapped.push_back(toml::table{{"id", "a"}});
  t.insert_or_assign("p", std::move(swapped));
  bool own = true;
  const std::string out = toml_keep(text, t, &own);
  CHECK(read(out) == t);
  // A table that becomes a value.
  toml::table v = read("[chat]\nrows = 9\n");
  v.insert_or_assign("chat", 3);
  CHECK(read(toml_keep("[chat]\nrows = 9\n", v, &own)) == v);
  CHECK_FALSE(own);
  // A text that is none, and an empty one.
  CHECK(read(toml_keep("[[[", v, &own)) == v);
  CHECK_FALSE(own);
  CHECK(read(toml_keep("", v, &own)) == v);
  CHECK_FALSE(own);
}

TEST_CASE("toml keep: whatever the text and whatever the table, the answer reads as the table") {
  const std::string_view texts[] = {
      "",
      "schema = 2\n",
      "# only a note",
      "schema = 2\nchat.rows = 9\nchat.x = 1.5\n[a.b]\nc = [ 1, 2,\n  3 ] # three\n",
      "chat = { rows = 9, x = 1 }\nlist = [ { a = 1 }, { a = 2 } ]\n",
      "[chat]\nrows = 9\n  [chat.deep] # indented\n  on = true\n\n[[p]]\nid = \"a\"\n[p.sub]\nk = 1\n"
      "[[p]]\nid = \"b\"\n",
      "[[p]]\nid = \"b\"\n[[p]]\nid = \"c\"\n[p.sub]\nk = 2\n[chat]\n",
      "\"a key\" = 'one'\n[\"a.b\".c]\nx = \"\"\n[chat.deep]\non = false\n",
      "[a]\n[a.b]\n[a.b.c]\nx = 1\n",
  };
  for (const std::string_view from : texts) {
    for (const std::string_view to : texts) {
      CAPTURE(from);
      CAPTURE(to);
      const toml::table want = read(to);
      CHECK(read(toml_keep(from, want)) == want);
    }
  }
}
