# one stand-in case by hand, TIMES times one after the other: one.py TREE CASE PREFIX TIMES LOG
import json,subprocess,sys,os,re
tree,case,prefix,times,log=sys.argv[1:6]
tests=json.loads(subprocess.run(["ctest","--show-only=json-v1"],cwd=tree,capture_output=True,text=True).stdout)["tests"]
t=[t for t in tests if t["name"]=="fakegame."+case][0]; cmd=list(t["command"])
i=cmd.index("--prefix"); cmd[i+1]=prefix
for sub in sys.argv[6:]:
    x,y=sub.split("=>"); cmd=[c.replace(x,y) for c in cmd]
e=dict(os.environ,WINEPREFIX=prefix,WINEDEBUG="-all"); e.pop("DISPLAY",None); e.pop("TMPDIR",None)
for n in range(int(times)):
    r=subprocess.run(cmd,capture_output=True,text=True,cwd=tree,env=e,errors="replace")
    out=r.stdout+r.stderr; open("%s.%d"%(log,n),"w").write(out)
    print(n,r.returncode,re.findall(r"^FAIL: .*$",out,flags=re.M)[:3],re.findall(r"renders=\d+ render_present=\d+",out)[-1:],re.findall(r"frame_ms_max=\S+ frame_ms_mean=\S+",out)[-1:],flush=True)
