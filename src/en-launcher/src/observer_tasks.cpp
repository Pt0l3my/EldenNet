// The tester's panel for the runs of GraceUI's observer (observer_tasks.hpp): the s0e-s4 package's steps as data.
#include "en/launcher/observer_tasks.hpp"

namespace en::launcher {

namespace w = proto::watch;

namespace {

Task title_look(bool eldennet) {
  return {TaskKind::Do, "Look at the title screen",
          // On the owner's game EldenNet stops sooner (this package carries no reader data for it), on the fake game
          // at its reader; either way an observer run shows the test run's banner (boot.cpp's show_banner).
          eldennet ? "GraceUI's notice \"GraceUI spike: recording\" and EldenNet's notice \"EldenNet test run: it "
                     "makes no call into the game\" should both show; EldenNet's is a plain note, not a warning. Note "
                     "whether both show, then press Pause."
                   : "GraceUI's notice \"GraceUI spike: recording\" should show, and no banner of EldenNet's: it is not "
                     "loaded in this run. Note whether it does, then press Pause.",
          0, true, "I have looked"};
}
Task load_save(const char* where) {
  return {TaskKind::Do, "Load your save", where, 0, true, "I am in the world"};
}
Task menu() {
  return {TaskKind::Do, "Open GraceUI's menu",
          "Press F5: GraceUI's menu opens, with GraceUI's own pointer (a gold-edged arrow). Move the mouse and stop: "
          "the pointer should stay where you left it. A key shows a gold ring round an item; the mouse puts it away. "
          "Press F5 again to close it, then press Pause.",
          0, true, "Menu opened and closed"};
}
Task overlay() {
  return {TaskKind::Do, "The Steam overlay",
          "If the Steam overlay shows in this game, press Shift+Tab to open it and again to close it, and note whether "
          "GraceUI's notice is still drawn afterwards; then press Pause. If it does not show, just press Pause.",
          0, true, "Done, or no overlay"};
}
Task play() {
  return {TaskKind::Wait, "Play for two minutes", "Play as you usually do; the panel counts the time down.", 120, false,
          ""};
}
Task quit() {
  return {TaskKind::End, "Quit the game", "That was the last task: quit from the game's own menu.", 0, false, ""};
}

}  // namespace

std::vector<Task> observer_tasks(w::Spike spike) {
  using K = TaskKind;
  switch (spike) {
    case w::Spike::S0e:  // runs A1 to A4
      return {title_look(true), load_save("When you stand in the world, press Pause."), menu(),
              {K::Do, "Open EldenNet's view",
               "Press F11: EldenNet's view opens. Press F11 again to close it, then press Pause.", 0, true,
               "View opened and closed"},
              overlay(), play(), quit()};
    case w::Spike::S0eAlone:  // run A0: no eldennet.dll, so the list starts with a task of the tester's
      return {title_look(false), load_save("When you stand in the world, press Pause."), menu(), overlay(), play(),
              quit()};
    case w::Spike::S4:  // run B
      return {load_save("Stand somewhere safe, away from enemies, then press Pause."),
              {K::Do, "The typing test",
               "Press F9: the typing test opens in the middle of the screen and takes the keyboard and the pad; the "
               "mouse stays the game's, so the camera may turn. For 60 seconds, type anything (W, A, S and D among "
               "it, some held down); what you type shows in the test's own field only. It closes by itself after 60 "
               "seconds (holding Esc for a second stops it early). Note whether the Tarnished moved while it was "
               "open, then press Pause.",
               0, true, "The test has closed"},
              {K::Do, "Walk into the menu",
               "Hold W so the Tarnished walks, press F5 while still holding it, let W go, then press F5 again: the "
               "Tarnished must stand still once the menu is open, and must not start walking again when it closes. "
               "Then press Pause.",
               0, true, "Done"},
              {K::Do, "Only if you have a pad",
               "With a pad connected: open GraceUI's menu with F5, then press B twice; the Tarnished must not dodge or "
               "roll. Without a pad, just press Pause.",
               0, true, "Done, or no pad"},
              {K::Do, "Menu size, once",
               "Press F5, and on the Menu page set Menu size to 1.50 (the left and right arrow keys change it); close "
               "the menu and open it again; then set it back to 1.25 (R resets it) and close the menu. Then press "
               "Pause.",
               0, true, "Done"},
              {K::Do, "The ways out",
               "Open GraceUI's menu with F5 and close it with F5. Open it and press Esc twice (the first goes back to "
               "the list on the left, the second closes it). Open it, Alt+Tab to another window and back: the menu "
               "must still be open where it was; close it with F5. Then press F9 for the typing test and press F5 "
               "twice quickly: the first only says the test has the controls, the second ends the test, and the menu "
               "does not open. Press F9 again and hold Esc for a second: the test ends again. Throughout, the "
               "Tarnished must not move, dodge or open the game's own menu. Then press Pause.",
               0, true, "Done"},
              {K::Do, "The window test",
               "Press F8: GraceUI's menu opens with a test window in front of it. With the mouse, drag the window's "
               "title bar to move it, drag its bottom-right corner to make it larger, press its \"Press me\" button, "
               "and close it with the X at its top right. Press F8 again: it opens where you left it; close it with "
               "Esc. On GraceUI's Menu page, set Layout in game to Windowed, press F8 (the window opens inside the "
               "menu's frame), drag the window and the frame by its \"GraceUI\" title bar, close the window with Esc, "
               "set Layout in game back to Full screen and close the menu with F5. The camera must not turn and the "
               "Tarnished must not move. The pad part of this step is only for a pad. Then press Pause.",
               0, true, "Done"},
              quit()};
    default:
      return {};
  }
}

std::string observer_who(w::Spike spike) {
  switch (spike) {
    case w::Spike::S0e: return "Spike S0-E: ";
    case w::Spike::S0eAlone: return "Spike S0-E (GraceUI alone): ";
    case w::Spike::S4: return "Spike S4: ";
    default: return "Spike: ";
  }
}

}  // namespace en::launcher
