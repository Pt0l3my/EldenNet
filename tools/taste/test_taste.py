#!/usr/bin/env python3
"""taste.py on invented lines: the page never says which line is which, the sides are even, and the bar is the design's."""
import contextlib
import io
import json
import pathlib
import re
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import taste  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent


def lines(prepared=5):
    keys = []
    for card in ('one', 'two', 'three'):
        for moment, against in (('engaged', 'tarnished'), ('ally_fell', 'other'), ('greet_npc', 'own')):
            keys.append({'id': 'x2-%s-%s' % (card, moment), 'who': card, 'variant': 'v', 'label': 'Fighter ' + card,
                         'manner': 'Loud.', 'moment': moment, 'against': against,
                         'written': ['Written %s %s %d.' % (card, moment, i) for i in range(3)],
                         'prepared': [{'server': 's', 'model': m, 'line': 'Prepared %s %s %s %d.' % (m[:1], card, moment, i)}
                                      for m in ('alpha.gguf', 'beta.gguf') for i in range(prepared)]})
    return {'schema': 1, 'set': 'x2', 'keys': keys}


class Taste(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.at = pathlib.Path(self.dir.name)

    def run_it(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = taste.main([str(a) for a in args])
        return code, out.getvalue(), err.getvalue()

    def make(self, data, *more):
        (self.at / 'lines.json').write_text(json.dumps(data))
        return self.run_it('make', self.at / 'lines.json', '--model', 'alpha', '--out', self.at / 's.html', '--key',
                           self.at / 'k.json', *more)

    def shown(self):
        page = (self.at / 's.html').read_text()
        return json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', page, re.S)[1])

    def key(self):
        return json.loads((self.at / 'k.json').read_text())

    def rater(self, name, choose, sheet=None, **flags):
        key = self.key()
        answers = {str(n): {'pick': choose(n, q), 'met': [], 'place': []} for n, q in enumerate(key['questions'], 1)}
        for flag, marks in flags.items():
            for n, side in marks:
                answers[str(n)][flag].append(side)
        path = self.at / (name + '.json')
        path.write_text(json.dumps({'schema': 1, 'sheet': sheet or key['sheet'], 'rater': name, 'answers': answers}))
        return path

    def raters(self, count, choose, **flags):
        return [self.rater('rater%d' % i, choose, **(flags if i == 0 else {})) for i in range(count)]

    def test_the_page_is_blind_and_even(self):
        code, out, _ = self.make(lines())
        self.assertEqual(code, 0)
        self.assertIn('27 questions', out)
        shown, key = self.shown(), self.key()
        self.assertEqual(shown['sheet'], key['sheet'])
        self.assertEqual(len(shown['questions']), 27)
        for q, k in zip(shown['questions'], key['questions']):
            self.assertEqual(set(q), {'label', 'manner', 'moment', 'a', 'b'})
            other = 'b' if k['prepared'] == 'a' else 'a'
            self.assertTrue(q[k['prepared']].startswith('Prepared a'))  # the model asked for, and no other's line
            self.assertTrue(q[other].startswith('Written'))
        self.assertIn(sum(k['prepared'] == 'a' for k in key['questions']), (13, 14))
        self.assertEqual(len({q['a'] for q in shown['questions']} | {q['b'] for q in shown['questions']}), 54)
        page = (self.at / 's.html').read_text()
        for word in ('alpha', 'beta', '"prepared"', '"written"', 'x2-one', '@DATA@', '@COUNT@'):
            self.assertNotIn(word, page)
        self.assertNotIn('Prepared', json.dumps(key))  # and the key holds no line
        self.assertIn('another foe', json.dumps(shown))

    def test_the_same_lines_make_the_same_sheet_and_another_seed_another(self):
        self.make(lines())
        first = (self.at / 's.html').read_bytes()
        self.make(lines())
        self.assertEqual((self.at / 's.html').read_bytes(), first)
        self.make(lines(), '--seed', 2)
        self.assertNotEqual((self.at / 's.html').read_bytes(), first)

    def test_no_line_ends_the_data_early(self):
        data = lines()
        data['keys'][0]['written'][0] = 'Oh </script><b>no</b> <!--'
        self.make(data)
        self.assertIn('Oh </script><b>no</b> <!--', [q[s] for q in self.shown()['questions'] for s in 'ab'])

    def test_short_keys_and_lines_alike(self):
        data = lines()
        data['keys'][0]['prepared'] = data['keys'][0]['prepared'][:2]
        data['keys'][1]['prepared'][0]['line'] = data['keys'][1]['written'][0].upper()  # what a rater can't tell apart
        code, out, _ = self.make(data)
        self.assertEqual(code, 0)
        self.assertIn('26 questions', out)
        self.assertIn('short: x2-one-engaged: 2 of 3 pairs', out)
        self.assertEqual(self.make(lines(0))[0], 2)
        self.assertEqual(self.run_it('make', self.at / 'lines.json', '--model', 'a', '--out', self.at / 's', '--key',
                                     self.at / 'k')[0], 2)

    def test_the_bar(self):
        self.make(lines())
        prepared = lambda n, q: q['prepared']  # noqa: E731
        written = lambda n, q: 'b' if q['prepared'] == 'a' else 'a'  # noqa: E731
        code, out, _ = self.run_it('score', self.at / 'k.json', *self.raters(5, prepared))
        self.assertEqual(code, 0)
        self.assertIn('preferred: 135 of 135 (100%)', out)
        self.assertIn('X2: passed', out)
        code, out, _ = self.run_it('score', self.at / 'k.json', *self.raters(4, prepared))
        self.assertEqual(code, 1)
        self.assertIn('4 raters of the 5', out)
        code, out, _ = self.run_it('score', self.at / 'k.json', *self.raters(5, written))
        self.assertEqual(code, 1)
        self.assertIn('fewer than half', out)
        # Half is enough, and a question left open counts for neither.
        half = lambda n, q: '' if n == 27 else prepared(n, q) if n % 2 else written(n, q)  # noqa: E731
        code, out, _ = self.run_it('score', self.at / 'k.json', *self.raters(5, half))
        self.assertEqual(code, 0)
        self.assertIn('65 of 130 (50%)', out)
        self.assertIn('5 left open', out)

    def test_a_flag_holds_it_until_the_line_is_read(self):
        self.make(lines())
        key = self.key()['questions']
        rest = [n for n, q in enumerate(key, 1) if q['moment'] == 'greet_npc']
        fight = [n for n, q in enumerate(key, 1) if q['moment'] != 'greet_npc']
        side = lambda n: key[n - 1]['prepared']  # noqa: E731
        other = 'b' if side(fight[2]) == 'a' else 'a'
        # What holds it: met before, anywhere; a wrong place, in a fight. A flag on a written line holds nothing.
        files = self.raters(5, lambda n, q: q['prepared'], met=[(rest[0], side(rest[0])), (fight[2], other)],
                            place=[(rest[1], side(rest[1])), (fight[0], side(fight[0]))])
        code, out, _ = self.run_it('score', self.at / 'k.json', *files)
        self.assertEqual(code, 1)
        read = ', '.join(map(str, sorted((rest[0], fight[0]))))
        self.assertIn('to read, by question: %s\n' % read, out)
        self.assertIn('flagged: 1 as if they had met before, 2 for a wrong time or place (1 of them in a fight)', out)
        self.assertIn('flags on written lines: 1 and 0', out)
        code, out, _ = self.run_it('score', self.at / 'k.json', *files, '--cleared', str(rest[0]))
        self.assertEqual(code, 1)
        code, out, _ = self.run_it('score', self.at / 'k.json', *files, '--cleared', read.replace(' ', ''))
        self.assertEqual(code, 0)
        self.assertIn('read and cleared: 2', out)
        self.assertEqual(self.run_it('score', self.at / 'k.json', *files, '--cleared', '4;17')[0], 2)
        self.assertNotIn('Prepared a', out)

    def test_what_is_no_raters_file(self):
        self.make(lines())
        good = self.rater('rater1', lambda n, q: 'a')
        for change in ({'sheet': 'another'}, {'rater': 'A name'}, {'answers': {'99': {'pick': 'a'}}},
                       {'answers': {'1': {'pick': 'c'}}}, {'answers': {'1': {'pick': 'a', 'met': ['x']}}}, {'schema': 2}):
            bad = self.at / 'bad.json'
            bad.write_text(json.dumps({**json.loads(good.read_text()), **change}))
            self.assertEqual(self.run_it('score', self.at / 'k.json', bad)[0], 2, change)
        again = self.at / 'again.json'
        again.write_text(good.read_text())
        self.assertEqual(self.run_it('score', self.at / 'k.json', good, again)[0], 2)

    def test_the_page_asks_no_server(self):
        page = (HERE / 'page.html').read_text()
        self.assertIn("default-src 'none'", page)
        for word in ('http://', 'https://', 'src=', 'fetch(', 'innerHTML', 'XMLHttp', 'WebSocket', 'sendBeacon'):
            self.assertNotIn(word, page)


if __name__ == '__main__':
    unittest.main()
