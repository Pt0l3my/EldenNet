#!/usr/bin/env python3
"""The core suite shared out over four processes: a whole file each, a slow file case by case; together the whole suite.
Usage: corefiles.py [BINARY] [WORKERS]. Logs and times in $S/ctq; exit 0 only when every case ran and none failed."""
import concurrent.futures as cf, json, os, re, subprocess, sys, time, xml.etree.ElementTree as ET
S = os.environ['EN_S'] + '/'
T = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] else S + 'build-home/src/en-core/en_core_tests'
W = int(sys.argv[2]) if len(sys.argv) > 2 else 4
D = S + 'ctq/'; os.makedirs(D, exist_ok=True); K = S + 'ctq.json'
for f in os.listdir(D): os.unlink(D + f)
was = json.load(open(K)) if os.path.exists(K) else {}
cases = {}
for c in ET.fromstring(subprocess.run([T, '-ltc', '-r=xml'], capture_output=True, text=True).stdout).iter('TestCase'):
    cases.setdefault(re.sub(r'.*/tests/', '', c.get('filename')), []).append(c.get('name'))
total = sum(map(len, cases.values()))
units = []
for f, names in cases.items():
    if was.get(f, 0) > 40 and len(names) > 1 and len(set(names)) == len(names):
        units += [(f + '#%d' % i, ['-sf=*/tests/' + f, '-tc=' + re.sub(r'[,\\"]', '?', n)]) for i, n in enumerate(names)]
    else:
        units.append((f, ['-sf=*/tests/' + f]))
units.sort(key=lambda u: -was.get(u[0], 20))
def run(u):
    a = time.time(); r = subprocess.run(['nice', '-n', '10', T, *u[1]], capture_output=True, text=True)
    open(D + u[0].replace('/', '_') + '.txt', 'w').write(r.stdout + r.stderr)
    m = re.search(r'test cases:\s*(\d+) \|\s*(\d+) passed \|\s*(\d+) failed', r.stdout)
    return u[0], time.time() - a, r.returncode, int(m[1]) if m else 0, int(m[3]) if m else 1
a = time.time()
with cf.ThreadPoolExecutor(W) as ex: got = list(ex.map(run, units))
now = {u: t for u, t, *_ in got}
for f in cases:
    parts = [t for u, t in now.items() if u.startswith(f + '#')]
    if parts: now[f] = sum(parts)
json.dump({**was, **now}, open(K, 'w'))
bad = [u for u, _, e, _, n in got if e or n]; ran = sum(g[3] for g in got)
print('core: %d of %d cases ran, %d failed units, %.0f s' % (ran, total, len(bad), time.time() - a))
print('slowest: ' + ', '.join('%s %.0f' % (u, t) for u, t, *_ in sorted(got, key=lambda g: -g[1])[:4]))
for u in bad: print('FAILED ' + u)
sys.exit(0 if not bad and ran == total else 1)
