import json,sys,collections
def load(p):
    d=json.load(open(p)); t=[t for t in d['tables'] if t['name']=='t_dp58'][0]
    of=collections.defaultdict(list)
    for r in t['rows']: of[r[0]].append((r[1:5],r[5:]))
    return of
WHY=['over','again','round','waits','asks','flag','unclear','odd','toolong','choice']
def show(p):
    o=load(p); print('==',p.split('/')[-1]); print('talks',o[1],'work',o[14])
    print('questions that lines lie behind (scripts, before):',[(w[0],n[0],n[3]) for w,n in o[4] if n[3]][:40])
    print('stirs with an effect (q,with: asked,louder,lines,followed,on):')
    for w,n in o[11]:
        if n[1] or n[4]: print('  ',w[:2],n[:5])
    for s in sorted({w[0] for w,n in o[12]}):
        by=collections.Counter(); sp=collections.Counter()
        for w,n in o[12]:
            if w[0]==s and w[1] in (0,6): by[(w[1],w[2],w[3])]+=n[0]; sp[(w[1],w[2],w[3])]+=n[1]
        print('halts stir',s,[(k[0],WHY[k[1]],k[2],v,sp[k]) for k,v in by.most_common(16)])
    print('said',[(w[:2],n[:4]) for w,n in o[13] if w[1] in (0,2,6)])
    print('settled',[(w[:2],n[:2]) for w,n in o[15]])
    print('answers taken',[(w,n[:4]) for w,n in o[10] if n[3]][:40])
    st=sorted(o[16],key=lambda x:-sum(x[1]))
    print('stays (stir,calling,q,with: same,other,above,below,else):')
    for w,n in st[:36]: print('  ',w,n[:5])
    print('on the way back to the key (q,with: same,other,above,below,else):')
    for w,n in st:
        if w[1]==2: print('  ',w,n[:5])
    print('done on the way (bank,kind: scripts):',[(w[:2],n[0]) for w,n in sorted(o[17],key=lambda x:-x[1][0])])
    NAME={0:'silent: scripts, runs, given up',1:'variant (1 later, 2 no end)',2:'answers changed: scripts, one line, 2-5, more',3:'flags changed: scripts',4:'question, answer: scripts, only one',5:'ends behind it: why, question'}
    for k in range(6):
        print('sought',NAME[k]); 
        for w,n in sorted((x for x in o[18] if x[0][0]==k),key=lambda x:x[0] if k in (1,2,3) else [-x[1][0]]): print('  ',([WHY[w[1]]]+w[2:3] if k==5 else w[1:3]),n[:4])
KIND = {0: "steps left (steps, -, shut)", 1: "on (n: scripts, held, didn't, not looked at)", 2: "own way", 3: "caller's way", 4: "else (1 back, 2 to the end)", 5: "called stood", 6: "calls (bank, -, kind)"}
HOW = {0: "same", 1: "other", 2: "above", 3: "below", 4: "else"}
def near(p):
    o = load(p)
    for add, title in ((0, "the flags as they stand"), (10, "all runs")):
        print("== near a line:", title)
        for kind in range(7):
            some = sorted((x for x in o[19] if x[0][0] == kind + add), key=lambda x: -x[1][0])
            print("  ", KIND[kind], len(some))
            for w, n in some[:40]: print("       ", w[1], HOW.get(w[2], w[2]) if kind in (1, 2, 3) else w[2], w[3], n[:4])
for p in sys.argv[1:]: show(p), near(p)
