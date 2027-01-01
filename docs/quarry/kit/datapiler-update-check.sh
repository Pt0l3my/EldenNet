set -u; S=/tmp/claude-0/s/938000856885/scratchpad; B=$S/up84; rm -rf $B; mkdir -p $B/g/Game $B/g/Smithbox; cd $B; touch g/Game/eldenring.exe g/Smithbox/Smithbox.exe
unzip -q $S/out/dp83/DataPiler-0.2.83.zip; ls DataPiler | head -30 | tr '\n' ' '; echo
python3 - $B <<'P'
import sys; sys.path.insert(0,sys.argv[1]+"/DataPiler")
from pathlib import Path; from datapiler.settings import save, Settings
b=Path(sys.argv[1]); save(b/"DataPiler/settings.json", Settings(game_dir=str(b/"g/Game"), smithbox_dir=str(b/"g/Smithbox"), devkit_dir=str(b/"g/old-kit")))
P
sum1(){ (cd DataPiler && sha256sum -c --quiet --strict manifest.sha256 && echo "whole by its manifest"); }
Z=$S/out/dp84/DataPiler-0.2.84.zip; D="timeout 60 python3 -B $S/up62drv.py $B/DataPiler"
echo "== 0.2.83 takes it"; $D take $Z 2>&1 | grep -v "INFO" | tail -12
cat > hp.py <<'P'
import sys, runpy, importlib.util
from pathlib import Path
root=Path(sys.argv[1]); sys.path[:0]=[str(root),str(root/"tests")]
sys.dont_write_bytecode=True
p=root/"update"/"0.2.84"/"update-helper.py"
spec=importlib.util.spec_from_file_location("h",p); h=importlib.util.module_from_spec(spec); sys.modules["h"]=h; spec.loader.exec_module(h)
said=[]
r=h.install(root, root/"update"/"pending.json", say=said.append) if sys.argv[2]=="in" else h.rollback(root, root/"update"/"backup-0.2.83", say=said.append)
print("helper", sys.argv[2], "->", r, "|", " / ".join(said)[-400:])
P
echo "== swap"; python3 hp.py $B/DataPiler in; sum1; $D look; grep devkit_dir DataPiler/settings.json | sed "s#$B##"
echo "== back"; python3 hp.py $B/DataPiler out; sum1; ls DataPiler/reader 2>&1 | sed "s#$B##"; $D look
echo "== again, and start it"; $D take $Z 2>&1 | tail -2; python3 hp.py $B/DataPiler in; sum1; $D take $Z 2>&1 | grep -v INFO | tail -9
