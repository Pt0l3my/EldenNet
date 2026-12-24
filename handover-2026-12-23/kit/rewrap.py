# Rewraps the paragraphs of a document that hold an added line over 120 characters (tables and code left alone).
import re, subprocess, sys, textwrap
for p in sys.argv[1:]:
    d = subprocess.run(['git', 'diff', '-U0', '--', p], capture_output=True, text=True).stdout
    added = set(); n = 0
    for l in d.split('\n'):
        m = re.match(r'@@ -\S+ \+(\d+)', l)
        if m: n = int(m.group(1)); continue
        if l.startswith('+') and not l.startswith('+++'): added.add(n); n += 1
    L = open(p, encoding='utf-8').read().split('\n')
    long = [i for i in sorted(added, reverse=True) if len(L[i-1]) > 120 and L[i-1].lstrip()[:1] not in ('|', '>')]
    done = 10**9
    for i in long:
        a = i - 1
        if a >= done: continue
        ind = re.match(r' *', L[a]).group()
        start = lambda s: re.match(r' *([-*] |\d+\. |Later \(|#)', s)
        while not start(L[a]) and a > 0 and L[a-1].strip() and a in added: a -= 1
        b = i
        while b < len(L) and b + 1 in added and L[b].strip() and not start(L[b]): b += 1
        first = re.match(r' *', L[a]).group(); rest = first + ('  ' if re.match(r' *[-*] ', L[a]) else '   ' if re.match(r' *\d+\. ', L[a]) else '')
        w = textwrap.wrap(' '.join(x.strip() for x in L[a:b]), 120, initial_indent=first, subsequent_indent=rest, break_long_words=False, break_on_hyphens=False)
        bad = [x for x in w[1:] if re.match(r' *\w+:', x)]
        if bad: print('CHECK', p, bad)
        L[a:b] = w; done = a
    open(p, 'w', encoding='utf-8').write('\n'.join(L)); print(p, len(long), 'long lines')
