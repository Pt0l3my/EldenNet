#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests of check.py, on made-up rows, then on the shipped files. Run: python3 -I tools/bindings/test_check.py"""
import importlib.util
import pathlib
import unittest

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("bindings_check", HERE / "check.py")
c = importlib.util.module_from_spec(spec)
spec.loader.exec_module(c)


def name(number, *rows):
    return {"nameId": number, "rows": [[row, 0, 0, places] for row, places in rows]}


def at(talk, map_id=60420000):
    return [map_id, 1, talk, 0]


class Check(unittest.TestCase):
    CENSUS = {"names": [
        name(100, (1, [at(500006000)]), (2, [at(0)]), (3, [])),
        name(101, (4, [at(500016000)])),
        name(200, (5, [at(600006000)])),
        name(300, (6, [at(700006100, 61440000)])),
    ]}

    def run_on(self, bound, left):
        return c.check(bound, left, c.talking(self.CENSUS))

    def test_a_body_under_another_name_number_is_found_by_its_talk_group(self):
        faults, nobody, known = self.run_on({1: "ann"}, {})
        self.assertEqual(known, 1)
        self.assertEqual(len(faults), 1)
        self.assertIn("row 4 (name number 101, on 60420000) can talk and is likely ann", faults[0])
        self.assertEqual([n[0] for n in nobody], [5, 6])

    def test_one_that_cannot_talk_or_is_placed_nowhere_is_no_fault(self):
        self.assertEqual(self.run_on({1: "ann", 4: "ann"}, {})[0], [])

    def test_left_out_with_a_reason(self):
        self.assertEqual(self.run_on({1: "ann"}, {4: "ann"})[0], [])
        self.assertIn("left out as bob, whose it is not", self.run_on({1: "ann"}, {4: "bob"})[0][0])
        self.assertIn("bound to ann and left out as well", self.run_on({1: "ann", 4: "ann"}, {4: "ann"})[0][0])
        self.assertIn("no body of that row can talk", self.run_on({1: "ann", 4: "ann"}, {2: "ann"})[0][0])

    def test_a_range_of_a_silent_kind_holds_somebody(self):
        nobody = self.run_on({1: "ann"}, {})[1]
        faults, rest, kinds = c.of_kinds([(5, 5, "a pedlar"), (10, 20, "a troll")], nobody)
        self.assertEqual(faults, ["no body that can talk stands in 10 to 20, where a troll should be"])
        self.assertEqual(([n[0] for n in rest], kinds), ([6], 1))

    def test_a_row_of_nobody_has_its_reason(self):
        nobody = self.run_on({1: "ann"}, {})[1]
        self.assertEqual(c.unexplained({5, 6}, nobody), [])
        self.assertIn("row 6 (name number 300, on 61440000) can talk and is nobody we know",
                      c.unexplained({5}, nobody)[0])
        self.assertEqual(c.unexplained({5, 6, 7}, nobody), ["row 7 is said to be nobody's, and is not left over"])

    def test_a_row_with_a_voice_is_on_the_list_of_those_whom_no_card_silences(self):
        unnamed = {"rows": [{"npcParamId": 8, "talkId": 700026000, "model": 0},
                            {"npcParamId": 9, "talkId": 700026000, "model": 1000}]}
        voices = c.human_voices(self.CENSUS, unnamed)
        self.assertEqual(voices, {1, 4, 5, 6, 8})  # the second row has no talk, the third no place, 9 no human body
        self.assertEqual(c.unheld({1: "ann", 4: "ann"}, {5, 6, 8}, voices), [])
        faults = c.unheld({1: "ann", 4: "ann"}, {2, 4, 5, 6}, voices)
        self.assertEqual(len(faults), 3)
        self.assertIn("row 8 has a talk of the game's own and is bound to nobody", faults[0])
        self.assertIn("row 2 is in types.toml's list of those with a voice, and has none or is bound", faults[1])
        self.assertIn("row 4 is in types.toml's list", faults[2])

    def test_a_row_is_its_persons_at_the_stage_whose_step_brings_the_body_out(self):
        stages = [("first", "true"), ("hut", "passed('ann.at_hut')"), ("mill", "flag('ann.at_mill') || flag('ann.late')")]
        ann = lambda **rows: {"ann": (stages, {int(k[1:]): v for k, v in rows.items()})}
        says = lambda *bodies: [{"id": "ann", "bodies": list(bodies)}]
        mill = {"row": 1, "by": ["ann.at_mill", "ann.late"]}
        self.assertEqual(c.out_of_reach(ann(r1=(None, None)), says(mill)), [])
        self.assertEqual(c.out_of_reach(ann(r1=("mill", None)), says(mill)), [])
        self.assertEqual(c.out_of_reach(ann(r1=(None, "mill")), says(mill)),
                         ["row 1 is brought out by %s, and is not ann's at the stage mill" % s for s in mill["by"]])
        # A stage put in later: the row ended where the road once did.
        self.assertEqual(len(c.out_of_reach(ann(r1=("hut", "mill")), says(mill))), 2)
        excuse = [{"row": 1, "not_at": s, "why": "she stands elsewhere"} for s in mill["by"]]
        self.assertEqual(c.out_of_reach(ann(r1=("hut", "mill")), says(mill, *excuse)), [])
        self.assertIn("is said not to be ann's", c.out_of_reach(ann(r1=(None, None)), says(mill, excuse[0]))[0])
        self.assertIn("no stage reads the step ann.gone",
                      c.out_of_reach(ann(r1=(None, None)), says({"row": 1, "by": ["ann.gone"]}))[0])
        self.assertIn("doesn't say what brings it out", c.out_of_reach(ann(r1=("hut", None)), [])[0])
        self.assertEqual(c.out_of_reach(ann(r1=("hut", None)), says({"row": 1, "why": "a fight"})), [])
        self.assertIn("not bound to them", c.out_of_reach(ann(r1=(None, None)), says({"row": 2, "why": "a fight"}))[0])
        self.assertIn("no bound persona", c.out_of_reach({}, says(mill))[0])

    def test_the_shipped_files(self):
        self.assertEqual(c.main([]), 0)


if __name__ == "__main__":
    unittest.main()
