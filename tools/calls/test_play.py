"""Tests for tools/calls/play.py, on lines of our own invention.

  python3 -I tools/calls/test_play.py
"""
import contextlib
import io
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import play  # noqa: E402

START = """ELDENNET boot pid=7 dll=eldennet.dll version=9.9.9-play.9 t=0
ELDENNET gate result=passed game=3.14.15.0 ms=2 t=2
"""
PLAYED = START + """ELDENNET first_reading state=running ms=50 t=600
ELDENNET group name=flags state=ok t=900
ELDENNET change what=phase to=in_world t=14000
ELDENNET change what=gate_opened to=open t=19000
ELDENNET key what=nobody who=none row=4100 model=41 dm=25 t=20000
ELDENNET key what=nobody who=none row=4100 model=41 dm=25 t=21000
ELDENNET key what=talk_rest who=wren t=22000
[2026-03-09 01:02:05.040] ELDENNET key what=opened who=wren t=25000
ELDENNET key what=again who=own row=70100 model=7 dm=20 t=26000
ELDENNET commit kind=player_said conv=1 chars=12 t=29000
ELDENNET llm what=failed error=Auth id=5 t=29500
ELDENNET commit kind=player_said conv=1 chars=9 t=33000
ELDENNET commit kind=npc_said conv=1 reply=2 page=0 chars=60 t=34000
ELDENNET commit kind=npc_page conv=1 reply=2 page=1 chars=60 t=37000
ELDENNET readings good=990 torn=8 held=3 lost=2 no_slot=0 unread=0 flags=100 flags_short=1 t=79000
"""


def answer(text, i=-1):
    return "\n".join(play.answer(play.runs(text)[i]))


class PlayTest(unittest.TestCase):
    def test_a_run_begins_at_its_boot_line_and_another_form_is_passed_over(self):
        runs = play.runs(START + "a line of someone else's\nELDENNET broken line here\n" + PLAYED)
        self.assertEqual([len(r) for r in runs], [2, 17])
        self.assertEqual(runs[1][0], ("boot", {"pid": "7", "dll": "eldennet.dll", "version": "9.9.9-play.9"}, 0))

    def test_a_talk_that_worked_and_what_stood_in_its_way_before(self):
        a = answer(PLAYED)
        self.assertIn("The world was there after 14.0 s.", a)
        self.assertIn("Talk was let through from 19.0 s.", a)
        self.assertIn("The talk key, 2 times from 20.0 s: nobody we know was near (row 4100, model 41, 2.5 m).", a)
        self.assertIn("The talk key, 1 time from 22.0 s: less than 3 s after the game's own talk (wren).", a)
        self.assertIn("The talk key, 1 time from 25.0 s: the box opened (wren).", a)
        self.assertIn("The talk key, 1 time from 26.0 s: the box opened again (one the player wrote, "
                      "row 70100, model 7, 2.0 m).", a)
        self.assertIn("The player wrote 2 lines, and 1 answer came.", a)
        self.assertIn("Calls that failed: 1 Auth.", a)
        self.assertIn("Readings: 990 good of 1000 (99.0 %), 8 torn, 2 lost, 3 held.", a)

    def test_one_recorded_as_silent_and_heard_all_the_same(self):
        self.assertIn("Recorded as having no line of the game's own, and heard with one: row 48100, 48101.",
                      answer(PLAYED + "ELDENNET not_silent row=48100 t=30000\nELDENNET not_silent row=48101 t=31000\n"))
        self.assertNotIn("Recorded as having no line", answer(PLAYED))

    def test_the_reader_that_never_began(self):
        a = answer(START + "ELDENNET first_reading state=inert why=phase_a t=600\n")
        self.assertIn("The reader never began: inert (phase_a).", a)
        self.assertIn("No world was reached", a)

    def test_talk_never_let_through_names_the_gate_the_parts_and_what_it_waits_for(self):
        a = answer(START + "ELDENNET group name=flags state=tripped t=900\n"
                   "ELDENNET group name=combat state=tripped t=900\n"
                   "ELDENNET change what=phase to=in_world t=14000\n"
                   "ELDENNET status phase=in_world level=L3 gate=0 why=unread t=20000\n"
                   "ELDENNET waits_long over=0 t=44000\nELDENNET waits_for gate=unread t=44000\n"
                   "ELDENNET waits_for group=flags state=tripped t=44000\n")
        self.assertIn("Talk was never let through: unread.", a)
        self.assertIn("were not read: flags (tripped).", a)  # combat is none of the seven a talk needs
        self.assertIn("It ended still waiting for the gate (unread), flags.", a)

    def test_the_story_counts_what_repeats_and_the_command_line_reads_a_folder(self):
        with tempfile.TemporaryDirectory() as d:
            (pathlib.Path(d) / "eldennet.log").write_text(START + PLAYED, encoding="utf-8")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(play.main([d, "--last"]), 0)
        text = out.getvalue()
        self.assertIn("Run 2 of 2: EldenNet 9.9.9-play.9, the game's build 3.14.15.0, 79.0 s long", text)
        self.assertNotIn("Run 1 of 2", text)
        self.assertIn("key what=nobody who=none row=4100 model=41 dm=25  (2 times)", text)
        self.assertNotIn("pid=7", text)


if __name__ == "__main__":
    unittest.main()
