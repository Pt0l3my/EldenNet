"""Servers by address (1.3, A.1): only loopback, private and link-local IP literals, or localhost; anything else is
refused with the reason. The review's item 22 (the AI PC check was wider than home networks) is covered here too."""
import unittest

from _harness import ip, jr


class HostRules(unittest.TestCase):
    def test_home_networks_are_taken(self):
        for h in ("127.0.0.1", "127.9.8.7", ip(10, 1, 2, 3), ip(10, 255, 255, 254), ip(172, 16, 0, 1),
                  ip(172, 31, 255, 254), ip(192, 168, 0, 20), ip(169, 254, 10, 20), "::1", "fd00::5", "fc00::1",
                  "fe80::1", "fe80::1%eth0", "fe80::1%12", "[fd12:3456::9]", "localhost", "LocalHost"):
            with self.subTest(h=h):
                self.assertTrue(jr.host_check(h))

    def test_everything_else_is_refused_with_the_rule(self):
        for h in (ip(172, 15, 255, 255), ip(172, 32, 0, 1), ip(192, 169, 0, 1), ip(100, 64, 0, 1),
                  ip(198, 18, 0, 1), "8.8.8.8", "0.0.0.0", "255.255.255.255", "192.0.2.10", "::", "2001:db8::1",
                  "fec0::1", "::ffff:" + ip(10, 0, 0, 1), "example.com", "my-pc", "", "   ",
                  ip(10, 1, 2, 3) + "%eth0", "fd00::1%eth0", "fe80::1%bad zone"):
            with self.subTest(h=h):
                with self.assertRaises(jr.Bad) as c:
                    jr.host_check(h)
                self.assertTrue(str(c.exception))

    def test_the_refusal_names_the_networks(self):
        with self.assertRaises(jr.Bad) as c:
            jr.host_check("8.8.8.8")
        for net in ("127/8", "10/8", "172.16/12", "192.168/16", "169.254/16", "::1", "fc00::/7", "fe80::/10",
                    "localhost"):
            self.assertIn(net, str(c.exception))


class Urls(unittest.TestCase):
    def test_forms_that_are_taken(self):
        a = ip(192, 168, 0, 20)
        cases = {"http://%s:1236" % a: a + ":1236", "http://%s:1236/" % a: a + ":1236", a + ":1238": a + ":1238",
                 "  http://127.0.0.1:8080  ": "127.0.0.1:8080", "http://[fd00::5]:1236": "[fd00::5]:1236",
                 "http://[fe80::1%25eth0]:1236": "[fe80::1%eth0]:1236", "http://localhost:1236": "localhost:1236",
                 "HTTP://127.0.0.1:1": "127.0.0.1:1"}
        for u, key in cases.items():
            with self.subTest(u=u):
                self.assertEqual(jr.server_url(u)[0], key)

    def test_forms_that_are_refused(self):
        a = ip(10, 1, 2, 3)
        for u in ("https://%s:1236" % a, "ftp://%s:21" % a, "http://%s" % a, "http://%s:0" % a,
                  "http://%s:65536" % a, "http://%s:1236/v1" % a, "http://%s:1236?x=1" % a, "http://user@%s:1236" % a,
                  "http://8.8.8.8:1236", "http://example.com:1236", "", None, 1236, "http://[fd00::5:1236",
                  "http://%s:12a" % a):
            with self.subTest(u=u):
                with self.assertRaises(jr.Bad):
                    jr.server_url(u)

    def test_localhost_is_never_looked_up(self):
        self.assertEqual(jr.connect_host("localhost"), "127.0.0.1")
        self.assertEqual(jr.connect_host("fd00::5"), "fd00::5")


if __name__ == "__main__":
    unittest.main()
