# Proposal 0021: a page for updates in the launcher

*2026-12-26 · Decided by the owner (O274), but for one question in §3; this is the plan for it. It adds to 0020.*

## 1. What the owner asked for

"can you also add an updater to the launcher? it could detect latest github release, and allow user to update manually
by dragging the eldenNet compressed file into drop zone or add manually via index. the drop zone and add file button to
open index would be part of the update page in the launcher."

Today a new version is unpacked into a folder of its own, the old folder is deleted by hand, and nothing says that there
is a new one. The copies of the game are already easy: their cards say "older" and Launch updates them (O271).

## 2. What the player sees

**Updates** stands beside Dashboard, Saves, Logs and Help, and opens a page in the same window:

- **This EldenNet**: its version, and the GraceUI it carries.
- **On GitHub**: **Look for a new version**, and what came of it: the newest version with its date and **Open its
  page**; "You have the newest one"; "Nothing is published there yet"; or "GitHub can't be reached". Test versions
  count, and are named as such.
- **Put a version in place**: a drop zone, "Drop EldenNet's zip file here", and **Add file…**, which opens Windows' own
  window for picking a file. A zip dropped on the list of copies opens this page with it.
- **Before anything is changed** the page says what the file is: its version against the one there, and whether it is
  the very file published on GitHub. An older one asks once more on the button.

Afterwards EldenNet starts itself again as the new version, and each copy's card offers its update as today.

## 3. Asking GitHub

- One request to `api.github.com` for the list of EldenNet's own releases. It carries the program's name and nothing of
  the player's. As with every page opened there, GitHub sees the address the request comes from.
- The newest is told by our own version numbers (`compare_versions`), never by the order of the list.
- Nothing is downloaded: the page of the release is opened in the browser, and the file comes back by the drop zone.
- **Open, for the owner**: does the launcher also look by itself? Recommended: yes, once a day at most, as its window
  opens, with a tick on the page, "Look for new versions by itself", to turn it off. Until it is answered only the
  button asks. *(Answered the same day, by the owner: "yes, allow the daily look with a tick to turn off"; §8.)*

## 4. What a file has to pass

1. It is a zip file with one folder, `EldenNet`, as every download is since 0.1.0-prealpha.14, with at most 4,096 files
   and 512 MB unpacked. Every name in it is a plain one below that folder: no "..", no drive, no name Windows keeps for
   itself.
2. It is unpacked into a new folder beside the program's own files, never over them.
3. Every file there matches `SHA256SUMS`, and none is missing or beyond it. `EldenNet.exe` and `eldennet.dll` name
   themselves EldenNet, of one version.

The list in the file shows that it is whole, not who made it. So where GitHub's list is to hand, the file's own SHA-256
is held against the one GitHub states for that release, and the page says "This is the file published on GitHub" or
"This file isn't one published on GitHub: use it only if you know where it comes from".

## 5. Putting it in place

- The two folders change their names, as an update of a copy does (0020 §5): each old one goes aside, the new one takes
  its name, and a change cut short is finished or taken back at the next start. A file of the player's that lay in the
  old folder is kept beside it, and the page says so.
- Every new file is asked to be on the disk before the first change of names, so that a loss of power just after leaves
  the old version or the new one, never an empty file (WHY§1939).
- Windows lets a running program be renamed, not replaced: `EldenNet.exe` goes aside, the new one takes its place, is
  started, and clears the old one away once it has ended.
- The menu's program in the browser is ended first. Nothing is done while the game runs from the same folder.
- `%APPDATA%\EldenNet` is not touched: settings, memories, voices and saves stay as they are.
- No administrator rights are asked for. Where the folder can't be written, the page says so and changes nothing.

## 6. How it is made

Reading a zip and unpacking it is a small module of our own (stored and deflated files, the two kinds our packer
writes), with tests on broken and hostile files and a fuzz target. The request goes by Windows' own WinHTTP. No new
dependency. The log says which step was reached, versions and counts, never a path or a file's name.

## 7. Order of work

| Step | What | Checked by |
|---|---|---|
| 1 | Reading a zip; the checks of §4 | tests with zips made for them; the fuzz target |
| 2 | Putting it in place, and the program's own exchange | tests for each way it can be cut short; a packed case that updates itself |
| 3 | GitHub's list | tests on answers written for them; a stand-in server; one real request by hand |
| 4 | The page, the drop zone, Add file | pictures at three scales; the keyboard; a case with a dropped file |
| 5 | The guides, README, the page on what leaves the PC | the docs' checks |

## 8. As built (2026-12-26)

All five steps are built, the fuzz target with them (`fuzz/launcher_zip`: 975,000 runs in its first minute, no finding).
One real request to GitHub is still to come, once a version is published there, and so is Windows itself.
Where it differs from the plan above:

- **An older version is refused** (§2 had it ask once more): "To go back to it, unpack it into a folder of its own."
  The version already there is taken, and the button then says **Repair**.
- **The new version puts itself in place** (§5 had the old program do it). The old one checks the file, unpacks it into
  `EldenNet.update` beside itself, starts the new `EldenNet.exe` from there and ends. The new one waits for that end,
  up to 30 seconds, exchanges the folders by the code that puts EldenNet into a copy of the game, starts the program now
  in place, and leaves it one line to say. So the exchange is always done by the newer code, and no program has to
  rename itself while it runs. The window that opens says how it went and deletes `EldenNet.update`.
- **What stops it**, with a sentence that says so: the game running, from whatever folder, or a second `EldenNet.exe`
  of the same folder. The menu's program in the browser is told to end first.
- A file can be dropped anywhere on the window, on the list of copies too.
- Of the version (§4, 3) the library's counts, as it does for a copy of the game; the program has to name itself
  EldenNet. Both now say the build's whole label.
- GitHub's list is held to 2 MiB, and an asset's `digest` in it ("sha256:…") is what the file is held against.
- **An update cut short** (the PC goes off between two renamings) is put right by the next start of `EldenNet.exe`,
  before anything asks for its folder: the exchange is finished or taken back, GraceUI's too, and the window says so.
  Not while the new version is still at it.
- **Never two versions side by side.** Before anything is changed, the new `EldenNet.exe` is held against its list and
  the old one must have ended; else nothing is put. Where the two are of different versions all the same, as after a
  zip unpacked over the folder while EldenNet ran, the window says so and what to do.
- **The GraceUI that came with it always goes in** in the launcher's own folder, over an older, a newer or an unknown
  one; settings and files that aren't GraceUI's are kept. Only a link of that name is left alone, and the window says
  so. In a copy of the game the rule of 0020 §5 stays: a newer GraceUI there is never replaced. Since 2026-12-26 that
  holds too where `EldenNet.exe` lies in the game's own folder, the one with `eldenring.exe` in it: the page puts its
  update there, and another mod's newer GraceUI stays (WHY§2036).
- GitHub's "too many questions" (403, 429) gets a sentence of its own: look again in an hour.
- **The launcher's own look** (the owner's yes of the same day; for prealpha.15): once a day at most, as the window
  opens, on a thread beside it. The day stands in `launcher.toml` (`looked_on`) before GitHub is asked, and so does the
  version found (`newest_seen`), which the window goes on naming until it is had: a dot at **Updates** and a sentence
  over the copies. The tick at the page's foot, "Look for a new version by itself, once a day" (`look_for_updates`),
  turns it off. The button's look goes the same way now, so that the rest of the window works while GitHub is asked.
- For the tests: `--file` gives the page its zip, and `--releases-port` puts a server on this PC in GitHub's place.
