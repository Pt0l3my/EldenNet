"""What can be checked by reading: the launcher as the 1.2 review's item 19 asks (DLLs from the system folder, Python
from PATH alone and isolated), the version in every place, the page's own rules (nothing from outside, nothing a
server sends drawn as HTML: item 20) and source files free of invisible characters."""
import os
import re
import unittest

from _harness import TESTS, jr, read

ROOT = os.path.dirname(TESTS)


class Launcher(unittest.TestCase):
    def test_item19_hardened(self):
        src = read(os.path.join(ROOT, "launcher-src", "launcher.cpp"))
        self.assertIn('GetProcAddress(k, "SetDefaultDllDirectories")', src)
        self.assertIn("0x00000800", src)                                   # LOAD_LIBRARY_SEARCH_SYSTEM32
        self.assertIn('SetDllDirectoryW(L"")', src)
        self.assertNotIn("SearchPathW(", src.replace("Not SearchPathW(NULL, ...)", ""))
        self.assertIn("key == exeKey || (!cwdKey.empty() && key == cwdKey)", src)
        self.assertIn('L"-I \\"" + script', src)
        self.assertLess(src.index("HardenDllSearch();\n    std::wstring dir"), src.index("FindOnPath(L\"pythonw.exe\""))

    def test_it_opens_the_page_with_its_ticket_and_waits_out_an_update(self):
        src = read(os.path.join(ROOT, "launcher-src", "launcher.cpp"))
        self.assertIn('L"http://127.0.0.1:%d/?ticket=%s"', src)
        self.assertIn('L"\\\\update\\\\pending.json"', src)

    def test_the_version_everywhere(self):
        parts = (jr.VERSION.split(".") + ["0", "0", "0"])[:4]           # 1.3.1 is 1.3.1.0 in the launcher's resources
        rc = read(os.path.join(ROOT, "launcher-src", "app.rc"))
        man = read(os.path.join(ROOT, "launcher-src", "app.manifest"))
        v4 = ".".join(parts)
        self.assertIn("FILEVERSION %s" % ",".join(parts), rc)
        self.assertIn("PRODUCTVERSION %s" % ",".join(parts), rc)
        self.assertEqual(rc.count('"%s"' % v4), 2)
        self.assertIn('assemblyIdentity version="%s"' % v4, man)
        self.assertIn('level="asInvoker"', man)
        for doc in ("README.md", "CHANGELOG.md"):
            self.assertIn(jr.VERSION, read(os.path.join(ROOT, doc)).split("\n", 3)[0] + read(os.path.join(ROOT, doc))[:400])


class Page(unittest.TestCase):
    def test_nothing_from_outside_and_no_inline_style_or_script(self):
        p = jr.PAGE
        self.assertNotRegex(p, r"<script[^>]*\bsrc=")
        self.assertNotRegex(p, r"<link\b")
        self.assertNotIn("@import", p)
        self.assertNotRegex(p, r"url\(")
        self.assertNotRegex(p, r'\sstyle="')                              # the CSP takes no inline style
        self.assertNotRegex(p, r"\son[a-z]+=")                            # nor inline handlers
        urls = re.findall(r"https?://[^\s\"'<]+", p)                    # help text names the form, never a place
        self.assertEqual([u for u in urls if "HOST:PORT" not in u and ".x.y:" not in u and not u.startswith("https://HOST/")], [])
        for bad in ("eval(", "new Function", "document.write", "insertAdjacentHTML(\"beforeend\", x"):
            self.assertNotIn(bad, p)
        self.assertNotIn("unsafe-inline", jr.CSP)
        self.assertIn("connect-src 'self'", jr.CSP)

    def test_item20_numbers_from_a_server_are_numbers(self):
        p = jr.PAGE
        self.assertNotIn("+ s.slots +", p)
        self.assertIn("isNum(s.slots)", p)
        self.assertNotIn('(r[7] == null ? "" : r[7])', p)
        self.assertIn("int(r[7])", p)
        self.assertNotIn("(r.pt == null ? \"\" : r.pt)", p)
        self.assertIn("int(r.pt)", p)

    def test_replies_are_drawn_as_text(self):
        p = jr.PAGE
        body = p[p.index("function md(text)"):p.index("function thumb(")]
        self.assertNotIn("innerHTML", body)
        self.assertIn("createTextNode", p[p.index("function inline("):p.index("function md(")])

    def test_151_tasks_fold_as_cards_do_and_running_now_has_a_fixed_height(self):
        """1.5.1: a job's Tasks fold and unfold as its card does (unfolded until it stops or finishes, the owner's own
        choice kept, Fold all and Unfold all reaching them), and Running now is one box of fixed height whose lines are
        drawn from the tool's memory, never stored by the page."""
        p = jr.PAGE
        body = p[p.index("function tasksOpen(j)"):p.index("function tasksSummary(j)")]
        self.assertIn('store.get("jr.tasks." + j.id)', body)
        self.assertIn('return !(j.state === "done" || j.state === "cancelled");', body)
        for b in ("foldAll", "unfoldAll"):
            line = next(x for x in p.splitlines() if x.startswith('$("%s").addEventListener' % b))
            self.assertIn('store.set("jr.fold." + j.id', line)
            self.assertIn('store.set("jr.tasks." + j.id', line)
        css = p[p.index(".runlog {"):p.index(".runlog .ln")]
        self.assertIn("height: 280px", css)
        self.assertIn("overflow: auto", css)
        self.assertIn('<div class="runlog" id="live"', p)
        live = p[p.index("let RLOG = "):p.index("function paintFollow()")]
        self.assertNotIn("store.set", live)                                 # in memory: the page keeps none of it
        self.assertNotIn("localStorage", live)
        self.assertIn('api("/api/live?since=" + RLOG.v)', p)

    def test_the_zip_name_is_read_from_filename_star(self):
        self.assertIn("filename\\*=UTF-8''", jr.PAGE)
        self.assertIn("decodeURIComponent(m[1])", jr.PAGE)


class Cloud(unittest.TestCase):
    """1.4's rules that reading shows: the tests' switches are set nowhere in the program, the page holds no key, and
    a paste in Chat goes the way of a dropped file."""

    def test_the_tests_switches_are_never_turned_on_by_the_program(self):
        src = read(os.path.join(ROOT, "llm_jobrunner.py"))
        for name in ("TEST_PROVIDERS", "TEST_KEYS"):
            uses = [ln.strip() for ln in src.splitlines() if name in ln and not ln.lstrip().startswith("#")]
            self.assertIn(name + (" = {}" if name == "TEST_PROVIDERS" else " = None"), uses)
            sets = [u for u in uses if re.search(name + r"\s*(\[[^\]]*\]\s*)?=[^=]|" + name + r"\.(update|setdefault|__setitem__)", u)]
            self.assertEqual(sets, [name + (" = {}" if name == "TEST_PROVIDERS" else " = None")], sets)
        self.assertIsNone(re.search(r"\bos\.environ\b|\bgetenv\(|\benviron\[", src))   # no environment variable reaches them
        self.assertEqual(jr.TEST_PROVIDERS.__class__, dict)
        self.assertIn("PICKS = ((\"NanoGPT\", \"https://nano-gpt.com/api/v1\"), (\"OpenRouter\", \"https://openrouter.ai/api/v1\"))", src)

    def test_the_page_sends_a_key_once_and_never_fills_one_in(self):
        p = jr.PAGE
        self.assertIn('id="pKey" type="password" autocomplete="new-password"', p)
        self.assertIn('class="pKeyNew" autocomplete="new-password"', p)
        self.assertEqual(re.findall(r'\$\("pKey"\)\.value = (?!"")', p), [])      # only ever emptied
        self.assertEqual(re.findall(r"has_key[^;]*\.value", p), [])
        self.assertNotIn("localStorage.setItem(\"jr.key", p)

    def test_paste_goes_the_way_of_a_dropped_file(self):
        p = jr.PAGE
        self.assertIn('document.addEventListener("paste", pasted)', p)
        body = p[p.index("function pasted(e)"):p.index("// ---- the Update pop-up")]
        self.assertIn("chatAttach(files.map(", body)                    # Attach's own path and checks
        self.assertIn('"pasted image " + pastedNumber(CKEY)', body)
        self.assertIn('TAB !== "chat"', body)


class Sources(unittest.TestCase):
    def test_no_invisible_or_right_to_left_character(self):
        for dp, dn, fn in os.walk(ROOT):
            dn[:] = [d for d in dn if d not in (".git", "__pycache__", "jobrunner-out", "update")]
            for n in fn:
                if n.endswith((".py", ".md", ".cpp", ".rc", ".manifest", ".json")):
                    with self.subTest(n=n):
                        data = read(os.path.join(dp, n), "rb")
                        text = data.decode("utf-8")
                        if n.endswith((".py", ".cpp", ".rc")):
                            self.assertTrue(all(b < 128 for b in data), n)
                        self.assertIsNone(re.search("[\u200b-\u200f\u202a-\u202e\u2066-\u2069\ufeff]", text), n)


if __name__ == "__main__":
    unittest.main()
