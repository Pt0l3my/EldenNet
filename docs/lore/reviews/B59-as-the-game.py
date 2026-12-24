"""Lines that a test state shows open and the game keeps shut (sheet B59).

For each character with stages: a state for every stage that can be read, together with the readable stages before it,
early and late in a journey, with and without the character's other steps. Each state is read twice: a step without a
number as "not set" (A, said in so many words), and as Unknown, as the game has it (B). It prints the lines that open in A alone.

    python3 -I B59-as-the-game.py REPOSITORY WORKFOLDER     (WORKFOLDER must not exist yet; the engine must be built)
"""
import tomllib,glob,re,os,subprocess,collections,sys
from concurrent.futures import ThreadPoolExecutor
if len(sys.argv)!=3: sys.exit(__doc__)
H=os.path.abspath(sys.argv[1])+'/'; G=H+'build/src/en-tools/eldennet-engine'; C=H+'content/eldenring'; d=os.path.abspath(sys.argv[2])+'/'; os.makedirs(d)
cat=tomllib.load(open(C+'/flags/catalog.toml','rb'))['flag']; z={r['alias'] for r in cat if not r.get('id') and 'offset' not in r}
q=lambda a:'['+', '.join('"%s"'%x for x in a)+']'
rows=[r['alias'] for r in cat]
late=tomllib.load(open(H+'tests/fixtures/flagstates/erdtree_burned.toml','rb'))
W={'early':(["limgrave","stormhill","stormveil","liurnia","roundtable"],["boss.margit","story.hub_open","boss.godrick","runes.ge1"]),
   'late':(late['reached'],[a for a,v in late['flags'].items() if v and a not in z])}
A=re.compile(r"(?<!!)(?:flag|passed)\('([a-z_.0-9]+)'\)")
jobs=[]; ns=0
for f in sorted(glob.glob(C+'/personas/*.toml')):
    n=os.path.basename(f)[:-5]; st=tomllib.load(open(f,'rb')).get('stages',[]); k=C+'/knowledge/npcs/'+n+'.toml'
    seg=tomllib.load(open(k,'rb')).get('segment',[]) if os.path.exists(k) else []
    own={a for s in seg for w in ([s['when']] if isinstance(s.get('when'),str) else s.get('when',[])) for a in re.findall(r"(?:flag|passed)\('([a-z_.0-9]+)'\)",w)}
    own|={a for a in rows if a.split('.')[0]==n}; staged=set(); acc=set(); states=[]
    per=[[a for a in A.findall(s.get('when','')) if a not in z] for s in st]
    for p in per: staged|=set(p)
    extra=sorted(a for a in own if a not in z and a not in staged and not a.startswith(('boss.','story.','runes.')))
    for i,s in enumerate(st):
        acc|=set(per[i])
        for w,(r,b) in W.items():
            for e,x in (('all',extra),('none',[])) if extra else (('none',[]),): states.append(('%s_%s_%s'%(s['id'],w,e),r,sorted(set(b)|acc|set(x))))
            for one in extra: states.append(('%s_%s_%s'%(s['id'],w,one.replace('.','_')),r,sorted(set(b)|acc|{one})))
    if not states: continue
    for m in 'AB':
        os.makedirs(d+n+m)
        for t,r,fl in states:
            t=t[:60]; open(d+n+m+'/'+t+'.toml','w').write('schema = 1\nstate = "%s"\njourney = 1\nreached = %s\n'%(t,q(r))+('unproved = %s\n'%q(sorted(z)) if m=='B' else '')+'\n[flags]\n'+''.join('"%s" = true\n'%a for a in fl)+(''.join('"%s" = false\n'%a for a in sorted(z-set(fl))) if m=='A' else ''))
    ns+=len(states); jobs+=[(n,'A'),(n,'B')]
def run(j):
    n,m=j; o=d+n+m+'.txt'; p=subprocess.run([G,'golden','update','--unlock',C,'--states',d+n+m,'--npc',n,'--golden',o],capture_output=True,text=True)
    if not os.path.exists(o): return j,None,(p.stdout+p.stderr)[-160:]
    r={}; base=None
    for l in open(o):
        h=re.match(r'^== (\S+) @ (\S+)',l)
        if h: cur=set(base or ()); r[h[2]]=cur; first=base is None; base=cur if first else base; continue
        if l.startswith((' ','#','=')) or not l.strip() or not r: continue
        l=l.rstrip('\n')
        if first: cur.add(l)
        elif l[0]=='+': cur.add(l[1:].strip())
        elif l[0]=='-': cur.discard(l[1:].strip())
    return j,r,''
R={}
with ThreadPoolExecutor(4) as ex:
    for j,r,e in ex.map(run,jobs):
        if r is None: print('FAILED',j,e)
        R[j]=r
lost=collections.defaultdict(set); more=0
for n,m in jobs:
    if m=='A' and R[n,'A'] and R[n,'B']:
        for s in R[n,'A']:
            for u in R[n,'A'][s]-R[n,'B'].get(s,set()): lost[n,u.split()[0],u.split()[-1]].add(s)
            more+=len(R[n,'B'].get(s,set())-R[n,'A'][s])
print(len(jobs)//2,'characters',ns,'states | shut only in the game:',len(lost),'| open only in the game:',more)
for k,v in sorted(lost.items()): print(' ',*k,len(v),sorted(v)[:3])
