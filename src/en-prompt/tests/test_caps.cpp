// What one render may use (ARCH §10.2): its steps, a value's size and depth, and the text a template gives, each
// refused with its place, whatever way a template finds to grow it.
#include <string>

#include "support.hpp"

using namespace en_test;

namespace {

// The error a template's render ends in, or "" when it renders.
std::string refusal(const std::string& source, const json& context = json::object(),
                    prompt::EnvironmentOptions options = {}) {
  const TempTree tree;
  prompt::Environment environment(tree.root(), prompt::builtin_registry(), options);
  try {
    (void)environment.render_source("[ user ]\n" + source, context, "t.j2");
  } catch (const prompt::TemplateError& error) {
    CHECK(error.site().template_name == "t.j2");
    return error.message();
  }
  return {};
}

}  // namespace

TEST_CASE("caps: a render's steps end a loop in a loop, and an empty one") {
  const std::string deep =
      "{% for i in range(10000) %}{% for j in range(10000) %}{% endfor %}{% endfor %}done";
  CHECK(refusal(deep) == "the render takes more than 20000 steps");
  CHECK(refusal("{% for i in range(9000) %}{% endfor %}done").empty());
  prompt::EnvironmentOptions few;
  few.max_steps = 20;
  CHECK(refusal("{% for i in range(5) %}{{ i }}{% endfor %}", json::object(), few).empty());
  CHECK(refusal("{% for i in range(50) %}{{ i }}{% endfor %}", json::object(), few) ==
        "the render takes more than 20 steps");
}

TEST_CASE("caps: a value that doubles is refused long before it fills the memory, a deep one before it nests") {
  const std::string big = "a value here holds more than 256 KB, or nests deeper than 32 levels";
  CHECK(refusal("{% set x = \"abcdefgh\" %}{% for i in range(60) %}{% set x = x + x %}{% endfor %}{{ length(x) }}") ==
        big);
  CHECK(refusal("{% set x = \"aa\" %}{% for i in range(60) %}{% set x = replace(x, \"a\", \"aa\") %}{% endfor %}"
                "{{ length(x) }}") == big);
  CHECK(refusal("{% set x = object() %}{% for i in range(60) %}{% set x = object(\"a\", x, \"b\", x) %}{% endfor %}"
                "{{ length(x) }}") == big);
  CHECK(refusal("{% set x = object() %}{% for i in range(60) %}{% set x = object(\"a\", x) %}{% endfor %}"
                "{{ length(x) }}") == big);
  CHECK(refusal("{% set x = object() %}{% for i in range(20) %}{% set x = object(\"a\", x) %}{% endfor %}"
                "{{ length(x) }}").empty());
}

TEST_CASE("caps: one call cannot multiply its text past what a value may hold") {
  const std::string a(2000, 'a');
  CHECK(refusal("{{ length(replace(a, \"a\", a)) }}", json{{"a", a}}).find("grows past") != std::string::npos);
  CHECK(refusal("{{ length(join(split(a, \"\"), a)) }}", json{{"a", a}}).find("grows past") != std::string::npos);
}

TEST_CASE("caps: the text a template gives, whole and by a loop") {
  const std::string kb(1024, 'x');
  CHECK(refusal("{% for i in range(60) %}{{ kb }}{% endfor %}", json{{"kb", kb}}).empty());
  CHECK(refusal("{% for i in range(70) %}{{ kb }}{% endfor %}", json{{"kb", kb}}) ==
        "the template gives more than 64 KB of text");
  CHECK(refusal(std::string(70 * 1024, 'x')) == "the template gives more than 64 KB of text");
}

TEST_CASE("caps: the renders inside a render count in it, and the next render starts again") {
  const TempTree tree;
  tree.write("inner.j2", "{% for i in range(1000) %}{% endfor %}in");
  tree.write("outer.j2", "[ user ]\n{% for i in range(n) %}{{ render_template(\"inner\") }}{% endfor %}");
  prompt::EnvironmentOptions options;
  options.max_steps = 5000;
  prompt::Environment environment(tree.root(), prompt::builtin_registry(), options);
  for (int i = 0; i < 3; ++i) CHECK_NOTHROW((void)environment.render("outer", json{{"n", 3}}));
  try {
    (void)environment.render("outer", json{{"n", 20}});
    FAIL("rendered");
  } catch (const prompt::TemplateError& error) {
    CHECK(error.message() == "the render takes more than 5000 steps");
    CHECK(error.site().template_name == "inner.j2");
  }
}
