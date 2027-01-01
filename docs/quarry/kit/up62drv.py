"""usage: up62drv.py ROOT PHASE [ZIP]: run ROOT's own DataPiler (with its tests' stand-in for Windows) through its API."""
import sys, os, json, time, threading, io, contextlib, base64, urllib.request, importlib.util
from pathlib import Path
root = Path(sys.argv[1]); phase = sys.argv[2]
sys.path[:0] = [str(root), str(root / "tests")]
os.chdir(root)
import _repo  # noqa
from datapiler import winapi, devkit_text, install
import datapiler
assert Path(datapiler.__file__).parents[1] == root, datapiler.__file__
from test_integration import IntegrationTest, UpdateTheWholeWay
import inspect, test_integration
FakeBackend = test_integration.FakeBackend
spec = importlib.util.spec_from_file_location("dpmain", str(root / "datapiler.py")); entry = importlib.util.module_from_spec(spec); spec.loader.exec_module(entry)
print("version", datapiler.VERSION if hasattr(datapiler, "VERSION") else "?")
if hasattr(devkit_text, "OWN"):
    f = devkit_text.locate("")
    print("reader", f.path.relative_to(root), devkit_text.version(""))
else:
    print("reader: this version has none of its own")
if phase == "take":
    h = IntegrationTest
    class T(UpdateTheWholeWay):
        def runTest(self): pass
    t = T(); t.root = root; t.entry = entry; t.gh = None; t.version = datapiler.VERSION
    with winapi.use(FakeBackend()):
        th, out, port = UpdateTheWholeWay.start(t, "--port", "0")
        raw = Path(sys.argv[3]).read_bytes()
        v = t.api(port, "/api/update/file", {"name": Path(sys.argv[3]).name, "data": base64.b64encode(raw).decode()})
        print(v["state"], v.get("plan")); [print("  ", c["id"], c["ok"], c["text"][:150]) for c in v["checks"]]
        print(t.api(port, "/api/update", {"action": "install"})); th.join(20); print("exit code", out.get("code"))
