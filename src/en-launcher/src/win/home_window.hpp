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
  void forget();  // what was asked for while something else went on, such as a second click on Launch

 private:
  struct Canvas;
  static DWORD WINAPI thread(void* self) noexcept;
  static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) noexcept;
  void run();
  void lay_out(bool place);
  LRESULT on(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  void ask(const home::Control& c);

  std::mutex mutex_;  // home_, fonts_ and asks_; the rest is the window's thread's own
  home::Home home_;
  fs::path fonts_;
  std::deque<home::Control> asks_;
  home::View view_;
  Canvas* canvas_ = nullptr;
  std::atomic<HWND> hwnd_{nullptr};
  HANDLE thread_ = nullptr;
  HANDLE asked_ = nullptr;
  HANDLE ready_ = nullptr;
};

// "Add a folder…" and "Other…": the player's pick, or nothing.
[[nodiscard]] std::optional<fs::path> pick_folder(HWND owner);
[[nodiscard]] std::optional<fs::path> pick_starter(HWND owner, const fs::path& near_by);

}  // namespace en::launcher::win
