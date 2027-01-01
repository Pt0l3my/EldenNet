"""Which of our own words cost log lines: for each lost line, the words of every template of that step that was never seen kept."""
import ast,glob,re,sys,collections
S=sys.argv[1]; T=[]
for p in glob.glob('datapiler/**/*.py',recursive=True):
    for n in ast.walk(ast.parse(open(p).read())):
        if isinstance(n,ast.Call) and isinstance(n.func,ast.Attribute) and n.func.attr in('info','warn','error') and n.args and isinstance(n.args[0],ast.Constant) and isinstance(n.args[0].value,str):
            T.append((p.split('/')[-1],n.lineno,n.args[0].value))
kept,lost=set(),collections.Counter()
for p in glob.glob(S+'/in/**/jobs/*.log',recursive=True)+glob.glob(S+'/in/**/en-*.log',recursive=True):
    for l in open(p,errors='replace'):
        m=l.split('  ',3); said=l.rstrip('\n').split('job      ',1)[-1]
        if 'left out: it holds a name' in said: lost[p.split('/')[-1]]+=1
        else: kept.add(said)
text="\n".join(kept).lower()
runs=set(re.findall(r'[a-z]{4,}',text)); 
def rx(t): return re.compile('.*'.join(re.escape(x) for x in t.split('%s')),re.S)
ops=set(re.findall(r'op \d+ (\w+):',text))
never=[]
for f,n,t in T:
    m=re.match(r'op %s (\w+):',t)
    if not m or m.group(1) not in ops: continue
    if not any(rx(t).fullmatch(k) for k in kept if m.group(1) in k): never.append((f,n,m.group(1),t))
print(len(T),'templates',len(never),'of steps that ran were never seen kept; lost lines',sum(lost.values()))
for f,n,o,t in never:
    w=[x for x in dict.fromkeys(re.findall(r'[a-z]{4,}',t.lower())) if x not in text]
    print(f,n,o,'| words in no kept line:',w,'| body' if 'body' in t.lower() else '')
