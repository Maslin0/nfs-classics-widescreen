# Assembles the GitHub repository folder: my sources, my configs, READMEs with links to the third-party parts.
# No game files and no third-party binaries. Usage: python -I mkrepo.py <repo dir>
import os, sys, shutil, re

G = r'D:\Games\NFS'
R = sys.argv[1]
os.makedirs(R, exist_ok=True)
VC = re.compile(r'call "[^"]*vcvars32\.bat" >nul', re.I)

def put(src, dst, text_fix=None):
    d = os.path.join(R, dst); os.makedirs(os.path.dirname(d), exist_ok=True)
    if text_fix:
        s = open(src, encoding='utf-8', errors='surrogateescape').read()
        open(d, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(text_fix(s))
    else:
        shutil.copyfile(src, d)

def bat_fix(depth):
    # build scripts: find Visual Studio with vswhere instead of a fixed path
    rel = '\\'.join(['..'] * depth)
    line = 'call "%~dp0' + rel + '\\tools\\vcvars32.bat" || exit /b 1'
    # built files go to ..\game (the folder that is copied over the game install)
    return lambda s: VC.sub(lambda m: line, s).replace('/OUT:..\\', '/OUT:..\\game\\').replace('/OUT:cdsfix.asi', '/OUT:..\\game\\cdsfix.asi').replace('/OUT:padnav.asi', '/OUT:..\\game\\padnav.asi')

# ---- NFS1SE: own patch DLL (IFORCE.DLL) + DPLAY stub ----
P = os.path.join(G, 'NFS1SE', '_patch')
for f in ('nfs1fix.c', 'nfs1fix.def', 'dplay.c', 'dplay.def', 'make_paths.py'): put(os.path.join(P, f), 'nfs1se/src/' + f)
put(os.path.join(P, 'build.bat'), 'nfs1se/src/build.bat', bat_fix(2))
for f in ('nfs1fix.ini', 'dgVoodoo.conf', 'README_nfs1fix.txt', 'nfs.cfg'): put(os.path.join(G, 'NFS1SE', f), 'nfs1se/game/' + f)
put(os.path.join(G, 'NFS1SE', 'GAMEDATA', 'CONFIG', 'JOYSTICK.CFG'), 'nfs1se/game/GAMEDATA/CONFIG/JOYSTICK.CFG')

# ---- NFS2SE: hudfix renderer proxy ----
P = os.path.join(G, 'NFS2SE', '_patch')
put(os.path.join(P, 'hudfix.c'), 'nfs2se/src/hudfix.c'); put(os.path.join(P, 'legend.h'), 'nfs2se/src/legend.h')
put(os.path.join(P, 'build.bat'), 'nfs2se/src/build.bat', bat_fix(2))
for f in ('nfs2se.ini', 'Xidi.ini', 'README_16x9_gamepad.txt', r'Drivers\hudfix\thrash.ini', r'FEDATA\PC\CONFIG\config.dat', r'FEDATA\PC\CONFIG\HUDCON.DAT', 'config.xml'):
    put(os.path.join(G, 'NFS2SE', f), 'nfs2se/game/' + f.replace('\\', '/'))

# ---- NFS3 / NFS4: legendfix renderer proxy (button legend) + configuration ----
for g in ('NFS3', 'NFS4'):
    P2 = os.path.join(G, g, '_patch')
    for f in ('legendfix.c', 'legend.h', 'gen.py'): put(os.path.join(P2, f), g.lower() + '/src/' + f)
    put(os.path.join(P2, 'build.bat'), g.lower() + '/src/build.bat', bat_fix(2))
    put(os.path.join(G, g, 'drivers', 'legendfix', 'thrash.ini'), g.lower() + '/game/drivers/legendfix/thrash.ini')
for f in ('nfs3.ini', 'Xidi.ini', 'README_16x9_gamepad.txt', r'drivers\nglide\thrash.ini', r'FEDATA\CONFIG\config.dat'):
    put(os.path.join(G, 'NFS3', f), 'nfs3/game/' + f.replace('\\', '/'))
for f in ('nfs4.ini', 'Xidi.ini', 'README_16x9_gamepad.txt', r'drivers\vulkan\vulkan.ini', r'SAVEDATA\config.dat'):
    put(os.path.join(G, 'NFS4', f), 'nfs4/game/' + f.replace('\\', '/'))

# ---- NFS5: cdsfix.asi, wsfix renderer proxy, setpad.py ----
P = os.path.join(G, 'NFS5', '_patch')
for f in ('cdsfix.c', 'wsfix.c', 'wsfix.def', 'wsfix_names.h', 'wsfix_stubs.h', 'setpad.py', 'padnav.c'): put(os.path.join(P, f), 'nfs5/src/' + f)
for f in ('build_cdsfix.bat', 'build_wsfix.bat', 'build_padnav.bat'): put(os.path.join(P, f), 'nfs5/src/' + f, bat_fix(2))
for f in ('nfs5.ini', 'Xidi.ini', 'README_16x9_gamepad.txt', r'Drivers\wsfix\thrash.ini', r'Drivers\opengl3\thrash.ini', r'Drivers\opengl1\thrash.ini', 'config.xml', 'fe.txt'):
    put(os.path.join(G, 'NFS5', f), 'nfs5/game/' + f.replace('\\', '/'))

# ---- tools: test aids, patch packer ----
for f in ('glshot.c', 'fakepad.c', 'dispy.c', 'watch.c'):
    put(os.path.join(P, f), 'tools/testaids/' + f, lambda s: s.replace('D:/Games/NFS/NFS5/watch.log', 'watch.log'))
for f in ('build_glshot.bat', 'build_fakepad.bat', 'build_dispy.bat', 'build_watch.bat'):
    put(os.path.join(P, f), 'tools/testaids/' + f, bat_fix(2))
for f in ('build.py', 'diff.py', 'itest.py', 'mkrepo.py', 'install_template.ps1', 'README_all.txt', 'mkmanifest.py', 'mkrelease.py', 'rtest.py'): put(os.path.join(G, '_work', 'pack', f), 'tools/pack/' + f)
for f in ('gsrv.py', 'gc.sh', 'ui.py', 'waitidle.py', 'gpost.py', 'n1post.py', 'n1fg.py', 'n5pad2.py', 'memscan.py'): put(os.path.join(G, '_work', 'tools', f), 'tools/gametest/' + f)
# repo-level files (README.md, LICENSE, .gitignore, build_all.bat, tools/vcvars32.bat)
RF = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'repo_files')
for dp, dn, fn in os.walk(RF):
    for f in fn: put(os.path.join(dp, f), os.path.relpath(os.path.join(dp, f), RF))
print('ok', sum(len(fn) for _, _, fn in os.walk(R)), 'files')
