#!/usr/bin/env python3
"""The 19 fake-game cases (or, with FG_ALL set, those and every GraceUI case) of a ctest tree in three lanes, each lane with a Wine prefix of its own.
usage: fg19par.py BUILD_DIR [LANES]. The commands are ctest's own, the prefix alone replaced. A case that fails in a lane
runs again alone, and both results are printed; the exit code is 0 only when every case passed in its lane."""
import json, os, shutil, subprocess, sys, threading, time
S = os.environ['EN_S']
B = sys.argv[1]; LANES = int(sys.argv[2]) if len(sys.argv) > 2 else 3
R = r'fakegame\.(prefix|launcher-eldennet|launcher-eldennet-graceui-(talk.*|chatbox.*)|launcher-eldennet-read-families)$'
if os.environ.get('FG_ALL'): R = r'fakegame\.(prefix|launcher-eldennet|launcher-eldennet-graceui.*|launcher-eldennet-read-(families|graceui)|gal-.*)$'
if os.environ.get('FG_ALL') == '2': R = r'fakegame\..*'  # every case, the reading ones and the launcher's too
BASE = S + '/wineprefix'; LOGS = S + '/fg19-parts'
shutil.rmtree(LOGS, ignore_errors=True); os.makedirs(LOGS)
tests = json.loads(subprocess.run(['ctest', '--show-only=json-v1', '-R', R], cwd=B, capture_output=True, text=True, check=True).stdout)['tests']
def props(t): return {p['name']: p['value'] for p in t.get('properties', [])}
setup = [t for t in tests if t['name'] == 'fakegame.prefix'][0]
cases = [t for t in tests if t is not setup]
skip = set(open(os.environ['FG_SKIP']).read().split()) if os.environ.get('FG_SKIP') else set()  # passed already on the same build
assert skip <= {t['name'] for t in cases}, skip
cases = [t for t in cases if t['name'] not in skip]
print('cases', len(cases) + 1, 'lanes', LANES, flush=True)
def run(t, prefix, tag=''):
    cmd = [prefix if a == BASE else a for a in t['command']]
    assert prefix in cmd, t['name']
    p = props(t); env = dict(os.environ)
    for kv in p.get('ENVIRONMENT', []):
        k, v = kv.split('=', 1); env[k] = v
    t0 = time.monotonic()
    with open('%s/%s%s.log' % (LOGS, t['name'], tag), 'w') as out:
        try: rc = subprocess.run(cmd, cwd=p.get('WORKING_DIRECTORY', B), env=env, stdout=out, stderr=subprocess.STDOUT, timeout=p.get('TIMEOUT', 480)).returncode
        except subprocess.TimeoutExpired: rc = 'timeout'
    print('%s%s exit %s %.0f s' % (t['name'], tag, rc, time.monotonic() - t0), flush=True)
    return rc
prefixes = []
for i in range(LANES):
    p = '%s/wineprefix-l%d' % (S, i)
    if not os.path.isdir(p): subprocess.run(['cp', '-a', BASE, p], check=True)
    if run(setup, p, '.l%d' % i) != 0: sys.exit('the prefix setup failed')
    prefixes.append(p)
# The longest first, so that no lane ends alone.
cases.sort(key=lambda t: 'read-families' not in t['name'])
lock = threading.Lock(); results = {}
def lane(i):
    time.sleep(3 * i)
    while True:
        with lock:
            if not cases: return
            t = cases.pop(0)
        results[t['name']] = (run(t, prefixes[i]), t)
threads = [threading.Thread(target=lane, args=(i,)) for i in range(LANES)]
[t.start() for t in threads]; [t.join() for t in threads]
bad = [t for rc, t in results.values() if rc != 0]
for t in bad: run(t, prefixes[0], '.alone')
print('fakegame parallel: %d of %d passed in their lanes%s' % (len(results) + 1 - len(bad), len(results) + 1, ''.join(' FAILED ' + t['name'] for t in bad)), flush=True)
sys.exit(1 if bad else 0)
