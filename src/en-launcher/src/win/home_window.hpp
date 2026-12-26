#pragma once
// The launcher's window (home.cpp): what it shows is home.hpp's Look, changed from the launcher's own thread; what the
// player asks for comes back as its controls.
#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>

#include "en/launcher/home.hpp"
#include "win.hpp"

namespace en::launcher::win {

class HomeWindow {
 public:
  HomeWindow();
  ~HomeWindow();
  HomeWindow(const HomeWindow&) = delete;
  HomeWindow& operator=(const HomeWindow&) = delete;

  // On a thread of its own. False: Windows couldn't make it or draw in it, and the start goes on without one.
  bool open(const home::Look& look, const fs::path& fonts);
  void close();
  [[nodiscard]] bool is_open() const noexcept { return hwnd_.load() != nullptr; }
  [[nodiscard]] HWND window() const noexcept { return hwnd_.load(); }  // the dialogs' owner

  [[nodiscard]] home::Look look();
  void change(const std::function<void(home::Look&)>& how);
  // What the player asked for next, or nothing within `wait_ms`.
  [[nodiscard]] std::optional<home::Control> next(DWORD wait_ms);
  // Whether that was asked for meanwhile (Cancel, Stop searching): taken out of the row, the others stay in it.
  [[nodiscard]] bool asked_for(home::Kind k);
  [[nodiscard]] std::optional<fs::path> dropped();  // the file let go over the window (Kind::Dropped), once
  void forget();  // what was asked for while something else went on, such as a second click on Launch

  // The window's own thread, from what Windows tells of a file dragged over it: where the mouse is on the screen, and
  // whether it is a zip file. True where letting go gives it to the launcher.
  bool held(POINTL at, bool zip);
  void held_no_more();
  bool take(const fs::path& file);

 private:
  struct Canvas;
  class Taker;
  static DWORD WINAPI thread(void* self) noexcept;
  static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept;
  void run();
  void lay_out(bool place);
  LRESULT on(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  void ask(const home::Control& c);

  std::mutex mutex_;  // home_, fonts_, asks_ and dropped_; the rest is the window's thread's own
  home::Home home_;
  fs::path fonts_;
  std::deque<home::Control> asks_;
  std::optional<fs::path> dropped_;
  home::View view_;
  Canvas* canvas_ = nullptr;
  std::atomic<HWND> hwnd_{nullptr};
  HANDLE thread_ = nullptr;
  HANDLE asked_ = nullptr;
  HANDLE ready_ = nullptr;
};

// "Add a folder…", "Other…" and "Add file…": the player's pick, or nothing.
[[nodiscard]] std::optional<fs::path> pick_folder(HWND owner);
[[nodiscard]] std::optional<fs::path> pick_starter(HWND owner, const fs::path& near_by);
[[nodiscard]] std::optional<fs::path> pick_zip(HWND owner);
// A file's folder, with the file chosen in it. False: Windows couldn't.
[[nodiscard]] bool show_in_folder(const fs::path& file);

// GitHub's list of EldenNet's releases (releases.cpp): one question, asked when the player presses the button, with
// nothing in it but EldenNet's name. `test_port`: this PC's port in GitHub's place. Its text where it answered 200.
struct Answer {
  DWORD status = 0;  // 0: no answer came
  std::string body;
};
[[nodiscard]] Answer ask_releases(std::uint32_t test_port);

}  // namespace en::launcher::win
