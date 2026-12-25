#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tools/pages/test_build.py: the pages with the game closed (tools/pages/build.py's off_game), on invented pages.

    python3 -I tools/pages/test_build.py

What off_game.toml leaves out goes with everything that hung on it, its words stand in the pages' places, and a line of
it that no longer fits the pages fails, naming it. Standard library only.
"""
import copy
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build  # noqa: E402

PAGES = {
    "categories": [{"id": "home", "name": "Home", "pages": ["home"]},
                   {"id": "shed", "name": "Shed", "pages": ["shed.oil"]},
                   {"id": "tower", "name": "Tower", "pages": ["tower.lamp", "tower.stairs"]}],
    "topics": [{"id": "lamp"}, {"id": "oil"}, {"id": "wind"}, {"id": "wick"}, {"id": "nights"}],
    "commands": ["lamp.light", "lamp.trim", "oil.pour"],
    "slow_commands": ["oil.pour"],
    "scope": {"label": "Night", "topic": "nights"},
    "quick": [{"id": "dim", "topic": "lamp", "command": "lamp.trim"}],
    "pages": [
        {"id": "home", "category": "home", "name": "Home", "description": "The tower now.",
         "help": {"purpose": "See the tower.", "steps": ["Look up.", "Light the lamp."]}, "related": ["shed.oil"],
         "actions": [{"id": "light", "command": "lamp.light"}, {"id": "trim", "command": "lamp.trim"}],
         "sections": [{"id": "lamp", "blocks": [{"topic": "lamp"}]}, {"id": "wind", "blocks": [{"topic": "wind"}]}]},
        {"id": "shed.oil", "category": "shed", "name": "Oil", "description": "The oil.",
         "sections": [{"id": "oil", "blocks": [{"topic": "oil"}], "actions": [{"id": "p", "command": "oil.pour"}]}]},
        {"id": "tower.lamp", "category": "tower", "name": "Lamp", "description": "The lamp.",
         "flow": {"topic": "lamp", "optional": ["b", "c"]},
         "tabs": [{"id": "a", "sections": [{"id": "one", "blocks": [{"topic": "wick"}, {"topic": "lamp"}]}]},
                  {"id": "b", "sections": [{"id": "two", "blocks": [{"topic": "lamp"}]}]},
                  {"id": "c", "sections": [{"id": "three", "blocks": [{"topic": "lamp"}]}]}]},
        {"id": "tower.stairs", "category": "tower", "name": "Stairs", "description": "The stairs.",
         "sections": [{"id": "steps", "description": "Mind them.", "blocks": [{"topic": "nights"}]}]},
    ],
}
SETTINGS = [{"key": "lamp.height", "home": "tower.lamp"}, {"key": "hidden"}]
LEAVE = '[leave]\npages = ["shed.oil"]\n'


def closed(text, settings=SETTINGS):
    return build.off_game(copy.deepcopy(PAGES), settings, text)


class OffGame(unittest.TestCase):
    def test_a_page_goes_with_all_that_hung_on_it(self):
        out = closed(LEAVE)
        self.assertEqual([p["id"] for p in out["pages"]], ["home", "tower.lamp", "tower.stairs"])
        self.assertEqual([c["id"] for c in out["categories"]], ["home", "tower"])
        self.assertEqual(out["pages"][0]["related"], [])
        self.assertEqual([t["id"] for t in out["topics"]], ["lamp", "wind", "wick", "nights"])
        self.assertEqual(out["commands"], ["lamp.light", "lamp.trim"])
        self.assertNotIn("slow_commands", out)

    def test_parts_of_a_page(self):
        out = closed('[leave]\nquick = ["dim"]\nactions = ["home/trim"]\ntabs = ["tower.lamp/b"]\n'
                     'sections = ["home/wind"]\nblocks = ["tower.lamp/one/wick"]\n')
        home, lamp = out["pages"][0], out["pages"][2]
        self.assertNotIn("quick", out)
        self.assertEqual([a["id"] for a in home["actions"]], ["light"])
        self.assertEqual([s["id"] for s in home["sections"]], ["lamp"])
        self.assertEqual([t["id"] for t in lamp["tabs"]], ["a", "c"])
        self.assertEqual(lamp["flow"]["optional"], ["c"])
        self.assertEqual(lamp["tabs"][0]["sections"][0]["blocks"], [{"topic": "lamp"}])
        self.assertEqual([t["id"] for t in out["topics"]], ["lamp", "oil", "nights"])
        self.assertEqual(out["commands"], ["lamp.light", "oil.pour"])

    def test_words_notes_and_what_is_only_here(self):
        out = closed('[note]\ntext = "Later."\npages = ["tower.stairs"]\n[scope]\nlabel = "Keeper"\n'
                     '[[topic]]\nid = "keepers"\n[[section]]\npage = "home"\nafter = "lamp"\nid = "keepers"\n'
                     'blocks = [{ topic = "keepers" }]\n'
                     '[[say]]\nfrom = "The tower now."\nto = "The tower asleep."\n[[say]]\nfrom = "Light the lamp."\nto = ""\n')
        home, stairs = out["pages"][0], out["pages"][3]
        self.assertEqual(home["description"], "The tower asleep.")
        self.assertEqual(home["help"]["steps"], ["Look up."])
        self.assertEqual([s["id"] for s in home["sections"]], ["lamp", "keepers", "wind"])
        self.assertEqual(stairs["description"], "The stairs. Later.")
        self.assertEqual(out["scope"], {"label": "Keeper", "topic": "nights"})
        self.assertEqual(out["topics"][-1], {"id": "keepers"})

    def test_a_page_that_is_only_here(self):
        page = ('[[page]]\nafter = "tower.lamp"\nid = "tower.well"\ncategory = "tower"\nname = "Well"\n'
                'description = "The well."\nsections = [{ id = "well", blocks = [{ topic = "well" }], '
                'actions = [{ id = "d", command = "well.draw" }] }]\n[[topic]]\nid = "well"\n')
        out = closed(page + '[commands]\nnames = ["well.draw"]\nsensitive = ["well.draw"]\n')
        self.assertEqual([p["id"] for p in out["pages"]], ["home", "shed.oil", "tower.lamp", "tower.well", "tower.stairs"])
        self.assertEqual(out["categories"][2]["pages"], ["tower.lamp", "tower.well", "tower.stairs"])
        self.assertNotIn("after", out["pages"][3])
        self.assertEqual(out["topics"][-1], {"id": "well"})
        self.assertEqual(out["commands"], PAGES["commands"] + ["well.draw"])
        self.assertEqual(out["sensitive_commands"], ["well.draw"])
        for text, words in (
                (page.replace('after = "tower.lamp"', 'after = "home"'), "tower has no page home to stand after"),
                (page.replace('category = "tower"', 'category = "cellar"'), "cellar has no page tower.lamp"),
                (page.replace("tower.well", "shed.oil"), "page shed.oil is there already"),
                (LEAVE + page.replace("tower.well", "shed.oil"), "page shed.oil is there already"),
                (page.replace("The well.", "x" * 161), "page tower.well's description is over 160"),
                (page.replace('name = "Well"', 'title = "Well"'), "title"),
                (page + '[commands]\nnames = ["well.fill"]\n', "the command well.fill is the game's own, or nothing"),
                (page + '[commands]\nnames = ["lamp.light"]\n', "the command lamp.light is the game's own"),
                (page + '[commands]\nnames = ["well.draw"]\nsensitive = ["lamp.trim"]\n', "lamp.trim is no command of")):
            with self.subTest(words), self.assertRaises(build.SourceError) as e:
                closed(text)
            self.assertIn(words, str(e.exception))

    def test_no_more_commands_than_graceui_takes(self):
        def well(count):
            names = ["well.draw%d" % i for i in range(count)]
            actions = ", ".join('{ id = "d%d", command = "%s" }' % (i, n) for i, n in enumerate(names))
            return ('[[page]]\nafter = "tower.lamp"\nid = "tower.well"\ncategory = "tower"\nname = "Well"\n'
                    'description = "The well."\nsections = [{ id = "well", actions = [%s] }]\n'
                    '[commands]\nnames = %s\nsensitive = %s\n' % (actions, names, names)).replace("'", '"')
        self.assertEqual(len(closed(well(16))["sensitive_commands"]), 16)
        for count, words in ((17, "off_game: 17 sensitive_commands, and GraceUI takes 16"),
                             (62, "off_game: 65 commands, and GraceUI takes 64")):
            with self.subTest(count), self.assertRaises(build.SourceError) as e:
                closed(well(count))
            self.assertIn(words, str(e.exception))

    def test_a_line_that_no_longer_fits_fails(self):
        for text, words in (
                ('[leave]\npages = ["cellar"]\n', "the space has no cellar"),
                ('[leave]\nquick = ["bright"]\n', "quick has no bright"),
                ('[leave]\nactions = ["home/pour"]\n', "home has no action pour"),
                ('[leave]\nactions = ["cellar/pour"]\n', "there is no page cellar"),
                ('[leave]\nactions = ["home"]\n', "action home has not 2 parts"),
                ('[leave]\ntabs = ["tower.lamp/z"]\n', "tower.lamp has no z"),
                ('[leave]\nsections = ["home/oil"]\n', "home has no section oil"),
                ('[leave]\nsections = ["tower.stairs/steps"]\n', "keeps a list of sections with none in it"),
                ('[leave]\nblocks = ["home/lamp/oil"]\n', "home has no block lamp/oil"),
                ('[leave]\nblocks = ["home/lamp/lamp"]\n', "home/lamp keeps no block"),
                ('[leave]\nwords = ["x"]\n', "words"),
                ('[note]\ntext = "x"\npages = ["cellar"]\n', "there is no page cellar"),
                ('[note]\ntext = "' + "x" * 150 + '"\npages = ["home"]\n', "home's description with the note is over 160"),
                ('[[section]]\npage = "home"\nafter = "oil"\nid = "x"\n', "there is no section home/oil"),
                ('[[say]]\nfrom = "Never said."\nto = "x"\n', "no page says: Never said."),
                ('[[say]]\nfrom = "Look up."\nto = "a"\n[[say]]\nfrom = "Look up."\nto = "b"\n', "said twice: Look up."),
                (LEAVE + '[[say]]\nfrom = "Look up."\nto = "Go to Shed › Oil."\n', "Shed › Oil is left out"),
                ('[leave]\npages = ["tower.lamp"]\n', "settings live on pages left out: tower.lamp")):
            with self.subTest(words), self.assertRaises(build.SourceError) as e:
                closed(text)
            self.assertIn(words, str(e.exception))

    def test_the_game_s_pages_are_not_touched(self):
        pages = copy.deepcopy(PAGES)
        build.off_game(pages, SETTINGS, LEAVE + 'actions = ["home/trim"]\n')
        self.assertEqual(pages, PAGES)


if __name__ == "__main__":
    unittest.main()
