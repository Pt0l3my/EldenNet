"""Cloud providers (1.4): a provider's address is https and a public host name, added by hand - never an IP literal, a
name of this PC or a home network, nor a name that leads to one when it is reached; the tests' fake provider alone
may be plain http on loopback, by a switch the program never turns on. Their settings and 1.3.1's carried over, the
providers' model lists (prices only as given, vision only where said), and the small rules behind the requests."""
import json
import os
import socket
import time
import unittest

from _harness import Home, cfg_with, ip, jr, provider, read

ROUTER = "https://openrouter.ai/api/v1"


def lookup(*addrs):
    """A stand-in for getaddrinfo: the name leads to these addresses."""
    def f(host, port, family=0, type=0):
        return [(socket.AF_INET6 if ":" in a else socket.AF_INET, socket.SOCK_STREAM, 6, "",
                 (a, port, 0, 0) if ":" in a else (a, port)) for a in addrs]
    return f


class Addresses(unittest.TestCase):
    def test_the_forms_that_are_taken(self):
        for given, url, kind in (("https://nano-gpt.com/api/v1", "https://nano-gpt.com/api/v1", "nanogpt"),
                                 ("https://nano-gpt.com/api/v1/", "https://nano-gpt.com/api/v1", "nanogpt"),
                                 ("  https://OpenRouter.ai/api/v1/chat/completions ", ROUTER, "openrouter"),
                                 ("https://openrouter.ai/api/v1/models", ROUTER, "openrouter"),
                                 ("https://api.example-cloud.com:8443/v1", "https://api.example-cloud.com:8443/v1", "openai"),
                                 ("https://llm.xn--bcher-kva.ch", "https://llm.xn--bcher-kva.ch", "openai")):
            with self.subTest(given=given):
                u = jr.provider_url(given)
                self.assertEqual((u["url"], u["kind"], u["tls"]), (url, kind, True))

    def test_everything_else_is_refused_with_the_reason(self):
        for bad, why in (("http://nano-gpt.com/api/v1", "starts https://"),
                         ("ftp://nano-gpt.com/api/v1", "starts https://"),
                         ("https://127.0.0.1/v1", "never by an IP address"),
                         ("https://%s/v1" % ip(10, 1, 2, 3), "never by an IP address"),
                         ("https://8.8.8.8/v1", "never by an IP address"),
                         ("https://[::1]/v1", "never by an IP address"),
                         ("https://[2001:db8::1]/v1", "never by an IP address"),
                         ("https://2130706433/v1", "never by an IP address"),
                         ("https://0x7f000001/v1", "never by an IP address"),
                         ("https://127.1/v1", "never by an IP address"),
                         ("https://localhost/v1", "localhost is not a public host name"),
                         ("https://ai.localhost/v1", "not a public host name"),
                         ("https://%s.%s/v1" % ("ai-pc", "local"), "not a public host name"),
                         ("https://%s.%s/v1" % ("ai-pc", "lan"), "not a public host name"),
                         ("https://%s.%s/v1" % ("box", "home.arpa"), "not a public host name"),
                         ("https://%s.%s/v1" % ("llm", "internal"), "not a public host name"),
                         ("https://aipc/v1", "not a public host name"),
                         ("https://bad_name.com/v1", "not a public host name"),
                         ("https://-x.com/v1", "not a public host name"),
                         ("https://user:pw" + chr(64) + "nano-gpt.com/api/v1", "no user name or password"),
                         ("https://nano-gpt.com/api/v1?key=x", "no ? or # part"),
                         ("https://nano-gpt.com/api/v1#x", "no ? or # part"),
                         ("https://nano-gpt.com/api/../v1", "its API's base"),
                         ("https://nano-gpt.com/api v1", "its API's base"),
                         ("https://nano-gpt.com:0/v1", "port is 1 to 65535"),
                         ("https://nano-gpt.com:99999/v1", "https:// and a public host name"),
                         ("", "https:// and a public host name"), (5, "https:// and a public host name"),
                         ("https://" + "a" * 300 + ".com", "300 characters at most")):
            with self.subTest(bad=bad):
                with self.assertRaises(jr.Bad) as c:
                    jr.provider_url(bad)
                self.assertIn(why, str(c.exception))

    def test_the_tests_switch_alone_lets_a_loopback_fake_in(self):
        fp = provider()
        try:
            u = jr.provider_url(fp.url)
            self.assertEqual((u["tls"], u["host"], u["port"], u["kind"]), (False, "127.0.0.1", fp.port, "openrouter"))
            del jr.TEST_PROVIDERS[fp.netloc]                        # as the shipped program has it: empty
            with self.assertRaises(jr.Bad) as c:
                jr.provider_url(fp.url)
            self.assertIn("starts https://", str(c.exception))
            with self.assertRaises(jr.Bad):
                jr.provider_url("https://" + fp.netloc + "/api/v1")
            with self.assertRaises(jr.Bad):                         # and nothing is reached over http without it
                jr.provider_conn(dict(u, tls=False), 1)
        finally:
            jr.TEST_PROVIDERS.pop(fp.netloc, None)
            fp.stop()

    def test_a_name_that_leads_home_is_never_reached(self):
        self.assertEqual(len(jr.public_addrs("api.example-cloud.com", 443, lookup("93.184.215.14"))), 1)
        self.assertEqual(len(jr.public_addrs("api.example-cloud.com", 443, lookup("2606:4700::6810:84e5"))), 1)
        for addr, why in (("127.0.0.1", "this PC"), ("::1", "this PC"), (ip(192, 168, 1, 20), "private"),
                          (ip(10, 0, 0, 8), "private"), (ip(169, 254, 1, 1), "private"), (ip(100, 64, 0, 1), "private"),
                          ("fd00::5", "private"), ("::ffff:" + ip(192, 168, 1, 2), "private"), ("0.0.0.0", "private"),
                          ("224.0.0.1", "private"), ("240.0.0.1", "private")):
            with self.subTest(addr=addr):
                with self.assertRaises(jr.Bad) as c:
                    jr.public_addrs("api.example-cloud.com", 443, lookup("93.184.215.14", addr))
                self.assertIn(why, str(c.exception))
                self.assertIn("nothing was sent", str(c.exception))

        def fails(*a):
            raise socket.gaierror("no such name")
        with self.assertRaises(jr.Bad) as c:
            jr.public_addrs("api.example-cloud.com", 443, fails)
        self.assertIn("does not resolve", str(c.exception))

    def test_a_request_to_a_name_that_leads_home_sends_nothing(self):
        real = jr.public_addrs
        jr.public_addrs = lambda host, port, given=None: real(host, port, lookup("127.0.0.1"))
        try:
            p = dict(jr.provider_url("https://api.example-cloud.com/v1"), id="a0b1c2d3", name="Cloudy")
            up = jr.CloudUpstream(p, "sk-test-0000", {"model": "m", "messages": []}, 5)
            kind, x = up.run(lambda c, r: None)
            self.assertEqual(kind, "blocked")
            self.assertIn("leads to this PC", x)
        finally:
            jr.public_addrs = real


class Settings(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.fp = provider()

    def tearDown(self):
        jr.TEST_PROVIDERS.pop(self.fp.netloc, None)
        self.fp.stop()
        self.h.cleanup()

    def provs(self, **kw):
        p = {"id": "a0b1c2d3", "name": "Cloudy", "url": self.fp.url, "concurrency": 2}
        p.update(kw)
        return p

    def test_providers_models_and_caps_are_checked_whole(self):
        s = jr.settings_check({"servers": [{"url": "http://127.0.0.1:1236", "name": "writer"}],
                               "providers": [self.provs(name="  Cloudy  ")],
                               "cloud_models": [{"id": "c0de0001", "provider": "a0b1c2d3", "model": "example/text-12b",
                                                 "name": "mini", "vision": True, "ctx": 8192,
                                                 "prices": {"in": 0.1, "out": 0.4}, "check": True}],
                               "spend": {"job_requests": 5, "job_usd": 0.5}})
        self.assertEqual(s["providers"], [self.provs()])
        self.assertEqual(s["cloud_models"][0]["name"], "mini")
        self.assertEqual(s["spend"], {"job_requests": 5, "job_usd": 0.5, "session_requests": 300, "session_usd": 3.0})
        self.assertNotIn("key", json.dumps(s))
        m = {"id": "c0de0001", "provider": "a0b1c2d3", "model": "example/text-12b", "name": ""}
        for bad, field in (({"providers": "x"}, "providers"),
                           ({"providers": [self.provs(id="XYZ")]}, "providers.0"),
                           ({"providers": [self.provs(), self.provs()]}, "providers.1"),
                           ({"providers": [self.provs(), self.provs(id="b0b1c2d3", name="cloudy")]}, "providers.1"),
                           ({"providers": [self.provs(name="")]}, "providers.0"),
                           ({"providers": [self.provs(url="http://nano-gpt.com/api/v1")]}, "providers.0"),
                           ({"providers": [self.provs(url="https://%s/v1" % ip(192, 168, 1, 5))]}, "providers.0"),
                           ({"providers": [self.provs(concurrency=0)]}, "providers.0"),
                           ({"providers": [self.provs(concurrency=True)]}, "providers.0"),
                           ({"providers": [self.provs(concurrency=9)]}, "providers.0"),
                           ({"providers": [self.provs()], "cloud_models": [dict(m, provider="ffffffff")]}, "cloud_models.0"),
                           ({"providers": [self.provs()], "cloud_models": [dict(m, model="has space")]}, "cloud_models.0"),
                           ({"providers": [self.provs()], "cloud_models": [m, dict(m, id="c0de0002")]}, "cloud_models.1"),
                           ({"providers": [self.provs()], "cloud_models": [dict(m, name="bad name")]}, "cloud_models.0"),
                           ({"providers": [self.provs()], "cloud_models": [dict(m, prices={"in": "cheap", "out": 1})]},
                            "cloud_models.0"),
                           ({"spend": {"job_requests": -1}}, "spend.job_requests"),
                           ({"spend": {"session_usd": "five"}}, "spend.session_usd"),
                           ({"spend": {"job_usd": True}}, "spend.job_usd")):
            with self.subTest(bad=bad):
                with self.assertRaises(jr.Bad) as c:
                    jr.settings_check(bad)
                self.assertEqual(c.exception.field, field)

    def test_131_settings_carry_over_with_no_provider_and_the_caps_on(self):
        old = {"port": 0, "panel_dir": "", "panel_servers": "auto",
               "servers": [{"url": "http://127.0.0.1:1236", "name": "writer"}],
               "scan": {"host": "127.0.0.1", "from": 1200, "to": 1299},
               "defaults": {"max_tokens": 256, "temperature": 0.8, "thinking": False},
               "caps": {"file_mb": 2, "items": 2000, "runs": 5000, "max_tokens": 2048, "timeout_s": 300},
               "output_dir": os.path.join(jr.HERE, "out"), "autopause_min": 10, "include_messages": True}
        self.h.write_settings(old)
        s = jr.settings_load()
        self.assertEqual({k: s[k] for k in old if k != "servers"}, {k: v for k, v in old.items() if k != "servers"})
        self.assertEqual(s["servers"], [{"url": "http://127.0.0.1:1236"}])   # 1.8: the address; its name let go
        self.assertEqual((s["providers"], s["cloud_models"]), ([], []))
        self.assertEqual(s["spend"], jr.defaults()["spend"])
        self.assertEqual(read(jr.STARTLOG).count("\n"), 1)            # one thing to say: the name let go
        self.assertIn("1.8 names each server by the model it has loaded: 1 name typed in Settings let go", read(jr.STARTLOG))
        self.assertFalse(os.path.exists(jr.KEYFILE))

    def test_an_update_never_writes_the_keys_file(self):
        self.assertTrue(jr.never_touched("llm_jobrunner.keys.json"))
        self.assertTrue(jr.never_touched("LLM_Jobrunner.Keys.json"))
        self.assertEqual(os.path.dirname(jr.KEYFILE), os.path.dirname(jr.CONFIG))     # beside the settings


class Models(unittest.TestCase):
    def test_openrouters_list(self):
        from fakes import ROUTER_MODELS
        got = {m["id"]: m for m in jr.parse_models({"data": ROUTER_MODELS + [{"id": 5}, "x", {"id": "a b"}]}, "openrouter")}
        self.assertEqual(sorted(got), ["example/auto", "example/free-8b", "example/text-12b", "example/vision-27b"])
        v = got["example/vision-27b"]
        self.assertEqual((v["vision"], v["ctx"], v["name"]), (True, 32768, "Example: Vision 27B"))
        self.assertEqual(v["prices"], {"in": 0.2, "out": 0.8})          # per token as text: per million here
        self.assertEqual(got["example/text-12b"]["prices"], {"in": 0.1, "out": 0.4})
        self.assertFalse(got["example/text-12b"]["vision"])
        self.assertIsNone(got["example/auto"]["prices"])               # "-1": a price that varies, never guessed
        self.assertIsNone(got["example/free-8b"]["prices"])            # none given

    def test_nanogpts_list(self):
        from fakes import NANO_MODELS
        got = {m["id"]: m for m in jr.parse_models({"object": "list", "data": NANO_MODELS}, "nanogpt")}
        self.assertEqual(got["example-vision-27b"]["prices"], {"in": 0.2, "out": 0.8})
        self.assertTrue(got["example-vision-27b"]["vision"])
        self.assertFalse(got["example-text-12b"]["vision"])
        bare = jr.parse_models({"data": [{"id": n["id"], "object": "model"} for n in NANO_MODELS]}, "nanogpt")
        self.assertEqual([(m["prices"], m["vision"], m["ctx"]) for m in bare], [(None, False, None)] * 2)

    def test_a_price_is_never_guessed(self):
        for pricing, kind in (({"prompt": "0.0000001", "completion": "0.0000004"}, "openai"),    # no unit said
                              ({"prompt": 0.1, "completion": 0.4, "unit": "per_request"}, "nanogpt"),
                              ({"prompt": 0.1, "completion": 0.4, "currency": "EUR", "unit": "per_million_tokens"}, "x"),
                              ({"prompt": 0.1, "unit": "per_million_tokens"}, "nanogpt"),
                              ({"prompt": True, "completion": 0.4, "unit": "per_million_tokens"}, "nanogpt"),
                              ({"prompt": "free", "completion": "0", "unit": "per_token"}, "openai"),
                              ("cheap", "openrouter")):
            with self.subTest(pricing=pricing):
                self.assertIsNone(jr.model_prices({"pricing": pricing}, kind))
        self.assertEqual(jr.model_prices({"pricing": {"prompt": "2e-7", "completion": "8e-7", "request": "0.005",
                                                      "unit": "per_token"}}, "openai"),
                         {"in": 0.2, "out": 0.8, "req": 0.005})

    def test_vision_only_where_the_list_says_so(self):
        self.assertTrue(jr.model_vision({"architecture": {"modality": "text+image->text"}}))
        self.assertTrue(jr.model_vision({"capabilities": {"vision": True}}))
        self.assertTrue(jr.model_vision({"input_modalities": ["image", "text"]}))
        for m in ({}, {"architecture": {"modality": "text->image"}}, {"capabilities": {"vision": "yes"}},
                  {"architecture": {"input_modalities": "image"}}):
            self.assertFalse(jr.model_vision(m), m)

    def test_odd_answers(self):
        for j in ([], {"data": {"id": "x"}}, {"models": []}, "x", 5):
            with self.subTest(j=j):
                if isinstance(j, list):
                    self.assertEqual(jr.parse_models(j, "openai"), [])
                else:
                    with self.assertRaises(jr.Bad):
                        jr.parse_models(j, "openai")


class Rules(unittest.TestCase):
    def test_the_request_for_a_cloud_model(self):
        p = {"max_tokens": 64, "temperature": 0.2, "thinking": True, "seed": 3, "top_k": 9}
        b = jr.cloud_body("example/text-12b", [{"role": "user", "content": "hi"}], p, "openrouter")
        self.assertEqual(b["model"], "example/text-12b")
        self.assertEqual((b["stream"], b["stream_options"], b["usage"], b["reasoning"]),
                         (True, {"include_usage": True}, {"include": True}, {"enabled": True}))
        self.assertEqual((b["max_tokens"], b["temperature"], b["seed"], b["top_k"]), (64, 0.2, 3, 9))
        for k in ("cache_prompt", "chat_template_kwargs", "enable_thinking", "reasoning_effort"):
            self.assertNotIn(k, b)                                     # a llama-server's own fields stay home
        b = jr.cloud_body("m", [], dict(p, thinking=False), "nanogpt")
        self.assertNotIn("reasoning", b)
        self.assertNotIn("usage", b)
        self.assertNotIn("reasoning", jr.cloud_body("m", [], p, "openai"))

    def test_retry_after(self):
        self.assertEqual(jr.retry_wait("7", 1), 7)
        self.assertEqual(jr.retry_wait(None, 1), jr.RETRY_S[0])
        self.assertEqual(jr.retry_wait("soon", 2), jr.RETRY_S[1])
        self.assertIsNone(jr.retry_wait("3600", 1))                    # past RETRY_AFTER_MAX: it fails instead
        when = time.strftime("%a, %d %b %Y %H:%M:%S GMT", time.gmtime(time.time() + 30))
        self.assertTrue(20 <= jr.retry_wait(when, 1) <= 31)

    def test_a_key_split_across_pieces_never_streams_back(self):
        jr._SECRETS.add("sk-test-0000")
        h = jr.Holdback()
        out = "".join(h.feed(x) for x in ("The key is sk-te", "st-0", "000, and sk-test-", "0000 again.")) + h.end()
        self.assertEqual(out, "The key is [key], and [key] again.")
        self.assertEqual(jr.said("no key: sk-test-0000 here"), "no key: [key] here")
        self.assertEqual(jr.scrub("x sk-test-0000 y"), "x [key] y")

    def test_an_estimate_uses_list_prices_and_max_tokens_alone(self):
        r = {"messages": [{"role": "user", "content": "x" * 400}], "params": {"max_tokens": 100}}
        self.assertAlmostEqual(jr.estimate_usd(r, {"in": 1.0, "out": 2.0}), (108 * 1.0 + 100 * 2.0) / 1e6)
        self.assertAlmostEqual(jr.estimate_usd(r, {"in": 1.0, "out": 2.0, "req": 0.01}), 0.01 + 308e-6)

    def test_a_cap_and_a_retry_never_pass_three_sends(self):
        self.assertEqual(jr.CLOUD_TRIES, 3)
        c = cfg_with([])
        self.assertEqual(c["spend"], {"job_requests": 100, "job_usd": 1.0, "session_requests": 300, "session_usd": 3.0})


if __name__ == "__main__":
    unittest.main()
