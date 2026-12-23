import subprocess,tomllib,re
g=lambda p: subprocess.run(['git','-C','/home/user/eldennet','show','origin/feat/lore:'+p],capture_output=True).stdout.decode()
cat=tomllib.loads(g('content/eldenring/flags/catalog.toml'))
flags={}
blocks={b['alias']:b for b in cat.get('block',[])}
for f in cat['flag']:
    flags[f['alias']]=f.get('id',0) or blocks.get(f.get('block'),{}).get('base',0)
w=tomllib.loads(g('content/eldenring/world/stages.toml'))
key=[k for k,v in w.items() if isinstance(v,list)][0]
ws={x['id']:x for x in w[key]}
names=subprocess.run(['git','-C','/home/user/eldennet','ls-tree','-r','--name-only','origin/feat/lore','content/eldenring/knowledge/lore'],capture_output=True).stdout.decode().split()
ev=set()
for n in names:
    for m in re.finditer(r"\b(flag|boss|world)\('([^']+)'\)",g(n)): ev.add(m.groups())
def atoms(k,a):
    if k=='world': return [x for m in re.findall(r"\b(flag|boss|world)\('([^']+)'\)",ws[a]['when']) for x in atoms(*m)]
    return [('boss.' if k=='boss' else '')+a]
no=[(k,a) for k,a in sorted(ev) if not all(flags.get(x,0) for x in atoms(k,a))]
print(len(ev),'signs;',len(no),'without an id',no)
