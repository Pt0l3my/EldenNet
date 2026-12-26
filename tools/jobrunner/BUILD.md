# Building LLMJobrunner.exe, and a release

The exe is a small C++ launcher, built the way PandorumLLM.exe is. It starts `llm_jobrunner.py` with pythonw (or with
py or python, with no window), found in PATH's own folders only and started isolated (`-I`). It loads DLLs from the
system folder only. It waits for the port file the tool writes, which is never older than this start, and opens the
browser there with the page's one-time ticket. It asks for no elevation (`asInvoker`), probes no socket and embeds no
Python.

You need MinGW-w64 (`x86_64-w64-mingw32-g++` and `x86_64-w64-mingw32-windres`): `sudo apt-get install mingw-w64`, or
MSYS2 on Windows. `app.rc` names `app.manifest` and `LLMJobrunner.ico` by bare filename, so build in a folder holding
all four inputs:

```
cp launcher-src/launcher.cpp launcher-src/app.rc launcher-src/app.manifest launcher-src/LLMJobrunner.ico /tmp/b/ && cd /tmp/b
x86_64-w64-mingw32-windres app.rc -O coff -o app.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -municode -mwindows -static -s launcher.cpp app.res -o LLMJobrunner.exe -lshell32 -lole32
```

Checks:
- `file LLMJobrunner.exe` must say **PE32+ executable (GUI) x86-64**.
- `strings -a -el LLMJobrunner.exe | grep 1.12.1.0` finds its version (twice: file and product).
- `strings -a LLMJobrunner.exe | grep -E 'SetDefaultDllDirectories|asInvoker'` finds both, and `grep SearchPathW` finds
  nothing.

## A release
Put the built `LLMJobrunner.exe` beside `llm_jobrunner.py`, then, in that folder:

```
python -I llm_jobrunner.py --pack-release ../LLMJobrunner-1.12.1.zip
```

It writes `manifest.sha256.txt` (every file's SHA-256: the exe, `llm_jobrunner.py`, README, CHANGELOG, BUILD,
`launcher-src/`, `samples/` and `tests/` with its fixtures) and the zip, one `LLMJobrunner` folder inside, and prints
the zip's SHA-256.
That zip is both the release and an update: the Update pop-up of an older version installs it.
`python -I llm_jobrunner.py --check-zip FILE` checks a zip as the Update pop-up does (any version is newer than 0.0
there).

## Tests
`python -I -m unittest discover -s tests`, standard library only: fake llama-servers and fake cloud providers on
127.0.0.1, nothing outside this PC. The update tests start copies of the tool in temporary folders of their own.

The cloud tests reach their fake providers over plain http on loopback, and keep keys in a stand-in for DPAPI, by two
switches only the tests set (`TEST_PROVIDERS` and `TEST_KEYS` in `llm_jobrunner.py`, empty in the program, which no
setting, page, file, argument or environment variable reaches). DPAPI itself is tested on Windows alone
(`tests/test_keys.py`, skipped elsewhere); elsewhere its ctypes calls are checked against stand-ins with its signatures.

`tests/test_archives.py` opens the 7z archives in `tests/fixtures/`, made by 7-Zip (23.01) from the invented jobpacks
in `tests/fixtures/src/`; `tests/fixtures/make.sh` holds the commands that made them. No encrypted archive is kept
there, as nothing could check what one holds: the test builds its encrypted 7z archives itself, from the format, as it
builds its zips and tars.

The page in Chromium (Node and Playwright), in `tools/e2e/`, which is not part of a release:
`node tools/e2e/drop.e2e.js SHOTS` has `tools/e2e/serve.py` set a stage up (the tool on a temporary folder of its own,
stand-in llama-servers from `tests/fakes.py`, and a folder of invented jobpacks and archives to drop), drives 1.6's
drop zone (a folder chosen, a zip, a 7z and a RAR dropped, one job file alone, a job run) and writes its screenshots
to SHOTS; with `--samples` it makes `samples/jobrunner-jobs.png` again. `node tools/e2e/queue.e2e.js SHOTS` drives
1.9.2's queue on the same stage (one job runs, the others wait and start by themselves) and reads the cards' border
colours (1.11). `node tools/e2e/follow.e2e.js SHOTS` drives 1.12's following tables and Running now, and
`node tools/e2e/still.e2e.js` looks at the page staying in place while Running now is full (1.12.1). The scenes that
made 1.5.1's and older samples (`page`, `gaming-pc`, `cloud`, `kinds` and `redo`) were not part of a release, and are
not kept here.

The stand-in decision llama-server (`tests/fakes.py`, `Fake(decision=True)`) answers System One in the shape of the
reference this version was written from (OpenRouter's "Submit a System One request"); llama-server's own form of
`/v1/systemone` is not documented there. `tests/test_kinds.py` also checks old jobpacks of your own against 1.4, when
given them: `JR_OLD_PACKS=FOLDER JR_OLD_TOOL=PATH-TO-1.4/llm_jobrunner.py python -m unittest discover -s tests -p
test_kinds.py`; and given `JR_OLD_TOOL` alone, `tests/test_retry.py` has 1.4 itself make a job folder that 1.5.1 then
retries (it builds one as 1.4 writes them in any case).
