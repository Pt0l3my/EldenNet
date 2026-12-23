# usage: sig.py SIGNAL WORD...: signals every process whose command line starts with a word given as "a|b" and holds the
# rest; never a shell (its command line may hold my own words).
import os, signal, sys
sig = getattr(signal, 'SIG' + sys.argv[1]); start, words = sys.argv[2], sys.argv[3:]
for p in os.listdir('/proc'):
    if p.isdigit() and int(p) != os.getpid():
        try: c = open(f'/proc/{p}/cmdline', 'rb').read().split(b'\0')
        except OSError: continue
        name = os.path.basename(c[0].decode('utf-8', 'replace')); line = b' '.join(c).decode('utf-8', 'replace')
        if name in ('bash', 'sh') or not name.startswith(tuple(start.split('|'))): continue
        if all(w in line for w in words): os.kill(int(p), sig); print(sys.argv[1], p, line[:110])
