#!/usr/bin/env python3
"""make_model.py: the tiny net of the tests comes out byte for byte as it is kept, and what doesn't fit is refused."""

import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
KEPT = HERE.parents[1] / "tests/fixtures/recall"


def make(weights, tokenizer, out):
    return subprocess.run([sys.executable, "-I", str(HERE / "make_model.py"), str(weights), str(tokenizer), str(out),
                           "--name", "tiny", "--ask", "find: ", "--heads", "4",
                           "--least", "0.5", "--twin", "0.9"], capture_output=True, text=True)


class MakeModel(unittest.TestCase):
    def test_the_same_bytes(self):
        with tempfile.TemporaryDirectory() as d:
            out = pathlib.Path(d) / "tiny.model"
            ran = make(KEPT / "tiny.safetensors", KEPT / "tiny-tokenizer.json", out)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertEqual(out.read_bytes(), (KEPT / "tiny.model").read_bytes())

    def test_a_word_list_that_does_not_fit(self):
        with tempfile.TemporaryDirectory() as d:
            told = json.loads((KEPT / "tiny-tokenizer.json").read_text(encoding="utf-8"))
            told["model"]["vocab"].pop("bell")
            other = pathlib.Path(d) / "tokenizer.json"
            other.write_text(json.dumps(told), encoding="utf-8")
            out = pathlib.Path(d) / "tiny.model"
            ran = make(KEPT / "tiny.safetensors", other, out)
            self.assertNotEqual(ran.returncode, 0)
            self.assertIn("don't fit", ran.stderr)
            self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
