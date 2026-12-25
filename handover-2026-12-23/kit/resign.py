"""Recreates, signed, every commit of BASE..TIP that is unsigned or stands on one; trees, messages, names and dates stay."""
import os, subprocess, sys
R, BASE, TIP = sys.argv[1:4]
def git(*a, inp=None, env=None):
    r = subprocess.run(['git', '-C', R, *a], input=inp, capture_output=True, env=dict(os.environ, **(env or {})))
    if r.returncode: sys.exit('git %s: %s' % (a[0], r.stderr.decode()[-300:]))
    return r.stdout
new = {}
for c in git('rev-list', '--topo-order', '--reverse', '%s..%s' % (BASE, TIP)).decode().split():
    raw = git('cat-file', 'commit', c); head, msg = raw.split(b'\n\n', 1)
    parents = [l.split()[1].decode() for l in head.split(b'\n') if l.startswith(b'parent ')]
    if b'\ngpgsig ' in head and not any(p in new for p in parents): continue
    an, ae, ad, cn, ce, cd = git('show', '-s', '--format=%an%n%ae%n%ad%n%cn%n%ce%n%cd', '--date=raw', c).decode().strip().split('\n')
    env = dict(GIT_AUTHOR_NAME=an, GIT_AUTHOR_EMAIL=ae, GIT_AUTHOR_DATE=ad, GIT_COMMITTER_NAME=cn, GIT_COMMITTER_EMAIL=ce, GIT_COMMITTER_DATE=cd)
    args = [x for p in parents for x in ('-p', new.get(p, p))]
    n = git('commit-tree', '-S', c + '^{tree}', *args, '-F', '-', inp=msg, env=env).decode().strip()
    nraw = git('cat-file', 'commit', n); nhead, nmsg = nraw.split(b'\n\n', 1)
    assert b'\ngpgsig ' in nhead and nmsg == msg, c
    new[c] = n; print(c[:8], '->', n[:8])
print('TIP', new[git('rev-parse', TIP).decode().strip()])
