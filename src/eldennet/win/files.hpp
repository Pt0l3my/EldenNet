#pragma once
// eldennet.dll's files on the PC: read and written whole, and never in a way that costs the player what they keep in
// them. "It isn't there" and "I can't tell" are two answers (`held`), and only the first may be written over. Windows on
// both toolchains: tests/test_files.cpp runs them by themselves.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace eldennet {

// Nothing: it can't be read now. One longer than `max_bytes` is answered as so many NUL letters and one more, for its
// parser to refuse by the size: never write such an answer anywhere.
[[nodiscard]] std::optional<std::string> read_text(const std::wstring& path, std::size_t max_bytes);

// One of the config folder's files (T1, T10, T11): another program may hold it for a moment (an editor that saves it, a
// virus scan), so it is asked for again for a third of a second while it stands there unread. `held`: it is there and
// still could not be read, which nobody may take for a file that is missing: written anew, it would lose all it had.
// One of nothing but NUL letters is answered as an empty one: a power cut leaves such a file, and nothing of the player's
// is in it. With one letter of any other kind it is theirs, whatever else is there.
struct ConfigText {
  std::optional<std::string> text;
  bool held = false;
};
[[nodiscard]] ConfigText read_config(const std::wstring& path, std::size_t max_bytes);

// A file that EldenNet writes itself, read at the start and later written anew as a whole. One that isn't `good`, being
// broken or of a later EldenNet's form, is moved to `old` first (`aside`), for it may be all there is of what the player
// chose. `held`: it can't be read, or not be moved, so nothing may be written there until this has been asked again.
struct WholeText {
  std::string text;  // empty where there is none, or none that is good
  bool held = false;
  bool aside = false;
};
[[nodiscard]] WholeText read_whole(const std::wstring& path, const std::wstring& old, std::size_t max_bytes,
                                   bool (*good)(std::string_view));

bool write_text(const std::wstring& path, std::string_view text);  // to path.part, then renamed over path

// A file that the player may have written by hand, written anew: what stood there stays as <path>.bak, and as <path>.old
// too where it isn't `ours`, since the second save from now on would take the .bak. False, and the file is as it was,
// where that can't be kept: it can't be read, is longer than 1 MiB, or there is no writing beside it.
bool replace_kept(const std::wstring& path, std::string_view text, bool (*ours)(std::string_view));

// A new file of ours in a folder that the player also puts files into: one that already stands at its name is theirs, and
// is given another name first, `4 (2).wav` for `4.wav`. False where neither could be done; theirs is there either way.
bool write_new(const std::wstring& path, std::string_view text);
// `path` moved to `to`, or to `to (2)` and so on before its ending where that is taken: never over another file.
bool move_free(const std::wstring& path, const std::wstring& to);

// write_text() with an access list that grants this user alone (no entry inherited from the folder): secrets.toml.
bool write_private(const std::wstring& path, std::string_view text);
bool make_dirs(const std::wstring& path);

}  // namespace eldennet
