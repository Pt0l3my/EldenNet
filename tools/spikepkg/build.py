#!/usr/bin/env python3
"""Builds a spike package of EldenNet for the owner's PC (the first in-game build's part 10): a development build,
labelled 0.1.0-spikes.N (GraceUI's spikes), 0.1.0-lodestar.N (Lodestar's runs) or 0.1.0-devkit.N (the devkit's), and
never shipped to players, zipped with gal/ (all but the devkit's), the licences and SHA256SUMS. Run it with `python3 -I`, from anywhere:

    build.py s0 --build build-cl-rel --out EldenNet-S0.zip [--engine build/src/en-tools/eldennet-engine]
    build.py s0e-s4 --build build-cl-rel --graceui <graceui>/build-cl-test --out EldenNet-Spikes.zip
    build.py find --build build-cl-rel --out EldenNet-Find.zip [--engine build/src/en-tools/eldennet-engine]
    build.py read --build build-cl-rel --out EldenNet-Read.zip [--engine build/src/en-tools/eldennet-engine]
    build.py trial --build build-cl-rel --out EldenNet-Trial.zip [--engine build/src/en-tools/eldennet-engine]
    build.py devkit --build build-cl-rel --out EldenNet-Devkit.zip
    build.py library --build build-cl-rel --out EldenNet-Devkit-Library.zip

The build tree must be a clang-cl Release one with its label set (EN_VERSION_LABEL), as its kind asks. `--engine` is a
Linux eldennet-engine of the same commit, which checks gal/ (lint --gal) before it is packed. The zip is the same for
the same inputs: its entries are sorted and dated 2026-01-01. (The `r1` kind, the package of the round with one call
into the game, went with R1: retired 2026-11-22, O106.)

`s0` is EldenNet's spikes S0-A to S0-D on the table-based start (DESIGN §16.1; roadmap S10.1.b): the clang-cl Release
tree's eldennet-launcher.exe, the probe build of eldennet.dll (EN_PROBE on, a 0.1.0-s0.N label: a probe build accepts
the build's table, every entry of which is still a lead, and forces S0-D's faults), eldennet-engine.exe (spike-report),
vehprobe.dll (our own stand-in for a crash reporter's vectored handler, S0-D's row beside one, O91), gal/ (with
recipes.toml, ids.toml and builds.toml and no patterns.toml), one .cmd file for each run (S0_RUNS: the launcher with
the run's options, then spike-report over the spikes and recordings folders) and README-SPIKES.txt, in one folder,
EldenNet-S0/. Nothing in it calls into the game.

`s0e-s4` is GraceUI's in-game spikes S0-E and S4 with EldenNet (GraceUI D175; EldenNet's side WHY§249 to §251): the
clang-cl Release tree's eldennet-launcher.exe and release eldennet.dll (EN_PROBE off, a 0.1.0-spikes.N label), gal/,
GraceUI's test build (`--graceui`, a clang-cl Release tree of GraceUI with GRACEUI_TEST_EXPORTS: its GraceUI folder as
the build laid it out, every file checked against its graceui.toml, and its grace-spike.dll),
one .cmd file for each run (RUNS) and README-SPIKES.txt (from README-S0E-S4.txt.in), in one folder, EldenNet-Spikes/.

`find` is Lodestar's offline finding run (proposal 0005, step L3; O100 to O102): the clang-cl Release tree's
eldennet-engine.exe (a 0.1.0-lodestar.N label; EN_PROBE either way), gal/ (with recipes.toml and no patterns.toml),
find.cmd, onto which the owner drops the game's executable file, and README-FIND.txt, in one folder, EldenNet-Find/.
It holds no launcher and no DLL: nothing in it starts or enters the game.

`read` is Lodestar's read-only round in game (proposal 0005, step L5): the clang-cl Release tree's
eldennet-launcher.exe, the probe build of eldennet.dll (EN_PROBE on, a 0.1.0-lodestar.N label) and
eldennet-engine.exe, gal/ (with recipes.toml and ids.toml and no patterns.toml), a start file for each focused job
(READ_JOBS), which starts the launcher with --read and the job's file by its hash, the job files in jobs/, JOBS.json
(each start file and job file with its SHA-256) and README-READ.txt, in one folder, EldenNet-Read/. The round calls
nothing in the game.

`trial` is the package of the changes the owner allowed (O268 and after; docs/ops/spikes/2026-12-25-first-writes.md)
and the one kind that writes to the game's memory: as `read`, from a tree with EN_TRIAL on too, with the eldennet.dll
that knows the file that writes, that file (eldennet-trial.dll), the devkit's reader (eldennet-devkit.exe), its own
jobs (TRIAL_JOBS), whose start files give the owner's word (--allow-write), and README-TRIAL.txt, in one folder,
EldenNet-Trial/. Every other kind, and every other builder that packs through here, refuses a file that holds or names
any of the first two.

`devkit` is the devkit's look at the map's files and the text (proposal 0013 §12.3; the key check, §9.1, and the
match, §9.2, went before it): the clang-cl Release tree's eldennet-engine.exe (a 0.1.0-devkit.N label), check.cmd, which the
owner double-clicks and which asks for the game's executable in a window, and README-DEVKIT.txt, in one folder,
EldenNet-Devkit/. The run writes two reports and its own log into send-back/, and those three files are all that comes
back: the owner copies nothing out of a console. It holds no gal/, no launcher and no DLL.

`library` is the devkit's reader for DataPiler's own helper process (O75, O79; DataPiler DP39): eldennet-devkit.dll and
its README, in one folder, EldenNet-Devkit-Library/. This script alone builds that file, which is in no default build,
and checks that it exports the calls of devkit/library/eldennet_devkit.h and nothing else. Every other kind refuses to
pack it. Nothing in the package runs by itself, and nothing comes back.

Nothing is read from outside the repository and the build trees (GraceUI's commit from its own source tree), and the
package holds nothing personal: no path of this PC (each text file is checked), no key. The privacy sweep still runs
on the zip before it leaves.
"""
import argparse
import hashlib
import importlib.util
import json
import os
import re
import subprocess
import sys
import zipfile

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.dirname(os.path.abspath(__file__))
DATE = (2026, 1, 1, 0, 0, 0)
SPIKES_LABEL = re.compile(r"0\.1\.0-spikes\.[0-9]+")
S0_LABEL = re.compile(r"0\.1\.0-s0\.[0-9]+")
FIND_LABEL = re.compile(r"0\.1\.0-lodestar\.[0-9]+")
DEVKIT_LABEL = re.compile(r"0\.1\.0-devkit\.[0-9]+")
DISCLOSURE_SOURCE = os.path.join(REPO, "src", "en-tools", "src", "probe_exe.cpp")


LIBRARY = "eldennet-devkit.dll"
LIBRARY_FOLDER = "EldenNet-Devkit-Library"
LIBRARY_IMPORTS = {"KERNEL32.dll"}  # what the library may need of Windows
TRIAL = "eldennet-trial.dll"  # the file that writes (O268): in the package of the trials alone
HAND = "eldennet-hand.dll"  # the file that turns people (O261)
READER = "eldennet-devkit.exe"  # the devkit's reader, a process of its own: the trials' package asks it for a silent sound
TRIAL_FOLDER = "EldenNet-Trial"
TRIAL_WORDS = tuple(w.encode(e) for w in ("eldennet-trial", "EldenNetTrial_Open") for e in ("ascii", "utf-16-le"))


def of_trials(name, data):
    """Whether a file is the one that writes, or a program that knows it: its name or its export in the bytes.

    eldennet-hand.dll names it for one thing alone: to open nothing where it is loaded, so that never two write in one
    game (src/en-hand/win/dll.cpp). Its export, which every program that uses it asks for, stands in no hand."""
    words = TRIAL_WORDS[2:] if name.lower().endswith(HAND) else TRIAL_WORDS
    return name.lower().endswith(TRIAL) or (name.lower().endswith((".dll", ".exe")) and any(w in data for w in words))


def fail(text):
    print("spikepkg: %s" % text, file=sys.stderr)
    sys.exit(1)


def cache(build):
    values = {}
    with open(os.path.join(build, "CMakeCache.txt"), encoding="utf-8") as f:
        for line in f:
            m = re.match(r"^([A-Za-z_0-9]+):[A-Z]+=(.*)$", line.rstrip("\n"))
            if m:
                values[m.group(1)] = m.group(2)
    return values


def disclosure(source=None):
    """The devkit's disclosure as probe-exe --help prints it, from its source (one text, two places), or as another
    source's command does."""
    with open(source or DISCLOSURE_SOURCE, encoding="utf-8") as f:
        src = f.read()
    start = src.index('"Safe use.')
    end = src.index('";', start) + 1  # the literal's own end: the text holds semicolons of its own
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', src[start:end])
    text = "".join(parts).replace("\\n", "\n").replace("\\'", "'").replace('\\"', '"')
    return "\n".join("  " + line if line else "" for line in text.rstrip("\n").split("\n"))


def git_commit(repo=REPO):
    out = subprocess.run(["git", "-C", repo, "rev-parse", "--short=7", "HEAD"], capture_output=True, text=True,
                         check=True)
    dirty = subprocess.run(["git", "-C", repo, "status", "--porcelain", "--untracked-files=no"], capture_output=True,
                           text=True, check=True).stdout.strip()
    return out.stdout.strip() + ("+changes" if dirty else "")


def notices(build, reader=False):
    """THIRD-PARTY-NOTICES.txt: the licence of each library the programs hold, unchanged. With `reader`, of those that the
    devkit's reader holds too."""
    libs = [("inja 3.4.0 (https://github.com/pantor/inja)", os.path.join(REPO, "third_party", "inja", "LICENSE")),
            ("nlohmann/json 3.11.3 (https://github.com/nlohmann/json)",
             os.path.join(build, "_deps", "nlohmann", "LICENSE.MIT")),
            ("toml++ 3.4.0 (https://github.com/marzer/tomlplusplus)",
             os.path.join(build, "_deps", "tomlplusplus", "LICENSE"))]
    out = ["Third-party notices for EldenNet's programs", "============================================", "",
           "eldennet-engine.exe holds the three header-only libraries below, eldennet-launcher.exe and eldennet.dll two "
           "of them",
           "(nlohmann/json and toml++), each under the MIT licence. Their licence texts follow, unchanged. The static",
           "Microsoft C runtime (/MT) is linked into each program as well; THIRD_PARTY.md lists every component.", ""]
    if reader:
        libs += [("libogg 1.3.5 (https://xiph.org/ogg/)", os.path.join(build, "_deps", "libogg-1.3.5", "COPYING")),
                 ("libvorbis 1.3.7 (https://xiph.org/vorbis/)",
                  os.path.join(build, "_deps", "libvorbis-1.3.7", "COPYING")),
                 ("dr_mp3 0.7.4 (https://github.com/mackron/dr_libs)",
                  os.path.join(build, "_deps", "dr_mp3-0.7.4", "LICENSE"))]
        out += ["eldennet-devkit.exe holds nlohmann/json; libogg and libvorbis, by the Xiph.Org Foundation, under the BSD",
                "3-clause licence; and dr_mp3, by David Reid, with minimp3, by lieff, in it, which their authors gave to the",
                "public domain.", ""]
    for title, path in libs:
        with open(path, encoding="utf-8") as f:
            text = f.read().rstrip("\n")
        out += ["-" * 72, title, "-" * 72, "", text, ""]
    return "\n".join(out) + "\n"


def spikes_notices(build):
    """THIRD-PARTY-NOTICES.txt for the s0e-s4 package: the libraries eldennet-launcher.exe and eldennet.dll hold, their
    licences unchanged, and where GraceUI's own files keep theirs."""
    libs = [("nlohmann/json 3.11.3 (https://github.com/nlohmann/json)",
             os.path.join(build, "_deps", "nlohmann", "LICENSE.MIT")),
            ("toml++ 3.4.0 (https://github.com/marzer/tomlplusplus)",
             os.path.join(build, "_deps", "tomlplusplus", "LICENSE")),
            ("Dear ImGui 1.93.0, its core (https://github.com/ocornut/imgui, tag v1.93.0)",
             os.path.join(build, "_deps", "imgui-1.93.0", "LICENSE.txt")),
            ("GraceUI's graceui-sys and ABI headers (GraceUI, MIT)",
             os.path.join(REPO, "third_party", "graceui-sys", "LICENSE"))]
    out = ["Third-party notices for EldenNet's programs", "============================================", "",
           "eldennet-launcher.exe and eldennet.dll hold nlohmann/json and toml++, and eldennet.dll also Dear ImGui's core",
           "(for the F11 view, with no backend) and GraceUI's graceui-sys headers, each under the MIT licence. Their",
           "licence texts follow, unchanged. Dear ImGui's core includes stb_rect_pack, stb_textedit and stb_truetype, by",
           "Sean Barrett (taken under the MIT licence, of their choice of it or the public domain), and the ProggyClean",
           "and ProggyForever fonts (MIT licence); GraceUI\\NOTICE.txt names each copyright. The static Microsoft C",
           "runtime (/MT) is linked into each program as well; THIRD_PARTY.md lists every component.", "",
           "GraceUI's files in this package (the GraceUI folder and grace-spike.dll) are GraceUI's,",
           "under its own MIT licence, GraceUI\\LICENSE.txt, with the notices of everything they hold (Dear ImGui with",
           "two of its backends, MinHook, and the fonts under the SIL Open Font License) in GraceUI\\NOTICE.txt and",
           "GraceUI\\fonts.", ""]
    for title, path in libs:
        with open(path, encoding="utf-8") as f:
            text = f.read().rstrip("\n")
        out += ["-" * 72, title, "-" * 72, "", text, ""]
    return "\n".join(out) + "\n"


def crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-8")


PERSONAL = re.compile(r"(?i)(/home/|/root/|/tmp/|[A-Z]:\\Users\\|scratchpad)")


def pack(files, folder, out, label, sums_in=""):
    """SHA256SUMS of every file, then the zip: one folder (or, with none, the files' own), entries sorted and dated DATE,
    so the same inputs give the same zip."""
    if folder != LIBRARY_FOLDER and any(n.lower().endswith(LIBRARY) or b"en_dk_open" in d for n, d in files):
        fail("%s is for DataPiler alone and goes into no other package" % LIBRARY)
    if folder != TRIAL_FOLDER and any(of_trials(n, d) for n, d in files):
        fail("%s, and any program that knows it, goes into the package of the trials alone" % TRIAL)
    sums = "".join("%s  %s\n" % (hashlib.sha256(d).hexdigest(), n) for n, d in files)
    files.append((sums_in + "SHA256SUMS", sums.encode()))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    tmp = out + ".part"
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(files, key=lambda f: f[0]):
            info = zipfile.ZipInfo("%s/%s" % (folder, name) if folder else name, DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
    os.replace(tmp, out)
    with open(out, "rb") as f:
        digest = hashlib.sha256(f.read()).hexdigest()
    print("spikepkg: %s written: %d files, label %s, SHA-256 %s" % (os.path.basename(out), len(files), label, digest))
    print(sums, end="")
    return 0


def launcher_checks(name, data, label):
    """What the kinds check in eldennet-launcher.exe and eldennet.dll: the label, no merged manifest, and the
    launcher's own manifest, in it and in eldennet-dashboard.exe, embedded as written."""
    if label.encode("utf-16-le") not in data and label.encode() not in data:
        fail("%s does not carry the label %s" % (name, label))
    if b"ms_asmv1:" in data:  # a linker-merged manifest Windows refuses with a side-by-side error (spike.1)
        fail("%s carries a merged manifest with namespaced attributes" % name)
    if name in ("eldennet-launcher.exe", "eldennet-dashboard.exe"):
        with open(os.path.join(REPO, "src", "en-launcher", "src", "win", "launcher.manifest"), "rb") as f:
            if f.read().strip() not in data:
                fail("%s does not embed launcher.manifest as it stands" % name)


def says_who(name, data):
    """A program that goes to a player says whose it is, and its checksum is filled in (the release's own rule: WHY
    2015, an antivirus stopped the one file that said nothing of itself)."""
    spec = importlib.util.spec_from_file_location("release_build", os.path.join(REPO, "tools", "release", "build.py"))
    release = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(release)
    try:
        release.check_says_who(name, data)
    except release.Refused as e:
        fail(str(e))


def gal_files():
    files = []
    gal = os.path.join(REPO, "gal")
    for root, _, names in sorted(os.walk(gal)):
        for n in sorted(names):
            path = os.path.join(root, n)
            rel = os.path.relpath(path, REPO).replace(os.sep, "/")
            with open(path, "rb") as f:
                files.append((rel, f.read()))  # byte for byte: the DLL and lint --gal read these very bytes
    return files


# GraceUI's in-game spikes (its tools/grace-spike/README.md, "The runs, in order"): each run's file and the launcher's
# options, which name nothing but the package's own files. --console gives the launcher's lines to the run's console
# window (the launcher is a Windows program, which writes to no console without it).
RUNS = [
    # Every run names the package's own graceui.toml (--expect-graceui): if the game's GraceUI folder is not the one the
    # package carries, the launcher asks before the start (E13; the owner's request of 2026-11-23, WHY§528).
    # Since 2026-11-23 (WHY§518) no run loads GraceUI's stand-in for another overlay: on the owner's PC it fell beside
    # the real overlays there, which are what S0-E asks about; A0 (GraceUI, the observer and the stand-in) went with it.
    ("A1", "S0-E with EldenNet: GraceUI loaded by the launcher before EldenNet, injected early",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s0e", "--inject-at", "suspended",
      "--also", "GraceUI\\graceui.dll", "--also", "grace-spike.dll"]),
    ("A2", "S0-E with EldenNet: GraceUI loaded by the launcher before EldenNet, injected late",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s0e", "--inject-at", "window",
      "--also", "GraceUI\\graceui.dll", "--also", "grace-spike.dll"]),
    ("A3", "S0-E with EldenNet: GraceUI loaded by EldenNet itself after the window, injected early",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s0e", "--inject-at", "suspended",
      "--also", "grace-spike.dll"]),
    ("A4", "S0-E with EldenNet: GraceUI loaded by EldenNet itself after the window, injected late",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s0e", "--inject-at", "window",
      "--also", "grace-spike.dll"]),
    ("B", "S4, input: with EldenNet, injected early; EldenNet loads GraceUI",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s4", "--inject-at", "suspended",
      "--also", "grace-spike.dll"]),
    # A5 (2026-11-23, WHY§511): GraceUI and its observer alone, with no EldenNet, injected early: it tells a fault of
    # GraceUI's own from one that comes only with EldenNet beside it.
    ("A5", "S0-E with GraceUI and its observer alone: no EldenNet, injected early",
     ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", "s0e_alone", "--inject-at", "suspended",
      "--also", "GraceUI\\graceui.dll", "--also", "grace-spike.dll"]),
]


def read_number(jobs=None):
    """The read package's own number, from its jobs' names (p59-...): two packages may carry the same programs, whose
    label is then the first one's. The trials' package has a number of its own, from its own jobs. A package that asks
    once more for a job of an earlier one keeps that one's number, with its version after it (p64-head-v2: 64 V2)."""
    numbers = {job.split("-")[0] for _, job, _ in (READ_JOBS if jobs is None else jobs)}
    if len(numbers) != 1 or not re.fullmatch(r"p[0-9]+", min(numbers)):
        fail("the read jobs are not of one package: %s" % sorted(numbers))
    versions = {(re.search(r"-v([0-9]+)$", job) or [None, ""])[1]
                for _, job, _ in (READ_JOBS if jobs is None else jobs)}
    if len(versions) != 1:
        fail("the read jobs are not of one version: %s" % sorted(versions))
    return min(numbers)[1:] + (" V" + min(versions) if min(versions) else "")


def run_cmd(run, what, options, label):
    """One run's .cmd file: from the package's own folder (%~dp0), the launcher with the run's options, then a pause so
    that its console stays readable."""
    return crlf("\n".join([
        "@echo off",
        "rem EldenNet's spike package %s, run %s: %s." % (label, run, what),
        "rem README-SPIKES.txt has the run's steps. This file names nothing outside the package's own folder.",
        "setlocal",
        "cd /d \"%~dp0\"",
        # The observer writes a state line every 200 ms rather than its default 5 s, so the last line before a fault
        # lies within a frame or two of it (Grace's request, WHY§511). The launcher hands its environment to the game.
        "set GRACE_SPIKE_STATE_MS=200",
        "eldennet-launcher.exe " + " ".join(options),
        "echo.",
        "echo Run %s has ended (the launcher's exit code: %%ERRORLEVEL%%). README-SPIKES.txt says what to send back."
        % run,
        "pause", ""]))


def graceui_files(tree):
    """GraceUI's test build: its GraceUI folder as the build laid it out, every file as its graceui.toml lists it (no
    file missing, changed or extra; its user/ folder of kept settings never), graceui.dll with its test exports, and
    the two spike tools from its bin. Answers the files and GraceUI's version and commit."""
    import tomllib  # Python 3.11 and later
    c = cache(tree)
    if c.get("CMAKE_BUILD_TYPE") != "Release" or c.get("GRACEUI_TEST_EXPORTS") != "ON":
        fail("GraceUI's tree must be Release, with GRACEUI_TEST_EXPORTS=ON")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("GraceUI's tree must be its clang-cl one")
    folder = os.path.join(tree, "GraceUI")
    with open(os.path.join(folder, "graceui.toml"), "rb") as f:
        raw = f.read()
    manifest = tomllib.loads(raw.decode("utf-8"))
    listed = manifest.get("files", {})
    found = set()
    for root, _, names in os.walk(folder):
        for n in names:
            found.add(os.path.relpath(os.path.join(root, n), folder).replace(os.sep, "/"))
    found.discard("graceui.toml")
    # GraceUI keeps the player's settings in user/ (its D179), which a release never carries and its manifest skips: a
    # build's folder gets one once a test run has used it. Never packed.
    user = sorted(n for n in found if n.startswith("user/"))
    if any(n.startswith("user/") for n in listed):
        fail("GraceUI's graceui.toml lists a file under user/, which a release never carries")
    if user:
        print("spikepkg: GraceUI\\user\\ left out (%d file(s): the settings a test run kept, D179)" % len(user))
    found -= set(user)
    if found != set(listed):
        fail("GraceUI's folder and its graceui.toml differ: %s" % sorted(found ^ set(listed)))
    files = [("GraceUI/graceui.toml", raw)]
    for name in sorted(listed):
        with open(os.path.join(folder, *name.split("/")), "rb") as f:
            data = f.read()
        if len(data) != listed[name]["size"] or hashlib.sha256(data).hexdigest() != listed[name]["sha256"]:
            fail("GraceUI\\%s is not the file its graceui.toml lists" % name)
        files.append(("GraceUI/" + name, data))  # byte for byte: the launcher's pre-flight checks these very bytes
    dll = dict(files)["GraceUI/graceui.dll"]
    if b"GraceUI_Test_GetState" not in dll:
        fail("GraceUI\\graceui.dll is not a test build (no GraceUI_Test_GetState): the observer reads its counters")
    for name in ("grace-spike.dll",):
        with open(os.path.join(tree, "bin", name), "rb") as f:
            files.append((name, f.read()))
    version = manifest.get("graceui", "")
    if version != c.get("CMAKE_PROJECT_VERSION"):
        fail("graceui.toml names GraceUI %s, its tree %s" % (version, c.get("CMAKE_PROJECT_VERSION")))
    return files, version, git_commit(c["CMAKE_HOME_DIRECTORY"])


def spikes(a):
    """The s0e-s4 kind: GraceUI's in-game spikes with the release DLL."""
    c = cache(a.build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or c.get("EN_PROBE") == "ON" or not SPIKES_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_PROBE off and EN_VERSION_LABEL=0.1.0-spikes.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    if not a.graceui:
        fail("s0e-s4 needs --graceui, GraceUI's clang-cl test build")
    if a.engine:
        r = subprocess.run([a.engine, "lint", "--gal", os.path.join(REPO, "gal")], capture_output=True, text=True)
        if r.returncode != 0:
            fail("lint --gal refused gal/:\n" + r.stdout)
        print(r.stdout.strip())
    files = []
    for name, path in [("eldennet-launcher.exe", os.path.join(a.build, "src", "en-launcher", "eldennet-launcher.exe")),
                       ("eldennet.dll", os.path.join(a.build, "src", "eldennet", "eldennet.dll"))]:
        with open(path, "rb") as f:
            data = f.read()
        if name == "eldennet.dll" and b"S\x00p\x00e\x00c\x00i\x00a\x00l\x00B\x00u\x00i\x00l\x00d" in data:
            fail("eldennet.dll is the probe build (SpecialBuild in its version resource): these runs take the release")
        launcher_checks(name, data, label)
        files.append((name, data))
    files += gal_files()
    grace, grace_version, grace_commit = graceui_files(a.graceui)
    files += grace
    for run, what, options in RUNS:
        files.append(("run-%s.cmd" % run, run_cmd(run, what, options, label)))
    with open(os.path.join(HERE, "README-S0E-S4.txt.in"), encoding="utf-8") as f:
        title = "EldenNet with GraceUI, the spikes S0-E and S4 (package %s)" % label
        readme = (f.read().replace("@LABEL@", label).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@GRACE_VERSION@", grace_version)
                  .replace("@GRACE_COMMIT@", grace_commit))
    if re.search(r"@[A-Z_]+@", readme):
        fail("README-SPIKES.txt has a placeholder left")
    files.append(("README-SPIKES.txt", crlf(readme)))
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    with open(os.path.join(REPO, "THIRD_PARTY.md"), encoding="utf-8") as f:
        files.append(("THIRD_PARTY.md", crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", crlf(spikes_notices(a.build))))
    for name, data in files:
        if name.endswith((".txt", ".md", ".cmd", ".toml", ".html")) and PERSONAL.search(data.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    return pack(files, "EldenNet-Spikes", a.out, label)


def find_cmd(label):
    """find.cmd: from the package's own folder, the finder on the one file dropped onto it, then the lint on what it
    wrote, then a pause. It names nothing outside the package's folder but the file it is given, which it never
    repeats."""
    return crlf("\n".join([
        "@echo off",
        "rem EldenNet's package %s: Lodestar's finding run. README-FIND.txt has the steps." % label,
        "rem Drop the game's executable file onto this file. It is read, never changed, and the game is not started.",
        "setlocal",
        "cd /d \"%~dp0\"",
        "if \"%~1\"==\"\" goto :nofile",
        "if not \"%~2\"==\"\" goto :nofile",
        "echo Reading the file. This takes a minute or two.",
        "eldennet-engine.exe lodestar find \"%~1\" --gal gal --out lodestar-found.json",
        "set FOUND=%ERRORLEVEL%",
        "if %FOUND% LEQ 1 eldennet-engine.exe lint --report lodestar-found.json",
        "echo.",
        "echo The run has ended (exit code: %FOUND%). README-FIND.txt says what to send back.",
        "pause",
        "exit /b %FOUND%",
        ":nofile",
        "echo Drop one file onto find.cmd: the game's executable, from the Game folder of your install.",
        "echo README-FIND.txt has the steps.",
        "pause",
        "exit /b 2", ""]))


def find(a):
    """The package for Lodestar's offline finding run (proposal 0005, step L3): the engine, gal/, find.cmd and its
    README. No launcher and no DLL: nothing in it starts or enters the game."""
    c = cache(a.build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or not FIND_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_VERSION_LABEL=0.1.0-lodestar.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    gal = os.path.join(REPO, "gal")
    if a.engine:
        r = subprocess.run([a.engine, "lint", "--gal", gal], capture_output=True, text=True)
        if r.returncode != 0:
            fail("lint --gal refused gal/:\n" + r.stdout)
        print(r.stdout.strip())
    if not os.path.isfile(os.path.join(gal, "recipes.toml")) or os.path.exists(os.path.join(gal, "patterns.toml")):
        fail("gal/ must hold recipes.toml and no patterns.toml (O102)")
    with open(os.path.join(a.build, "src", "en-tools", "eldennet-engine.exe"), "rb") as f:
        engine = f.read()
    if label.encode() not in engine:
        fail("eldennet-engine.exe does not carry the label %s" % label)
    if b"lodestar find" not in engine:
        fail("eldennet-engine.exe has no lodestar command")
    files = [("eldennet-engine.exe", engine), ("find.cmd", find_cmd(label))]
    files += gal_files()
    with open(os.path.join(HERE, "README-FIND.txt.in"), encoding="utf-8") as f:
        title = "EldenNet, Lodestar's finding run (package %s)" % label
        readme = (f.read().replace("@LABEL@", label).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@DISCLOSURE@", disclosure()))
    if re.search(r"@[A-Z]+@", readme):
        fail("README-FIND.txt has a placeholder left")
    files.append(("README-FIND.txt", crlf(readme)))
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    with open(os.path.join(REPO, "THIRD_PARTY.md"), encoding="utf-8") as f:
        files.append(("THIRD_PARTY.md", crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", crlf(notices(a.build))))
    for name, data in files:
        if not name.endswith((".exe", ".dll")) and PERSONAL.search(data.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    return pack(files, "EldenNet-Find", a.out, label)


# The read package's jobs (Engine's K303, K306 and K315), in the order the owner runs them: a start file of its own and
# a job file each (jobs/<id>.toml: what the job watches and what it asks of the owner, as data that the package's
# programs read; handover-2026-11-21/JOB-FILES.md on docs/lodestar). The last word says whether the job reads the
# character's sheet or the save data, which the owner has allowed (on 2026-12-22 for every job from then on; before,
# package by package): only then does its start file carry --allow-sheet. No job reads another's output, and a job
# that fails or is left out stops none after it.
READ_JOBS = [
    ("1-box.cmd", "p80-box", False),
]
# The jobs of the package of the trials (O268), each with the owner's own yes and none beside it. Package 75's (the owner's
# "Allow compass test" of 2026-12-28): the compass put away for ten seconds by its own switch, and put back.
TRIAL_JOBS = [
    ("1-compass.cmd", "p75-compass", False),
]
# Package 74's (the owner's "Try turning people" of 2026-12-27: one person's body turned to the player and back), package
# 72's (the yes of 2026-12-27 for one person more: package 69's change, on lines that end in a question with two
# answers), package 71's (the yes of 2026-12-27 for one more person: lines that go over into a list), package 69's (the yes of the
# same day: one person's voice led to a silent sound of the game's own, which the devkit's reader looks up), package 67's two that write (of 2026-12-26) and package 66's (of 2026-12-25), in no package now: the
# harness still runs them. The compare of the saves came before the talk: a change that a save kept would be no temporary one.
TRIAL_PROOF_JOBS = [
    ("1-walk.cmd", "p74-walk", False),
    ("1-turn.cmd", "p74-turn", False),
    ("1-choice.cmd", "p72-choice", False),
    ("1-list.cmd", "p71-list", False),
    ("1-mute.cmd", "p69-mute", False),
    ("1-save.cmd", "p67-save", False),
    ("2-hush.cmd", "p67-hush", False),
    ("1-look.cmd", "p66-look", False),
    ("2-save.cmd", "p66-save", False),
    ("3-talk.cmd", "p66-talk", False),
]
# The jobs of packages 79, 78, 77, 73, 70, 68 and 65 to 50, in no package now: the harness still runs them, package 50's four as the proof that a job
# file does what the compiled job did (JOB-FILES.md, section 7). And package 67's that only read, which went with the
# trials.
PROOF_JOBS = [
    ("1-goods.cmd", "p79-goods", False),
    ("2-sell.cmd", "p79-sell", True),
    ("1-invader.cmd", "p78-invader", False),
    ("2-buy.cmd", "p78-buy", False),
    ("3-sell.cmd", "p78-sell", False),
    ("1-visit.cmd", "p77-visit", False),
    ("2-compass.cmd", "p77-compass", False),
    ("3-steps.cmd", "p77-steps", False),
    ("1-list.cmd", "p73-list", False),
    ("2-question.cmd", "p73-question", False),
    ("1-compass.cmd", "p70-compass", False),
    ("1-voice.cmd", "p67-voice", False),
    ("1-miriel.cmd", "p65-miriel", False),
    ("2-rennala.cmd", "p65-rennala", False),
    ("3-boc.cmd", "p65-boc", False),
    ("1-head-v2.cmd", "p64-head-v2", False),
    ("1-head.cmd", "p64-head", False),
    ("2-hold.cmd", "p64-hold", False),
    ("1-blaidd.cmd", "p63-blaidd", False),
    ("2-castle.cmd", "p63-castle", False),
    ("3-radahn.cmd", "p63-radahn", False),
    ("1-turn.cmd", "p62-turn", False),
    ("2-hold.cmd", "p62-hold", False),
    ("1-people.cmd", "p61-people", False),
    ("2-melina.cmd", "p61-melina", False),
    ("3-rogier.cmd", "p61-rogier", False),
    # (Never sent: the owner wants no more jobs on foes without a voice. They prove the two ways to a body.)
    ("1-cave.cmd", "p61-cave", False),
    ("3-field.cmd", "p61-field", False),
    ("1-rest.cmd", "p60-rest", False),
    ("2-limgrave.cmd", "p60-near", False),
    ("3-liurnia.cmd", "p60-liurnia", False),
    ("4-gelmir.cmd", "p60-gelmir", False),
    ("1-margit.cmd", "p59-margit", True),
    ("2-shack.cmd", "p59-shack", False),
    ("3-hold.cmd", "p59-hold", False),
    ("4-road.cmd", "p59-road", False),
    ("1-camp.cmd", "p58-camp", False),
    ("2-lines.cmd", "p58-lines", False),
    ("3-foe.cmd", "p58-foe", False),
    ("4-hands.cmd", "p58-hands", True),
    ("3-bag.cmd", "p57-bag", True),
    ("5-tower.cmd", "p57-tower", False),
    ("1-blows.cmd", "p57-blows", False),
    ("2-doll.cmd", "p57-doll", False),
    ("4-church.cmd", "p57-church", False),
    ("1-items.cmd", "p56-items", True),
    ("1-journey.cmd", "p55-journey", True),
    ("1-names.cmd", "p54-names", False),
    ("2-journey.cmd", "p54-journey", True),
    ("1-places.cmd", "p53-places", False),
    ("2-holds.cmd", "p53-holds", False),
    ("1-names.cmd", "p52-names", False),
    ("2-fight.cmd", "p52-fight", True),
    ("1-names.cmd", "p51-names", False),
    ("2-character.cmd", "p51-character", True),
    ("3-great-foe.cmd", "p51-great", True),
    ("1-tables.cmd", "p50-tables", False),
    ("2-place.cmd", "p50-place", False),
    ("3-great-foe.cmd", "p50-great", False),
    ("4-settings.cmd", "p50-settings", True),
]
JOBS = os.path.join(HERE, "jobs")
WORD_OBJECTS = {"sheet", "save_data"}  # the objects whose reading needs the owner's word (en-gal's job_file.cpp)
WORD_CLASSES = {"player_data", "save_data", "item_id"}  # and the classes, for a job's fields (layout_look.cpp)


LONGEST_WAIT_S = 120


def read_job(job):
    """A job file's bytes as they are, its SHA-256 and its text parsed. The launcher and the DLL hold it to every rule;
    what is checked here is what the package adds: its name is its id, and the word is asked for where it is needed."""
    import tomllib  # Python 3.11 and later
    with open(os.path.join(JOBS, job + ".toml"), "rb") as f:
        data = f.read()
    parsed = tomllib.loads(data.decode("ascii"))
    if parsed.get("id") != job:
        fail("jobs/%s.toml has another id" % job)
    return data, hashlib.sha256(data).hexdigest(), parsed


def too_long(parsed):
    """The waits of a job that last longer than the owner allows (2026-12-24: no step of any job over two minutes)."""
    return [s["wait"] for s in parsed.get("step", []) if s.get("wait", 0) > LONGEST_WAIT_S]


def needs_word(parsed):
    """Whether a job file asks for something that only the owner's word lets it read."""
    fields = parsed.get("seek", {}).get("fields", [])
    return "items" in parsed.get("seek", {}) or any(w["object"] in WORD_OBJECTS for w in parsed.get("watch", [])) or \
        any(f.split(".")[0] in WORD_CLASSES for f in fields)


def writes(parsed):
    """Whether a job tries one of the three changes (O268): it goes into the package of the trials alone."""
    return any("trial" in s for s in parsed.get("step", []))


def read_cmd(label, name, job, word, trial=False):
    """One job's start file: from the package's own folder, the launcher with --read and the job's file by its hash;
    once the launcher has ended, the tool's contact sheet of the job's pictures (K289; it finds the job's last run by
    the same id); then the launcher again, which packs the job's files into one where F7 asked for it, or asks
    here, and waits for a key so that the console stays readable; a pause of the file's own only where it can't.

    What it does goes into files too, in the probe folder that the owner sends back, so that no line of the console is
    ever asked for (the owner's word, 2026-12-22): start-files.log has the launcher's exit code and the sheet's own
    line (its others say where the page lies, and stay on the console). The launcher itself leaves launcher-last.log
    there, its log with every private line withheld, for a job that ended before it had a folder."""
    _, sha, parsed = read_job(job)
    probe = "%APPDATA%\\EldenNet\\probe"
    if word != needs_word(parsed):
        fail("%s: the owner's word is %s for a job that %s it" % (name, "given" if word else "missing",
                                                                 "does not need" if word else "needs"))
    if writes(parsed) and not trial:
        fail("%s: a job that changes something in the game goes into the package of the trials alone" % name)
    sheet, number = ("README-TRIAL.txt", read_number(TRIAL_JOBS)) if trial else ("README-READ.txt", read_number())
    does = "It starts the game offline with EldenNet loaded. EldenNet only reads: it calls nothing in the game."
    if writes(parsed):
        does = "It starts the game offline with EldenNet loaded, and changes for a moment what %s says." % sheet
    options = (" --allow-sheet" if word else "") + (" --allow-write" if writes(parsed) else "")
    return crlf("\n".join([
        "@echo off",
        "rem EldenNet's package %s (%s), %s: %s. %s has the steps." % (number, label, name[:-4], parsed["what"], sheet),
        "rem " + does,
        "rem When the game has closed, a page that lays the job's pictures beside the report's rows is written, and the",
        "rem job's files are packed into one where F7 asked for it, or asks for it here.",
        "setlocal",
        "cd /d \"%~dp0\"",
        "eldennet-launcher.exe --read --read-job jobs\\%s.toml --read-job-sha256 %s%s" % (
            job, sha, options),
        "set \"EN_LAUNCHER=%ERRORLEVEL%\"",
        "echo.",
        "if not exist \"%s\" mkdir \"%s\"" % (probe, probe),
        "set \"EN_SHEET=%TEMP%\\eldennet-foes-sheet.txt\"",
        "eldennet-engine.exe foes-sheet --job %s > \"%%EN_SHEET%%\" 2>&1" % job,
        "set \"EN_PAGE=%ERRORLEVEL%\"",
        "type \"%EN_SHEET%\"",
        ">> \"%s\\start-files.log\" echo %s %s: launcher exit=%%EN_LAUNCHER%% page exit=%%EN_PAGE%%" % (
            probe, label, name),
        "\"%%SystemRoot%%\\System32\\find.exe\" \"foes-sheet: \" < \"%%EN_SHEET%%\" >> \"%s\\start-files.log\"" % probe,
        "del \"%EN_SHEET%\"",
        "echo.",
        "echo This job has ended (the launcher's exit code: %EN_LAUNCHER%). Its files are in the probe folder's",
        "echo job-%s. %s says what comes next." % (job, sheet),
        "echo.",
        "eldennet-launcher.exe --pack-job %s" % job,
        "if errorlevel 1 pause", ""]))


def gal_hash(files):
    """One SHA-256 for gal/: of its files' own, each with its path, as SHA256SUMS lists them (Engine's K345: a package
    may differ from the verified one by an addition to gal/, and says which gal/ it carries)."""
    lines = "".join("%s  %s\n" % (hashlib.sha256(data).hexdigest(), rel) for rel, data in sorted(files))
    return hashlib.sha256(lines.encode()).hexdigest()


def unplaced_fields(parsed, layout):
    """The fields a job file names that the game's table has no place for: the round would say so of each, too late."""
    missing = []
    for text in parsed.get("seek", {}).get("fields", []):
        owner, name = text.split("[")[0].split(".")
        if name not in layout.get("class", {}).get(owner, {}).get("fields", {}):
            missing.append(text)
    return missing


def read_job_files(label, jobs, trial=False):
    """The jobs' start files, their job files, and JOBS.json: each job's two files with their SHA-256, its id and its
    folder, in order, and gal/'s hash."""
    import tomllib
    layouts = [tomllib.loads(data.decode("utf-8")) for rel, data in gal_files() if "layouts/" in rel]
    files, rows = [], []
    for name, job, word in jobs:
        data = read_cmd(label, name, job, word, trial)
        text, sha, parsed = read_job(job)
        if too_long(parsed):
            fail("%s has a wait of more than %d s: %s" % (job, LONGEST_WAIT_S, too_long(parsed)))
        for layout in layouts:
            if unplaced_fields(parsed, layout):
                fail("%s names fields that gal/ has no place for: %s" % (job, unplaced_fields(parsed, layout)))
        files += [(name, data), ("jobs/%s.toml" % job, text)]
        rows.append({"job": len(rows) + 1, "start_file": name, "sha256": hashlib.sha256(data).hexdigest(),
                     "id": job, "job_file": "jobs/%s.toml" % job, "job_sha256": sha, "folder": "job-" + job,
                     "what": parsed["what"], "allow_sheet": word, **({"allow_write": writes(parsed)} if trial else {})})
    if len({r["id"] for r in rows}) != len(rows):
        fail("two of the package's jobs have one id")
    listed = {"label": label, "gal_sha256": gal_hash(gal_files()), "jobs": rows}
    files.append(("JOBS.json", (json.dumps(listed, indent=2) + "\n").encode()))
    return files


def read(a, trial=False):
    """The package for Lodestar's read-only round in game (proposal 0005, step L5): the launcher, the probe build of
    the DLL, the engine, gal/, a start file for each job, their list and the README. With `trial`, the package of the
    trials (O268): the same, with the DLL that knows the file that writes, and that file."""
    jobs = TRIAL_JOBS if trial else READ_JOBS
    sheet = "README-TRIAL.txt" if trial else "README-READ.txt"
    c = cache(a.build)
    if trial and c.get("EN_TRIAL") != "ON":
        fail("the build tree must have EN_TRIAL=ON for the package of the trials")
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or c.get("EN_PROBE") != "ON" or not FIND_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_PROBE=ON and EN_VERSION_LABEL=0.1.0-lodestar.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    gal = os.path.join(REPO, "gal")
    if a.engine:
        r = subprocess.run([a.engine, "lint", "--gal", gal], capture_output=True, text=True)
        if r.returncode != 0:
            fail("lint --gal refused gal/:\n" + r.stdout)
        print(r.stdout.strip())
    for need in ("recipes.toml", "ids.toml", "leads.toml", "builds.toml"):
        if not os.path.isfile(os.path.join(gal, need)):
            fail("gal/ must hold %s" % need)
    if os.path.exists(os.path.join(gal, "patterns.toml")):
        fail("gal/ must hold no patterns.toml (O102)")
    binaries = [("eldennet-launcher.exe", os.path.join(a.build, "src", "en-launcher", "eldennet-launcher.exe")),
                ("eldennet.dll", os.path.join(a.build, "src", "eldennet", "trial" if trial else "probe",
                                              "eldennet.dll")),
                ("eldennet-engine.exe", os.path.join(a.build, "src", "en-tools", "eldennet-engine.exe"))]
    if trial:
        binaries += [(TRIAL, os.path.join(a.build, "src", "en-trial", TRIAL)),
                     (READER, os.path.join(a.build, "devkit", READER))]
    files = []
    for name, path in binaries:
        with open(path, "rb") as f:
            data = f.read()
        if of_trials(name, data) != (trial and name in ("eldennet.dll", TRIAL)):
            fail("%s: a program that knows the file that writes in the wrong place" % name)
        if name == "eldennet.dll" and b"S\x00p\x00e\x00c\x00i\x00a\x00l\x00B\x00u\x00i\x00l\x00d" not in data:
            fail("eldennet.dll is not the probe build (no SpecialBuild in its version resource)")
        if name == "eldennet.dll" and b"lodestar-found.json" not in data and \
                "lodestar-found.json".encode("utf-16-le") not in data:
            fail("eldennet.dll has no read-only round")
        if name == "eldennet-launcher.exe" and (b"--read" not in data or b"--read-job" not in data):
            fail("eldennet-launcher.exe has no --read with --read-job")
        if name == "eldennet-engine.exe" and b"foes-sheet" not in data:
            fail("eldennet-engine.exe has no foes-sheet command (the start files run it; the probe option's tool has it)")
        if name == "eldennet-launcher.exe" and trial and b"--allow-write" not in data:
            fail("eldennet-launcher.exe has no --allow-write")
        if name != TRIAL:  # (which carries no label: the DLL that loads it holds it to its version of the calls)
            launcher_checks(name, data, label)
        says_who(name, data)
        files.append((name, data))
    files += read_job_files(label, jobs, trial)
    files += gal_files()
    with open(os.path.join(HERE, sheet + ".in"), encoding="utf-8") as f:
        number = read_number(jobs)
        title = "EldenNet, %s: package %s" % ("a silent voice" if trial else "the read-only round", number)
        readme = (f.read().replace("@LABEL@", label).replace("@PACKAGE@", number).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@DISCLOSURE@", disclosure()))
    for name, job, _ in jobs:
        if name not in readme or "job-" + job not in readme:
            fail("%s.in does not name %s and its folder job-%s" % (sheet, name, job))
    if re.search(r"@[A-Z]+@", readme):
        fail("%s has a placeholder left" % sheet)
    files.append((sheet, crlf(readme)))
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    with open(os.path.join(REPO, "THIRD_PARTY.md"), encoding="utf-8") as f:
        files.append(("THIRD_PARTY.md", crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", crlf(notices(a.build, reader=trial))))
    for name, data in files:
        if not name.endswith((".exe", ".dll")) and PERSONAL.search(data.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    return pack(files, TRIAL_FOLDER if trial else "EldenNet-Read", a.out, label)


# EldenNet's S0 spikes (DESIGN §16.1 on the table-based start; README-SPIKES.txt has the owner's steps): each run's
# file, the spike its report reads, what it is, and the launcher's options, which name nothing but the package's own
# files. --console gives the launcher's lines and the tester's panel's Pause key to the run.
S0_RUNS = [
    ("S0A-early", "s0a", "S0-A, early load: 20 starts, each closed by the launcher",
     ["--console", "--spike", "s0a", "--runs", "20", "--inject-at", "suspended"]),
    ("S0A-late", "s0a", "S0-A, late load: 20 starts at the title, each closed by the launcher",
     ["--console", "--spike", "s0a", "--runs", "20", "--inject-at", "title"]),
    ("S0B", "s0b", "S0-B, the reader on EldenNet's own thread for two hours of play",
     ["--console", "--spike", "s0b"]),
    ("S0C-file", "s0c", "S0-C, offline play started with the appid file",
     ["--console", "--spike", "s0c", "--appid-method", "file"]),
    ("S0C-env", "s0c", "S0-C, offline play started with the appid in the environment",
     ["--console", "--spike", "s0c", "--appid-method", "env"]),
    ("S0D", "s0d", "S0-D, guarded reads: faults forced in EldenNet's own reads",
     ["--console", "--spike", "s0d"]),
    ("S0D-veh", "s0d", "S0-D beside our own stand-in for a crash reporter's vectored handler",
     ["--console", "--spike", "s0d", "--also", "vehprobe.dll"]),
    ("S0D-crash", "s0d", "S0-D's forced crashes: 5 starts, each crashed on purpose and recorded",
     ["--console", "--spike", "s0d-crash", "--runs", "5"]),
]


def s0_report_line(spike):
    """The run's .cmd line that runs spike-report over the spikes and recordings folders (both EldenNet's own, under
    %APPDATA%), writing its report beside the logs."""
    return ('eldennet-engine.exe spike-report %s --spikes "%%APPDATA%%\\EldenNet\\spikes" --recordings '
            '"%%APPDATA%%\\EldenNet\\recordings" --out "%%APPDATA%%\\EldenNet\\spikes\\report-%s.json"' % (spike, spike))


def s0_cmd(run, spike, what, options, label):
    """One S0 run's .cmd file: from the package's own folder (%~dp0), the launcher with the run's options, then
    spike-report on what the runs so far left, then a pause so that the console stays readable."""
    return crlf("\n".join([
        "@echo off",
        "rem EldenNet's spike package %s, run %s: %s." % (label, run, what),
        "rem README-SPIKES.txt has the run's steps. This file names nothing outside the package's own folder but",
        "rem EldenNet's own folder in %APPDATA%, where the launcher keeps the spikes' files.",
        "setlocal",
        "cd /d \"%~dp0\"",
        "eldennet-launcher.exe " + " ".join(options),
        "set RUN=%ERRORLEVEL%",
        "echo.",
        "echo The launcher has ended (its exit code: %RUN%). The spike's report so far:",
        s0_report_line(spike),
        "echo.",
        "echo Run %s has ended. README-SPIKES.txt says what to send back." % run,
        "pause", ""]))


def s0_notices(build):
    """THIRD-PARTY-NOTICES.txt for the s0 package: the libraries its three programs hold, their licences unchanged."""
    libs = [("inja 3.4.0 (https://github.com/pantor/inja)", os.path.join(REPO, "third_party", "inja", "LICENSE")),
            ("nlohmann/json 3.11.3 (https://github.com/nlohmann/json)",
             os.path.join(build, "_deps", "nlohmann", "LICENSE.MIT")),
            ("toml++ 3.4.0 (https://github.com/marzer/tomlplusplus)",
             os.path.join(build, "_deps", "tomlplusplus", "LICENSE")),
            ("Dear ImGui 1.93.0, its core (https://github.com/ocornut/imgui, tag v1.93.0)",
             os.path.join(build, "_deps", "imgui-1.93.0", "LICENSE.txt")),
            ("GraceUI's graceui-sys and ABI headers (GraceUI, MIT)",
             os.path.join(REPO, "third_party", "graceui-sys", "LICENSE"))]
    out = ["Third-party notices for EldenNet's programs", "============================================", "",
           "eldennet-engine.exe holds inja, nlohmann/json and toml++; eldennet-launcher.exe nlohmann/json and toml++;",
           "eldennet.dll nlohmann/json, toml++, inja, Dear ImGui's core (for the F11 view, with no backend) and",
           "GraceUI's graceui-sys headers. Each is under the MIT licence; their licence texts follow, unchanged. Dear",
           "ImGui's core includes stb_rect_pack, stb_textedit and stb_truetype, by Sean Barrett (taken under the MIT",
           "licence, of their choice of it or the public domain), and the ProggyClean and ProggyForever fonts (MIT",
           "licence). vehprobe.dll holds no library. The static Microsoft C runtime (/MT) is linked into each program",
           "as well; THIRD_PARTY.md lists every component.", ""]
    for title, path in libs:
        with open(path, encoding="utf-8") as f:
            text = f.read().rstrip("\n")
        out += ["-" * 72, title, "-" * 72, "", text, ""]
    return "\n".join(out) + "\n"


def s0(a):
    """The s0 kind: EldenNet's S0 spikes on the table-based start, with the probe build of the DLL."""
    c = cache(a.build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or c.get("EN_PROBE") != "ON" or not S0_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_PROBE=ON and EN_VERSION_LABEL=0.1.0-s0.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    gal = os.path.join(REPO, "gal")
    if a.engine:
        r = subprocess.run([a.engine, "lint", "--gal", gal], capture_output=True, text=True)
        if r.returncode != 0:
            fail("lint --gal refused gal/:\n" + r.stdout)
        print(r.stdout.strip())
    for need in ("recipes.toml", "ids.toml", "builds.toml"):
        if not os.path.isfile(os.path.join(gal, need)):
            fail("gal/ must hold %s" % need)
    if os.path.exists(os.path.join(gal, "patterns.toml")):
        fail("gal/ must hold no patterns.toml (O102)")
    binaries = [("eldennet-launcher.exe", os.path.join(a.build, "src", "en-launcher", "eldennet-launcher.exe")),
                ("eldennet.dll", os.path.join(a.build, "src", "eldennet", "probe", "eldennet.dll")),
                ("eldennet-engine.exe", os.path.join(a.build, "src", "en-tools", "eldennet-engine.exe")),
                ("vehprobe.dll", os.path.join(a.build, "tests", "vehprobe", "vehprobe.dll"))]
    files = []
    for name, path in binaries:
        with open(path, "rb") as f:
            data = f.read()
        if name == "eldennet.dll" and b"S\x00p\x00e\x00c\x00i\x00a\x00l\x00B\x00u\x00i\x00l\x00d" not in data:
            fail("eldennet.dll is not the probe build (no SpecialBuild in its version resource)")
        if name in ("eldennet.dll", "eldennet-launcher.exe") and b"spike_run" not in data:
            fail("%s does not know the S0 runs' report (its kind, spike_run)" % name)
        if name == "eldennet-launcher.exe" and b"--spike-pace-s" not in data:
            fail("eldennet-launcher.exe has no S0 tasks (--spike-pace-s)")
        if name == "eldennet-engine.exe" and (label.encode() not in data or b"--spikes" not in data):
            fail("eldennet-engine.exe does not carry the label %s, or its spike-report has no --spikes" % label)
        if name == "vehprobe.dll" and b"VEHPROBE " not in data:
            fail("vehprobe.dll is not our stand-in")
        if name in ("eldennet-launcher.exe", "eldennet.dll"):
            launcher_checks(name, data, label)
        files.append((name, data))
    files += gal_files()
    for run, spike, what, options in S0_RUNS:
        files.append(("run-%s.cmd" % run, s0_cmd(run, spike, what, options, label)))
    with open(os.path.join(HERE, "README-SPIKES.txt.in"), encoding="utf-8") as f:
        title = "EldenNet, the spikes S0-A to S0-D (package %s)" % label
        readme = (f.read().replace("@LABEL@", label).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@DISCLOSURE@", disclosure()))
    if re.search(r"@[A-Z_]+@", readme):
        fail("README-SPIKES.txt has a placeholder left")
    files.append(("README-SPIKES.txt", crlf(readme)))
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    with open(os.path.join(REPO, "THIRD_PARTY.md"), encoding="utf-8") as f:
        files.append(("THIRD_PARTY.md", crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", crlf(s0_notices(a.build))))
    for name, data in files:
        if not name.endswith((".exe", ".dll")) and PERSONAL.search(data.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    return pack(files, "EldenNet-S0", a.out, label)


# The character rows of the six names that no map places (docs/quarry/log.md y1.11), for the event scripts.
SCRIPT_ROWS = (33209000, 33209010, 523350000, 523350010, 523350052, 523350068, 523350079, 533350000, 533350068,
               523560000, 523610000, 523700000, 523710000)


def check_cmd(label):
    """check.cmd: from the package's own folder, the look on what is chosen in the window (or on the executable dropped
    onto it), then the lint on what it wrote, then a pause. The three files that come back are in send-back/, the log of
    the run among them. Outside the package's folder it names only the folder where a probe build of EldenNet leaves its
    reports."""
    log = ">> send-back\\devkit-map-log.txt "
    look = ("eldennet-engine.exe devkit map %s --out send-back\\devkit-map.json --text "
            "send-back\\devkit-text.json --talk \"%%APPDATA%%\\EldenNet\\probe\"" + "".join(" --number %d" % n for n in SCRIPT_ROWS))
    return crlf("\n".join([
        "@echo off",
        "rem EldenNet's package %s: the devkit's look at the map, the scripts and the text. README-DEVKIT.txt has the steps."
        % label,
        "rem The game's files are read, never changed. The game's process is never opened.",
        "setlocal",
        "cd /d \"%~dp0\"",
        "if not exist send-back mkdir send-back",
        "for %%F in (devkit-map.json devkit-text.json devkit-map-log.txt) do "
        "if exist send-back\\%%F del send-back\\%%F",
        "if \"%~1\"==\"\" goto :ask",
        look % "\"%~1\"",
        "goto :ran",
        ":ask",
        look % "--ask",
        ":ran",
        "set CHECK=%ERRORLEVEL%",
        "for %%F in (devkit-map.json devkit-text.json) do if exist send-back\\%%F " + log
        + "2>&1 eldennet-engine.exe lint --report send-back\\%%F",
        log + "echo The run has ended (exit code: %CHECK%).",
        "echo.",
        "echo The run has ended (exit code: %CHECK%). Send back the files in the folder send-back, in Quarry's chat.",
        "pause",
        "exit /b %CHECK%", ""]))


def devkit(a):
    """The package for the devkit's look at the map's files and the text (proposal 0013 §12.3): the engine, check.cmd and
    the README. No gal/, no launcher and no DLL: nothing in it enters the game."""
    c = cache(a.build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or not DEVKIT_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_VERSION_LABEL=0.1.0-devkit.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    with open(os.path.join(a.build, "src", "en-tools", "eldennet-engine.exe"), "rb") as f:
        engine = f.read()
    if label.encode() not in engine:
        fail("eldennet-engine.exe does not carry the label %s" % label)
    if any(w not in engine for w in (b"devkit_map", b"devkit_text", b"--talk", b"known_found")):
        fail("eldennet-engine.exe has no devkit map and devkit text, or none that this package's check.cmd can use")
    text = disclosure()
    if disclosure(os.path.join(REPO, "devkit", "cmd", "devkit.cpp")) != text:
        fail("the devkit command's disclosure is not the one probe-exe prints")
    files = [("eldennet-engine.exe", engine), ("check.cmd", check_cmd(label))]
    with open(os.path.join(HERE, "README-DEVKIT.txt.in"), encoding="utf-8") as f:
        title = "EldenNet, the devkit's second look at the map and the text (package %s)" % label
        readme = (f.read().replace("@LABEL@", label).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@DISCLOSURE@", text))
    if re.search(r"@[A-Z]+@", readme):
        fail("README-DEVKIT.txt has a placeholder left")
    files.append(("README-DEVKIT.txt", crlf(readme)))
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    with open(os.path.join(REPO, "THIRD_PARTY.md"), encoding="utf-8") as f:
        files.append(("THIRD_PARTY.md", crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", crlf(notices(a.build))))
    for name, data in files:
        if not name.endswith(".exe") and PERSONAL.search(data.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    return pack(files, "EldenNet-Devkit", a.out, label)


def exports_and_imports(data):
    """The names a 64-bit DLL exports, and the DLLs it imports from, at load or later."""
    def u16(at):
        return int.from_bytes(data[at:at + 2], "little")

    def u32(at):
        return int.from_bytes(data[at:at + 4], "little")

    pe = u32(0x3C)
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0" or u16(pe + 24) != 0x20B:
        fail("%s is no 64-bit Windows library" % LIBRARY)
    sections = [pe + 24 + u16(pe + 20) + 40 * i for i in range(u16(pe + 6))]

    def at_rva(rva):
        for x in sections:
            if u32(x + 12) <= rva < u32(x + 12) + u32(x + 16):
                return rva - u32(x + 12) + u32(x + 20)
        fail("%s names a place outside its sections" % LIBRARY)

    def text(rva):
        at = at_rva(rva)
        return data[at:data.index(b"\0", at)].decode("ascii")

    folders = pe + 24 + 112
    exports, imports = [], set()
    if u32(folders):
        table = at_rva(u32(folders))
        names = at_rva(u32(table + 32))
        exports = [text(u32(names + 4 * i)) for i in range(u32(table + 24))]
        if u32(table + 20) != len(exports):
            fail("%s exports something without a name" % LIBRARY)
    for folder, step, name in ((1, 20, 12), (13, 32, 4)):
        if u32(folders + 8 * folder):
            at = at_rva(u32(folders + 8 * folder))
            while u32(at + name):
                imports.add(text(u32(at + name)))
                at += step
    return exports, imports


def library(a):
    """The devkit's reader for DataPiler, which this function alone builds: the DLL, its README and the licences."""
    c = cache(a.build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or not DEVKIT_LABEL.fullmatch(label):
        fail("the build tree must be Release, with EN_VERSION_LABEL=0.1.0-devkit.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        fail("the build tree must be the clang-cl one")
    made = subprocess.run(["cmake", "--build", a.build, "--target", "en_devkit_library"], capture_output=True,
                          text=True)
    if made.returncode:
        fail("the library doesn't build:\n" + made.stdout[-2000:])
    with open(os.path.join(a.build, "devkit", LIBRARY), "rb") as f:
        data = f.read()
    launcher_checks(LIBRARY, data, label)
    with open(os.path.join(REPO, "devkit", "library", "eldennet_devkit.h"), encoding="utf-8") as f:
        header = f.read()
    calls = re.findall(r"^EN_DK_API [^;(]*?(en_dk_\w+)\(", header, re.M)
    interface = re.search(r"^#define EN_DK_ABI (\d+)u$", header, re.M)
    if not interface:
        fail("eldennet_devkit.h names no interface")
    exports, imports = exports_and_imports(data)
    if not calls or sorted(exports) != sorted(calls):
        fail("%s exports %s, and its header has %s" % (LIBRARY, sorted(exports), sorted(calls)))
    if not imports <= LIBRARY_IMPORTS:
        fail("%s needs %s" % (LIBRARY, sorted(imports - LIBRARY_IMPORTS)))
    for word in (b"nlohmann", b"toml++", b"inja"):
        if word in data:
            fail("%s holds a library that this package has no licence text for" % LIBRARY)
    with open(os.path.join(HERE, "README-LIBRARY.txt.in"), encoding="utf-8") as f:
        title = "EldenNet's devkit, the reader for DataPiler (package %s)" % label
        readme = (f.read().replace("@LABEL@", label).replace("@UNDERLINE@", "=" * len(title))
                  .replace("@COMMIT@", git_commit()).replace("@FOLDER@", LIBRARY_FOLDER)
                  .replace("@INTERFACE@", interface.group(1))
                  .replace("@DISCLOSURE@", disclosure(os.path.join(REPO, "devkit", "cmd", "devkit.cpp"))))
    if re.search(r"@[A-Z]+@", readme):
        fail("README-LIBRARY.txt has a placeholder left")
    files = [(LIBRARY, data), ("README-LIBRARY.txt", crlf(readme))]
    with open(os.path.join(REPO, "LICENSE"), encoding="utf-8") as f:
        files.append(("LICENSE.txt", crlf(f.read())))
    for name, content in files:
        if name != LIBRARY and PERSONAL.search(content.decode("utf-8")):
            fail("%s holds a path of this PC" % name)
    if PERSONAL.search(data.decode("latin-1")):
        fail("%s holds a path of this PC" % LIBRARY)
    return pack(files, LIBRARY_FOLDER, a.out, label)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("kind", choices=["s0", "s0e-s4", "find", "read", "trial", "devkit", "library"])
    p.add_argument("--build", required=True, help="the clang-cl Release tree: with EN_PROBE on and a 0.1.0-s0.N label "
                   "(s0), with EN_PROBE off and a 0.1.0-spikes.N label (s0e-s4), with a 0.1.0-lodestar.N label "
                   "(find; read, with EN_PROBE on; trial, with EN_PROBE and EN_TRIAL on), or with a 0.1.0-devkit.N label (devkit, library)")
    p.add_argument("--graceui", help="s0e-s4: GraceUI's clang-cl Release tree with GRACEUI_TEST_EXPORTS")
    p.add_argument("--out", required=True, help="the zip to write")
    p.add_argument("--engine", help="a Linux eldennet-engine of the same commit, for lint --gal")
    a = p.parse_args()
    if a.kind == "s0":
        return s0(a)
    if a.kind == "s0e-s4":
        return spikes(a)
    if a.kind == "find":
        return find(a)
    if a.kind == "devkit":
        return devkit(a)
    if a.kind == "library":
        return library(a)
    return read(a, trial=a.kind == "trial")


if __name__ == "__main__":
    sys.exit(main())
