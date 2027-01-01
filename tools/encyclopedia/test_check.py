#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests of check.py: the shipped records pass, and each kind of fault is found on a small invented library."""
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check  # noqa: E402

LIBRARY = """schema = 1
[[entry]]
id = "lore.places.a.mill"
when = ["true"]
spoiler = 0
text = "A mill stands by the river."
  [[entry.part]]
  id = "fire"
  spoiler = 1
  when = ["flag('mill_burnt')"]
  text = "The mill has burnt down."
[[entry]]
id = "lore.places.a.far_mill"
when = ["runes >= 2 && reached('coast')"]
spoiler = 2
text = "Another mill stands on the coast."
"""
RECORDS = """schema = 1
themes = ["craft", "travel"]
[[record]]
id = "place.mill"
kind = "place"
title = "The mill"
themes = ["craft"]
regions = ["coast"]
entries = ["lore.places.a.mill"]
see = ["place.far_mill"]
opens = "part"
[[record]]
id = "place.far_mill"
kind = "place"
title = "The far mill"
themes = ["craft", "travel"]
entries = ["lore.places.a.far_mill"]
see = ["place.mill"]
opens = "shut"
"""


class Check(unittest.TestCase):
    def run_on(self, records=RECORDS, library=LIBRARY, aliases="schema = 1\n"):
        with tempfile.TemporaryDirectory() as folder:
            content = pathlib.Path(folder)
            (content / "knowledge" / "lore").mkdir(parents=True)
            (content / "encyclopedia").mkdir()
            (content / "knowledge" / "lore" / "a.toml").write_text(library, "utf-8")
            (content / "knowledge" / "aliases.toml").write_text(aliases, "utf-8")
            (content / "personas").mkdir()
            (content / "personas" / "miller.toml").write_text('[public]\nsummary = "A miller."\n', "utf-8")
            (content / "regions.toml").write_text('[[region]]\nkey = "coast"\n', "utf-8")
            (content / "encyclopedia" / "place.toml").write_text(records, "utf-8")
            faults, counts, wrong = check.check(content)
            if wrong:
                check.write_opens(content / "encyclopedia" / "place.toml", wrong)
                self.assertEqual(check.check(content)[2], {})
            return faults, counts

    def found(self, old, new, says, count=1):
        self.assertEqual(RECORDS.count(old), count, old)
        faults, _ = self.run_on(RECORDS.replace(old, new))
        self.assertTrue(any(says in f for f in faults), faults)

    def test_shipped(self):
        faults, _, _ = check.check(pathlib.Path(__file__).resolve().parents[2] / "content" / "eldenring")
        self.assertEqual(faults, [])

    def test_small_book_is_sound(self):
        faults, counts = self.run_on()
        self.assertEqual(faults, [])
        self.assertIn("texts: 1 open, 2 locked (1 by place, 1 by event)", counts)

    def test_faults(self):
        self.found('see = ["place.mill"]', 'see = ["place.mill", "place.far_mill"]', "itself or no record")
        self.found('see = ["place.mill"]\n', "see = []\n", "does not come back")
        self.found('see = ["place.mill"]\n', "", "no cross-reference")
        self.found('title = "The far mill"', 'title = "the mill"', "used twice")
        self.found('themes = ["craft", "travel"]\nentries', 'themes = ["war"]\nentries', "all from the list")
        self.found('regions = ["coast"]', 'regions = ["moon"]', "unknown region")
        self.found('opens = "part"', 'opens = "start"', "the texts say part")
        self.found('entries = ["lore.places.a.far_mill"]', 'entries = ["lore.places.a.mill"]', "more than one record")
        self.found('entries = ["lore.places.a.far_mill"]\n', "", "stands in no record")
        self.found('kind = "place"\ntitle = "The mill"', 'kind = "beast"\ntitle = "The mill"', "not one of the nine")
        self.found('kind = "place"\ntitle = "The mill"', 'kind = "beast"\ntitle = "The mill"',
                   "it stands in place.toml")
        self.found('opens = "shut"\n', 'opens = "shut"\ncolour = "red"\n', "unknown field colour")

    def test_the_list_fits_a_frame(self):
        notes = "".join(f'  [[record.note]]\n  id = "n{n}"\n  text = "{"grain " * 116}"\n' for n in range(8))
        ring = [f'[[record]]\nid = "place.barn_{n}"\nkind = "place"\ntitle = "Barn {n}"\nthemes = ["craft"]\n'
                f'see = ["place.barn_{(n + 1) % 41}", "place.barn_{(n - 1) % 41}"]\nopens = "start"\n{notes}'
                for n in range(41)]
        faults, counts = self.run_on(RECORDS + "".join(ring))
        self.assertEqual(faults[:-1], ["place.toml is larger than 64 KB"])
        self.assertIn("a view takes 256 in one frame", faults[-1])
        self.assertIn("the list at most 22", counts)

    def test_the_list_holds_a_line_in_one_form(self):
        forms = {"text": "Short.", "version": [{"text": "A longer form of it.", "tales": ["And a tale."]}],
                 "part": [{"text": "Another line."}, {"version": [{"text": "One that comes later."}]}, {}]}
        self.assertEqual(check.words(forms), ["A longer form of it. And a tale.", "Another line.", "One that comes later."])
        record = {"title": "The mill", "themes": ["craft"], "regions": ["coast", "nameless"], "entries": ["a"]}
        sizes = [check.list_size([record], {"a": {"text": t}}, {}, {"coast": name, "nameless": ""})
                 for t, name in (("Grain.", "The coast"), ("Grain, and more.", "The coast"), ("Grain.", "The long coast"))]
        self.assertEqual(sizes[1] - sizes[0], 10)
        self.assertEqual(sizes[2] - sizes[0], 2 * 5)  # a region's name is in a row twice, as its filter and in words

    def test_notes(self):
        note = 'opens = "shut"\n  [[record.note]]\n  id = "flour"\n  text = "Its flour was grey."\n'
        faults, _ = self.run_on(RECORDS.replace('opens = "shut"\n', note))
        self.assertEqual([f for f in faults if "the texts say part" not in f], [])
        self.found('opens = "shut"\n', note + "  spoiler = 2\n", "neither a place nor an event opens it")
        self.found('opens = "shut"\n', note + '  item = { list = "herbs", id = 7 }\n', "one of the game's five lists")

    def test_names_typed_in_a_hurry(self):
        records = RECORDS.replace('title = "The far mill"', 'title = "The Millbrook and the Harvest"')
        library = LIBRARY.replace('when = ["true"]\nspoiler = 0\n', 'when = ["true"]\nspoiler = 0\ntopics = ["ossiel"]\n')
        said = 'schema = 1\nnames = ["millbrook", "ossiel"]\nordinary = ["harvest home"]\n'
        self.assertEqual(self.run_on(records, library, said)[0], [])
        self.assertEqual(self.run_on(records, library)[0], [])  # no names: no line is read so
        self.assertIn("aliases.toml: names: ossiel is no word of a topic, an alias or a title",
                      self.run_on(records, LIBRARY, said)[0])
        self.assertIn("aliases.toml: harvest stands in a title, and in neither names nor ordinary",
                      self.run_on(records, library, said.replace("harvest ", ""))[0])

    def test_profiles(self):
        who = 'opens = "shut"\n  [[record.profile]]\n  id = "miller"\n'
        self.found('opens = "shut"\n', who, "the texts say part")
        late = who + "  spoiler = 2\n  when = [\"reached('coast')\"]\n"
        faults, _ = self.run_on(RECORDS.replace('opens = "shut"\n', late))
        self.assertEqual(faults, [])
        self.found('opens = "shut"\n', who.replace("miller", "baker"), "no such file has a public summary")
        self.found('opens = "shut"\n', who + '  [[record.profile]]\n  id = "miller"\n', "more than one record")


if __name__ == "__main__":
    unittest.main()
