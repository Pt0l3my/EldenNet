#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/browser_check.py: EldenNet's pages in GraceUI's real browser view, by GraceUI's space check (D265).

    python3 -I tests/pages/browser_check.py --web <a GraceUI checkout's web/> --pages src/en-overlay/pages \
        --fixtures tests/pages --work <a folder of its own>

For each of its folders, a space folder as grace-dev takes it (pages.json, settings.json and a fixture state's
topics.json), it runs `npm run -s check:space -- <folder> --increment 0.3` in GraceUI's web/ folder, which must hold
its built view (`npm ci --ignore-scripts`, then `npm run build`): the real view in Chromium (the Playwright the machine
has) over GraceUI's fake host, the space welcomed at its own increment (GraceUI 0.2.71, D265 as amended), dumping
this PC's browser, a paired device's and each shown_with switch turned the other way, and failing on a console error,
a CSP violation, an off-origin request or a text under 4.5:1. The rail's lines name each category's icon (D265 amended
again; the owner's O149 and O156), so the goldens guard the icons as the in-game goldens do. The dump is read from its
output, which since GraceUI 0.2.62 goes whole through a pipe (D269 (1); at 0.2.58 it was cut at 64 KiB, and this read
the --golden file instead), and is kept in <work>/<name>.dump. Of the dump, the part this check holds to
tests/pages/browser/<name>.txt (EN_UPDATE_GOLDENS=1 writes them anew): each view's rail, every page named present or
absent in it, and the text whole of Home, the AI pages, Tools › Workshop (its gate first), Settings › Developer and,
since v0.3, the memory pages (Characters › Named NPCs, and History's Conversations, Memories and World).
Since 0.2.62 a page is read once its every topic has come (D269 (2)), so Home's and AI's pages, of many topics, hold
still from run to run; the other pages' text is left to the in-game goldens. The folders:

  - world: the world state's fixtures as the settings' defaults leave them, Developer views off;
  - developer: the same with Developer views on by default, so that a paired device's view, with the switch on, shows
    Tools › Workshop absent by pc_only alone (GraceUI D264), and this PC's shows it behind its gate;
  - off_game: the dashboard with the game closed (O76), its own pages (pages/off_game/pages.json) over its own state.

Exit 0 when every folder passes; 77 (CTest's skip) when the web view is not built or no Node is found; 1 otherwise.
Standard library only.
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import shutil
import subprocess
import sys

SKIP = 77
OFF_GAME = "off_game"
FOLDERS = (("world", "world", False), ("developer", "world", True), (OFF_GAME, OFF_GAME, False))
INCREMENT = "0.4"  # en-overlay's kIncrement, as tests/pages/preview.py welcomes the space in grace-dev
# The pages whose text the golden holds whole, with AI's: since v0.3 the memory pages too (S12.2), over the world's two
# journeys, the second in view.
WHOLE = ("home", "tools.workshop", "settings.developer", "characters.named", "history.events",
         "history.conversations", "history.memories", "history.world", "encyclopedia")


# With the game closed, those too whose words are the closed game's: they have no golden in game to be held by.
WHOLE_OFF_GAME = ("characters.journey", "system.status", "tools.report", "tools.devkit", "tools.texts", "tools.map",
                  "tools.pictures", "tools.models")


def whole(page, name):
    return page in WHOLE or page.startswith("ai.") or (name == OFF_GAME and page in WHOLE_OFF_GAME)


def held(dump, name):
    """The part of a dump the golden holds: views, rails, each page's presence, and the whole pages' text."""
    out = []
    whole_page = False
    for line in dump.splitlines():
        if line.startswith("#") or line.startswith("== ") or line.startswith("rail:"):
            out.append(line)
            whole_page = False
        elif line.startswith("page "):
            page = line[5:].split(":", 1)[0]
            whole_page = whole(page, name)
            out.append(line if whole_page or line.endswith(": absent") else "page %s: present" % page)
        elif line.startswith("  "):
            if whole_page:
                out.append(line)
        else:
            out.append(line)
    return "\n".join(out) + "\n"


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--web", required=True, type=pathlib.Path, help="a GraceUI checkout's web/ folder")
    parser.add_argument("--pages", required=True, type=pathlib.Path, help="the folder of pages.json and settings.json")
    parser.add_argument("--fixtures", required=True, type=pathlib.Path)
    parser.add_argument("--work", required=True, type=pathlib.Path)
    args = parser.parse_args(argv)
    npm = shutil.which("npm")
    if npm is None or not (args.web / "dist" / "index.html").is_file() or not (args.web / "node_modules").is_dir():
        print("browser_check: GraceUI's web view is not built (npm ci --ignore-scripts, npm run build): skipped")
        return SKIP
    update = os.environ.get("EN_UPDATE_GOLDENS") is not None
    goldens = args.fixtures / "browser"
    goldens.mkdir(exist_ok=True)
    shutil.rmtree(args.work, ignore_errors=True)
    failures = []
    for name, state, panel in FOLDERS:
        folder = args.work / name
        folder.mkdir(parents=True)
        # The page data as built: since GraceUI 0.2.71 check:space welcomes the space at EldenNet's own increment
        # (--increment, D265 as amended), so v0.3's pages are present as the menu has them, with no stand-in.
        shutil.copyfile((args.pages / OFF_GAME if state == OFF_GAME else args.pages) / "pages.json",
                        folder / "pages.json")
        settings = json.loads((args.pages / "settings.json").read_text(encoding="utf-8"))
        if panel:
            for s in settings["settings"]:
                if s["key"] == "debug.panel":
                    s["default"] = True
        (folder / "settings.json").write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
        shutil.copyfile(args.fixtures / state / "topics.json", folder / "topics.json")

    def check(name):
        command = [npm, "run", "-s", "check:space", "--", str((args.work / name).resolve()), "--increment", INCREMENT]
        return subprocess.run(command, cwd=args.web, capture_output=True, text=True, encoding="utf-8")

    # The folders side by side, each with a browser and a loopback port of its own.
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(FOLDERS)) as pool:
        runs = list(pool.map(check, [name for name, _, _ in FOLDERS]))
    for (name, _, _), done in zip(FOLDERS, runs):
        golden = goldens / (name + ".txt")
        (args.work / (name + ".dump")).write_text(done.stdout, encoding="utf-8")
        if done.returncode == 2:
            print("browser_check: GraceUI's space check found no build: skipped (%s)" % done.stderr.strip()[-200:])
            return SKIP
        if done.returncode != 0:
            failures.append("%s: exit %d: %s" % (name, done.returncode, (done.stderr or done.stdout).strip()[-2000:]))
            continue
        text = held(done.stdout, name)
        if update:
            golden.write_text(text, encoding="utf-8")
        if not golden.is_file() or golden.read_text(encoding="utf-8") != text:
            failures.append("%s: the dump differs from tests/pages/browser/%s.txt (EN_UPDATE_GOLDENS=1 writes it)" %
                            (name, name))
    for f in failures:
        print("browser_check: " + f, file=sys.stderr)
    if not failures:
        print("browser_check: %d space folders pass in the browser view" % len(FOLDERS))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
