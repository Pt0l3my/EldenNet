"""Tests for tools/calls/play.py, on lines of our own invention.

  python3 -I tools/calls/test_play.py
"""
import contextlib
import io
import lzma
import pathlib
import re
import struct
import sys
import tempfile
import unittest
import zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import calls  # noqa: E402
import packed  # noqa: E402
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


def packed_as_eldennet_does(files):
    """A `.7z` in the one form src/en-logs/src/archive.cpp writes: one LZMA stream, the pictures behind it as they are,
    and a plain header last."""
    def number(n):
        if n < 0x80:
            return bytes([n])
        return b"\xff" + struct.pack("<Q", n)

    lzma1 = {"id": lzma.FILTER_LZMA1, "dict_size": 1 << 16, "lc": 3, "lp": 0, "pb": 2}
    pack = lzma.LZMACompressor(lzma.FORMAT_RAW, filters=[lzma1])
    logs = [t for n, t in files.items() if t and not n.endswith(".jpg")]
    pictures = [t for n, t in files.items() if t and n.endswith(".jpg")]
    held = [of for of in (logs, pictures) if of]
    parts = len(held)
    streams = ([pack.compress(b"".join(logs)) + pack.flush()] if logs else []) + ([b"".join(pictures)] if pictures else [])
    head = bytes([1, 4, 6, 0, parts, 9]) + b"".join(number(len(s)) for s in streams) + bytes([0, 7, 11, parts, 0])
    if logs:
        head += bytes([1, 0x23, 3, 1, 1, 5, 93]) + struct.pack("<I", 1 << 16)
    if pictures:
        head += bytes([1, 1, 0])
    head += bytes([12]) + b"".join(number(sum(map(len, of))) for of in held)
    head += bytes([0, 8, 13]) + b"".join(number(len(of)) for of in held)
    if len(logs) + len(pictures) > parts:
        head += bytes([9]) + b"".join(number(len(t)) for of in held for t in of[:-1])
    head += bytes([10, 1]) + b"".join(struct.pack("<I", zlib.crc32(t)) for t in logs + pictures) + bytes([0, 0, 5])
    names = b"\0" + "".join(n + "\0" for n in files).encode("utf-16-le")
    head += number(len(files)) + bytes([17]) + number(len(names)) + names
    if (none := len(files) - len(logs) - len(pictures)) != 0:
        bits = bytearray((len(files) + 7) // 8)
        for i, t in enumerate(files.values()):
            bits[i // 8] |= 0 if t else 0x80 >> i % 8
        head += bytes([14]) + number(len(bits)) + bytes(bits)
        head += bytes([15]) + number((none + 7) // 8) + (((1 << none) - 1) << -none % 8).to_bytes((none + 7) // 8, "big")
    head += bytes([0, 0])
    first = struct.pack("<QQI", sum(map(len, streams)), len(head), zlib.crc32(head))
    return packed.SIGNATURE + struct.pack("<I", zlib.crc32(first)) + first + b"".join(streams) + head


class PlayTest(unittest.TestCase):
    def test_the_archive_that_a_test_lists_end_makes_has_its_pictures_as_they_are(self):
        # F7 past a list's last step: the logs in one part, the pictures in another, unpacked (O281).
        logs = {"eldennet.log": (START + PLAYED).encode(), "requests.log": b"", "GraceUI/graceui.log": b"GRACEUI boot\n"}
        pictures = {"pictures/step-1.jpg": bytes(range(256)) * 9, "pictures/step-2.jpg": b"\xff\xd8two"}
        for files in ({**logs, **pictures}, pictures, {"eldennet.log": b"one"}, {"one.jpg": b"\xff\xd8"}):
            self.assertEqual(packed.read_7z(packed_as_eldennet_does(files)), files)
        whole = packed_as_eldennet_does({**logs, **pictures})
        refused = 0
        for i in range(len(whole)):  # a byte of it changed, wherever: refused, or one that no file's bytes hang on
            try:
                self.assertEqual(packed.read_7z(whole[:i] + bytes([whole[i] ^ 0x55]) + whole[i + 1:]), {**logs, **pictures})
            except ValueError:
                refused += 1
        self.assertGreater(refused, len(whole) - 8)

    def test_the_archive_that_pack_all_logs_makes_is_read_as_the_folder_is(self):
        files = {"eldennet.log": (START + PLAYED).encode(), "requests.log": b"", "crashes/crash-1.json": b"{}",
                 "GraceUI/graceui.log": b"GRACEUI boot\n"}
        whole = packed_as_eldennet_does(files)
        self.assertEqual(packed.read_7z(whole), files)
        with tempfile.TemporaryDirectory() as d:
            at = pathlib.Path(d) / "EldenNet-logs.7z"
            at.write_bytes(whole)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(play.main([str(at), "--short"]), 0)
                self.assertEqual(play.main([d]), 1)  # a folder with the archive in it, and no log
            self.assertIn("Crash records: crashes/crash-1.json", out.getvalue())
            self.assertIn("Run 2 of 2: EldenNet 9.9.9-play.9", out.getvalue())
            self.assertIn("no eldennet.log here, but: EldenNet-logs.7z", out.getvalue())
            sent = "[2026-03-09 01:02:03.040] " + '{"request": 17, "purpose": "reply", "body": {}}\n'
            at.write_bytes(packed_as_eldennet_does({"requests.log": sent.encode(), "replies.log": b""}))
            out = io.StringIO()
            self.assertEqual(calls.main([str(at)], out), 0)
            self.assertEqual(out.getvalue().split()[0], "17")
            for i in (9, 20, 40, len(whole) - 3):  # a byte of it changed: refused, never half read
                at.write_bytes(whole[:i] + bytes([whole[i] ^ 0x55]) + whole[i + 1:])
                with contextlib.redirect_stdout(io.StringIO()) as said:
                    self.assertEqual(play.main([str(at)]), 1)
                self.assertIn("can't be read", said.getvalue())
            at.write_bytes(whole[:-5])
            with self.assertRaises(ValueError):
                packed.Logs(at)

    def test_every_word_of_the_talk_key_has_its_sentence(self):
        source = (HERE.parents[1] / "src/en-core/src/conversation/conversation.cpp").read_text(encoding="utf-8")
        written = set(re.findall(r'note_key\("([a-z_]+)"', source))
        self.assertGreater(len(written), 5)
        self.assertEqual(written - set(play.KEYS), set())

    def test_every_way_a_speech_server_can_fail_has_its_words(self):
        source = (HERE.parents[1] / "src/en-voice/src/client.cpp").read_text(encoding="utf-8")
        written = set(re.findall(r'case Fault::\w+: return "([a-z_]+)"', source)) - {"none"}
        self.assertGreater(len(written), 5)
        self.assertEqual(written, set(play.VOICE_FAULTS))

    def test_the_voices(self):
        made = "ELDENNET voice_line took_ms={} length_ms={} letters=40 of=game sample_ms=8000{} t=40000\n"
        failed = "ELDENNET voice_line failed={} status=0 took_ms=13000 letters=40 of=file sample_ms=8000 t=41000\n"
        self.assertNotIn("Voices", answer(PLAYED))
        self.assertIn("Voices: 1 sentence made, in 1.5 s as a rule and 1.5 s at most; a second of speech took 0.5 s to "
                      "make.", answer(PLAYED + made.format(1500, 3000, "")))
        self.assertIn("Voices: 3 sentences made, in 2.0 s as a rule and 6.0 s at most; a second of speech took 0.9 s to "
                      "make; 3 failed (2 the server broke down, 1 no answer in time); 1 asked for once more, 1 of them "
                      "made then.",
                      answer(PLAYED + made.format(1000, 3000, "") + failed.format("server") + failed.format("timed_out") +
                             made.format(2000, 4000, " again=1") + failed.format("server") + made.format(6000, 3000, "")))
        self.assertIn("Voices: 0 sentences made; 1 failed (1 nobody there).",
                      answer(PLAYED + failed.format("no_connection")))
        # A line that nobody waited for any more is no failure of the server's.
        self.assertIn("Voices: 1 sentence made, in 1.5 s as a rule and 1.5 s at most; a second of speech took 0.5 s to "
                      "make; 1 failed (1 no answer in time); 2 given up before their voice came, as the talk had "
                      "ended.",
                      answer(PLAYED + failed.format("stopped") + made.format(1500, 3000, "") +
                             failed.format("timed_out") + failed.format("stopped")))
        self.assertIn("Voices: 0 sentences made; 1 given up before its voice came, as the talk had ended.",
                      answer(PLAYED + failed.format("stopped")))

    def test_floating_text_the_unasked_lines_and_an_error_inside(self):
        a = answer(PLAYED + "ELDENNET key what=free who=none t=40000\n"
                   "ELDENNET floating page=head state=on body=1 t=41000\n"
                   "ELDENNET floating page=foot state=on body=1 t=42000\n"
                   "ELDENNET floating_run frames=600 moved=580 spent_us=9000 mean_us=15 gap_us=33400 t=43000\n"
                   "ELDENNET bark_note what=admitted id=1 trigger=engaged class=bark seed=1 why=none t=44000\n"
                   "ELDENNET bark_note what=admitted id=2 trigger=low_hp class=bark seed=0 why=none t=45000\n"
                   "ELDENNET bark_note what=shown id=1 trigger=engaged class=bark seed=1 why=none t=45100\n"
                   "ELDENNET bark_note what=dropped id=2 trigger=low_hp class=bark seed=0 why=gate.scripted t=45200\n"
                   "ELDENNET part_fault part=conversation off=0 kind=out_of_range t=46000\n"
                   "ELDENNET part_fault part=conversation off=1 kind=out_of_range t=47000\n")
        self.assertIn("The talk key, 1 time from 40.0 s: the box opened with nobody at hand.", a)
        self.assertIn("Floating Text: pages went over a head 1 time and to the foot of the screen 1 time; 600 frames "
                      "drawn, 580 of them moved, the camera's readings 33.4 ms apart at most.", a)
        self.assertIn("Said unasked: 1 shown of 2 let through; not shown: 1 gate scripted.", a)
        self.assertIn("An error inside EldenNet at 46.0 s, in talks (out_of_range).", a)
        self.assertIn("at 47.0 s, in talks (out_of_range): switched off for the rest of the run.", a)

    def test_answers_held_back_and_dropped(self):
        a = answer(PLAYED + "ELDENNET answer_held what=began by=talk ms=0 t=40000\n"
                   "ELDENNET answer_held what=went_on by=talk ms=4200 t=44200\n"
                   "ELDENNET answer_held what=began by=hidden ms=0 t=50000\n"
                   "ELDENNET answer_held what=dropped by=talk ms=10000 t=60000\n")
        self.assertIn("Answers held back: 2 (1 while a menu or the like stood over them, 1 while the game itself was "
                      "talking); dropped so, 1.", a)
        self.assertNotIn("held back", answer(PLAYED))

    def test_every_word_of_an_answer_held_back_is_one_the_story_knows(self):
        source = (HERE.parents[1] / "src/en-core/src/conversation/conversation.cpp").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r'note_held\("([a-z_]+)"', source)), {"began", "went_on", "dropped"})

    def test_words_that_hung_from_the_head_and_the_looks_that_found_none(self):
        run = ("ELDENNET floating_run frames=600 moved=580 on_head=410 spent_us=9000 mean_us=15 gap_us=33400 t=43000\n"
               "ELDENNET joints good=%d other_body=90 no_table=0 no_turn=0 neck=%d height=0 aside=0 t=%d\n")
        a = answer(PLAYED + run % (300, 4, 100000) + run % (900, 120, 700000))
        self.assertIn("in 820 the words hung from the head's own place; looks for that place that found none: "
                      "neck 120, other_body 90.", a)  # its counts run on: the last line holds the whole session's
        whole = answer(PLAYED + run.replace("other_body=90", "other_body=0") % (300, 0, 100000))
        self.assertIn("in 410 the words hung from the head's own place.", whole)

    def test_the_measures_of_the_release_from_a_runs_last_lines(self):
        cost = ("ELDENNET cost steps=900 mean_us=%d p99_us=%d max_us=2000 readings=300 reading_mean_us=90 "
                "reading_p99_us=300 core_steps=1200 core_mean_us=40 core_p99_us=250 core_max_us=5300 t=%d\n")
        a = answer(PLAYED + cost % (900, 9000, 80000) + cost % (120, 480, 614000) +
                   "ELDENNET answers calls=14 shown=12 unshown=1 token_median_ms=700 page_median_ms=1100 "
                   "page_p90_ms=2900 local=0 t=614000\n")
        self.assertIn("In the world for 10 minutes (C1).", a)
        self.assertIn("The reader's step: 0.12 ms on average, 99 in 100 within 0.48 ms, within the target (C3); the "
                      "core's: 0.04 ms, 99 in 100 within 0.25 ms, the longest 5.3 ms.", a)
        self.assertIn("The first page of 12 answers: half within 1.1 s, nine in ten within 2.9 s, within the target "
                      "for a model in the cloud (C5).", a)
        a = answer(PLAYED + cost % (151, 480, 80000) +
                   "ELDENNET answers calls=3 shown=3 unshown=0 page_median_ms=2600 local=1 t=80000\n")
        self.assertIn("within 0.48 ms, over the target (C3)", a)
        self.assertIn("The first page of 3 answers: half within 2.6 s, over the target for a model on a server of the "
                      "player's own (C5).", a)
        self.assertNotIn("Words over heads", a)
        with_words = cost.replace(" t=", " frames=%d frame_mean_us=12 frame_p99_us=%d frame_max_us=700 t=")
        a = answer(PLAYED + with_words % (120, 480, 0, 0, 80000))
        self.assertNotIn("Words over heads", a)  # none stood over a head
        a = answer(PLAYED + with_words % (120, 480, 5240, 31, 80000))
        self.assertIn("Words over heads: 5240 frames of the game's, 0.01 ms of each on average, 99 in 100 within "
                      "0.03 ms, within the target (C3).", a)
        self.assertIn("over the target (C3)", answer(PLAYED + with_words % (120, 480, 5240, 639, 80000)))
        # The memory of the whole process, from the first of these lines to the last; one alone says nothing.
        with_memory = cost.replace(" t=", " process_mb=%d t=")
        a = answer(PLAYED + with_memory % (120, 480, 9100, 600000) + with_memory % (120, 480, 9400, 1200000) +
                   with_memory % (120, 480, 9250, 1800000))
        self.assertIn("The whole game, its mods with it, held 9100 MB at 10 minutes and 9250 MB at 30, 9400 MB at "
                      "most.", a)
        self.assertNotIn("The whole game", answer(PLAYED + with_memory % (120, 480, 9100, 600000)))
        # The world left for the title and entered again: the time at the title is no play.
        a = answer(START + "ELDENNET change what=phase to=in_world t=60000\n"
                   "ELDENNET change what=phase to=title t=360000\n"
                   "ELDENNET change what=phase to=in_world t=960000\n"
                   "ELDENNET gate result=passed t=1080000\n")
        self.assertIn("In the world for 7 minutes (C1).", a)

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

    def test_the_games_own_talk_taken_over_and_what_its_reader_cost(self):
        self.assertNotIn("The game's own talk", answer(PLAYED))
        rows = ["game_lines what=words state=ready", "game_lines what=reader does=started how=ok ms=0",
                "game_lines what=reader does=opened how=ok ms=2400",
                "game_lines what=reader does=road how=asks ms=30 lines=0 answers=0 needs=70 asks=4",
                "game_lines what=reader does=road how=choice ms=40 lines=3 answers=2 needs=0",
                "game_lines what=reader does=road how=waits ms=40 lines=1 answers=0 needs=2 stays=2",
                "game_lines what=stay question=15 asked=bare times=3",
                "game_lines what=stay question=27 asked=same with=0 times=1 calling=1",
                "game_lines what=reader does=road how=round ms=40 lines=1 answers=0 needs=2 stays=1",
                "game_lines what=stay question=15 asked=bare times=1",
                "game_lines what=said named=3 said=3 first=1 in_order=3 known_ms=410 first_ms=900 offers=3 chose=2 on_offer=2 picked=3 picked_on_offer=2",
                "game_lines what=said named=1 said=2 first=0 in_order=0 known_ms=410 first_ms=700 offers=2 chose=1 on_offer=0",
                "game_lines what=said named=0 said=0 first=0 in_order=0 known_ms=0 first_ms=0 offers=0 chose=1 on_offer=0 none=late",
                "game_lines what=said named=0 said=1 first=0 in_order=0 known_ms=0 first_ms=700 none=empty",
                "game_lines what=said named=0 said=2 first=0 in_order=0 known_ms=0 first_ms=700 none=late",
                "game_lines what=said named=0 said=1 first=0 in_order=0 known_ms=0 first_ms=700 none=late",
                "game_lines what=unseen",
                "game_lines what=known ms=410 questions=2 flags=70 lines=3 answers=2",
                "game_lines what=texts of=lines table=360 read=3 none=0 unread=0 longest=118",
                "game_lines what=texts of=answers table=33 read=1 none=0 unread=0 longest=9",
                "game_lines what=late ms=8010 questions=1 flags=0 lines=0 answers=0",
                "game_lines what=texts of=lines table=360 read=2 none=0 unread=1 longest=140",
                "game_lines what=texts of=answers table=0 read=0 none=1 unread=0 longest=0",
                "game_talk what=begun ok=1 lines=0 more=0 ms=0", "game_talk what=asked ok=1 lines=2 more=0 ms=0",
                "game_talk what=asked ok=1 lines=1 more=0 ms=0", "game_talk what=answered ok=1 lines=2 more=31 ms=1800",
                "game_talk what=answered ok=0 lines=1 more=0 ms=900", "game_talk what=met ok=1 lines=2 more=0 ms=3200",
                "game_talk what=met ok=0 lines=1 more=0 ms=0", "game_talk what=chosen ok=1 lines=0 more=0 ms=0",
                "game_lines what=reader_use held_kb=30720 most_kb=61440 cpu_ms=2500",
                "game_lines what=reader does=stopped how=ended ms=60000 exit=0x5"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        for s in ("The game's own talk: 1 time, and 2 passages of it reached; a version stood ready for 1 of them, half "
                  "of the time 3.2 s before it was needed, at least 3.2 s.",
                  "Passages asked of the model: 2; 1 came back good, half within 1.8 s, the slowest after 1.8 s, 1 failed "
                  "or were refused.", "Answers chosen in the game's lists: 1, 1 of them known.",
                  "What the talk's reading came to: 1 known (half within 0.4 s), 1 late (half within 8.0 s).",
                  "The reader of the talk scripts was open after 2.4 s.", "Its answers halted at: asks (1), choice (1), round (1), waits (1).",
                  "The game itself spoke 5 times; with its lines named beforehand 2 times: it began with the first of "
                  "them 1 time, with another 0 times and with none of them 1 time; 3 of its 5 lines came as named, in "
                  "their order.",
                  "Where none of its lines was named: no answer in time (2), read, and no line found (1).",
                  "Choices that the game's own number showed: 4; the answers on offer were known for 3, and 2 of these were "
                  "one of them.",
                  "Choices that the window's own number showed: 3; the answers on offer were known for 3, and 2 of these "
                  "were one of them.",
                  "Talks with somebody whose body the readings didn't have: 1.",
                  "Where the scripts stay they ask (question:how:with, c for one that waits for a part it called): "
                  "15:bare:- (2), c27:same:0 (1).",
                  "Questions of the scripts that it can't answer, by their number: 4 (1).",
                  "Words of its lines in the game's table 360: 5 read, 1 without words or not read, the longest 140 "
                  "characters.", "Words of its answers in the game's table 33: 1 read, the longest 9 characters.",
                  "Words of its answers in none of the tables: 0 read, 1 without words or not read.",
                  "It stopped: ended (1).", "It held 60 MB at most and used 2.5 s of the processor.",
                  "The game's own words could be read."):
            self.assertIn(s, a)
        a = answer(PLAYED + "ELDENNET game_lines what=words state=off sheet=3 text=0 table=0 t=30000\n")
        self.assertIn("The game's own words could not be read (sheet 3, text 0, table 0).", a)

    def test_a_persons_own_list_and_a_shops_goods(self):
        self.assertNotIn("Lists of people's own", answer(PLAYED))
        rows = ["own_list what=known row=31 lists=4 entries=9 held=5 flags=12 questions=2 ms=700 talk=2 shop=1 other=1 leave=1 "
                "mute=1 asks=9-14", "own_list what=known row=31 lists=4 entries=9 held=4 flags=12 questions=1 ms=300 talk=2",
                "own_list what=late row=32 lists=0 entries=0 held=0 flags=0 questions=0 ms=8000",
                "wares what=tables state=ready",
                "wares what=goods asked=40 rows=38 held=21 unsure=0 nameless=1 strange=2 flagged=12 finite=9 odd=3 bare=2 icons=20 "
                "goods=25 weapons=8 armour=4 unknown=1 ms=400",
                "wares what=unread asked=9 rows=0 held=0 unsure=0 nameless=0 strange=0 flagged=0 finite=0 odd=0 icons=0 ms=9",
                "wares what=shown asked=40 rows=38 held=21 unsure=0 nameless=1 strange=2 flagged=12 finite=9 odd=3 icons=20 "
                "words=21 pictures=18 blank=2 turns=4 ms=26000", "wares what=pictures drawn=18 blank=0 missing=2 ms=360 most_ms=41",
                "wares what=place of=goods place=48 own=1 looked=88 rows=64 held=64 numbers=50 pictured=49",
                "wares what=place of=weapons place=190 own=1 looked=300 rows=64 held=64 numbers=60 pictured=3",
                "wares what=place of=weapons place=192 own=0 looked=300 rows=64 held=64 numbers=60 pictured=58",
                "wares what=order of=goods place=32 own=1 holds=1 "
                "rows=64 held=60 numbers=58 sorts=9 runs=11 chance=47 back=20",
                "wares what=order of=weapons place=8 own=1 holds=0 "
                "rows=64 held=64 numbers=3 sorts=20 runs=50 chance=55 back=9",
                "wares what=order of=weapons place=12 own=0 holds=1 "
                "rows=64 held=64 numbers=64 sorts=20 runs=22 chance=55 back=9",
                "wares what=across kinds=1 rows=60 runs=7 chance=40 tools=1 upgrades=3 keys=2",
                "wares what=apart of=goods by=32 place=62 rows=60 sorts=9 runs=9 chance=47",
                "wares what=apart of=goods by=32 place=114 rows=60 sorts=14 runs=15 chance=52",
                "said_again what=asked conv=1 reply=2 n=1", "said_again what=anew conv=1 reply=2 n=1",
                "said_again what=left_out conv=1 reply=2 n=1", "said_again what=kept conv=1 reply=3 n=2"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        for s in ("Lists of people's own read: 2, of 1 person; row 31: 5 of 9 entries hold at most (2 to a talk, 1 to a shop, "
                  "1 to something else, 1 to leaving), 1 without words, questions without an answer 9-14.",
                  "Lists that could not be read: no answer in time (1).",
                  "A shop's goods read 1 time, first after 0.4 s; the fullest has 38 rows (25 goods, 8 weapons, 4 armour, 1 "
                  "unknown), 21 for sale, 9 that run out, 1 without a name, 2 paid otherwise.",
                  "Against the places in the shops' table: 3 rows where the number of pieces and the flag that counts them "
                  "don't fit together (2 of them run out with no flag to count them), 1 of no known kind.",
                  "The order of goods: the layout's place 32 can be sorted by, and is (60 of 64 rows have a number, 58 "
                  "different ones; 9 sorts of things in 11 stretches, by chance 47).",
                  "The order of weapons: the layout's place 8 can't be sorted by, so they stand as the game's table has "
                  "them (64 of 64 rows have a number, 3 different ones; 20 sorts of things in 50 stretches, by chance 55); other "
                  "places that could be it: 12 (20 sorts in 22 stretches, by chance 55).",
                  "Within goods, in order by place 32, things that stand together share a byte at: 62 (9 sorts in 9 stretches "
                  "of 60 rows, by chance 47), 114 (14 sorts in 15 stretches of 60 rows, by chance 52).",
                  "The kinds by their middle numbers: tools, keys, upgrades (7 stretches in 60 rows of 1 table, by "
                  "chance 40).",
                  "Shops whose goods could not be read: the game's table not read (1).",
                  "Goods were looked at 1 time, for 26 s in all, with 4 turns of the tabs; at most 18 pictures and 21 "
                  "descriptions had come, 2 had no picture.",
                  "Pictures of goods: 18 drawn, 20 ms each, the slowest 41 ms; 2 not in the game's files.",
                  "Where the pictures of goods stand: the layout's place 48 has a picture for 49 of 50 numbers, so it is right.",
                  "Where the pictures of weapons stand: the layout's place 190 has a picture for 3 of 60 numbers, so it is "
                  "wrong; the best is place 192 with 58 of 60.",
                  "Lines of the player's that had been answered before: 1; replies that began with what was said before and "
                  "were asked for once more: 1; sentences left out for it: 1, shown all the same as nothing else came: 2."):
            self.assertIn(s, a)
        self.assertNotIn("Blacked out", a)
        a = answer(PLAYED + "ELDENNET game_lines what=reader does=road how=round stays=redacted t=30000\n" * 2)
        self.assertIn("Blacked out by the log itself, a fault of ours: game_lines stays (2).", a)
        a = answer(PLAYED + "ELDENNET wares what=tables state=off miss=3 table=27 t=30000\n")
        self.assertIn("The game's tables of goods were refused (check 3 of table 27).", a)

    def test_the_games_keys_pressed_for_the_player(self):
        self.assertNotIn("own keys pressed", answer(PLAYED))
        rows = ["own_answer what=begun id=1 line=1 lines=3 lit=0", "own_answer what=tap how=unread",
                "own_answer what=over id=1 how=done taps=3 ms=410 why=done", "own_answer what=begun id=2 line=0 lines=2 lit=0",
                "own_answer what=over id=2 how=done taps=1 ms=180 why=done", "own_answer what=begun id=3 line=1 lines=2 lit=0",
                "own_answer what=over id=3 how=player taps=1 ms=90 why=by_hand"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        for s in ("The game's own keys pressed for the player: 3 answers begun, the light moved 5 times; chosen after 410 ms in the middle and "
                  "410 at most; how they ended: chosen, and the game said so 2, broken off: a key of the player's, "
                  "the box closed, a fight 1.",
                  "Taps that came to nothing: the game never read it 1."):
            self.assertIn(s, a)
        self.assertNotIn("chose another line", a)
        a = answer(PLAYED + "ELDENNET own_answer what=over id=1 how=wrong taps=2 ms=300 why=by_hand t=30000\n")
        self.assertIn("The game chose another line than the one that was lit for the player", a)
        rows = ["own_answer what=over id=1 how=gone taps=2 chose=1 said=none ms=2487 why=none",
                "own_answer what=over id=2 how=gone taps=0 chose=0 said=none ms=300 why=none"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        self.assertIn("how they ended: the window went first 1, chosen, and the game's next page was up before it said which line 1.", a)
        self.assertNotIn("another than the wanted", a)
        a = answer(PLAYED + f"ELDENNET {rows[0].replace('said=none', 'said=other')} t=30000\n")
        self.assertIn("with the next page up was another than the wanted line's 1 time: to be looked at.", a)

    def test_the_games_own_talk_opened_for_the_player(self):
        self.assertNotIn("opened for the player", answer(PLAYED))
        rows = ["talk_key what=begun offered=1", "talk_key what=over how=opened ms=640 why=none", "talk_key what=begun offered=0",
                "talk_key what=over how=not_offered ms=2010 why=none", "talk_key what=begun offered=1", "talk_key what=stopped"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        self.assertIn("The game's own talk, opened for the player from our screen: asked for 3 times; how it ended: the talk "
                      "began 1, the game offered none with them 1, broken off: a fight, a menu, the switch 1; the slowest "
                      "after 640 ms.", a)

    def test_every_way_a_press_of_buy_or_sell_ends_has_its_words(self):
        source = (HERE.parents[1] / "src/eldennet/src/goods_pick.cpp").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r'case GoodsEnd::\w+: return "([a-z_]+)"', source)), set(play.GOODS_ENDED))

    def test_goods_bought_and_things_sold_in_one_go(self):
        self.assertNotIn("in one go", answer(PLAYED))
        rows = ["buy what=short end=none ms=0", "buy what=asked end=none ms=5200",
                "own_goods what=begun sells=0 known=1 trusted=0",
                "own_goods what=over sells=0 how=shown taps=8 cells=21 chose=0 ms=2100 why=none",
                "buy what=over end=shown ms=7300", "buy what=asked end=none ms=4100",
                "own_goods what=over sells=0 how=bought taps=4 cells=21 chose=1 ms=1900 why=none",
                "buy what=over end=bought ms=6000", "sell what=asked end=none ms=4000",
                "own_goods what=over sells=1 how=player taps=2 cells=40 chose=0 ms=700 why=no_press",
                "sell what=over end=player ms=4700"]
        told = lambda some: answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(some)))
        a = told(rows)
        self.assertIn("Goods bought for the player in one go: pressed 3 times; no key for 1 of them (the runes don't reach "
                      "1); how the others ended: bought 1, only shown, as the first of each start is 1; 1900 ms in the "
                      "middle and 1900 at most; the light moved 12 times.", a)
        self.assertIn("Things sold for the player in one go: pressed once; how the others ended: the player took over, or "
                      "there was danger 1; the light moved 2 times.", a)
        self.assertIn("What GraceUI said to the last press of those that came to nothing: no press 1.", a)
        self.assertNotIn("to be looked at before anything else", a)
        rows[-2] = "own_goods what=over sells=1 how=wrong taps=2 cells=40 chose=1 ms=2700 why=none"
        self.assertIn("wasn't what was asked for, or not for its price", told(rows))

    def test_the_way_into_a_page_of_the_games_own_and_the_screen_beside_somebody(self):
        rows = ["way what=asked ms=0", "way what=opened ms=640", "way what=chosen ms=5210", "way what=far ms=0",
                "way what=asked ms=0", "way what=by_hand ms=6000",
                "beside state=shown entries=4 talking=0 placed=90 refused=0 camera_cm=340 fov_tenths=480 looks=0",
                "beside state=gone placed=900 refused=0 camera_cm=1210 fov_tenths=480 looks=2",
                "beside state=shown entries=4 talking=1 placed=990 refused=0 camera_cm=820 fov_tenths=480 looks=2"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={40000 + 100 * i}\n" for i, r in enumerate(rows)))
        self.assertIn("Pages of the game's own asked for from our screen or in words: 3; what became of them: left to the "
                      "player's hand 1, the entry found on their list and chosen 1, the game offers no talk from there 1; "
                      "from the asking to the choice 5210 ms in the middle and 5210 at most.", a)
        self.assertIn("The screen beside somebody: shown 2 times, from 3.4 to 8.2 m off; the camera was turned with the "
                      "right button held 2 times.", a)
        for word in ("Pages of the game's own", "beside somebody", "turned to the player"):
            self.assertNotIn(word, answer(PLAYED))

    def test_the_games_own_lines_hidden(self):
        def told(*rows):
            return answer(PLAYED + "".join(f"ELDENNET hand {r} t={40000 + 100 * i}\n" for i, r in enumerate(rows)))
        sounds = "what=sounds how=%s told=2 long_ms=%d short_ms=%d starts=1 open_ms=600 took_ms=900%s"
        row = "what=rows held=%d changed=%d refused=%d lost=%d late=%d most=%d"
        a = told("what=loaded abi=4", sounds % ("found", 5000, 1000, ""), row % (3, 0, 0, 0, 0, 3), row % (4, 1, 2, 1, 1, 4))
        self.assertIn("Silent sounds of the game's own: 5.0 s and 1.0 s.", a)
        self.assertIn("Lines of the game's that stood hidden: 7, at most 4 at one time; 1 given the other silence; 1 begun "
                      "before they were hidden, so the game's; 2 refused by the file that writes; 1 taken back by the game or "
                      "the file.", a)
        self.assertNotIn("put back what it had", a)
        self.assertIn("Silent sounds of the game's own: none, so no line of its was hidden (none).", told(sounds % ("none", 0, 0, "")))
        self.assertIn("was hidden (time).", told(sounds % ("failed", 0, 0, " why=time")))
        self.assertIn("The file that writes stopped, and put back what it had.", told("what=stopped"))
        self.assertIn("isn't made for it", told("what=missing why=kind"))
        self.assertIn("was not taken (abi)", told("what=missing why=abi"))
        for word in ("Silent sounds", "stood hidden"):
            self.assertNotIn(word, answer(PLAYED))

    def test_somebody_turned_to_the_player(self):
        over = ("turn what=over turn=%d how=%s why=%s ms=7000 back_ms=900 aims=3 far_deg=170 looks=700 writes=5 ours=600 "
                "as_before=90 other=%d")
        rows = ["turn what=loaded abi=2", "turn what=begun turn=0 deg=24 head_cm=168", over % (0, "back", "no_talk", 0),
                "turn what=begun turn=1 deg=171", over % (1, "gone", "file", 2), "turn what=refused why=3 deg=40"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={40000 + 100 * i}\n" for i, r in enumerate(rows)))
        self.assertIn("Somebody turned to the player: 2 times, by 24 to 171 degrees; how it ended: as they stood before 1, "
                      "their body was gone 1; for what: the file let go by itself 1, the talk was over 1; looks that found "
                      "a heading neither ours nor theirs: 2.", a)
        self.assertIn("Not turned: the file refused 1 time.", a)

    def test_every_word_of_the_way_and_of_the_turning_has_its_own(self):
        root = HERE.parents[1] / "src"
        way = (root / "en-core/src/conversation/way_in.cpp").read_text(encoding="utf-8")
        written = set(re.findall(r'case WayNote::What::\w+: return "([a-z_]+)"', way))
        self.assertGreater(len(written), 5)
        self.assertEqual(written, set(play.WAYS_ENDED) | {"asked", "opened"})
        turned = (root / "eldennet/win/turned.cpp").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r'case TurnEnd::\w+: return "([a-z_]+)"', turned)), set(play.TURNS_ENDED))
        turning = (root / "en-core/include/en/core/turning.hpp").read_text(encoding="utf-8")
        words = set(re.findall(r'"([a-z_]+)"', re.search(r"kTurnNot\[\] = \{([^}]*)\}", turning).group(1)))
        words |= set(re.findall(r't\.why = (?:t\.late \? )?"([a-z_]+)"', turned)) | {"body"}
        self.assertEqual(words, set(play.TURNS_WHY))

    def test_the_games_own_choices(self):
        self.assertNotIn("Windows of choices", answer(PLAYED))
        w = "own_list what=window how=%s list=%d question=%d lists=4 ms=%d chose=%s"
        rows = [w % at for at in (("first", 3, 0, 180, "known"), ("behind", 0, 2, 220, "known"), ("back", 3, 0, 90, "left"),
                                  ("several", 2, 2, 210, "some"), ("late", 3, 0, 0, "none"))]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        for s in ("Windows of choices that the game put up: 5 (lines as a list alone 3, as a question alone 1, as both 1); which "
                  "it was is known for 3 (the first of the talk 1, behind what was chosen 1, the one before, or one above it 1), "
                  "after 180 ms in the middle and 220 at most.",
                  "Not known for 2: more than one could be it 1, gone before that was known 1.",
                  "What was chosen in them: an answer that it has 2, left without one 1, an answer, where it wasn't known which "
                  "it is 1, nothing that was seen 1."):
            self.assertIn(s, a)
        self.assertNotIn("Lists of people's own", a)
        self.assertNotIn("a wrong one was told", a)
        self.assertNotIn("The windows' classes", a)
        k = "own_list what=window how=first list=%d question=%d kind=%d lists=4 ms=180 chose=known"
        rows = [k % at for at in ((3, 0, 4096), (3, 0, 4096), (2, 0, 4096), (0, 2, 4352), (0, 2, 0))]
        self.assertIn("The windows' classes, by their place in the game's image: 4096 (a list of 2 1, a list of 3 2); 4352 (a "
                      "question of 2 1).", answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows))))
        self.assertNotIn("in a list's own window", a)
        rows = [f"own_list what=window how={how} list={at} question={q} kind=4096 lists=4 ms=180 box={box} chose=known"
                for how, at, q, box in (("behind", 2, 0, 1), ("behind", 0, 2, 1), ("first", 2, 0, 0))]
        self.assertIn("Questions of a yes and a no in a list's own window: 1.",
                      answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows))))
        self.assertNotIn("shown with their answers", a)
        rows = [w % ("only", 3, 0, 40, "other"), w % ("doubt", 3, 0, 40, "some"),
                "game_question what=opened ok=1 id=3 n=2 ms=0", "game_question what=opened ok=0 id=4 n=3 ms=0",
                "game_question what=neither ok=1 id=3 n=0 ms=700", "game_question what=told ok=1 id=3 n=0 ms=1400",
                "game_question what=said ok=1 id=3 n=1 ms=0", "game_question what=asked ok=0 id=3 n=1 ms=0",
                "game_question what=done ok=1 id=3 n=1 ms=310", "game_question what=said ok=0 id=4 n=2 ms=650",
                "game_question what=by_hand ok=0 id=4 n=2 ms=0", "game_question what=failed ok=0 id=4 n=0 ms=9000"]
        a = answer(PLAYED + "".join(f"ELDENNET {r} t={30000 + i}\n" for i, r in enumerate(rows)))
        for s in ("Not known for 1: a wrong one was told before 1.",
                  "; an answer that none of the lists it could be has: 1, so a wrong one was told.",
                  "The game's choices shown with their answers: 2, 1 of them certain enough to choose from. The player's own "
                  "words gave an answer 2 times (1 by rule, 1 by the model) and none 1 time; the person spoke of the choice 1 "
                  "time, and 1 time no line of theirs came.",
                  "Choices made for the player: 1 begun, 1 came about, the slowest after 310 ms; left to the player's own "
                  "hand: 1."):
            self.assertIn(s, a)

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

    def test_graceuis_own_log_says_what_drawing_took_the_last_of_each_kind_and_the_newest_session_alone(self):
        at = "[2030-01-02 03:04:05.678] GraceUI: "
        log = (at + "GraceUI 9.9.9 starting (ABI 1.24)\n" +
               at + "frame times in 900 s: the menu open: 5 frames, 9.00 ms median, 9.00 p99, 9.00 worst, 5 over 0.80\n" +
               at + "GraceUI 9.9.9 starting (ABI 1.24)\n" +
               at + "frame times in 60 s: the menu open: 900 frames, 0.30 ms median, 0.95 p99, 1.10 worst, 9 over 0.80\n" +
               at + "frame times in 600 s: the start: 4 frames, 212.40 ms worst\n" +
               at + "frame times in 600 s: the menu open: 25810 frames, 0.21 ms median, 0.52 p99, 1.90 worst, 11 over 0.80; "
                    "the driver 0.12 p99\n" +
               at + "frame times in 600 s: panels alone: 100 frames, 0.05 ms median, 1.11 p99, 1.40 worst, 2 over 1.00; "
                    "the driver 0.06 p99\n" +
               at + "frame times in 600 s: the mods' own drawing: 180230 frames, 0.01 ms median, 0.03 p99, 0.40 worst\n" +
               at + "frame times in 600 s: the game: 59.8 frames a second with the menu closed, 59.7 with it open\n")
        said = play.drawn(log)
        self.assertEqual(said[0], "GraceUI's drawing in 10 minutes:")
        self.assertIn("  the menu open: 25810 frames, 99 in 100 within 0.52 ms, the longest 1.90 ms, "
                      "within the target of 0.80 ms", said)
        self.assertIn("  panels alone: 100 frames, 99 in 100 within 1.11 ms, the longest 1.40 ms, "
                      "over the target of 1.00 ms", said)
        self.assertIn("  the mods' own drawing: 180230 frames, 99 in 100 within 0.03 ms, the longest 0.40 ms", said)
        self.assertIn("  the game: 59.8 frames a second with the menu closed, 59.7 with it open", said)
        self.assertEqual(len(said), 6)
        self.assertEqual(play.drawn(at + "GraceUI 9.9.9 started\n"), [])
        with tempfile.TemporaryDirectory() as d:
            (pathlib.Path(d) / "eldennet.log").write_text(START + PLAYED, encoding="utf-8")
            (pathlib.Path(d) / "GraceUI").mkdir()
            (pathlib.Path(d) / "GraceUI" / "graceui.log").write_text(log, encoding="utf-8")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(play.main([d, "--last", "--short"]), 0)
        self.assertIn("GraceUI's drawing in 10 minutes:", out.getvalue())


if __name__ == "__main__":
    unittest.main()
