"""Providers' keys (1.4): typed once, never shown again; kept with DPAPI for this Windows user (bound to its provider and
host) in a file of their own beside the settings, never in plain text, never in the settings, the page's state or an
answer; off Windows the tests' stand-in alone. The DPAPI code's ctypes calls are checked here against stand-in
functions with DPAPI's own signatures; on Windows, against DPAPI itself."""
import base64
import ctypes
import json
import os
import sys
import unittest

from _harness import KEY, Home, LiveApp, TestKeys, ip, jr, provider, read, wait

PID, HOST = "a0b1c2d3", "nano-gpt.com"


def files_hold(text):
    """Every file of the test's home that holds text, in any of the forms it could be written in."""
    forms = [text.encode(), base64.b64encode(text.encode()), text.encode().hex().encode(), text.encode("utf-16-le")]
    out = []
    for dp, _, fn in os.walk(jr.HERE):
        for n in fn:
            data = read(os.path.join(dp, n), "rb")
            if any(f in data for f in forms):
                out.append(n)
    return out


class Store(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        jr.TEST_KEYS = self.keys if hasattr(self, "keys") else jr.TEST_KEYS
        self.h.cleanup()

    def test_kept_protected_and_read_back(self):
        jr.KEYS.put(PID, HOST, KEY)
        self.assertTrue(jr.KEYS.has(PID))
        self.assertEqual(jr.KEYS.get(PID, HOST), KEY)
        self.assertTrue(os.path.isfile(jr.KEYFILE))
        self.assertEqual(os.path.dirname(jr.KEYFILE), jr.HERE)
        self.assertEqual(files_hold(KEY), [])                       # never in plain text, nor plainly encoded
        d = json.loads(read(jr.KEYFILE))
        self.assertEqual((d["format"], list(d["keys"])), ("llm_jobrunner-keys/1", [PID]))
        jr.KEYS.put("b0b1c2d3", HOST, "sk-test-1111")
        jr.KEYS.prune({PID})
        self.assertEqual((jr.KEYS.has(PID), jr.KEYS.has("b0b1c2d3")), (True, False))
        jr.KEYS.drop(PID)
        self.assertFalse(os.path.exists(jr.KEYFILE))                 # the last key gone: the file too

    def test_a_key_is_bound_to_its_provider_and_host(self):
        jr.KEYS.put(PID, HOST, KEY)
        with self.assertRaises(jr.Bad) as c:
            jr.KEYS.get(PID, "openrouter.ai")                        # the same blob, another host: it does not read
        self.assertIn("does not read", str(c.exception))
        d = json.loads(read(jr.KEYFILE))
        d["keys"]["b0b1c2d3"] = d["keys"][PID]                       # moved to another provider by hand
        with open(jr.KEYFILE, "w") as fh:
            json.dump(d, fh)
        with self.assertRaises(jr.Bad):
            jr.KEYS.get("b0b1c2d3", HOST)
        with self.assertRaises(jr.Bad) as c:
            jr.KEYS.get("c0c1c2c3", HOST)
        self.assertIn("has no key", str(c.exception))

    def test_a_key_of_the_wrong_form_is_refused_without_saying_it(self):
        for bad in ("short", "sk test 0000", "sk-test-0000\r\nX-Evil: 1", "sk-\u00e9t\u00e9-0000", "x" * 513, 5, None):
            with self.subTest(bad=bad):
                with self.assertRaises(jr.Bad) as c:
                    jr.KEYS.put(PID, HOST, bad)
                self.assertEqual(c.exception.field, "key")
                if isinstance(bad, str) and len(bad) > 6:
                    self.assertNotIn(bad[:8], str(c.exception))
        self.assertFalse(os.path.exists(jr.KEYFILE))

    def test_no_store_no_key(self):
        self.keys = jr.TEST_KEYS
        jr.TEST_KEYS = None                                            # as the shipped program is, off Windows
        if sys.platform != "win32":
            self.assertIn("Windows", jr.KEYS.why_not())
            with self.assertRaises(jr.Bad):
                jr.KEYS.put(PID, HOST, KEY)
            self.assertFalse(os.path.exists(jr.KEYFILE))

    def test_a_store_that_does_not_protect_keeps_nothing(self):
        class Plain:                                                   # a broken DPAPI: hands the key back as it is
            def protect(self, data, entropy):
                return data

            def unprotect(self, blob, entropy):
                return blob

        class Refuses(TestKeys):
            def protect(self, data, entropy):
                raise OSError("refused")
        self.keys = jr.TEST_KEYS
        for store, why in ((Plain(), "did not give a probe back"), (Refuses(), "did not work here")):
            with self.subTest(store=type(store).__name__):
                jr.TEST_KEYS = store
                self.assertIn(why, jr.KEYS.why_not())
                with self.assertRaises(jr.Bad):
                    jr.KEYS.put(PID, HOST, KEY)
                self.assertFalse(os.path.exists(jr.KEYFILE))

    def test_a_keys_file_that_does_not_read(self):
        with open(jr.KEYFILE, "w") as fh:
            fh.write("{not json")
        self.assertFalse(jr.KEYS.has(PID))
        self.assertIn("keys file did not read", read(jr.STARTLOG))


class Marshalling(unittest.TestCase):
    """dpapi()'s ctypes code against stand-ins with DPAPI's own signatures (DATA_BLOB in and out, the description,
    the entropy, CRYPTPROTECT_UI_FORBIDDEN, LocalFree), made as ctypes callbacks: what Windows' DLLs would be given."""

    def test_the_calls_as_dpapi_takes_them(self):
        class Blob(ctypes.Structure):
            _fields_ = [("cbData", ctypes.c_uint32), ("pbData", ctypes.POINTER(ctypes.c_char))]
        held, seen = {}, []

        def blob_at(p):
            b = ctypes.cast(p, ctypes.POINTER(Blob)).contents
            return ctypes.string_at(b.pbData, b.cbData)

        def give(pout, data):
            buf = ctypes.create_string_buffer(data, len(data))
            held[ctypes.addressof(buf)] = buf
            o = ctypes.cast(pout, ctypes.POINTER(Blob)).contents
            o.cbData, o.pbData = len(data), ctypes.cast(buf, ctypes.POINTER(ctypes.c_char))

        def protect(pin, descr, pent, reserved, prompt, flags, pout):
            seen.append(("protect", ctypes.wstring_at(descr) if descr else None, flags, reserved, prompt))
            data, ent = blob_at(pin), blob_at(pent)
            give(pout, b"MOCK" + bytes(a ^ (ent[i % len(ent)] if ent else 0x5a) for i, a in enumerate(data)) + ent[:4])
            return 1

        def unprotect(pin, descr, pent, reserved, prompt, flags, pout):
            seen.append(("unprotect", descr, flags, reserved, prompt))
            data, ent = blob_at(pin), blob_at(pent)
            if data[:4] != b"MOCK" or data[-4:] != ent[:4]:
                return 0
            body = data[4:-4]
            give(pout, bytes(a ^ (ent[i % len(ent)] if ent else 0x5a) for i, a in enumerate(body)))
            return 1

        def free(p):
            held.pop(p, None)
            return None
        proto = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p,
                                 ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p)

        class Lib:
            pass
        crypt32, kernel32 = Lib(), Lib()
        crypt32.CryptProtectData, crypt32.CryptUnprotectData = proto(protect), proto(unprotect)
        kernel32.LocalFree = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(free)
        d = jr.dpapi(crypt32, kernel32)
        b = d.protect(KEY.encode(), b"entropy-1")
        self.assertNotIn(KEY.encode(), b)
        self.assertEqual(d.unprotect(b, b"entropy-1"), KEY.encode())
        with self.assertRaises(OSError):
            d.unprotect(b, b"another")                                # DPAPI's refusal: an OSError, never a key
        self.assertEqual(held, {})                                     # every blob DPAPI gave was freed
        self.assertEqual(seen[0][1:], ("LLM Jobrunner provider key", 1, None, None))   # UI_FORBIDDEN, no prompt
        self.assertEqual(seen[1][1:], (None, 1, None, None))

    @unittest.skipUnless(sys.platform == "win32", "DPAPI is Windows' own")
    def test_dpapi_itself(self):
        d = jr.dpapi()
        b = d.protect(KEY.encode(), b"llm_jobrunner test")
        self.assertNotIn(KEY.encode(), b)
        self.assertEqual(d.unprotect(b, b"llm_jobrunner test"), KEY.encode())
        with self.assertRaises(OSError):
            d.unprotect(b, b"another entropy")


class Page(unittest.TestCase):
    """Settings' Cloud providers over HTTP, as the page sends them: no answer ever holds the key."""

    def setUp(self):
        self.h = Home()
        self.fp = provider()
        self.h.write_settings({"output_dir": os.path.join(jr.HERE, "out")})
        self.app = LiveApp(self.h)

    def tearDown(self):
        self.app.close()
        jr.TEST_PROVIDERS.pop(self.fp.netloc, None)
        self.fp.stop()
        self.h.cleanup()

    def no_key_anywhere(self, *answers):
        for a in answers:
            self.assertNotIn(KEY, json.dumps(a))
        st, s = self.app.get("/api/settings")
        st2, state = self.app.get("/api/state")
        self.assertNotIn(KEY, json.dumps(s) + json.dumps(state))
        self.assertEqual(files_hold(KEY), [])

    def test_typed_once_never_shown_again(self):
        a = self.app
        st, r = a.post("/api/providers/add", {"name": "Cloudy", "url": self.fp.url, "key": KEY, "concurrency": 3})
        self.assertEqual(st, 200, r)
        pid = r["id"]
        p = next(x for x in r["providers"] if x["id"] == pid)
        self.assertEqual((p["has_key"], p["host"], p["concurrency"], p["name"]), (True, "127.0.0.1", 3, "Cloudy"))
        self.no_key_anywhere(r)
        self.assertNotIn("key", json.loads(read(jr.CONFIG))["providers"][0])
        self.assertEqual(jr.KEYS.get(pid, "127.0.0.1"), KEY)
        st, r = a.post("/api/providers/key", {"id": pid, "key": "sk-test-9999"})        # Replace
        self.assertEqual((st, jr.KEYS.get(pid, "127.0.0.1")), (200, "sk-test-9999"))
        self.no_key_anywhere(r)
        st, r = a.post("/api/providers/unkey", {"id": pid})                             # Remove
        self.assertFalse(next(x for x in r["providers"] if x["id"] == pid)["has_key"])
        self.assertFalse(os.path.exists(jr.KEYFILE))

    def test_refusals_write_nothing(self):
        a = self.app
        st, r = a.post("/api/providers/add", {"name": "Cloudy", "url": "https://%s/v1" % ip(192, 168, 1, 4), "key": KEY})
        self.assertEqual((st, r["field"]), (400, "url"))
        st, r = a.post("/api/providers/add", {"name": "Cloudy", "url": self.fp.url, "key": "has a space"})
        self.assertEqual((st, r["field"]), (400, "key"))
        self.assertNotIn("has a space", r["error"])
        st, r = a.post("/api/providers/add", {"name": "", "url": self.fp.url, "key": KEY})
        self.assertEqual((st, r["field"]), (400, "name"))
        self.assertFalse(os.path.exists(jr.KEYFILE))
        st, r = a.post("/api/providers/add", {"name": "Cloudy", "url": self.fp.url, "key": KEY})
        self.assertEqual(st, 200)
        before = read(jr.KEYFILE)
        st, r = a.post("/api/providers/add", {"name": "cloudy", "url": self.fp.url, "key": "sk-test-2222"})
        self.assertEqual(st, 400)                                     # a name used twice: no second key kept
        self.assertEqual(read(jr.KEYFILE), before)
        st, r = a.post("/api/providers/key", {"id": "ffffffff", "key": KEY})
        self.assertEqual((st, r["error"]), (400, "no such provider"))

    def test_the_general_save_keeps_the_providers_and_removing_one_drops_its_key(self):
        a = self.app
        st, r = a.post("/api/providers/add", {"name": "Cloudy", "url": self.fp.url, "key": KEY})
        pid = r["id"]
        st, s = a.get("/api/settings")
        body = dict(s, providers=[], cloud_models=[], spend=dict(s["spend"], job_requests=7))
        st, r = a.post("/api/settings", body)                        # Settings' Save: the providers stay
        self.assertEqual(st, 200, r)
        st, s = a.get("/api/settings")
        self.assertEqual(([p["id"] for p in s["providers"]], s["spend"]["job_requests"]), ([pid], 7))
        self.assertEqual(s["picks"], [{"name": "NanoGPT", "url": "https://nano-gpt.com/api/v1"},
                                      {"name": "OpenRouter", "url": "https://openrouter.ai/api/v1"}])
        self.assertEqual(s["keys_why"], "")
        st, r = a.post("/api/providers/remove", {"id": pid})
        self.assertEqual((st, r["providers"]), (200, []))
        self.assertFalse(os.path.exists(jr.KEYFILE))
        self.assertTrue(wait(lambda: not any(k.startswith("cloud %s" % pid) and t.is_alive()
                                             for k, t in self.app.R.workers.items()), 5))


if __name__ == "__main__":
    unittest.main()
