#!/usr/bin/env python3
"""The Windows unit suites of both trees and Wine's heap check of the clang-cl ones, in lanes with a Wine prefix each.
usage: winepar.py ENGINE_DIR [LANES]. The core suite runs in three parts (doctest's -f and -l, the last part open-ended).
One that fails in a lane runs again alone, and both results are printed; exit 0 only when all passed in their lanes."""
import os, re, shutil, subprocess, sys, threading, time
S = os.environ['EN_S']
E = sys.argv[1]; LANES = int(sys.argv[2]) if len(sys.argv) > 2 else 4
WINE = '/usr/lib/wine/wine64'; BASE = S + '/wineprefix'; LOGS = S + '/wine-parts'
UNITS = ['en_core_tests', 'en_gal_tests', 'en_llm_tests', 'en_store_tests', 'en_overlay_tests', 'en_shell_tests',
         'en_launcher_tests', 'en_prompt_tests', 'en_proto_tests', 'en_augur_tests', 'en_devkit_tests']
HEAP = ['en_core_tests', 'en_store_tests', 'en_overlay_tests', 'en_shell_tests', 'en_launcher_tests']
shutil.rmtree(LOGS, ignore_errors=True); os.makedirs(LOGS)
def exe(tree, name):
    for d, dirs, files in os.walk(os.path.join(E, tree)):
        dirs[:] = [x for x in dirs if x != 'CMakeFiles']
        if name + '.exe' in files: return os.path.join(d, name + '.exe')
    sys.exit('no %s in %s' % (name, tree))
prefixes = []
for i in range(LANES):
    p = '%s/wineprefix-l%d' % (S, i)
    if not os.path.isdir(p): subprocess.run(['cp', '-a', BASE, p], check=True)
    prefixes.append(p)
def run(job, prefix, tag=''):
    kind, tree, name, part = job
    label = '%s-%s-%s%s' % (kind, tree, name, '' if part is None else '-%d' % part[0])
    env = {k: v for k, v in os.environ.items() if k != 'TMPDIR'}
    env['WINEPREFIX'] = prefix; env['WINEDEBUG'] = '-all,err+heap,warn+heap' if kind == 'heap' else '-all'
    f = exe(tree, name)
    cmd = [WINE, './' + name + '.exe'] + ([] if part is None else ['-f=%d' % part[1], '-l=%d' % part[2]])
    log = '%s/%s%s.log' % (LOGS, label, tag); t0 = time.monotonic()
    with open(log, 'w') as out:
        try: rc = subprocess.run(cmd, cwd=os.path.dirname(f), env=env, stdout=out, stderr=subprocess.STDOUT, timeout=1800).returncode
        except subprocess.TimeoutExpired: rc = 'timeout'
    text = open(log, encoding='utf-8', errors='replace').read()
    heap = text.count(':heap:') if kind == 'heap' else 0
    ok = rc == 0 and 'Status: SUCCESS' in text and heap == 0
    a = re.findall(r'assertions:\s*(\d+)', text)
    print('%s%s %s exit %s heap lines %d assertions %s %.0f s' % (label, tag, 'ok' if ok else 'FAILED', rc, heap, a[-1] if a else '?', time.monotonic() - t0), flush=True)
    return ok
def parts(tree):
    f = exe(tree, 'en_core_tests')
    env = {k: v for k, v in os.environ.items() if k != 'TMPDIR'}; env['WINEPREFIX'] = prefixes[0]; env['WINEDEBUG'] = '-all'
    out = subprocess.run([WINE, './en_core_tests.exe', '-c'], cwd=os.path.dirname(f), env=env, capture_output=True, text=True).stdout
    n = int(re.findall(r'(\d+)\s*$', out.strip())[-1]); k = (n + 2) // 3
    return [(0, 1, k), (1, k + 1, 2 * k), (2, 2 * k + 1, 1000000)]
jobs = []
for kind, tree, names in (('heap', 'build-cl', HEAP), ('units', 'build-win', UNITS), ('units', 'build-cl', UNITS)):
    for n in names: jobs += [(kind, tree, n, p) for p in (parts(tree) if n == 'en_core_tests' else [None])]
jobs.sort(key=lambda j: (j[2] != 'en_core_tests', j[0] != 'heap', UNITS.index(j[2])))  # the longest first
total = len(jobs); lock = threading.Lock(); bad = []
def lane(i):
    while True:
        with lock:
            if not jobs: return
            j = jobs.pop(0)
        if not run(j, prefixes[i]):
            with lock: bad.append(j)
threads = [threading.Thread(target=lane, args=(i,)) for i in range(LANES)]
[t.start() for t in threads]; [t.join() for t in threads]
for j in bad: run(j, prefixes[0], '.alone')
print('wine stage: %d of %d passed in their lanes' % (total - len(bad), total), flush=True)
sys.exit(1 if bad else 0)
