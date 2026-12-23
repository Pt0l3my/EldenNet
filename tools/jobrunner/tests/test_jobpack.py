"""Jobpack format 1 as 1.3 reads it: the description (D.2), the "*" server (C.2), each run's item position (the review's
item 8), JSON Lines (item 13) and images described in results (item 15)."""
import base64
import json
import unittest

from _harness import Home, jr

CFG = None


def cfg():
    global CFG
    if CFG is None:
        CFG = jr.settings_check({})
    return CFG


def where(name):
    if name in ("writer", "judge", "seer"):
        return {"writer": "127.0.0.1:1236", "judge": "127.0.0.1:1237", "seer": "127.0.0.1:1238"}[name], \
            name == "seer"
    raise jr.Bad("its server %s is not a name set in Settings" % name)


STAR = [("127.0.0.1:1236", False, "writer"), ("127.0.0.1:1238", True, "seer")]


def parse(obj_or_text, fname="probes.jobpack.json", star=None):
    raw = obj_or_text if isinstance(obj_or_text, bytes) else (
        obj_or_text.encode("utf-8") if isinstance(obj_or_text, str) else json.dumps(obj_or_text).encode())
    return jr.parse_jobpack(raw, fname, cfg(), where, (lambda: star) if star is not None else None)


IMG = "data:image/png;base64," + base64.b64encode(jr.check_image()).decode()


class Format(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_description(self):
        head, runs, _ = parse({"name": "p", "server": "writer", "description": "Line one.\nLine two.",
                               "items": [{"id": "a", "prompt": "x"}]})
        self.assertEqual(head["description"], "Line one.\nLine two.")
        for bad in ("", "  ", "x" * 601, "tab\there", "bell\x07", 5):
            with self.subTest(bad=bad):
                with self.assertRaises(jr.Bad):
                    parse({"name": "p", "server": "writer", "description": bad, "items": [{"id": "a", "prompt": "x"}]})
        head, _, _ = parse({"name": "p", "server": "writer", "description": "y" * 600, "items": [{"id": "a", "prompt": "x"}]})
        self.assertEqual(len(head["description"]), 600)

    def test_item8_a_refused_duplicate_has_its_own_place(self):
        _, runs, _ = parse({"name": "p", "server": "writer", "items": [
            {"id": "a", "prompt": "x"}, {"id": "a", "prompt": "y"}, {"id": "bad id!", "prompt": "z"},
            {"id": "item-3", "prompt": "w"}]})
        self.assertEqual([(r["item"], r["id"], r["state"]) for r in runs],
                         [(1, "a", "queued"), (2, "a", "failed"), (3, "item-3", "failed"), (4, "item-3", "queued")])
        self.assertEqual(len({(r["item"], r["server"], r["run"]) for r in runs}), 4)

    def test_item13_json_lines(self):
        line = json.dumps({"id": "a", "prompt": "one\u2028two\u0085three"}, ensure_ascii=False)
        _, runs, _ = parse('{"format": "jobpack/1", "server": "writer"}\n' + line + "\r\n", "x.jsonl")
        self.assertEqual([r["state"] for r in runs], ["queued"])
        self.assertEqual(runs[0]["messages"][0]["content"], "one\u2028two\u0085three")
        head, runs, _ = parse('{"id": "solo", "server": "judge", "prompt": "hi"}\n', "solo.jsonl")
        self.assertEqual((head["name"], [r["id"] for r in runs], runs[0]["server"]), ("solo", ["solo"], "judge"))
        head, runs, _ = parse('{"name": "nohead", "server": "seer"}\n{"id": "a", "prompt": "x"}\n{"id": "b", "prompt": "y"}',
                              "n.jsonl")
        self.assertEqual((head["name"], [r["server"] for r in runs]), ("nohead", ["seer", "seer"]))

    def test_the_name_drops_jobpack_from_the_file(self):
        head, _, _ = parse({"server": "writer", "items": [{"id": "a", "prompt": "x"}]}, "c14-probes.jobpack.json")
        self.assertEqual(head["name"], "c14-probes")
        self.assertTrue(jr.job_title("c14-probes.jobpack.json", 0).startswith("c14-probes "))

    def test_star_one_run_per_server_up_and_item(self):
        _, runs, _ = parse({"name": "p", "server": "*", "items": [
            {"id": "a", "prompt": "x", "repeat": 2}, {"id": "b", "server": "judge", "prompt": "y"},
            {"id": "img", "messages": [{"role": "user", "content": [{"type": "text", "text": "what"},
                                                                    {"type": "image_url", "image_url": {"url": IMG}}]}]}]},
            star=STAR)
        self.assertEqual([(r["id"], r["server"], r["run"]) for r in runs],
                         [("a", "writer", 1), ("a", "writer", 2), ("a", "seer", 1), ("a", "seer", 2),
                          ("b", "judge", 1), ("img", "seer", 1)])           # an image goes to vision servers only
        self.assertTrue(all(r["star"] for r in runs if r["id"] != "b"))
        _, runs, _ = parse({"name": "p", "server": "*", "items": [{"id": "a", "prompt": "x"}]}, star=[])
        # 1.5: no server up waits for one, saying so (1.4 refused it: "no server is up")
        self.assertEqual((runs[0]["state"], runs[0]["key"], runs[0]["hold"], runs[0]["want"]),
                         ("queued", None, "no text server is up", "chat"))
        _, runs, _ = parse({"name": "p", "server": "*", "items": [{"id": "i", "messages": [{"role": "user", "content": [
            {"type": "image_url", "image_url": {"url": IMG}}]}]}]}, star=[STAR[0]])
        self.assertEqual(runs[0]["error"], "no server that is up takes images")

    def test_item15_images_are_described_in_results(self):
        _, runs, _ = parse({"name": "p", "server": "seer", "items": [{"id": "i", "repeat": 3, "messages": [
            {"role": "user", "content": [{"type": "text", "text": "what"}, {"type": "image_url", "image_url": {"url": IMG}}]}]}]})
        R = jr.Runner.__new__(jr.Runner)
        cache = {}
        lines = [jr.Runner.result_line(R, dict(r, res={"reply": "ok"}, state="done"), True, cache) for r in runs]
        part = lines[0]["messages"][0]["content"][1]
        self.assertEqual(part["image_url"]["image"], "png")
        self.assertEqual(part["image_url"]["bytes"], len(jr.check_image()))
        self.assertEqual(len(part["image_url"]["sha256"]), 64)
        self.assertNotIn("base64", json.dumps(lines))
        self.assertEqual(len(cache), 1)                       # the three runs' messages described once
        self.assertEqual(lines[0]["item"], 1)

    def test_the_check_jobpack_is_a_jobpack(self):
        raw = jr.jbytes(jr.check_jobpack("now"))
        head, runs, _ = jr.parse_jobpack(raw, "server-check.jobpack.json", cfg(), where, lambda: STAR)
        self.assertTrue(jr._is_check(head, runs))
        self.assertEqual(sorted({r["id"] for r in runs if r["server"] == "seer"}),
                         ["greeting", "json", "long", "reasoning", "vision"])
        self.assertNotIn("vision", {r["id"] for r in runs if r["server"] == "writer"})


if __name__ == "__main__":
    unittest.main()
