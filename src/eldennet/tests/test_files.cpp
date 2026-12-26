// eldennet.dll's files (win/files.cpp) on a disk: what the player keeps in one outlives whatever happens to its reading.
#include <doctest.h>

#include <filesystem>
#include <string>

#include "files.hpp"

namespace {

using namespace eldennet;

// A folder of the case's own, gone with it.
struct Folder {
  std::filesystem::path at = std::filesystem::current_path() / (L"files-" + std::to_wstring(GetCurrentProcessId()));
  Folder() {
    std::error_code ec;
    std::filesystem::remove_all(at, ec);
    std::filesystem::create_directories(at);
  }
  ~Folder() {
    std::error_code ec;
    std::filesystem::remove_all(at, ec);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  std::wstring operator/(const wchar_t* name) const { return (at / name).wstring(); }
};

// Another program that has a file open and lets nobody else.
struct Holding {
  HANDLE h;
  explicit Holding(const std::wstring& path)
      : h(CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {
    REQUIRE(h != INVALID_HANDLE_VALUE);
  }
  ~Holding() { CloseHandle(h); }
  Holding(const Holding&) = delete;
  Holding& operator=(const Holding&) = delete;
};

std::string whole(const std::wstring& path) { return read_text(path, std::size_t{4} << 20).value_or("(none)"); }
bool ours(std::string_view text) { return text.starts_with("rev"); }
bool good(std::string_view text) { return text.starts_with("list"); }

}  // namespace

TEST_CASE("files: what the player wrote by hand is kept whole, however long, when the editor saves over it") {
  const Folder dir;
  const std::wstring file = dir / L"layer.toml", bak = dir / L"layer.toml.bak", old = dir / L"layer.toml.old";
  const std::string by_hand = "# mine\n" + std::string(20'000, 'a');
  REQUIRE(write_text(file, by_hand));
  CHECK(replace_kept(file, "rev 1", &ours));
  CHECK(whole(file) == "rev 1");
  CHECK(whole(bak) == by_hand);
  CHECK(whole(old) == by_hand);
  CHECK(replace_kept(file, "rev 2", &ours));  // takes the .bak, and not the other
  CHECK(whole(file) == "rev 2");
  CHECK(whole(bak) == "rev 1");
  CHECK(whole(old) == by_hand);
}

TEST_CASE("files: nothing is written over a file that can't be kept") {
  const Folder dir;
  const std::wstring file = dir / L"layer.toml", bak = dir / L"layer.toml.bak";
  CHECK(replace_kept(file, "rev 1", &ours));  // there is none yet
  CHECK(whole(file) == "rev 1");
  CHECK(whole(bak) == "(none)");
  {
    const Holding other(file);
    CHECK_FALSE(replace_kept(file, "rev 2", &ours));
  }
  CHECK(whole(file) == "rev 1");
  REQUIRE(make_dirs(bak));  // no file can be written there
  CHECK_FALSE(replace_kept(file, "rev 2", &ours));
  CHECK(whole(file) == "rev 1");
  std::filesystem::remove(bak);
  const std::string huge((std::size_t{1} << 20) + 1, 'a');
  REQUIRE(write_text(file, huge));
  CHECK_FALSE(replace_kept(file, "rev 2", &ours));
  CHECK(whole(file) == huge);
  CHECK(whole(bak) == "(none)");
}

TEST_CASE("files: one that can't be read now is held, and only one that isn't there is missing") {
  const Folder dir;
  const std::wstring file = dir / L"settings.toml";
  CHECK_FALSE(read_config(file, 100).held);
  CHECK_FALSE(read_config(dir / L"no\\folder.toml", 100).held);
  REQUIRE(write_text(file, "a = 1"));
  CHECK(read_config(file, 100).text == "a = 1");
  {
    const Holding other(file);
    const ConfigText now = read_config(file, 100);
    CHECK(now.held);
    CHECK_FALSE(now.text.has_value());
  }
  CHECK(read_config(file, 4).text == std::string(5, '\0'));  // too long, for its parser to refuse
  // Windows says neither "there" nor "not there" of this one, as of a file that is just being deleted.
  CHECK(read_config(dir / L"a<b.toml", 100).held);
}

TEST_CASE("files: a list of a form that isn't known goes aside before one is written in its place") {
  const Folder dir;
  const std::wstring file = dir / L"list.json", old = dir / L"list.old.json";
  WholeText none = read_whole(file, old, 100, &good);
  CHECK_FALSE((none.held || none.aside || !none.text.empty()));
  REQUIRE(write_text(file, "list of ours"));
  WholeText list = read_whole(file, old, 100, &good);
  CHECK(list.text == "list of ours");
  CHECK_FALSE((list.held || list.aside));
  {
    const Holding other(file);
    list = read_whole(file, old, 100, &good);
    CHECK((list.held && !list.aside && list.text.empty()));
  }
  // A later form, and one past its cap: whole beside, whatever was read of it.
  for (const std::string& text : {std::string("a later list"), "list " + std::string(200, 'x')}) {
    REQUIRE(write_text(file, text));
    list = read_whole(file, old, 100, &good);
    CHECK((list.aside && !list.held && list.text.empty()));
    CHECK(whole(file) == "(none)");
    CHECK(whole(old) == text);
  }
  std::filesystem::remove(old);
  REQUIRE(make_dirs(old));
  REQUIRE(write_text((old + L"\\x"), "x"));  // it can't be moved there
  REQUIRE(write_text(file, "a later list"));
  list = read_whole(file, old, 100, &good);
  CHECK((list.held && !list.aside));
  CHECK(whole(file) == "a later list");
}
