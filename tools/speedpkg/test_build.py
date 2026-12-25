#!/usr/bin/env python3
"""Tests of the speed test's package (build.py): an invented build tree and a stand-in engine that writes invented packs.
Run with `python3 -I tools/speedpkg/test_build.py`. No program of a real build is read, started or needed."""
import contextlib
import hashlib
import importlib.util
import io
import json
import os
import shutil
import stat
import sys
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("speedpkg_build", os.path.join(HERE, "build.py"))
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)

ENGINE = """#!%s
import json, os, sys
at = sys.argv[sys.argv.index("--jobpack") + 1]
stem = os.path.basename(at)
items = [{"id": "i%%d" %% i, "messages": [{"role": "user", "content": "line %%d" %% i}]} for i in range(100)]
with open(os.path.join(at, stem + "-2.jobpack.json"), "w") as f:
    json.dump({"format": "jobpack/1", "defaults": {"max_tokens": 9}, "items": items}, f)
""" % sys.executable


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode())


class SpeedPackage(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.tree = os.path.join(self.dir, "tree")
        self.engine = os.path.join(self.dir, "engine")
        write(self.engine, ENGINE)
        os.chmod(self.engine, stat.S_IRWXU)
        self.cache()
        self.program()
        for name, file in (("nlohmann", "LICENSE.MIT"), ("tomlplusplus", "LICENSE")):
            write(os.path.join(self.tree, "_deps", name, file), "a licence\n")

    def cache(self, label="0.1.0-speed.1", kind="Release", chain="cmake/clang-cl.cmake"):
        write(os.path.join(self.tree, "CMakeCache.txt"),
              "EN_VERSION_LABEL:STRING=%s\nCMAKE_BUILD_TYPE:STRING=%s\nCMAKE_TOOLCHAIN_FILE:FILEPATH=%s\n"
              % (label, kind, chain))

    def program(self, data=b"MZ 0.1.0-speed.1 --shouts cloud-budget"):
        write(os.path.join(self.tree, "src", "en-tools", "eldennet-engine.exe"), data)

    def run_it(self):
        out, said, err = os.path.join(self.dir, "out.zip"), io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(err):
            code = build.main(["--build", self.tree, "--engine", self.engine, "--out", out])
        return code, out, err.getvalue()

    def test_packs(self):
        code, out, err = self.run_it()
        self.assertEqual((code, err), (0, ""))
        with zipfile.ZipFile(out) as z:
            got = {n.split("/", 1)[1]: z.read(n) for n in z.namelist()}
            self.assertTrue(all(n.startswith("EldenNet-Speed/") for n in z.namelist()))
        self.assertEqual(set(got), {"eldennet-engine.exe", "speed-test.cmd", "replies.jobpack.json",
                                    "shouts.jobpack.json", "README.txt", "LICENSE.txt", "THIRD_PARTY.md",
                                    "THIRD-PARTY-NOTICES.txt", "SHA256SUMS"})
        replies = json.loads(got["replies.jobpack.json"])
        self.assertEqual(len(replies["items"]), build.KEPT)
        self.assertEqual([i["id"] for i in replies["items"]][:3], ["i0", "i2", "i5"])
        self.assertEqual(replies["defaults"], {"max_tokens": 9})
        for line in got["SHA256SUMS"].decode().splitlines():
            digest, name = line.split("  ", 1)
            self.assertEqual(hashlib.sha256(got[name]).hexdigest(), digest)
        for name in ("README.txt", "speed-test.cmd"):
            self.assertNotIn(b"@", got[name].replace(b"@echo off", b""))
            self.assertEqual(got[name].count(b"\n"), got[name].count(b"\r\n"))
        with open(out, "rb") as f:
            first = f.read()
        self.run_it()
        with open(out, "rb") as f:
            self.assertEqual(f.read(), first)

    def test_refusals(self):
        def refused(words):
            code, out, err = self.run_it()
            self.assertEqual(code, 1)
            self.assertIn(words, err)
            self.assertFalse(os.path.exists(out))
        self.cache(label="0.1.0-devkit.7")
        refused("0.1.0-speed.N")
        self.cache(kind="Debug")
        refused("must be Release")
        self.cache(chain="cmake/mingw-w64.cmake")
        refused("clang-cl")
        self.cache()
        self.program(b"MZ 0.1.0-speed.1")
        refused("no speed command")
        self.program(b"MZ --shouts cloud-budget")
        refused("does not carry the label")
        self.program()
        write(self.engine, "#!/bin/sh\nexit 1\n")
        refused("the engine wrote no one pack")

    def test_the_command_and_this_script_agree(self):
        with open(os.path.join(build.REPO, "src", "en-tools", "lib", "speed.hpp"), encoding="utf-8") as f:
            self.assertIn("kSpeedCountMax = %d;" % build.KEPT, f.read())


if __name__ == "__main__":
    unittest.main()
