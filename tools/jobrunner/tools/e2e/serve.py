"""LLM Jobrunner's page in Chromium, the stage of 1.6's drops: the tool started on a folder of its own (HOME) with
stand-in llama-servers on loopback addresses (tests/fakes.py, through tests/_harness.py as the tests use them), and a
folder of invented jobpacks and archives to drop (HOME/drop). It prints one line, "STAGE " and JSON (the page's address
with its one-time ticket, and the drop folder), and runs until the page's Quit. Not part of a release; standard library
only. Run by tools/e2e/*.e2e.js: python3 -I tools/e2e/serve.py HOME [SECONDS between a reply's pieces]"""
import io
import json
import os
import sys
import threading
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tests"))

from _harness import Fake, jr, read, wait  # noqa: E402

FIX = os.path.join(ROOT, "tests", "fixtures")


def mill(n):
    return ('{"format": "jobpack/1", "name": "mill-%02d", "server": "*", "items": [{"id": "mill-%02d", '
            '"prompt": "Name windmill number %02d."}]}\n' % (n, n, n)).encode()


def put(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as fh:
        fh.write(data)


def zipped(entries):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in entries:
            z.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), data)
    return buf.getvalue()


def drop_folder(d):
    """What the page drops: a folder of jobs (its own subfolders, a zip, a broken file, hidden and system files and a
    note), a zip, a 7z, a RAR's first bytes and the two-item sample. Every name and prompt is invented."""
    j = os.path.join(d, "lantern-jobs")
    put(os.path.join(j, "lanterns.jobpack.json"), read(os.path.join(FIX, "src", "lanterns.jobpack.json"), "rb"))
    put(os.path.join(j, "sub", "ferries.jsonl"), read(os.path.join(FIX, "src", "sub", "ferries.jsonl"), "rb"))
    put(os.path.join(j, "sub", "deeper", "mill-40.json"), mill(40))
    put(os.path.join(j, "broken.json"), b'{"format": "jobpack/1", "name": "broken"')
    put(os.path.join(j, "notes.txt"), b"Notes beside the jobs: not a job file.\n")
    put(os.path.join(j, ".hidden.json"), mill(43))
    put(os.path.join(j, "Thumbs.db"), b"\0" * 16)
    put(os.path.join(j, ".git", "config.json"), mill(44))
    put(os.path.join(j, "bundle.zip"), zipped([("mill-41.json", mill(41)), ("mill-42.json", mill(42))]))
    put(os.path.join(d, "more.zip"), zipped([("more/mill-31.json", mill(31)), ("more\\mill-32.json", mill(32)),
                                             ("more/readme.txt", b"Read me: invented."),
                                             ("more/inner.zip", zipped([("mill-33.json", mill(33))]))]))
    put(os.path.join(d, "mills.7z"), read(os.path.join(FIX, "many-solid.7z"), "rb"))
    put(os.path.join(d, "old.rar"), b"Rar!\x1a\x07\x00" + bytes(64))
    put(os.path.join(d, "sample.jobpack.json"), read(os.path.join(ROOT, "samples", "sample.jobpack.json"), "rb"))


def main(home, delay=0.0):
    jr.set_home(home)
    fakes = [Fake(alias="writer"), Fake(host="127.0.0.2", vision=True, alias="seer", model="example-4b-vision.Q4_K_M.gguf"),
             Fake(host="127.0.0.2", alias="judge", model="example-8b.Q5_K_M.gguf"), Fake(host="127.0.0.3", alias="scribe")]
    for f in fakes:
        f.cfg["delay"] = delay
    with open(jr.CONFIG, "w", encoding="utf-8") as fh:
        json.dump({"servers": [{"url": f.url, "name": n} for f, n in zip(fakes, ("writer", "seer", "judge", "scribe"))],
                   "output_dir": os.path.join(home, "out")}, fh)
    drop_folder(os.path.join(home, "drop"))
    t = threading.Thread(target=jr.main, args=(["--port", "0", "--no-browser"],), daemon=True)
    t.start()
    got = wait(lambda: os.path.isfile(jr.PORTFILE) and read(jr.PORTFILE).split(), 15)
    print("STAGE " + json.dumps({"url": "http://127.0.0.1:%s/?ticket=%s" % (got[0], got[1]),
                                 "drop": os.path.join(home, "drop"), "port": int(got[0])}), flush=True)
    t.join()
    for f in fakes:
        f.stop()


if __name__ == "__main__":
    main(os.path.abspath(sys.argv[1]), float(sys.argv[2]) if len(sys.argv) > 2 else 0.0)
