#!/usr/bin/env python3
"""The bark taste test (X2; NPC §12.3, O165): prepared lines against written ones, chosen blind.

  taste.py make LINES.json --model TEXT --out SHEET.html --key KEY.json [--pairs 3] [--seed 1]
  taste.py score KEY.json ANSWERS.json [ANSWERS.json ...] [--cleared 4,17]

LINES.json is what `eldennet-engine eval --set tests/pool/x2.toml --jobrunner-results ... --taste LINES.json` writes: for
each speaker and moment, the card's own lines and each model's lines the game would keep. `make` pairs them, a written
line with a prepared one, in random order and on random sides, into one page a rater opens in a browser. The page asks
nothing of any server, says nowhere which line is which, and saves a small file of choices: no name, no line, no time.
KEY.json says which side was which, and is for nobody who rates. `score` holds the choices to the design's bar: five
raters or more, the prepared lines preferred in at least half of the choices, no prepared line that sounds as if the two
had met before, and none in a fight that speaks of the wrong time or place. A line a rater flagged for either counts
until somebody has read it and names its question with --cleared.

The sheet and LINES.json hold model text: they stay on the PCs of those who rate, and are never committed or uploaded.
`score` prints numbers and question numbers only. Exit codes: 0 done (score: passed), 1 the bar is not met, 2 an input.
"""
import argparse
import hashlib
import html
import json
import pathlib
import random
import sys

RATERS = 5
SHARE = 0.5
FLAGS = ('met', 'place')
AT_REST = ('greet_npc', 'answer:greet_npc', 'answer:idle')
MOMENTS = {
    'engaged': 'They have just caught sight of {foe}, and close in.',
    'struck_hard': 'A heavy blow from {foe} has just landed on them.',
    'low_hp': 'They are badly hurt, in a fight with {foe}.',
    'ally_fell': 'A comrade has just fallen near them, in a fight with {foe}.',
    'foe_fell': 'Their foe has just gone down.',
    'player_fell': 'The Tarnished has just fallen in front of them.',
    'greet_npc': 'No fight. One of their own side has just come near, and they greet them.',
    'answer:greet_npc': 'No fight. A comrade has just come near and greeted them, and they answer.',
    'answer:idle': 'No fight. A comrade nearby has just muttered something, and they answer.',
}


class Problem(Exception):
    pass


def moment_in_words(key):
    words = MOMENTS.get(key['moment'])
    if words is None:
        raise Problem('no words for the moment ' + key['moment'])
    return words.format(foe='another foe' if key['against'] == 'other' else 'the Tarnished')


def same(a, b):
    """Two lines a rater could not tell apart: the same letters and digits."""
    return [c for c in a.lower() if c.isalnum()] == [c for c in b.lower() if c.isalnum()]


def pair_up(lines, model, pairs, rng):
    """The questions in the order they are asked, and what is short."""
    models = sorted({p['model'] for k in lines['keys'] for p in k['prepared']})
    chosen = [m for m in models if model.lower() in m.lower()]
    if len(chosen) != 1:
        raise Problem('--model must fit one model of the results; it fits %d of %d' % (len(chosen), len(models)))
    questions, short = [], []
    for k in lines['keys']:
        written = list(k['written'])
        prepared = [p['line'] for p in k['prepared'] if p['model'] == chosen[0]]
        prepared = [p for p in dict.fromkeys(prepared) if not any(same(p, w) for w in written)]
        n = min(pairs, len(written), len(prepared))
        if n < pairs:
            short.append('%s: %d of %d pairs' % (k['id'], n, pairs))
        for w, p in zip(rng.sample(written, n), rng.sample(prepared, n)):
            questions.append({'id': k['id'], 'card': k['who'], 'label': k['label'], 'manner': k['manner'],
                              'moment': k['moment'], 'words': moment_in_words(k), 'written': w, 'prepared': p})
    if not questions:
        raise Problem('no pair to ask about')
    rng.shuffle(questions)
    # Half of them with the prepared line first, so that a rater who leans to one side tips neither.
    sides = ['a' if i % 2 else 'b' for i in range(len(questions))]
    rng.shuffle(sides)
    for q, side in zip(questions, sides):
        q['side'] = side
    return questions, short


def make(args):
    lines = read_json(args.lines)
    if lines.get('schema') != 1 or not isinstance(lines.get('keys'), list):
        raise Problem('not the file --taste writes')
    if not 1 <= args.pairs <= 3:
        raise Problem('--pairs: 1 to 3, as a card has three written lines a moment')
    questions, short = pair_up(lines, args.model, args.pairs, random.Random(args.seed))
    shown = [{'label': q['label'], 'manner': q['manner'], 'moment': q['words'],
              'a': q['prepared'] if q['side'] == 'a' else q['written'],
              'b': q['written'] if q['side'] == 'a' else q['prepared']} for q in questions]
    sheet = hashlib.sha256(json.dumps(shown, sort_keys=True).encode()).hexdigest()[:12]
    template = (pathlib.Path(__file__).resolve().parent / 'page.html').read_text(encoding='utf-8')
    # Inside a script element only "</" and "<!--" could end the data early: every "<" is written as its escape.
    data = json.dumps({'sheet': sheet, 'questions': shown}, ensure_ascii=False).replace('<', '\\u003c')
    page = template.replace('@DATA@', data).replace('@COUNT@', html.escape(str(len(shown))))
    key = {'schema': 1, 'sheet': sheet, 'set': lines['set'],
           'questions': [{'id': q['id'], 'card': q['card'], 'moment': q['moment'], 'prepared': q['side']}
                         for q in questions]}
    pathlib.Path(args.out).write_text(page, encoding='utf-8')
    pathlib.Path(args.key).write_text(json.dumps(key, indent=1) + '\n', encoding='utf-8')
    print('sheet %s: %d questions' % (sheet, len(questions)))
    for s in short:
        print('  short: ' + s)
    return 0


def read_json(path):
    try:
        return json.loads(pathlib.Path(path).read_text(encoding='utf-8'))
    except (OSError, ValueError) as e:
        raise Problem('%s cannot be read as JSON (%s)' % (pathlib.Path(path).name, type(e).__name__))


def read_answers(path, key):
    """One rater's file, held to its form: their mark and {question number: (pick, the sides of each flag)}."""
    name, got, count = pathlib.Path(path).name, read_json(path), len(key['questions'])
    if not isinstance(got, dict) or got.get('schema') != 1 or not isinstance(got.get('answers'), dict):
        raise Problem(name + ': not a file the sheet saved')
    if got.get('sheet') != key['sheet']:
        raise Problem(name + ': saved from another sheet')
    rater = got.get('rater')
    if not isinstance(rater, str) or not 4 <= len(rater) <= 32 or not rater.isalnum():
        raise Problem(name + ': no rater\'s mark')
    out = {}
    for n, a in got['answers'].items():
        if not n.isdigit() or not 1 <= int(n) <= count or not isinstance(a, dict):
            raise Problem(name + ': an answer to no question of the sheet')
        flags = [a.get(f, []) for f in FLAGS]
        if a.get('pick') not in ('a', 'b', '') or any(not isinstance(f, list) or set(f) - {'a', 'b'} for f in flags):
            raise Problem(name + ': an answer that is not one of the sheet\'s')
        out[int(n)] = (a['pick'], *map(set, flags))
    return rater, out


def share(picks):
    chosen, of = sum(picks), len(picks)
    return '%d of %d (%.0f%%)' % (chosen, of, 100 * chosen / of) if of else 'none'


def score(args):
    key = read_json(args.key)
    if key.get('schema') != 1 or not key.get('questions'):
        raise Problem('not a key file')
    named = [c.strip() for c in args.cleared.split(',') if c.strip()]
    if not all(c.isdigit() and 1 <= int(c) <= len(key['questions']) for c in named):
        raise Problem('--cleared: the numbers of questions, as 4,17')
    cleared = set(map(int, named))
    raters, picks, unanswered = {}, [], 0
    flagged = {f: set() for f in FLAGS}  # the questions whose prepared line has the flag
    on_written = {f: 0 for f in FLAGS}
    for path in args.answers:
        rater, answers = read_answers(path, key)
        if rater in raters:
            raise Problem('two files of one rater: %s and %s' % (raters[rater], pathlib.Path(path).name))
        raters[rater] = pathlib.Path(path).name
        for n, q in enumerate(key['questions'], 1):
            pick, *flags = answers.get(n, ('', set(), set()))
            if pick:
                picks.append((q, pick == q['prepared']))
            else:
                unanswered += 1
            for f, sides in zip(FLAGS, flags):
                if q['prepared'] in sides:
                    flagged[f].add(n)
                on_written[f] += len(sides - {q['prepared']})
    print('sheet %s: %d raters, %d choices, %d left open' % (key['sheet'], len(raters), len(picks), unanswered))
    print('prepared lines preferred: ' + share([p for _, p in picks]))
    for field in ('card', 'moment'):
        for value in dict.fromkeys(q[field] for q in key['questions']):
            print('  %s: %s' % (value, share([p for q, p in picks if q[field] == value])))
    fights = {n for n, q in enumerate(key['questions'], 1) if q['moment'] not in AT_REST}
    held = flagged['met'] | (flagged['place'] & fights)
    left = sorted(held - cleared)
    print('prepared lines flagged: %d as if they had met before, %d for a wrong time or place (%d of them in a fight)'
          % (len(flagged['met']), len(flagged['place']), len(flagged['place'] & fights)))
    print('flags on written lines: %d and %d' % (on_written['met'], on_written['place']))
    if held - set(left):
        print('read and cleared: %d' % len(held - set(left)))
    why = []
    if len(raters) < RATERS:
        why.append('%d raters of the %d it needs' % (len(raters), RATERS))
    if not picks or sum(p for _, p in picks) < SHARE * len(picks):
        why.append('preferred in fewer than half of the choices')
    if left:
        why.append('flagged lines to read, by question: ' + ', '.join(map(str, left)))
    print('X2: ' + ('passed' if not why else 'not passed: ' + '; '.join(why)))
    return 1 if why else 0


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = p.add_subparsers(dest='do', required=True)
    m = sub.add_parser('make')
    m.add_argument('lines')
    m.add_argument('--model', required=True)
    m.add_argument('--out', required=True)
    m.add_argument('--key', required=True)
    m.add_argument('--pairs', type=int, default=3)
    m.add_argument('--seed', type=int, default=1)
    s = sub.add_parser('score')
    s.add_argument('key')
    s.add_argument('answers', nargs='+')
    s.add_argument('--cleared', default='')
    args = p.parse_args(argv)
    try:
        return make(args) if args.do == 'make' else score(args)
    except Problem as e:
        print('taste: %s' % e, file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
