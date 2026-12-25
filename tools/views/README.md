# views: text views set from a text that is gone

`ctx.name = persona.name_at(stage)`, where `ctx.name` is a `std::string_view` and `name_at` returns a new
`std::string`: the text ends with the statement, and whoever reads the view later reads freed memory. No compiler we use
warns of it, and the tests passed while a prompt began "You are" and then held whatever stood there (2026-12-24).

```
python3 -I tools/views/check.py --build BUILD [--jobs N] [FILE...]
```

It asks `clang-query` (clang-tools 15 or later) for two forms in every source of a configured build, tests aside: a view
assigned from such a text, also inside a condition, and one put into a list of views. The Windows build reads the
sources only Windows compiles. Exit 1 is a finding, 2 a source that couldn't be read, 3 no clang-query here.

A finding is mended by handing the text out as a reference to where it is kept, or by keeping the text itself.
`views.query` holds the forms, `sample.cpp` what must be found and what must not, and `test_check.py` (ctest
`tools_views`) holds the check to it.
