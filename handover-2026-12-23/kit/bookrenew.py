"""Puts a build of EldenNet and GraceUI into the pictures' folder: the DLL, and GraceUI's folder with its real browser
app in place of the test build's stand-in page, the version file's rows renewed to match."""
import hashlib, os, re, shutil, sys
show, dll, grace, dist = sys.argv[1:]
shutil.copy2(dll, show + '/eldennet/eldennet.dll')
g = show + '/game/GraceUI'
user = show + '/user-kept'
if os.path.isdir(g + '/user'): shutil.move(g + '/user', user)
shutil.rmtree(g); shutil.copytree(grace, g)
if os.path.isdir(user):
    shutil.rmtree(g + '/user', ignore_errors=True); shutil.move(user, g + '/user')
shutil.rmtree(g + '/web'); shutil.copytree(dist, g + '/web')
t = open(g + '/graceui.toml').read()
t = re.sub(r'(?m)^"web/.*\n', '', t).rstrip('\n') + '\n'
for d, _, names in sorted(os.walk(g + '/web')):
    for n in sorted(names):
        p = os.path.join(d, n); b = open(p, 'rb').read()
        t += '"%s" = { size = %d, sha256 = "%s" }\n' % (os.path.relpath(p, g), len(b), hashlib.sha256(b).hexdigest())
open(g + '/graceui.toml', 'w').write(t)
print(t.split('\n')[1], sum(1 for l in t.split('\n') if l.startswith('"web/')))
